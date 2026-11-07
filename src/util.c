#include "internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Buffer                                                                    */
/* ------------------------------------------------------------------------- */

void thornhttp__buffer_init(thornhttp_buffer *buffer)
{
    if (buffer == NULL) {
        return;
    }

    buffer->data = NULL;
    buffer->len = 0;
    buffer->capacity = 0;
}

void thornhttp__buffer_free(thornhttp_buffer *buffer)
{
    if (buffer == NULL) {
        return;
    }

    free(buffer->data);
    buffer->data = NULL;
    buffer->len = 0;
    buffer->capacity = 0;
}

thornhttp_status thornhttp__buffer_reserve(thornhttp_buffer *buffer, size_t extra)
{
    size_t needed;
    size_t capacity;
    unsigned char *data;

    if (buffer == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (extra > SIZE_MAX - buffer->len) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    needed = buffer->len + extra;
    if (needed <= buffer->capacity) {
        return THORNHTTP_OK;
    }

    capacity = buffer->capacity == 0 ? 64 : buffer->capacity;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }

    data = realloc(buffer->data, capacity);
    if (data == NULL) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    buffer->data = data;
    buffer->capacity = capacity;
    return THORNHTTP_OK;
}

thornhttp_status thornhttp__buffer_append(thornhttp_buffer *buffer, const void *data,
                                          size_t length)
{
    thornhttp_status status;

    if (length == 0) {
        return THORNHTTP_OK;
    }

    if (buffer == NULL || data == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    status = thornhttp__buffer_reserve(buffer, length);
    if (status != THORNHTTP_OK) {
        return status;
    }

    memcpy(buffer->data + buffer->len, data, length);
    buffer->len += length;
    return THORNHTTP_OK;
}

thornhttp_status thornhttp__buffer_append_str(thornhttp_buffer *buffer, const char *text)
{
    if (text == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    return thornhttp__buffer_append(buffer, text, strlen(text));
}

thornhttp_status thornhttp__buffer_append_char(thornhttp_buffer *buffer, char value)
{
    return thornhttp__buffer_append(buffer, &value, 1);
}

/* ------------------------------------------------------------------------- */
/* Strings                                                                   */
/* ------------------------------------------------------------------------- */

char *thornhttp__strndup(const char *text, size_t length)
{
    char *copy;

    if (text == NULL) {
        return NULL;
    }

    copy = malloc(length + 1);
    if (copy == NULL) {
        return NULL;
    }

    if (length > 0) {
        memcpy(copy, text, length);
    }
    copy[length] = '\0';
    return copy;
}

char *thornhttp__strdup(const char *text)
{
    if (text == NULL) {
        return NULL;
    }

    return thornhttp__strndup(text, strlen(text));
}

static int thornhttp__lower(unsigned char value)
{
    if (value >= (unsigned char)'A' && value <= (unsigned char)'Z') {
        return (int)(value - (unsigned char)'A' + (unsigned char)'a');
    }

    return (int)value;
}

int thornhttp__ascii_casecmp(const char *left, const char *right)
{
    const unsigned char *a = (const unsigned char *)left;
    const unsigned char *b = (const unsigned char *)right;

    if (a == NULL || b == NULL) {
        if (a == b) {
            return 0;
        }
        return a == NULL ? -1 : 1;
    }

    while (*a != '\0' && *b != '\0') {
        int difference = thornhttp__lower(*a) - thornhttp__lower(*b);
        if (difference != 0) {
            return difference;
        }
        ++a;
        ++b;
    }

    return thornhttp__lower(*a) - thornhttp__lower(*b);
}

int thornhttp__ascii_ncasecmp(const char *left, const char *right, size_t length)
{
    const unsigned char *a = (const unsigned char *)left;
    const unsigned char *b = (const unsigned char *)right;
    size_t index;

    if (a == NULL || b == NULL) {
        if (a == b) {
            return 0;
        }
        return a == NULL ? -1 : 1;
    }

    for (index = 0; index < length; ++index) {
        int difference = thornhttp__lower(a[index]) - thornhttp__lower(b[index]);
        if (difference != 0) {
            return difference;
        }
        if (a[index] == '\0') {
            return 0;
        }
    }

    return 0;
}

char *thornhttp__trim(char *text)
{
    char *start;
    char *end;

    if (text == NULL) {
        return NULL;
    }

    start = text;
    while (*start == ' ' || *start == '\t') {
        ++start;
    }

    end = start + strlen(start);
    while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
        --end;
    }
    *end = '\0';

    return start;
}

int thornhttp__has_token(const char *value, const char *token)
{
    const char *cursor;
    size_t token_length;

    if (value == NULL || token == NULL) {
        return 0;
    }

    token_length = strlen(token);
    cursor = value;

    while (*cursor != '\0') {
        const char *end = strchr(cursor, ',');
        const char *token_start = cursor;
        const char *token_end;

        if (end == NULL) {
            end = cursor + strlen(cursor);
        }

        token_end = end;
        while (token_start < token_end &&
               (*token_start == ' ' || *token_start == '\t')) {
            ++token_start;
        }
        while (token_end > token_start &&
               (token_end[-1] == ' ' || token_end[-1] == '\t')) {
            --token_end;
        }

        if ((size_t)(token_end - token_start) == token_length &&
            thornhttp__ascii_ncasecmp(token_start, token, token_length) == 0) {
            return 1;
        }

        if (*end == '\0') {
            break;
        }
        cursor = end + 1;
    }

    return 0;
}
