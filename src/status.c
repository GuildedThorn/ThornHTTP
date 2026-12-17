#include "thornhttp/status.h"

const char *thornhttp_status_string(thornhttp_status status)
{
    switch (status) {
    case THORNHTTP_OK:
        return "ok";
    case THORNHTTP_ERR_INVALID_ARGUMENT:
        return "invalid argument";
    case THORNHTTP_ERR_OUT_OF_MEMORY:
        return "out of memory";
    case THORNHTTP_ERR_PARSE:
        return "malformed HTTP response";
    case THORNHTTP_ERR_UNSUPPORTED:
        return "unsupported feature";
    case THORNHTTP_ERR_RESOLVE:
        return "host name resolution failed";
    case THORNHTTP_ERR_CONNECT:
        return "connection failed";
    case THORNHTTP_ERR_IO:
        return "network I/O failed";
    case THORNHTTP_ERR_TIMEOUT:
        return "operation timed out";
    case THORNHTTP_ERR_TOO_LARGE:
        return "response exceeded configured limit";
    case THORNHTTP_ERR_TLS:
        return "TLS error";
    }

    return "unknown error";
}
