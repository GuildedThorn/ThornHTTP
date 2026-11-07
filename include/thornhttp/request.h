#ifndef THORNHTTP_REQUEST_H
#define THORNHTTP_REQUEST_H

#include <stddef.h>

#include "thornhttp/export.h"
#include "thornhttp/headers.h"
#include "thornhttp/status.h"
#include "thornhttp/url.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum thornhttp_method {
    THORNHTTP_GET,
    THORNHTTP_HEAD,
    THORNHTTP_POST,
    THORNHTTP_PUT,
    THORNHTTP_DELETE,
    THORNHTTP_PATCH,
    THORNHTTP_OPTIONS
} thornhttp_method;

typedef struct thornhttp_request {
    thornhttp_method method;
    thornhttp_url url;
    thornhttp_headers headers;
    unsigned char *body;
    size_t body_len;
} thornhttp_request;

THORNHTTP_API void thornhttp_request_init(thornhttp_request *request);
THORNHTTP_API void thornhttp_request_free(thornhttp_request *request);

THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_request_set_url(thornhttp_request *request, const char *url);

THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_request_set_body(thornhttp_request *request, const void *body, size_t body_len);

THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_request_add_header(thornhttp_request *request, const char *name, const char *value);

THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_request_set_header(thornhttp_request *request, const char *name, const char *value);

/* Returns the wire name ("GET", "POST", ...), or NULL for an invalid method. */
THORNHTTP_API const char *thornhttp_method_name(thornhttp_method method);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_REQUEST_H */
