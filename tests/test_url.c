#include "thornhttp/url.h"

#include <stdlib.h>

#include "test.h"

static void test_basic_url(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com", &url), THORNHTTP_OK);
    THORN_TEST_CHECK_STR(url.scheme, "http");
    THORN_TEST_CHECK_STR(url.host, "example.com");
    THORN_TEST_CHECK_INT(url.port, 80);
    THORN_TEST_CHECK_STR(url.path, "/");
    THORN_TEST_CHECK(url.query == NULL);
    THORN_TEST_CHECK(url.userinfo == NULL);
    thornhttp_url_free(&url);
}

static void test_https_url(void)
{
    thornhttp_url url;
    char *header;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("https://example.com/path?q=1", &url), THORNHTTP_OK);
    THORN_TEST_CHECK_STR(url.scheme, "https");
    THORN_TEST_CHECK_STR(url.host, "example.com");
    THORN_TEST_CHECK_INT(url.port, 443);
    THORN_TEST_CHECK_STR(url.path, "/path");
    THORN_TEST_CHECK_STR(url.query, "q=1");
    header = thornhttp_url_host_header(&url);
    THORN_TEST_CHECK_STR(header, "example.com");
    free(header);
    thornhttp_url_free(&url);
}

static void test_path_and_query(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(
        thornhttp_url_parse("http://example.com/a/b?x=1&y=2#fragment", &url),
        THORNHTTP_OK);
    THORN_TEST_CHECK_STR(url.path, "/a/b");
    THORN_TEST_CHECK_STR(url.query, "x=1&y=2");
    thornhttp_url_free(&url);
}

static void test_explicit_port(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com:8080/", &url),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_INT(url.port, 8080);
    THORN_TEST_CHECK_STR(url.host, "example.com");
    thornhttp_url_free(&url);
}

static void test_ipv6(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://[::1]:8000/", &url),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_STR(url.host, "::1");
    THORN_TEST_CHECK_INT(url.port, 8000);
    THORN_TEST_CHECK_STR(url.path, "/");
    thornhttp_url_free(&url);
}

static void test_userinfo(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://user:pass@example.com/", &url),
                         THORNHTTP_OK);
    THORN_TEST_CHECK_STR(url.userinfo, "user:pass");
    THORN_TEST_CHECK_STR(url.host, "example.com");
    thornhttp_url_free(&url);
}

static void test_invalid_urls(void)
{
    thornhttp_url url;

    thornhttp_url_init(&url);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("ftp://example.com/", &url),
                         THORNHTTP_ERR_UNSUPPORTED);
    THORN_TEST_CHECK(url.host == NULL);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("example.com/", &url),
                         THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://", &url), THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://host:0/", &url),
                         THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://host:99999/", &url),
                         THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://host:abc/", &url),
                         THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com/a b", &url),
                         THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(
        thornhttp_url_parse("http://example.com/a\r\nX-Injected: yes", &url),
        THORNHTTP_ERR_PARSE);
    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com/?q=a b", &url),
                         THORNHTTP_ERR_PARSE);
}

static void test_host_header(void)
{
    thornhttp_url url;
    char *header;

    thornhttp_url_init(&url);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com/", &url),
                         THORNHTTP_OK);
    header = thornhttp_url_host_header(&url);
    THORN_TEST_CHECK_STR(header, "example.com");
    free(header);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://example.com:8080/", &url),
                         THORNHTTP_OK);
    header = thornhttp_url_host_header(&url);
    THORN_TEST_CHECK_STR(header, "example.com:8080");
    free(header);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("http://[::1]:8080/", &url),
                         THORNHTTP_OK);
    header = thornhttp_url_host_header(&url);
    THORN_TEST_CHECK_STR(header, "[::1]:8080");
    free(header);

    THORN_TEST_CHECK_INT(thornhttp_url_parse("https://example.com:8443/", &url),
                         THORNHTTP_OK);
    header = thornhttp_url_host_header(&url);
    THORN_TEST_CHECK_STR(header, "example.com:8443");
    free(header);

    thornhttp_url_free(&url);
}

int main(void)
{
    THORN_TEST_RUN(test_basic_url);
    THORN_TEST_RUN(test_https_url);
    THORN_TEST_RUN(test_path_and_query);
    THORN_TEST_RUN(test_explicit_port);
    THORN_TEST_RUN(test_ipv6);
    THORN_TEST_RUN(test_userinfo);
    THORN_TEST_RUN(test_invalid_urls);
    THORN_TEST_RUN(test_host_header);

    return thorn_test_report();
}
