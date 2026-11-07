#ifndef THORNHTTP_INTERNAL_H
#define THORNHTTP_INTERNAL_H

#include <stddef.h>

#include "thornhttp/request.h"
#include "thornhttp/response.h"
#include "thornhttp/status.h"

#define THORNHTTP_DEFAULT_MAX_HEADER_BYTES (64u * 1024u)
#define THORNHTTP_DEFAULT_MAX_BODY_BYTES (32u * 1024u * 1024u)

/* ------------------------------------------------------------------------- */
/* Growable byte buffer                                                      */
/* ------------------------------------------------------------------------- */

typedef struct thornhttp_buffer {
    unsigned char *data;
    size_t len;
    size_t capacity;
} thornhttp_buffer;

void thornhttp__buffer_init(thornhttp_buffer *buffer);
void thornhttp__buffer_free(thornhttp_buffer *buffer);
thornhttp_status thornhttp__buffer_reserve(thornhttp_buffer *buffer, size_t extra);
thornhttp_status thornhttp__buffer_append(thornhttp_buffer *buffer, const void *data,
                                          size_t length);
thornhttp_status thornhttp__buffer_append_str(thornhttp_buffer *buffer, const char *text);
thornhttp_status thornhttp__buffer_append_char(thornhttp_buffer *buffer, char value);

/* ------------------------------------------------------------------------- */
/* Small string helpers                                                      */
/* ------------------------------------------------------------------------- */

char *thornhttp__strdup(const char *text);
char *thornhttp__strndup(const char *text, size_t length);
int thornhttp__ascii_casecmp(const char *left, const char *right);
int thornhttp__ascii_ncasecmp(const char *left, const char *right, size_t length);
char *thornhttp__trim(char *text);
int thornhttp__has_token(const char *value, const char *token);

/* ------------------------------------------------------------------------- */
/* Request serialisation                                                     */
/* ------------------------------------------------------------------------- */

thornhttp_status thornhttp__request_build(const thornhttp_request *request,
                                          const char *user_agent,
                                          thornhttp_buffer *output);

/* ------------------------------------------------------------------------- */
/* Incremental response parser                                               */
/* ------------------------------------------------------------------------- */

typedef enum thornhttp_parse_result {
    THORNHTTP_PARSE_NEED_MORE = 0,
    THORNHTTP_PARSE_DONE,
    THORNHTTP_PARSE_ERROR
} thornhttp_parse_result;

typedef enum thornhttp_parser_state {
    THORNHTTP_STATE_STATUS_LINE = 0,
    THORNHTTP_STATE_HEADERS,
    THORNHTTP_STATE_BODY_IDENTITY,
    THORNHTTP_STATE_BODY_UNTIL_CLOSE,
    THORNHTTP_STATE_CHUNK_SIZE,
    THORNHTTP_STATE_CHUNK_DATA,
    THORNHTTP_STATE_CHUNK_DATA_CRLF,
    THORNHTTP_STATE_TRAILERS,
    THORNHTTP_STATE_DONE,
    THORNHTTP_STATE_ERROR
} thornhttp_parser_state;

typedef struct thornhttp_parser {
    thornhttp_response *response;
    thornhttp_parser_state state;
    thornhttp_buffer line;
    thornhttp_buffer body;
    size_t header_bytes;
    size_t max_header_bytes;
    size_t max_body_bytes;
    size_t remaining;
    int has_content_length;
    int chunked;
    int no_body;
    int body_taken;
    thornhttp_status error;
} thornhttp_parser;

void thornhttp__parser_init(thornhttp_parser *parser, thornhttp_response *response,
                            size_t max_header_bytes, size_t max_body_bytes, int no_body);
void thornhttp__parser_dispose(thornhttp_parser *parser);

thornhttp_parse_result thornhttp__parser_execute(thornhttp_parser *parser, const void *data,
                                                 size_t length, size_t *consumed);
thornhttp_status thornhttp__parser_finish(thornhttp_parser *parser);

#endif /* THORNHTTP_INTERNAL_H */
