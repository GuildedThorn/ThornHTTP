#include "internal.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void thornhttp__parser_init(thornhttp_parser *parser, thornhttp_response *response,
                            size_t max_header_bytes, size_t max_body_bytes, int no_body)
{
    if (parser == NULL) {
        return;
    }

    memset(parser, 0, sizeof(*parser));
    parser->response = response;
    parser->state = THORNHTTP_STATE_STATUS_LINE;
    parser->max_header_bytes =
        max_header_bytes == 0 ? (size_t)THORNHTTP_DEFAULT_MAX_HEADER_BYTES : max_header_bytes;
    parser->max_body_bytes = max_body_bytes;
    parser->no_body = no_body;
    parser->error = THORNHTTP_OK;
    thornhttp__buffer_init(&parser->line);
    thornhttp__buffer_init(&parser->body);
}

void thornhttp__parser_dispose(thornhttp_parser *parser)
{
    if (parser == NULL) {
        return;
    }

    thornhttp__buffer_free(&parser->line);
    thornhttp__buffer_free(&parser->body);
}

static void thornhttp__parser_fail(thornhttp_parser *parser, thornhttp_status status)
{
    parser->error = status;
    parser->state = THORNHTTP_STATE_ERROR;
}

static void thornhttp__parser_complete(thornhttp_parser *parser)
{
    if (!parser->body_taken) {
        parser->response->body = parser->body.data;
        parser->response->body_len = parser->body.len;
        parser->body.data = NULL;
        parser->body.len = 0;
        parser->body.capacity = 0;
        parser->body_taken = 1;
    }

    parser->state = THORNHTTP_STATE_DONE;
}

static void thornhttp__parser_append_body(thornhttp_parser *parser, const unsigned char *data,
                                          size_t length)
{
    if (length == 0) {
        return;
    }

    if (parser->max_body_bytes != 0) {
        if (length > parser->max_body_bytes ||
            parser->body.len > parser->max_body_bytes - length) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_TOO_LARGE);
            return;
        }
    }

    if (thornhttp__buffer_append(&parser->body, data, length) != THORNHTTP_OK) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_OUT_OF_MEMORY);
    }
}

static int thornhttp__parser_read_line(thornhttp_parser *parser, const unsigned char *data,
                                       size_t length, size_t *position,
                                       int count_header_bytes)
{
    const unsigned char *newline;
    size_t available = length - *position;
    size_t take;

    newline = memchr(data + *position, '\n', available);
    take = newline == NULL ? available : (size_t)(newline - (data + *position)) + 1;

    if (take > 0) {
        if (parser->max_header_bytes != 0 &&
            (take > parser->max_header_bytes ||
             parser->line.len > parser->max_header_bytes - take)) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_TOO_LARGE);
            return -1;
        }

        if (count_header_bytes != 0 && parser->max_header_bytes != 0) {
            if (parser->header_bytes > parser->max_header_bytes - take) {
                thornhttp__parser_fail(parser, THORNHTTP_ERR_TOO_LARGE);
                return -1;
            }
            parser->header_bytes += take;
        }
        if (thornhttp__buffer_append(&parser->line, data + *position, take) != THORNHTTP_OK) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_OUT_OF_MEMORY);
            return -1;
        }
        *position += take;
    }

    if (newline == NULL) {
        return 0;
    }

    if (thornhttp__buffer_reserve(&parser->line, 1) != THORNHTTP_OK) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_OUT_OF_MEMORY);
        return -1;
    }

    parser->line.data[parser->line.len] = '\0';

    if (parser->line.len > 0 && parser->line.data[parser->line.len - 1] == (unsigned char)'\n') {
        --parser->line.len;
    }
    if (parser->line.len > 0 && parser->line.data[parser->line.len - 1] == (unsigned char)'\r') {
        --parser->line.len;
    }
    parser->line.data[parser->line.len] = '\0';

    return 1;
}

static int thornhttp__parse_size(const char *text, size_t *value)
{
    const char *cursor = text;
    size_t result = 0;

    if (cursor == NULL || value == NULL || *cursor == '\0') {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        unsigned int digit;

        if (!isdigit((unsigned char)*cursor)) {
            return 0;
        }

        digit = (unsigned int)(*cursor - '0');
        if (result > (SIZE_MAX - digit) / 10u) {
            return 0;
        }
        result = result * 10u + digit;
    }

    *value = result;
    return 1;
}

static int thornhttp__parse_hex_size(const char *text, size_t *value)
{
    const char *cursor = text;
    size_t result = 0;

    if (cursor == NULL || value == NULL || *cursor == '\0') {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        unsigned int digit;

        if (*cursor >= '0' && *cursor <= '9') {
            digit = (unsigned int)(*cursor - '0');
        } else if (*cursor >= 'a' && *cursor <= 'f') {
            digit = 10u + (unsigned int)(*cursor - 'a');
        } else if (*cursor >= 'A' && *cursor <= 'F') {
            digit = 10u + (unsigned int)(*cursor - 'A');
        } else {
            return 0;
        }

        if (result > (SIZE_MAX - digit) / 16u) {
            return 0;
        }
        result = result * 16u + digit;
    }

    *value = result;
    return 1;
}

static void thornhttp__parser_finish_headers(thornhttp_parser *parser)
{
    const char *transfer_encoding =
        thornhttp_headers_get(&parser->response->headers, "Transfer-Encoding");
    const char *content_length =
        thornhttp_headers_get(&parser->response->headers, "Content-Length");
    int code = parser->response->status_code;

    if (transfer_encoding != NULL && thornhttp__has_token(transfer_encoding, "chunked")) {
        parser->chunked = 1;
    }

    if (content_length != NULL) {
        if (!thornhttp__parse_size(content_length, &parser->remaining)) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
            return;
        }
        parser->has_content_length = 1;
    }

    if (parser->no_body || code == 204 || code == 304 || (code >= 100 && code < 200)) {
        thornhttp__parser_complete(parser);
        return;
    }

    if (parser->chunked) {
        parser->state = THORNHTTP_STATE_CHUNK_SIZE;
        return;
    }

    if (parser->has_content_length) {
        if (parser->remaining == 0) {
            thornhttp__parser_complete(parser);
            return;
        }
        parser->state = THORNHTTP_STATE_BODY_IDENTITY;
        return;
    }

    parser->state = THORNHTTP_STATE_BODY_UNTIL_CLOSE;
}

static void thornhttp__parser_status_line(thornhttp_parser *parser)
{
    const char *cursor = (const char *)parser->line.data;
    const char *reason;
    int major = 0;
    int minor = 0;
    int code = 0;
    int index;

    if (strncmp(cursor, "HTTP/", 5) != 0) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }
    cursor += 5;

    if (!isdigit((unsigned char)*cursor)) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }
    while (isdigit((unsigned char)*cursor)) {
        major = major * 10 + (*cursor - '0');
        if (major > 99) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
            return;
        }
        ++cursor;
    }

    if (*cursor != '.') {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }
    ++cursor;

    if (!isdigit((unsigned char)*cursor)) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }
    while (isdigit((unsigned char)*cursor)) {
        minor = minor * 10 + (*cursor - '0');
        if (minor > 99) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
            return;
        }
        ++cursor;
    }

    if (*cursor != ' ') {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }
    ++cursor;

    for (index = 0; index < 3; ++index) {
        if (!isdigit((unsigned char)cursor[index])) {
            thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
            return;
        }
        code = code * 10 + (cursor[index] - '0');
    }
    cursor += 3;

    if (code < 100 || code > 599) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }

    if (*cursor == ' ') {
        ++cursor;
        reason = cursor;
    } else if (*cursor == '\0') {
        reason = "";
    } else {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }

    parser->response->reason = thornhttp__strdup(reason);
    if (parser->response->reason == NULL) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_OUT_OF_MEMORY);
        return;
    }

    parser->response->http_major = major;
    parser->response->http_minor = minor;
    parser->response->status_code = code;
    parser->state = THORNHTTP_STATE_HEADERS;
}

static void thornhttp__parser_header_line(thornhttp_parser *parser)
{
    char *line = (char *)parser->line.data;
    char *colon;
    char *name;
    char *value;
    thornhttp_status status;

    if (line[0] == '\0') {
        thornhttp__parser_finish_headers(parser);
        return;
    }

    colon = strchr(line, ':');
    if (colon == NULL) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }

    *colon = '\0';
    name = thornhttp__trim(line);
    value = thornhttp__trim(colon + 1);

    if (*name == '\0') {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }

    status = thornhttp_headers_add(&parser->response->headers, name, value);
    if (status != THORNHTTP_OK) {
        thornhttp__parser_fail(parser, status);
    }
}

static void thornhttp__parser_chunk_size_line(thornhttp_parser *parser)
{
    char *line = (char *)parser->line.data;
    char *semicolon = strchr(line, ';');
    char *text;
    size_t size;

    if (semicolon != NULL) {
        *semicolon = '\0';
    }

    text = thornhttp__trim(line);
    if (!thornhttp__parse_hex_size(text, &size)) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
        return;
    }

    if (size == 0) {
        parser->state = THORNHTTP_STATE_TRAILERS;
        return;
    }

    parser->remaining = size;
    parser->state = THORNHTTP_STATE_CHUNK_DATA;
}

thornhttp_parse_result thornhttp__parser_execute(thornhttp_parser *parser, const void *data,
                                                 size_t length, size_t *consumed)
{
    const unsigned char *bytes = (const unsigned char *)data;
    size_t position = 0;

    if (parser == NULL) {
        return THORNHTTP_PARSE_ERROR;
    }

    if (length > 0 && bytes == NULL) {
        thornhttp__parser_fail(parser, THORNHTTP_ERR_INVALID_ARGUMENT);
        if (consumed != NULL) {
            *consumed = 0;
        }
        return THORNHTTP_PARSE_ERROR;
    }

    while (position < length) {
        switch (parser->state) {
        case THORNHTTP_STATE_STATUS_LINE: {
            int line_status =
                thornhttp__parser_read_line(parser, bytes, length, &position, 1);
            if (line_status < 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_ERROR;
            }
            if (line_status == 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_NEED_MORE;
            }
            thornhttp__parser_status_line(parser);
            parser->line.len = 0;
            break;
        }
        case THORNHTTP_STATE_HEADERS: {
            int line_status =
                thornhttp__parser_read_line(parser, bytes, length, &position, 1);
            if (line_status < 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_ERROR;
            }
            if (line_status == 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_NEED_MORE;
            }
            thornhttp__parser_header_line(parser);
            parser->line.len = 0;
            break;
        }
        case THORNHTTP_STATE_BODY_IDENTITY: {
            size_t available = length - position;
            size_t take = available < parser->remaining ? available : parser->remaining;

            thornhttp__parser_append_body(parser, bytes + position, take);
            position += take;
            parser->remaining -= take;

            if (parser->state != THORNHTTP_STATE_ERROR && parser->remaining == 0) {
                thornhttp__parser_complete(parser);
            }
            break;
        }
        case THORNHTTP_STATE_BODY_UNTIL_CLOSE: {
            size_t available = length - position;
            thornhttp__parser_append_body(parser, bytes + position, available);
            position = length;
            break;
        }
        case THORNHTTP_STATE_CHUNK_SIZE: {
            int line_status =
                thornhttp__parser_read_line(parser, bytes, length, &position, 0);
            if (line_status < 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_ERROR;
            }
            if (line_status == 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_NEED_MORE;
            }
            thornhttp__parser_chunk_size_line(parser);
            parser->line.len = 0;
            break;
        }
        case THORNHTTP_STATE_CHUNK_DATA: {
            size_t available = length - position;
            size_t take = available < parser->remaining ? available : parser->remaining;

            thornhttp__parser_append_body(parser, bytes + position, take);
            position += take;
            parser->remaining -= take;

            if (parser->state != THORNHTTP_STATE_ERROR && parser->remaining == 0) {
                parser->state = THORNHTTP_STATE_CHUNK_DATA_CRLF;
            }
            break;
        }
        case THORNHTTP_STATE_CHUNK_DATA_CRLF: {
            size_t available = length - position;
            size_t missing = parser->line.len >= 2 ? 0 : 2 - parser->line.len;
            size_t take = available < missing ? available : missing;

            if (take > 0) {
                if (thornhttp__buffer_append(&parser->line, bytes + position, take) !=
                    THORNHTTP_OK) {
                    thornhttp__parser_fail(parser, THORNHTTP_ERR_OUT_OF_MEMORY);
                    if (consumed != NULL) {
                        *consumed = position;
                    }
                    return THORNHTTP_PARSE_ERROR;
                }
                position += take;
            }

            if (parser->line.len < 2) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_NEED_MORE;
            }

            if (parser->line.data[0] != (unsigned char)'\r' ||
                parser->line.data[1] != (unsigned char)'\n') {
                thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_ERROR;
            }

            parser->line.len = 0;
            parser->state = THORNHTTP_STATE_CHUNK_SIZE;
            break;
        }
        case THORNHTTP_STATE_TRAILERS: {
            int line_status =
                thornhttp__parser_read_line(parser, bytes, length, &position, 0);
            if (line_status < 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_ERROR;
            }
            if (line_status == 0) {
                if (consumed != NULL) {
                    *consumed = position;
                }
                return THORNHTTP_PARSE_NEED_MORE;
            }

            if (parser->line.len == 0) {
                thornhttp__parser_complete(parser);
            }
            parser->line.len = 0;
            break;
        }
        case THORNHTTP_STATE_DONE:
            if (consumed != NULL) {
                *consumed = position;
            }
            return THORNHTTP_PARSE_DONE;
        case THORNHTTP_STATE_ERROR:
            if (consumed != NULL) {
                *consumed = position;
            }
            return THORNHTTP_PARSE_ERROR;
        }

        if (parser->state == THORNHTTP_STATE_ERROR) {
            if (consumed != NULL) {
                *consumed = position;
            }
            return THORNHTTP_PARSE_ERROR;
        }
        if (parser->state == THORNHTTP_STATE_DONE) {
            if (consumed != NULL) {
                *consumed = position;
            }
            return THORNHTTP_PARSE_DONE;
        }
    }

    if (consumed != NULL) {
        *consumed = position;
    }

    if (parser->state == THORNHTTP_STATE_DONE) {
        return THORNHTTP_PARSE_DONE;
    }
    if (parser->state == THORNHTTP_STATE_ERROR) {
        return THORNHTTP_PARSE_ERROR;
    }
    return THORNHTTP_PARSE_NEED_MORE;
}

thornhttp_status thornhttp__parser_finish(thornhttp_parser *parser)
{
    if (parser == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (parser->state == THORNHTTP_STATE_DONE) {
        return THORNHTTP_OK;
    }

    if (parser->state == THORNHTTP_STATE_BODY_UNTIL_CLOSE) {
        thornhttp__parser_complete(parser);
        return THORNHTTP_OK;
    }

    if (parser->state == THORNHTTP_STATE_ERROR) {
        return parser->error;
    }

    thornhttp__parser_fail(parser, THORNHTTP_ERR_PARSE);
    return parser->error;
}
