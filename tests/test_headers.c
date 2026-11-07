#include "thornhttp/headers.h"

#include "test.h"

static void test_add_and_get(void)
{
    thornhttp_headers headers;

    thornhttp_headers_init(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Content-Type", "text/plain"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "X-Test", "one"), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 2);
    THORN_TEST_CHECK_STR(thornhttp_headers_get(&headers, "content-type"), "text/plain");
    THORN_TEST_CHECK_STR(thornhttp_headers_get(&headers, "X-TEST"), "one");
    THORN_TEST_CHECK(thornhttp_headers_get(&headers, "missing") == NULL);
    thornhttp_headers_free(&headers);
}

static void test_set_replaces(void)
{
    thornhttp_headers headers;

    thornhttp_headers_init(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Accept", "text/plain"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "accept", "application/json"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 2);

    THORN_TEST_CHECK_INT(thornhttp_headers_set(&headers, "Accept", "text/html"),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 1);
    THORN_TEST_CHECK_STR(thornhttp_headers_get(&headers, "accept"), "text/html");
    thornhttp_headers_free(&headers);
}

static void test_remove(void)
{
    thornhttp_headers headers;

    thornhttp_headers_init(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "A", "1"), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "B", "2"), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "a", "3"), THORNHTTP_OK);

    THORN_TEST_CHECK_INT(thornhttp_headers_remove(&headers, "A"), 2);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 1);
    THORN_TEST_CHECK(thornhttp_headers_get(&headers, "a") == NULL);
    THORN_TEST_CHECK_STR(thornhttp_headers_get(&headers, "B"), "2");

    thornhttp_headers_clear(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 0);
    thornhttp_headers_free(&headers);
}

static void test_iteration(void)
{
    thornhttp_headers headers;
    const thornhttp_header *header;

    thornhttp_headers_init(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "One", "1"), THORNHTTP_OK);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Two", "2"), THORNHTTP_OK);

    header = thornhttp_headers_at(&headers, 0);
    THORN_TEST_CHECK(header != NULL);
    if (header != NULL) {
        THORN_TEST_CHECK_STR(header->name, "One");
        THORN_TEST_CHECK_STR(header->value, "1");
    }

    THORN_TEST_CHECK(thornhttp_headers_at(&headers, 2) == NULL);

    thornhttp_headers_free(&headers);
}

static void test_rejects_injection(void)
{
    thornhttp_headers headers;

    thornhttp_headers_init(&headers);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Bad\r\nName", "x"),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Name", "bad\r\nvalue"),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "", "value"),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_headers_add(&headers, "Name:bad", "value"),
                         THORNHTTP_ERR_INVALID_ARGUMENT);
    THORN_TEST_CHECK_INT(thornhttp_headers_count(&headers), 0);
    thornhttp_headers_free(&headers);
}

int main(void)
{
    THORN_TEST_RUN(test_add_and_get);
    THORN_TEST_RUN(test_set_replaces);
    THORN_TEST_RUN(test_remove);
    THORN_TEST_RUN(test_iteration);
    THORN_TEST_RUN(test_rejects_injection);

    return thorn_test_report();
}
