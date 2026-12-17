#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif

#include "thornhttp/thornhttp.h"
#include "thornhttp/build_config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#  include <arpa/inet.h>
#  include <netinet/in.h>
#  include <signal.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

#include "test.h"

static void test_https_is_unsupported(void)
{
    thornhttp_response response;

    thornhttp_response_init(&response);
#if THORNHTTP_HAS_TLS
    /* With TLS compiled in, https parsing is supported; actual connect may fail,
     * but the URL must not be rejected as unsupported. Use an unroutable port
     * on localhost to get a connect error, not UNSUPPORTED. */
    {
        thornhttp_status st = thornhttp_get("https://127.0.0.1:1/", &response);
        THORN_TEST_CHECK(st != THORNHTTP_ERR_UNSUPPORTED);
    }
#else
    THORN_TEST_CHECK_INT(thornhttp_get("https://example.com/", &response),
                         THORNHTTP_ERR_UNSUPPORTED);
#endif
    thornhttp_response_free(&response);
}

static void test_invalid_arguments(void)
{
    thornhttp_response response;
    thornhttp_request request;
    thornhttp_client client;

    THORN_TEST_CHECK_INT(thornhttp_get(NULL, &response), THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_get("http://example.com/", NULL),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_post("http://example.com/", NULL, 1, NULL, &response),
                         THORNHTTP_ERR_INVALID_ARGUMENT);

    thornhttp_request_init(&request);
    request.method = THORNHTTP_GET;
    THORN_TEST_CHECK_INT(thornhttp_client_init(&client, NULL), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_client_perform(&client, &request, &response),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    thornhttp_client_cleanup(&client);
    thornhttp_request_free(&request);
}

#ifndef _WIN32

typedef struct test_server {
    int listen_fd;
    unsigned short port;
    pid_t pid;
} test_server;

static int server_open(test_server *server)
{
    struct sockaddr_in address;
    socklen_t address_length = (socklen_t)sizeof(address);
    int fd;
    int enabled = 1;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }

    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, (socklen_t)sizeof(enabled));

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;

    if (bind(fd, (const struct sockaddr *)&address, (socklen_t)sizeof(address)) != 0 ||
        listen(fd, 1) != 0 ||
        getsockname(fd, (struct sockaddr *)&address, &address_length) != 0) {
        (void)close(fd);
        return -1;
    }

    server->listen_fd = fd;
    server->port = ntohs(address.sin_port);
    server->pid = -1;
    return 0;
}

static size_t request_content_length(const char *headers)
{
    const char *cursor = strstr(headers, "Content-Length: ");
    size_t value = 0;

    if (cursor == NULL) {
        return 0;
    }

    cursor += strlen("Content-Length: ");
    while (*cursor >= '0' && *cursor <= '9') {
        value = value * 10u + (size_t)(*cursor - '0');
        ++cursor;
    }

    return value;
}

static ssize_t read_request(int fd, char *buffer, size_t capacity)
{
    size_t used = 0;
    size_t header_end = 0;
    size_t content_length = 0;
    int have_headers = 0;

    while (used + 1u < capacity) {
        ssize_t count;

        if (have_headers && used >= header_end + content_length) {
            break;
        }

        count = recv(fd, buffer + used, capacity - used - 1u, 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (count == 0) {
            break;
        }

        used += (size_t)count;
        buffer[used] = '\0';

        if (!have_headers) {
            char *end = strstr(buffer, "\r\n\r\n");

            if (end != NULL) {
                header_end = (size_t)(end - buffer) + 4u;
                content_length = request_content_length(buffer);
                have_headers = 1;
            }
        }
    }

    buffer[used] = '\0';
    return (ssize_t)used;
}

static void server_child(int listen_fd, const char *expected, const char *response,
                         size_t response_length)
{
    int client;
    char buffer[8192];
    ssize_t count;
    int status = 1;

    client = accept(listen_fd, NULL, NULL);
    (void)close(listen_fd);

    if (client < 0) {
        _exit(1);
    }

    count = read_request(client, buffer, sizeof(buffer));
    if (count > 0 && expected != NULL && strstr(buffer, expected) != NULL) {
        status = 0;
    }

    if (status == 0) {
        size_t sent = 0;

        while (sent < response_length) {
            ssize_t written = send(client, response + sent, response_length - sent, 0);

            if (written <= 0) {
                status = 1;
                break;
            }
            sent += (size_t)written;
        }
    }

    (void)close(client);
    _exit(status);
}

static int server_start(test_server *server, const char *expected, const char *response,
                        size_t response_length)
{
    if (server_open(server) != 0) {
        return -1;
    }

    server->pid = fork();
    if (server->pid < 0) {
        (void)close(server->listen_fd);
        return -1;
    }

    if (server->pid == 0) {
        server_child(server->listen_fd, expected, response, response_length);
    }

    (void)close(server->listen_fd);
    server->listen_fd = -1;
    return 0;
}

static int server_wait(test_server *server)
{
    int status = 0;
    pid_t result;

    if (server->pid < 0) {
        return -1;
    }

    do {
        result = waitpid(server->pid, &status, 0);
    } while (result < 0 && errno == EINTR);

    server->pid = -1;
    if (result < 0) {
        return -1;
    }

    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

static void test_get_round_trip(void)
{
    static const char response_text[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 2\r\n"
        "Content-Type: text/plain\r\n"
        "Connection: close\r\n"
        "\r\n"
        "OK";
    static const char expected[] =
        "GET /hello HTTP/1.1\r\n"
        "Host: 127.0.0.1:";
    test_server server;
    thornhttp_response response;
    char url[64];
    thornhttp_status status;

    THORN_TEST_CHECK(server_start(&server, expected, response_text,
                                  sizeof(response_text) - 1) == 0);

    (void)snprintf(url, sizeof url, "http://127.0.0.1:%u/hello", (unsigned int)server.port);

    thornhttp_response_init(&response);
    status = thornhttp_get(url, &response);

    THORN_TEST_CHECK_INT(status, THORNHTTP_OK);
    THORN_TEST_CHECK_INT(response.status_code, 200);
    THORN_TEST_CHECK_STR(response.reason, "OK");
    THORN_TEST_CHECK(response.body_len == 2);
    THORN_TEST_CHECK(memcmp(response.body, "OK", 2) == 0);
    thornhttp_response_free(&response);
    THORN_TEST_CHECK(server_wait(&server) == 0);
}

static void test_post_round_trip(void)
{
    static const char response_text[] =
        "HTTP/1.1 201 Created\r\n"
        "Content-Length: 4\r\n"
        "Connection: close\r\n"
        "\r\n"
        "done";
    /* Host is the first header emitted by the builder, so this is contiguous. */
    static const char expected[] =
        "POST /submit HTTP/1.1\r\n"
        "Host: 127.0.0.1:";
    test_server server;
    thornhttp_response response;
    char url[64];
    thornhttp_status status;

    THORN_TEST_CHECK(server_start(&server, expected, response_text,
                                  sizeof(response_text) - 1) == 0);

    (void)snprintf(url, sizeof url, "http://127.0.0.1:%u/submit", (unsigned int)server.port);

    thornhttp_response_init(&response);
    status = thornhttp_post(url, "name", 4, "text/plain", &response);

    THORN_TEST_CHECK_INT(status, THORNHTTP_OK);
    THORN_TEST_CHECK_INT(response.status_code, 201);
    THORN_TEST_CHECK(response.body_len == 4);
    if (status == THORNHTTP_OK && response.body != NULL && response.body_len == 4) {
        THORN_TEST_CHECK(memcmp(response.body, "done", 4) == 0);
    }
    thornhttp_response_free(&response);
    THORN_TEST_CHECK(server_wait(&server) == 0);
}

#endif /* _WIN32 */

int main(void)
{
    THORN_TEST_RUN(test_https_is_unsupported);
    THORN_TEST_RUN(test_invalid_arguments);
#ifndef _WIN32
    THORN_TEST_RUN(test_get_round_trip);
    THORN_TEST_RUN(test_post_round_trip);
#endif
    return thorn_test_report();
}
