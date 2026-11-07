#include "thornhttp/response.h"

#include <stdlib.h>
#include <string.h>

#include "test.h"

static void expect_ok(const char *raw, int expected_code, const char *expected_body)
{
    thornhttp_response response;

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_response_parse(raw, strlen(raw), &response),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(response.status_code, expected_code);

    if (expected_body != NULL) {
        size_t expected_length = strlen(expected_body);
        THORN_TEST_CHECK_INT(response.body_len, expected_length);
        if (response.body_len == expected_length && response.body != NULL) {
            THORN_TEST_CHECK(memcmp(response.body, expected_body, expected_length) == 0);
        }
    }

    thornhttp_response_free(&response);
}

static void test_content_length(void)
{
    thornhttp_response response;

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(
        thornhttp_response_parse("HTTP/1.1 200 OK\r\n"
                                 "Content-Length: 5\r\n"
                                 "Content-Type: text/plain\r\n"
                                 "\r\n"
                                 "hello",
                                 strlen("HTTP/1.1 200 OK\r\n"
                                        "Content-Length: 5\r\n"
                                        "Content-Type: text/plain\r\n"
                                        "\r\n"
                                        "hello"),
                                 &response),
        THORNHTTP_OK);
    THORN_TEST_CHECK_INT(response.http_major, 1);
    THORN_TEST_CHECK_INT(response.http_minor, 1);
    THORN_TEST_CHECK_INT(response.status_code, 200);
    THORN_TEST_CHECK_STR(response.reason, "OK");
    THORN_TEST_CHECK_STR(thornhttp_response_header(&response, "content-type"),
                         "text/plain");
    THORN_TEST_CHECK_INT(response.body_len, 5);
    if (response.body != NULL) {
        THORN_TEST_CHECK(memcmp(response.body, "hello", 5) == 0);
    }
    thornhttp_response_free(&response);
}

static void test_chunked(void)
{
    expect_ok("HTTP/1.1 200 OK\r\n"
              "Transfer-Encoding: chunked\r\n"
              "\r\n"
              "5\r\n"
              "hello\r\n"
              "6\r\n"
              " world\r\n"
              "0\r\n"
              "\r\n",
              200, "hello world");
}

static void test_chunked_extensions_and_trailers(void)
{
    expect_ok("HTTP/1.1 200 OK\r\n"
              "Transfer-Encoding: Chunked\r\n"
              "\r\n"
              "4;name=value\r\n"
              "wiki\r\n"
              "0\r\n"
              "X-Trailer: yes\r\n"
              "\r\n",
              200, "wiki");
}

static void test_no_body_status(void)
{
    expect_ok("HTTP/1.1 204 No Content\r\n"
              "Content-Length: 10\r\n"
              "\r\n",
              204, "");
}

static void test_body_until_close(void)
{
    expect_ok("HTTP/1.0 200 OK\r\n"
              "\r\n"
              "read until eof",
              200, "read until eof");
}

static void test_empty_reason(void)
{
    expect_ok("HTTP/1.1 200\r\n"
              "\r\n",
              200, "");
}

static void test_many_chunks_do_not_count_as_headers(void)
{
    static const char head[] =
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    static const char tail[] = "0\r\n\r\n";
    const size_t chunks = 50000;
    const size_t chunk_line = 6; /* "1\r\nx\r\n" */
    size_t capacity = sizeof(head) + chunks * chunk_line + sizeof(tail);
    size_t offset = 0;
    size_t index;
    char *raw;
    thornhttp_response response;

    raw = malloc(capacity);
    THORN_TEST_CHECK(raw != NULL);
    if (raw == NULL) {
        return;
    }

    memcpy(raw + offset, head, sizeof(head) - 1);
    offset += sizeof(head) - 1;

    for (index = 0; index < chunks; ++index) {
        memcpy(raw + offset, "1\r\nx\r\n", chunk_line);
        offset += chunk_line;
    }

    memcpy(raw + offset, tail, sizeof(tail) - 1);
    offset += sizeof(tail) - 1;

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_response_parse(raw, offset, &response), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(response.body_len, chunks);
    thornhttp_response_free(&response);

    free(raw);
}

static void test_truncated_body(void)
{
    thornhttp_response response;
    const char *raw = "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nshort";

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_response_parse(raw, strlen(raw), &response),
                         THORNHTTP_ERR_PARSE);
    thornhttp_response_free(&response);
}

static void test_invalid_status_line(void)
{
    thornhttp_response response;
    const char *raw = "NOT-HTTP 200 OK\r\n\r\n";

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_response_parse(raw, strlen(raw), &response),
                         THORNHTTP_ERR_PARSE);
    thornhttp_response_free(&response);
}

static void test_invalid_content_length(void)
{
    thornhttp_response response;
    const char *raw = "HTTP/1.1 200 OK\r\nContent-Length: nope\r\n\r\n";

    thornhttp_response_init(&response);
    THORN_TEST_CHECK_INT(thornhttp_response_parse(raw, strlen(raw), &response),
                         THORNHTTP_ERR_PARSE);
    thornhttp_response_free(&response);
}

int main(void)
{
    THORN_TEST_RUN(test_content_length);
    THORN_TEST_RUN(test_chunked);
    THORN_TEST_RUN(test_chunked_extensions_and_trailers);
    THORN_TEST_RUN(test_no_body_status);
    THORN_TEST_RUN(test_body_until_close);
    THORN_TEST_RUN(test_empty_reason);
    THORN_TEST_RUN(test_many_chunks_do_not_count_as_headers);
    THORN_TEST_RUN(test_truncated_body);
    THORN_TEST_RUN(test_invalid_status_line);
    THORN_TEST_RUN(test_invalid_content_length);

    return thorn_test_report();
}
