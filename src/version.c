#include "thornhttp/version.h"

#include "thorn/core/version.h"

const char *thornhttp_version_string(void)
{
    return THORNHTTP_VERSION_STRING;
}

const char *thornhttp_thornlib_version(void)
{
    return thorn_version_string();
}
