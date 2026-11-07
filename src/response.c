#include "thornhttp/response.h"

#include <stdlib.h>
#include <string.h>

#include "internal.h"

void thornhttp_response_init(thornhttp_response *response)
{
    if (response == NULL) {
        return;
    }

    response->http_major = 0;
    response->http_minor = 0;
    response->status_code = 0;
    response->reason = NULL;
    thornhttp_headers_init(&response->headers);
    response->body = NULL;
    response->body_len = 0;
}

void thornhttp_response_free(thornhttp_response *response)
{
    if (response == NULL) {
        return;
    }

    free(response->reason);
    thornhttp_headers_free(&response->headers);
    free(response->body);
    thornhttp_response_init(response);
}

const char *thornhttp_response_header(const thornhttp_response *response, const char *name)
{
    if (response == NULL) {
        return NULL;
    }

    return thornhttp_headers_get(&response->headers, name);
}

thornhttp_status thornhttp_response_parse(const void *data, size_t length,
                                          thornhttp_response *response)
{
    thornhttp_parser parser;
    thornhttp_parse_result result;
    thornhttp_status status;
    size_t consumed = 0;

    if (response == NULL || (length > 0 && data == NULL)) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    thornhttp__parser_init(&parser, response, 0, 0, 0);
    result = thornhttp__parser_execute(&parser, data, length, &consumed);

    if (result == THORNHTTP_PARSE_DONE) {
        status = THORNHTTP_OK;
    } else if (result == THORNHTTP_PARSE_ERROR) {
        status = parser.error;
    } else {
        status = thornhttp__parser_finish(&parser);
    }

    thornhttp__parser_dispose(&parser);
    return status;
}
