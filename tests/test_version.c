#include "thornhttp/thornhttp.h"

#include "thorn/core/version.h"
#include "test.h"

static void test_version(void)
{
    THORN_TEST_CHECK(thornhttp_version_string() != NULL);
    THORN_TEST_CHECK_STR(thornhttp_version_string(), THORNHTTP_VERSION_STRING);
    THORN_TEST_CHECK(thornhttp_thornlib_version() != NULL);
    THORN_TEST_CHECK_STR(thornhttp_thornlib_version(), thorn_version_string());
}

static void test_status_strings(void)
{
    THORN_TEST_CHECK_STR(thornhttp_status_string(THORNHTTP_OK), "ok");
    THORN_TEST_CHECK(thornhttp_status_string(THORNHTTP_ERR_TIMEOUT) != NULL);
    THORN_TEST_CHECK(thornhttp_status_string((thornhttp_status)999) != NULL);
}

int main(void)
{
    THORN_TEST_RUN(test_version);
    THORN_TEST_RUN(test_status_strings);

    return thorn_test_report();
}
