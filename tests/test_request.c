#include "thornhttp/request.h"

#include <string.h>

#include "internal.h"
#include "test.h"

static void expect_request(const thornhttp_request *request, const char *expected)
{
    thornhttp_buffer buffer;
    size_t expected_length = strlen(expected);

    thornhttp__buffer_init(&buffer);
    THORN_TEST_CHECK_INT(thornhttp__request_build(request, "test-agent", &buffer),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(buffer.len, expected_length);
    if (buffer.len == expected_length && buffer.data != NULL) {
        THORN_TEST_CHECK(memcmp(buffer.data, expected, expected_length) == 0);
    }
    thornhttp__buffer_free(&buffer);
}

static void test_get_request(void)
{
    thornhttp_request request;

    thornhttp_request_init(&request);
    request.method = THORNHTTP_GET;
    THORN_TEST_CHECK_INT(thornhttp_request_set_url(&request, "http://example.com/a?x=1"),
                         THORNHTTP_OK);

    expect_request(&request,
                   "GET /a?x=1 HTTP/1.1\r\n"
                   "Host: example.com\r\n"
                   "User-Agent: test-agent\r\n"
                   "Connection: close\r\n"
                   "\r\n");

    thornhttp_request_free(&request);
}

static void test_post_request(void)
{
    thornhttp_request request;

    thornhttp_request_init(&request);
    request.method = THORNHTTP_POST;
    THORN_TEST_CHECK_INT(
        thornhttp_request_set_url(&request, "http://example.com:8080/submit"),
        THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_request_set_body(&request, "hello", 5), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(
        thornhttp_request_set_header(&request, "Content-Type", "text/plain"),
        THORNHTTP_OK);

    expect_request(&request,
                   "POST /submit HTTP/1.1\r\n"
                   "Host: example.com:8080\r\n"
                   "User-Agent: test-agent\r\n"
                   "Connection: close\r\n"
                   "Content-Length: 5\r\n"
                   "Content-Type: text/plain\r\n"
                   "\r\n"
                   "hello");

    thornhttp_request_free(&request);
}

static void test_empty_post_has_content_length(void)
{
    thornhttp_request request;

    thornhttp_request_init(&request);
    request.method = THORNHTTP_POST;
    THORN_TEST_CHECK_INT(thornhttp_request_set_url(&request, "http://example.com/"),
                         THORNHTTP_OK);

    expect_request(&request,
                   "POST / HTTP/1.1\r\n"
                   "Host: example.com\r\n"
                   "User-Agent: test-agent\r\n"
                   "Connection: close\r\n"
                   "Content-Length: 0\r\n"
                   "\r\n");

    thornhttp_request_free(&request);
}

static void test_custom_default_headers(void)
{
    thornhttp_request request;

    thornhttp_request_init(&request);
    request.method = THORNHTTP_GET;
    THORN_TEST_CHECK_INT(thornhttp_request_set_url(&request, "http://example.com/"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_request_set_header(&request, "Host", "override.test"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_request_set_header(&request, "User-Agent", "custom"),
                         THORNHTTP_OK);

    expect_request(&request,
                   "GET / HTTP/1.1\r\n"
                   "Connection: close\r\n"
                   "Host: override.test\r\n"
                   "User-Agent: custom\r\n"
                   "\r\n");

    thornhttp_request_free(&request);
}

static void test_set_body_copies(void)
{
    thornhttp_request request;
    char source[6] = "hello";

    thornhttp_request_init(&request);
    THORN_TEST_CHECK_INT(thornhttp_request_set_body(&request, source, 5), THORNHTTP_OK);
    source[0] = 'x';
    THORN_TEST_CHECK_INT(request.body_len, 5);
    THORN_TEST_CHECK(request.body != NULL);
    if (request.body != NULL) {
        THORN_TEST_CHECK(memcmp(request.body, "hello", 5) == 0);
    }

    THORN_TEST_CHECK_INT(thornhttp_request_set_body(&request, NULL, 0), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(request.body_len, 0);
    THORN_TEST_CHECK(request.body == NULL);

    THORN_TEST_CHECK_INT(thornhttp_request_set_body(&request, NULL, 3),
                         THORNHTTP_ERR_INVALID_ARGUMENT);

    thornhttp_request_free(&request);
}

static void test_method_names(void)
{
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_GET), "GET");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_HEAD), "HEAD");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_POST), "POST");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_PUT), "PUT");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_DELETE), "DELETE");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_PATCH), "PATCH");
    THORN_TEST_CHECK_STR(thornhttp_method_name(THORNHTTP_OPTIONS), "OPTIONS");
    THORN_TEST_CHECK(thornhttp_method_name((thornhttp_method)999) == NULL);
}

int main(void)
{
    THORN_TEST_RUN(test_get_request);
    THORN_TEST_RUN(test_post_request);
    THORN_TEST_RUN(test_empty_post_has_content_length);
    THORN_TEST_RUN(test_custom_default_headers);
    THORN_TEST_RUN(test_set_body_copies);
    THORN_TEST_RUN(test_method_names);

    return thorn_test_report();
}
