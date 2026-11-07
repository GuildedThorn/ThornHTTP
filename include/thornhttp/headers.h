#ifndef THORNHTTP_HEADERS_H
#define THORNHTTP_HEADERS_H

#include <stddef.h>

#include "thornhttp/export.h"
#include "thornhttp/status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct thornhttp_header {
    char *name;
    char *value;
} thornhttp_header;

typedef struct thornhttp_headers {
    thornhttp_header *items;
    size_t count;
    size_t capacity;
} thornhttp_headers;

THORNHTTP_API void thornhttp_headers_init(thornhttp_headers *headers);
THORNHTTP_API void thornhttp_headers_free(thornhttp_headers *headers);

/* Adds a header. Name and value are copied. Duplicates are preserved. */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_headers_add(thornhttp_headers *headers, const char *name, const char *value);

/* Removes every existing header with this name, then adds the new one. */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_headers_set(thornhttp_headers *headers, const char *name, const char *value);

/* Case-insensitive lookup. Returns NULL when absent. */
THORNHTTP_API const char *thornhttp_headers_get(const thornhttp_headers *headers,
                                                const char *name);

/* Removes all headers with this name. Returns the number removed. */
THORNHTTP_API int thornhttp_headers_remove(thornhttp_headers *headers, const char *name);

THORNHTTP_API size_t thornhttp_headers_count(const thornhttp_headers *headers);
THORNHTTP_API const thornhttp_header *thornhttp_headers_at(const thornhttp_headers *headers,
                                                           size_t index);
THORNHTTP_API void thornhttp_headers_clear(thornhttp_headers *headers);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_HEADERS_H */
