#include "thornhttp/request.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

void thornhttp_request_init(thornhttp_request *request)
{
    if (request == NULL) {
        return;
    }

    request->method = THORNHTTP_GET;
    thornhttp_url_init(&request->url);
    thornhttp_headers_init(&request->headers);
    request->body = NULL;
    request->body_len = 0;
}

void thornhttp_request_free(thornhttp_request *request)
{
    if (request == NULL) {
        return;
    }

    thornhttp_url_free(&request->url);
    thornhttp_headers_free(&request->headers);
    free(request->body);
    request->body = NULL;
    request->body_len = 0;
    request->method = THORNHTTP_GET;
}

thornhttp_status thornhttp_request_set_url(thornhttp_request *request, const char *url)
{
    if (request == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    return thornhttp_url_parse(url, &request->url);
}

thornhttp_status thornhttp_request_set_body(thornhttp_request *request, const void *body,
                                            size_t body_len)
{
    unsigned char *copy = NULL;

    if (request == NULL || (body_len > 0 && body == NULL)) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (body_len > 0) {
        copy = malloc(body_len);
        if (copy == NULL) {
            return THORNHTTP_ERR_OUT_OF_MEMORY;
        }
        memcpy(copy, body, body_len);
    }

    free(request->body);
    request->body = copy;
    request->body_len = body_len;
    return THORNHTTP_OK;
}

thornhttp_status thornhttp_request_add_header(thornhttp_request *request, const char *name,
                                              const char *value)
{
    if (request == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    return thornhttp_headers_add(&request->headers, name, value);
}

thornhttp_status thornhttp_request_set_header(thornhttp_request *request, const char *name,
                                              const char *value)
{
    if (request == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    return thornhttp_headers_set(&request->headers, name, value);
}

const char *thornhttp_method_name(thornhttp_method method)
{
    switch (method) {
    case THORNHTTP_GET:
        return "GET";
    case THORNHTTP_HEAD:
        return "HEAD";
    case THORNHTTP_POST:
        return "POST";
    case THORNHTTP_PUT:
        return "PUT";
    case THORNHTTP_DELETE:
        return "DELETE";
    case THORNHTTP_PATCH:
        return "PATCH";
    case THORNHTTP_OPTIONS:
        return "OPTIONS";
    }

    return NULL;
}

static int thornhttp__method_has_body(thornhttp_method method)
{
    switch (method) {
    case THORNHTTP_POST:
    case THORNHTTP_PUT:
    case THORNHTTP_PATCH:
        return 1;
    case THORNHTTP_GET:
    case THORNHTTP_HEAD:
    case THORNHTTP_DELETE:
    case THORNHTTP_OPTIONS:
        return 0;
    }

    return 0;
}

thornhttp_status thornhttp__request_build(const thornhttp_request *request,
                                          const char *user_agent,
                                          thornhttp_buffer *output)
{
    thornhttp_status status = THORNHTTP_OK;
    const char *method;
    const char *host_header;
    char *generated_host = NULL;
    char number[32];
    int written;
    size_t index;

    if (request == NULL || output == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (request->url.scheme == NULL || request->url.host == NULL ||
        request->url.path == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    if (request->body_len > 0 && request->body == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    method = thornhttp_method_name(request->method);
    if (method == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

#define THORNHTTP_TRY(expression)                                                        \
    do {                                                                                 \
        status = (expression);                                                           \
        if (status != THORNHTTP_OK) {                                                    \
            goto done;                                                                   \
        }                                                                                \
    } while (0)

    THORNHTTP_TRY(thornhttp__buffer_append_str(output, method));
    THORNHTTP_TRY(thornhttp__buffer_append_char(output, ' '));
    THORNHTTP_TRY(thornhttp__buffer_append_str(output, request->url.path));

    if (request->url.query != NULL) {
        THORNHTTP_TRY(thornhttp__buffer_append_char(output, '?'));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, request->url.query));
    }

    THORNHTTP_TRY(thornhttp__buffer_append_str(output, " HTTP/1.1\r\n"));

    host_header = thornhttp_headers_get(&request->headers, "Host");
    if (host_header == NULL) {
        generated_host = thornhttp_url_host_header(&request->url);
        if (generated_host == NULL) {
            status = THORNHTTP_ERR_OUT_OF_MEMORY;
            goto done;
        }
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "Host: "));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, generated_host));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "\r\n"));
    }

    if (user_agent != NULL &&
        thornhttp_headers_get(&request->headers, "User-Agent") == NULL) {
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "User-Agent: "));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, user_agent));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "\r\n"));
    }

    if (thornhttp_headers_get(&request->headers, "Connection") == NULL) {
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "Connection: close\r\n"));
    }

    if (thornhttp_headers_get(&request->headers, "Content-Length") == NULL &&
        (request->body_len > 0 || thornhttp__method_has_body(request->method))) {
        written = snprintf(number, sizeof number, "%zu", request->body_len);
        if (written < 0 || (size_t)written >= sizeof number) {
            status = THORNHTTP_ERR_OUT_OF_MEMORY;
            goto done;
        }
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "Content-Length: "));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, number));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "\r\n"));
    }

    for (index = 0; index < request->headers.count; ++index) {
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, request->headers.items[index].name));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, ": "));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, request->headers.items[index].value));
        THORNHTTP_TRY(thornhttp__buffer_append_str(output, "\r\n"));
    }

    THORNHTTP_TRY(thornhttp__buffer_append_str(output, "\r\n"));

    if (request->body_len > 0) {
        THORNHTTP_TRY(thornhttp__buffer_append(output, request->body, request->body_len));
    }

done:
    free(generated_host);
#undef THORNHTTP_TRY
    return status;
}
