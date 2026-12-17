#ifndef THORNHTTP_STATUS_H
#define THORNHTTP_STATUS_H

#include "thornhttp/export.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum thornhttp_status {
    THORNHTTP_OK = 0,
    THORNHTTP_ERR_INVALID_ARGUMENT,
    THORNHTTP_ERR_OUT_OF_MEMORY,
    THORNHTTP_ERR_PARSE,
    THORNHTTP_ERR_UNSUPPORTED,
    THORNHTTP_ERR_RESOLVE,
    THORNHTTP_ERR_CONNECT,
    THORNHTTP_ERR_IO,
    THORNHTTP_ERR_TIMEOUT,
    THORNHTTP_ERR_TOO_LARGE,
    THORNHTTP_ERR_TLS
} thornhttp_status;

/* Human-readable description of a status code. Never returns NULL. */
THORNHTTP_API const char *thornhttp_status_string(thornhttp_status status);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_STATUS_H */
