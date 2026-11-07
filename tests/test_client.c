#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif

#include "thornhttp/thornhttp.h"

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
    THORN_TEST_CHECK_INT(thornhttp_get("https://example.com/", &response),
                         THORNHTTP_ERR_UNSUPPORTED);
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

    do {
        result = waitpid(server->pid, &status, 0);
    } while (result < 0 && errno == EINTR);

    if (result < 0 || !WIFEXITED(status)) {
        return -1;
    }

    return WEXITSTATUS(status);
}

static void test_get_request(void)
{
    static const char response[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 12\r\n"
        "Content-Type: text/plain\r\n"
        "\r\n"
        "hello server";
    test_server server;
    thornhttp_response result;
    char url[64];

    if (server_start(&server, "GET /hello HTTP/1.1\r\n", response,
                     sizeof(response) - 1u) != 0) {
        THORN_TEST_CHECK(0 && "failed to start local test server");
        return;
    }

    (void)snprintf(url, sizeof(url), "http://127.0.0.1:%u/hello",
                   (unsigned int)server.port);

    thornhttp_response_init(&result);
    THORN_TEST_CHECK_INT(thornhttp_get(url, &result), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(result.status_code, 200);
    THORN_TEST_CHECK_STR(result.reason, "OK");
    THORN_TEST_CHECK_STR(thornhttp_response_header(&result, "content-type"), "text/plain");
    THORN_TEST_CHECK_INT(result.body_len, 12);
    if (result.body_len == 12 && result.body != NULL) {
        THORN_TEST_CHECK(memcmp(result.body, "hello server", 12) == 0);
    }
    thornhttp_response_free(&result);

    THORN_TEST_CHECK_INT(server_wait(&server), 0);
}

static void test_post_request(void)
{
    static const char response[] =
        "HTTP/1.1 201 Created\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "5\r\n"
        "saved\r\n"
        "0\r\n"
        "\r\n";
    test_server server;
    thornhttp_response result;
    char url[64];

    if (server_start(&server, "POST /submit HTTP/1.1", response,
                     sizeof(response) - 1u) != 0) {
        THORN_TEST_CHECK(0 && "failed to start local test server");
        return;
    }

    (void)snprintf(url, sizeof(url), "http://127.0.0.1:%u/submit",
                   (unsigned int)server.port);

    thornhttp_response_init(&result);
    THORN_TEST_CHECK_INT(thornhttp_post(url, "hello", 5, "text/plain", &result),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(result.status_code, 201);
    THORN_TEST_CHECK_INT(result.body_len, 5);
    if (result.body_len == 5 && result.body != NULL) {
        THORN_TEST_CHECK(memcmp(result.body, "saved", 5) == 0);
    }
    thornhttp_response_free(&result);

    THORN_TEST_CHECK_INT(server_wait(&server), 0);
}

static void test_head_request(void)
{
    static const char response[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 99\r\n"
        "\r\n";
    test_server server;
    thornhttp_client client;
    thornhttp_request request;
    thornhttp_response result;
    char url[64];

    if (server_start(&server, "HEAD / HTTP/1.1\r\n", response,
                     sizeof(response) - 1u) != 0) {
        THORN_TEST_CHECK(0 && "failed to start local test server");
        return;
    }

    (void)snprintf(url, sizeof(url), "http://127.0.0.1:%u/", (unsigned int)server.port);

    thornhttp_request_init(&request);
    THORN_TEST_CHECK_INT(thornhttp_request_set_url(&request, url), THORNHTTP_OK);
    request.method = THORNHTTP_HEAD;

    thornhttp_response_init(&result);
    THORN_TEST_CHECK_INT(thornhttp_client_init(&client, NULL), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_client_perform(&client, &request, &result),
                         THORNHTTP_OK);
    thornhttp_client_cleanup(&client);

    THORN_TEST_CHECK_INT(result.status_code, 200);
    THORN_TEST_CHECK_INT(result.body_len, 0);

    thornhttp_response_free(&result);
    thornhttp_request_free(&request);

    THORN_TEST_CHECK_INT(server_wait(&server), 0);
}

static void test_connection_refused(void)
{
    test_server server;
    thornhttp_response response;
    char url[64];

    if (server_open(&server) != 0) {
        THORN_TEST_CHECK(0 && "failed to reserve a loopback port");
        return;
    }

    /*
     * Keep the port reserved while closing the listener so that the client is
     * rejected instead of racing another process for the port.
     */
    {
        unsigned short port = server.port;

        (void)close(server.listen_fd);
        (void)snprintf(url, sizeof(url), "http://127.0.0.1:%u/", (unsigned int)port);
    }

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_get(url, &response), THORNHTTP_ERR_CONNECT);
    thornhttp_response_free(&response);
}

#else /* _WIN32 */

static void test_posix_only_tests_skipped(void)
{
    /* The end-to-end tests require fork() and a POSIX socket API. */
    THORN_TEST_CHECK(1);
}

#endif /* _WIN32 */

int main(void)
{
#ifndef _WIN32
    (void)signal(SIGPIPE, SIG_IGN);
#endif

    THORN_TEST_RUN(test_https_is_unsupported);
    THORN_TEST_RUN(test_invalid_arguments);

#ifndef _WIN32
    THORN_TEST_RUN(test_get_request);
    THORN_TEST_RUN(test_post_request);
    THORN_TEST_RUN(test_head_request);
    THORN_TEST_RUN(test_connection_refused);
#else
    THORN_TEST_RUN(test_posix_only_tests_skipped);
#endif

    return thorn_test_report();
}
