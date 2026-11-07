#include "thornhttp/headers.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

static int thornhttp__valid_header_name(const char *name)
{
    const unsigned char *cursor = (const unsigned char *)name;

    if (cursor == NULL || *cursor == '\0') {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        unsigned int value = (unsigned int)*cursor;
        if (value <= 0x20u || value == 0x7fu || value == (unsigned int)':') {
            return 0;
        }
    }

    return 1;
}

static int thornhttp__valid_header_value(const char *value)
{
    const unsigned char *cursor = (const unsigned char *)value;

    if (cursor == NULL) {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        unsigned int byte = (unsigned int)*cursor;
        if (byte == (unsigned int)'\r' || byte == (unsigned int)'\n') {
            return 0;
        }
        if (byte < 0x20u && byte != (unsigned int)'\t') {
            return 0;
        }
    }

    return 1;
}

static thornhttp_status thornhttp__headers_reserve(thornhttp_headers *headers, size_t extra)
{
    size_t needed;
    size_t capacity;
    thornhttp_header *items;

    if (extra > SIZE_MAX - headers->count) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    needed = headers->count + extra;
    if (needed <= headers->capacity) {
        return THORNHTTP_OK;
    }

    capacity = headers->capacity == 0 ? 8 : headers->capacity;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }

    if (capacity > SIZE_MAX / sizeof(thornhttp_header)) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    items = realloc(headers->items, capacity * sizeof(thornhttp_header));
    if (items == NULL) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    headers->items = items;
    headers->capacity = capacity;
    return THORNHTTP_OK;
}

void thornhttp_headers_init(thornhttp_headers *headers)
{
    if (headers == NULL) {
        return;
    }

    headers->items = NULL;
    headers->count = 0;
    headers->capacity = 0;
}

void thornhttp_headers_clear(thornhttp_headers *headers)
{
    size_t index;

    if (headers == NULL) {
        return;
    }

    for (index = 0; index < headers->count; ++index) {
        free(headers->items[index].name);
        free(headers->items[index].value);
    }

    headers->count = 0;
}

void thornhttp_headers_free(thornhttp_headers *headers)
{
    if (headers == NULL) {
        return;
    }

    thornhttp_headers_clear(headers);
    free(headers->items);
    headers->items = NULL;
    headers->capacity = 0;
}

thornhttp_status thornhttp_headers_add(thornhttp_headers *headers, const char *name,
                                       const char *value)
{
    thornhttp_status status;
    char *name_copy;
    char *value_copy;

    if (headers == NULL || name == NULL || value == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (!thornhttp__valid_header_name(name) || !thornhttp__valid_header_value(value)) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    status = thornhttp__headers_reserve(headers, 1);
    if (status != THORNHTTP_OK) {
        return status;
    }

    name_copy = thornhttp__strdup(name);
    if (name_copy == NULL) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    value_copy = thornhttp__strdup(value);
    if (value_copy == NULL) {
        free(name_copy);
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    headers->items[headers->count].name = name_copy;
    headers->items[headers->count].value = value_copy;
    ++headers->count;

    return THORNHTTP_OK;
}

int thornhttp_headers_remove(thornhttp_headers *headers, const char *name)
{
    size_t index = 0;
    int removed = 0;

    if (headers == NULL || name == NULL) {
        return 0;
    }

    while (index < headers->count) {
        if (thornhttp__ascii_casecmp(headers->items[index].name, name) == 0) {
            size_t remaining;

            free(headers->items[index].name);
            free(headers->items[index].value);

            remaining = headers->count - index - 1;
            if (remaining > 0) {
                memmove(&headers->items[index], &headers->items[index + 1],
                        remaining * sizeof(thornhttp_header));
            }
            --headers->count;
            ++removed;
        } else {
            ++index;
        }
    }

    return removed;
}

thornhttp_status thornhttp_headers_set(thornhttp_headers *headers, const char *name,
                                       const char *value)
{
    if (headers == NULL || name == NULL || value == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    (void)thornhttp_headers_remove(headers, name);
    return thornhttp_headers_add(headers, name, value);
}

const char *thornhttp_headers_get(const thornhttp_headers *headers, const char *name)
{
    size_t index;

    if (headers == NULL || name == NULL) {
        return NULL;
    }

    for (index = 0; index < headers->count; ++index) {
        if (thornhttp__ascii_casecmp(headers->items[index].name, name) == 0) {
            return headers->items[index].value;
        }
    }

    return NULL;
}

size_t thornhttp_headers_count(const thornhttp_headers *headers)
{
    if (headers == NULL) {
        return 0;
    }

    return headers->count;
}

const thornhttp_header *thornhttp_headers_at(const thornhttp_headers *headers, size_t index)
{
    if (headers == NULL || index >= headers->count) {
        return NULL;
    }

    return &headers->items[index];
}
