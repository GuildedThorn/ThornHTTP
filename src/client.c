#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif

#include "thornhttp/client.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "thornhttp/version.h"

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
typedef SOCKET thornhttp_socket;
typedef int thornhttp_ssize;
typedef int thornhttp_socklen;
#  define THORNHTTP_INVALID_SOCKET INVALID_SOCKET
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <poll.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#  include <unistd.h>
typedef int thornhttp_socket;
typedef ssize_t thornhttp_ssize;
typedef socklen_t thornhttp_socklen;
#  define THORNHTTP_INVALID_SOCKET (-1)
#endif

#ifdef MSG_NOSIGNAL
#  define THORNHTTP_SEND_FLAGS MSG_NOSIGNAL
#else
#  define THORNHTTP_SEND_FLAGS 0
#endif

void thornhttp_client_config_init(thornhttp_client_config *config)
{
    if (config == NULL) {
        return;
    }

    config->connect_timeout_ms = 10000u;
    config->io_timeout_ms = 30000u;
    config->max_header_bytes = (size_t)THORNHTTP_DEFAULT_MAX_HEADER_BYTES;
    config->max_body_bytes = (size_t)THORNHTTP_DEFAULT_MAX_BODY_BYTES;
    config->user_agent = "thornhttp/" THORNHTTP_VERSION_STRING;
}

static void thornhttp_close_fd(thornhttp_socket fd)
{
    if (fd == THORNHTTP_INVALID_SOCKET) {
        return;
    }

#ifdef _WIN32
    (void)closesocket(fd);
#else
    (void)close(fd);
#endif
}

static void thornhttp_close_socket(thornhttp_client *client)
{
    if (client == NULL || client->socket_handle == (intptr_t)THORNHTTP_INVALID_SOCKET) {
        return;
    }

    thornhttp_close_fd((thornhttp_socket)client->socket_handle);
    client->socket_handle = (intptr_t)THORNHTTP_INVALID_SOCKET;
}

static int thornhttp_last_error(void)
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

static int thornhttp_is_interrupt(int error)
{
#ifdef _WIN32
    return error == WSAEINTR;
#else
    return error == EINTR;
#endif
}

static int thornhttp_is_would_block(int error)
{
#ifdef _WIN32
    return error == WSAEWOULDBLOCK;
#else
    return error == EAGAIN || error == EWOULDBLOCK;
#endif
}

static int thornhttp_is_connect_pending(int error)
{
#ifdef _WIN32
    return error == WSAEWOULDBLOCK;
#else
    return error == EINPROGRESS || error == EWOULDBLOCK;
#endif
}

static int thornhttp_set_nonblocking(thornhttp_socket fd)
{
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(fd, (long)FIONBIO, &mode) == 0 ? 0 : -1;
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0 ? 0 : -1;
#endif
}

/*
 * Returns 1 when ready, 0 on timeout, -1 on error.
 */
static int thornhttp_wait(thornhttp_socket fd, int for_write, unsigned int timeout_ms)
{
    int timeout;

    if (timeout_ms == 0) {
        timeout = -1;
    } else if (timeout_ms > (unsigned int)INT_MAX) {
        timeout = INT_MAX;
    } else {
        timeout = (int)timeout_ms;
    }

#ifdef _WIN32
    {
        WSAPOLLFD descriptor;
        descriptor.fd = fd;
        descriptor.events = (short)(for_write != 0 ? POLLOUT : POLLIN);
        descriptor.revents = 0;
        return WSAPoll(&descriptor, (ULONG)1, timeout);
    }
#else
    {
        struct pollfd descriptor;
        descriptor.fd = fd;
        descriptor.events = (short)(for_write != 0 ? POLLOUT : POLLIN);
        descriptor.revents = 0;
        return poll(&descriptor, (nfds_t)1, timeout);
    }
#endif
}

static thornhttp_status thornhttp_connect(thornhttp_socket fd, const struct sockaddr *address,
                                          thornhttp_socklen address_length,
                                          unsigned int timeout_ms)
{
    int result;
    int error;
    int socket_error = 0;
    thornhttp_socklen option_length;

    result = connect(fd, address, address_length);
    if (result == 0) {
        return THORNHTTP_OK;
    }

    error = thornhttp_last_error();
    if (!thornhttp_is_connect_pending(error)) {
        return THORNHTTP_ERR_CONNECT;
    }

    for (;;) {
        int ready = thornhttp_wait(fd, 1, timeout_ms);

        if (ready == 0) {
            return THORNHTTP_ERR_TIMEOUT;
        }
        if (ready < 0) {
            error = thornhttp_last_error();
            if (thornhttp_is_interrupt(error)) {
                continue;
            }
            return THORNHTTP_ERR_CONNECT;
        }
        break;
    }

    option_length = (thornhttp_socklen)sizeof(socket_error);
#ifdef _WIN32
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, (char *)&socket_error, &option_length) != 0) {
        return THORNHTTP_ERR_CONNECT;
    }
#else
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &socket_error, &option_length) != 0) {
        return THORNHTTP_ERR_CONNECT;
    }
#endif

    if (socket_error != 0) {
        return THORNHTTP_ERR_CONNECT;
    }

    return THORNHTTP_OK;
}

static thornhttp_status thornhttp_send_all(thornhttp_socket fd, const void *data,
                                           size_t length, unsigned int timeout_ms)
{
    const unsigned char *bytes = (const unsigned char *)data;
    size_t sent = 0;

    while (sent < length) {
        size_t chunk = length - sent;
        thornhttp_ssize result;

        if (chunk > (size_t)INT_MAX) {
            chunk = (size_t)INT_MAX;
        }

#ifdef _WIN32
        result = send(fd, (const char *)(bytes + sent), (int)chunk, THORNHTTP_SEND_FLAGS);
#else
        result = send(fd, (const char *)(bytes + sent), chunk, THORNHTTP_SEND_FLAGS);
#endif
        if (result > 0) {
            sent += (size_t)result;
            continue;
        }
        if (result == 0) {
            return THORNHTTP_ERR_IO;
        }

        {
            int error = thornhttp_last_error();

            if (thornhttp_is_interrupt(error)) {
                continue;
            }
            if (thornhttp_is_would_block(error)) {
                int ready = thornhttp_wait(fd, 1, timeout_ms);

                if (ready == 0) {
                    return THORNHTTP_ERR_TIMEOUT;
                }
                if (ready < 0) {
                    error = thornhttp_last_error();
                    if (thornhttp_is_interrupt(error)) {
                        continue;
                    }
                    return THORNHTTP_ERR_IO;
                }
                continue;
            }
            return THORNHTTP_ERR_IO;
        }
    }

    return THORNHTTP_OK;
}

static thornhttp_status thornhttp_receive(thornhttp_socket fd, unsigned char *buffer,
                                          size_t capacity, size_t *received,
                                          unsigned int timeout_ms)
{
    if (capacity > (size_t)INT_MAX) {
        capacity = (size_t)INT_MAX;
    }

    for (;;) {
#ifdef _WIN32
        thornhttp_ssize result = recv(fd, (char *)buffer, (int)capacity, 0);
#else
        thornhttp_ssize result = recv(fd, (char *)buffer, capacity, 0);
#endif

        if (result >= 0) {
            *received = (size_t)result;
            return THORNHTTP_OK;
        }

        {
            int error = thornhttp_last_error();

            if (thornhttp_is_interrupt(error)) {
                continue;
            }
            if (thornhttp_is_would_block(error)) {
                int ready = thornhttp_wait(fd, 0, timeout_ms);

                if (ready == 0) {
                    return THORNHTTP_ERR_TIMEOUT;
                }
                if (ready < 0) {
                    error = thornhttp_last_error();
                    if (thornhttp_is_interrupt(error)) {
                        continue;
                    }
                    return THORNHTTP_ERR_IO;
                }
                continue;
            }
            return THORNHTTP_ERR_IO;
        }
    }
}

thornhttp_status thornhttp_client_init(thornhttp_client *client,
                                       const thornhttp_client_config *config)
{
    if (client == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    memset(client, 0, sizeof(*client));

    if (config != NULL) {
        client->config = *config;
    } else {
        thornhttp_client_config_init(&client->config);
    }

    client->socket_handle = (intptr_t)THORNHTTP_INVALID_SOCKET;

#ifdef _WIN32
    {
        WSADATA wsa_data;

        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
            return THORNHTTP_ERR_IO;
        }
        client->wsa_started = 1;
    }
#endif

    return THORNHTTP_OK;
}

void thornhttp_client_cleanup(thornhttp_client *client)
{
    if (client == NULL) {
        return;
    }

    thornhttp_close_socket(client);

#ifdef _WIN32
    if (client->wsa_started != 0) {
        (void)WSACleanup();
        client->wsa_started = 0;
    }
#endif

    memset(client, 0, sizeof(*client));
    client->socket_handle = (intptr_t)THORNHTTP_INVALID_SOCKET;
}

thornhttp_status thornhttp_client_perform(thornhttp_client *client,
                                          const thornhttp_request *request,
                                          thornhttp_response *response)
{
    thornhttp_status status;
    thornhttp_buffer head;
    thornhttp_parser parser;
    struct addrinfo hints;
    struct addrinfo *addresses = NULL;
    struct addrinfo *address;
    char port_text[6];
    int result;
    int parser_ready = 0;
    thornhttp_socket fd = THORNHTTP_INVALID_SOCKET;
    unsigned char receive_buffer[8192];

    if (client == NULL || request == NULL || response == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (request->url.scheme == NULL || request->url.host == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (thornhttp__ascii_casecmp(request->url.scheme, "http") != 0) {
        return THORNHTTP_ERR_UNSUPPORTED;
    }

    if (request->url.userinfo != NULL) {
        return THORNHTTP_ERR_UNSUPPORTED;
    }

    if (request->body_len > 0 && request->body == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    thornhttp__buffer_init(&head);

    status = thornhttp__request_build(request, client->config.user_agent, &head);
    if (status != THORNHTTP_OK) {
        thornhttp__buffer_free(&head);
        return status;
    }

    (void)snprintf(port_text, sizeof(port_text), "%u", (unsigned int)request->url.port);

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    result = getaddrinfo(request->url.host, port_text, &hints, &addresses);
    if (result != 0) {
        thornhttp__buffer_free(&head);
        return THORNHTTP_ERR_RESOLVE;
    }

    status = THORNHTTP_ERR_CONNECT;

    for (address = addresses; address != NULL; address = address->ai_next) {
        fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (fd == THORNHTTP_INVALID_SOCKET) {
            continue;
        }

#ifdef SO_NOSIGPIPE
        {
            int enabled = 1;
            (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &enabled,
                             (thornhttp_socklen)sizeof(enabled));
        }
#endif

        if (thornhttp_set_nonblocking(fd) != 0) {
            thornhttp_close_fd(fd);
            fd = THORNHTTP_INVALID_SOCKET;
            continue;
        }

        status = thornhttp_connect(fd, address->ai_addr,
                                   (thornhttp_socklen)address->ai_addrlen,
                                   client->config.connect_timeout_ms);
        if (status == THORNHTTP_OK) {
            break;
        }

        thornhttp_close_fd(fd);
        fd = THORNHTTP_INVALID_SOCKET;
    }

    freeaddrinfo(addresses);

    if (fd == THORNHTTP_INVALID_SOCKET) {
        thornhttp__buffer_free(&head);
        return status == THORNHTTP_OK ? THORNHTTP_ERR_CONNECT : status;
    }

    client->socket_handle = (intptr_t)fd;

    status = thornhttp_send_all(fd, head.data, head.len, client->config.io_timeout_ms);
    thornhttp__buffer_free(&head);

    if (status != THORNHTTP_OK) {
        goto done;
    }

    thornhttp__parser_init(&parser, response, client->config.max_header_bytes,
                           client->config.max_body_bytes,
                           request->method == THORNHTTP_HEAD ? 1 : 0);
    parser_ready = 1;

    for (;;) {
        size_t received = 0;
        size_t consumed = 0;
        thornhttp_parse_result parse_result;

        status = thornhttp_receive(fd, receive_buffer, sizeof(receive_buffer), &received,
                                   client->config.io_timeout_ms);
        if (status != THORNHTTP_OK) {
            break;
        }

        if (received == 0) {
            status = thornhttp__parser_finish(&parser);
            break;
        }

        parse_result =
            thornhttp__parser_execute(&parser, receive_buffer, received, &consumed);

        if (parse_result == THORNHTTP_PARSE_ERROR) {
            status = parser.error;
            break;
        }
        if (parse_result == THORNHTTP_PARSE_DONE) {
            status = THORNHTTP_OK;
            break;
        }
    }

done:
    if (parser_ready != 0) {
        thornhttp__parser_dispose(&parser);
    }

    thornhttp_close_socket(client);
    return status;
}

thornhttp_status thornhttp_get(const char *url, thornhttp_response *response)
{
    thornhttp_client_config config;
    thornhttp_client client;
    thornhttp_request request;
    thornhttp_status status;

    if (url == NULL || response == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    thornhttp_response_init(response);
    thornhttp_request_init(&request);
    thornhttp_client_config_init(&config);

    status = thornhttp_request_set_url(&request, url);
    if (status == THORNHTTP_OK) {
        request.method = THORNHTTP_GET;
        status = thornhttp_client_init(&client, &config);
        if (status == THORNHTTP_OK) {
            status = thornhttp_client_perform(&client, &request, response);
            thornhttp_client_cleanup(&client);
        }
    }

    thornhttp_request_free(&request);
    return status;
}

thornhttp_status thornhttp_post(const char *url, const void *body, size_t body_len,
                                const char *content_type, thornhttp_response *response)
{
    thornhttp_client_config config;
    thornhttp_client client;
    thornhttp_request request;
    thornhttp_status status;

    if (url == NULL || response == NULL || (body_len > 0 && body == NULL)) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    thornhttp_response_init(response);
    thornhttp_request_init(&request);
    thornhttp_client_config_init(&config);

    status = thornhttp_request_set_url(&request, url);
    if (status == THORNHTTP_OK) {
        request.method = THORNHTTP_POST;

        status = thornhttp_request_set_body(&request, body, body_len);
        if (status == THORNHTTP_OK && content_type != NULL) {
            status = thornhttp_request_set_header(&request, "Content-Type", content_type);
        }
    }

    if (status == THORNHTTP_OK) {
        status = thornhttp_client_init(&client, &config);
        if (status == THORNHTTP_OK) {
            status = thornhttp_client_perform(&client, &request, response);
            thornhttp_client_cleanup(&client);
        }
    }

    thornhttp_request_free(&request);
    return status;
}
