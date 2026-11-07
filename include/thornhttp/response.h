#ifndef THORNHTTP_RESPONSE_H
#define THORNHTTP_RESPONSE_H

#include <stddef.h>

#include "thornhttp/export.h"
#include "thornhttp/headers.h"
#include "thornhttp/status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct thornhttp_response {
    int http_major;
    int http_minor;
    int status_code;
    char *reason; /* Owned. May be an empty string. */
    thornhttp_headers headers;
    unsigned char *body;
    size_t body_len;
} thornhttp_response;

THORNHTTP_API void thornhttp_response_init(thornhttp_response *response);
THORNHTTP_API void thornhttp_response_free(thornhttp_response *response);

/* Case-insensitive response header lookup. Returns NULL when absent. */
THORNHTTP_API const char *thornhttp_response_header(const thornhttp_response *response,
                                                     const char *name);

/*
 * Parses a complete HTTP/1.x response held in memory.
 *
 * Supports Content-Length, chunked transfer encoding, and bodies delimited by
 * end-of-input. response must have been initialised with
 * thornhttp_response_init(). On error the response may contain partial data
 * and must still be released with thornhttp_response_free().
 */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_response_parse(const void *data, size_t length, thornhttp_response *response);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_RESPONSE_H */
