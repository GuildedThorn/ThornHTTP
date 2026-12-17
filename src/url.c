#include "thornhttp/url.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

void thornhttp_url_init(thornhttp_url *url)
{
    if (url == NULL) {
        return;
    }

    url->scheme = NULL;
    url->userinfo = NULL;
    url->host = NULL;
    url->port = 0;
    url->path = NULL;
    url->query = NULL;
}

void thornhttp_url_free(thornhttp_url *url)
{
    if (url == NULL) {
        return;
    }

    free(url->scheme);
    free(url->userinfo);
    free(url->host);
    free(url->path);
    free(url->query);
    thornhttp_url_init(url);
}

static int thornhttp__parse_port(const char *text, size_t length, unsigned short *port)
{
    size_t index;
    unsigned long value = 0;

    if (text == NULL || port == NULL || length == 0) {
        return 0;
    }

    for (index = 0; index < length; ++index) {
        unsigned char byte = (unsigned char)text[index];
        unsigned long digit;

        if (byte < (unsigned char)'0' || byte > (unsigned char)'9') {
            return 0;
        }

        digit = (unsigned long)(byte - (unsigned char)'0');
        value = value * 10u + digit;
        if (value > 65535u) {
            return 0;
        }
    }

    if (value == 0) {
        return 0;
    }

    *port = (unsigned short)value;
    return 1;
}

static int thornhttp__valid_target_component(const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;

    if (cursor == NULL) {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        if (*cursor <= 0x20u || *cursor == 0x7fu) {
            return 0;
        }
    }

    return 1;
}

static int thornhttp__valid_host(const char *host)
{
    const unsigned char *cursor = (const unsigned char *)host;

    if (cursor == NULL || *cursor == '\0') {
        return 0;
    }

    for (; *cursor != '\0'; ++cursor) {
        unsigned int byte = (unsigned int)*cursor;
        if (byte <= 0x20u || byte == 0x7fu) {
            return 0;
        }
        if (byte == (unsigned int)'/' || byte == (unsigned int)'?' ||
            byte == (unsigned int)'#' || byte == (unsigned int)'@' ||
            byte == (unsigned int)'[' || byte == (unsigned int)']') {
            return 0;
        }
    }

    return 1;
}

thornhttp_status thornhttp_url_parse(const char *text, thornhttp_url *url)
{
    const char *scheme_end;
    const char *authority_start;
    const char *authority_end;
    const char *host_start;
    const char *host_end;
    const char *port_start = NULL;
    const char *path_start;
    const char *end;
    const char *query_start = NULL;
    const char *cursor;
    const char *at = NULL;
    char *host = NULL;
    char *userinfo = NULL;
    char *path = NULL;
    char *query = NULL;
    char *scheme = NULL;
    unsigned short port = 80;
    int is_https = 0;

    if (text == NULL || url == NULL) {
        return THORNHTTP_ERR_INVALID_ARGUMENT;
    }

    thornhttp_url_free(url);

    scheme_end = strstr(text, "://");
    if (scheme_end == NULL) {
        return THORNHTTP_ERR_PARSE;
    }

    if ((size_t)(scheme_end - text) == 5 &&
        thornhttp__ascii_ncasecmp(text, "https", 5) == 0) {
        is_https = 1;
        port = 443;
        scheme = thornhttp__strdup("https");
    } else if ((size_t)(scheme_end - text) == 4 &&
               thornhttp__ascii_ncasecmp(text, "http", 4) == 0) {
        is_https = 0;
        port = 80;
        scheme = thornhttp__strdup("http");
    } else {
        return THORNHTTP_ERR_UNSUPPORTED;
    }

    if (scheme == NULL) {
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    authority_start = scheme_end + 3;
    authority_end = authority_start;
    while (*authority_end != '\0' && *authority_end != '/' &&
           *authority_end != '?' && *authority_end != '#') {
        ++authority_end;
    }

    if (authority_end == authority_start) {
        free(scheme);
        return THORNHTTP_ERR_PARSE;
    }

    for (cursor = authority_start; cursor < authority_end; ++cursor) {
        if (*cursor == '@') {
            at = cursor;
        }
    }

    host_start = at == NULL ? authority_start : at + 1;
    if (host_start >= authority_end) {
        free(scheme);
        return THORNHTTP_ERR_PARSE;
    }

    if (*host_start == '[') {
        const char *close = memchr(host_start, ']', (size_t)(authority_end - host_start));

        if (close == NULL) {
            free(scheme);
            return THORNHTTP_ERR_PARSE;
        }

        host = thornhttp__strndup(host_start + 1, (size_t)(close - host_start - 1));
        if (host == NULL) {
            free(scheme);
            return THORNHTTP_ERR_OUT_OF_MEMORY;
        }

        if (close + 1 < authority_end) {
            if (close[1] != ':') {
                free(host);
                free(scheme);
                return THORNHTTP_ERR_PARSE;
            }
            port_start = close + 2;
        }
    } else {
        const char *colon = NULL;

        for (cursor = host_start; cursor < authority_end; ++cursor) {
            if (*cursor == ':') {
                colon = cursor;
            }
        }

        host_end = colon == NULL ? authority_end : colon;
        if (host_end == host_start) {
            free(scheme);
            return THORNHTTP_ERR_PARSE;
        }

        host = thornhttp__strndup(host_start, (size_t)(host_end - host_start));
        if (host == NULL) {
            free(scheme);
            return THORNHTTP_ERR_OUT_OF_MEMORY;
        }

        if (colon != NULL) {
            port_start = colon + 1;
        }
    }

    if (!thornhttp__valid_host(host)) {
        free(host);
        free(scheme);
        return THORNHTTP_ERR_PARSE;
    }

    if (port_start != NULL) {
        if (port_start >= authority_end) {
            free(host);
            free(scheme);
            return THORNHTTP_ERR_PARSE;
        }
        if (!thornhttp__parse_port(port_start, (size_t)(authority_end - port_start), &port)) {
            free(host);
            free(scheme);
            return THORNHTTP_ERR_PARSE;
        }
    }

    if (at != NULL) {
        userinfo = thornhttp__strndup(authority_start, (size_t)(at - authority_start));
        if (userinfo == NULL) {
            free(host);
            free(scheme);
            return THORNHTTP_ERR_OUT_OF_MEMORY;
        }
    }

    path_start = authority_end;
    end = path_start;
    while (*end != '\0' && *end != '#') {
        ++end;
    }

    for (cursor = path_start; cursor < end; ++cursor) {
        if (*cursor == '?') {
            query_start = cursor;
            break;
        }
    }

    if (*path_start == '/') {
        const char *path_end = query_start == NULL ? end : query_start;
        path = thornhttp__strndup(path_start, (size_t)(path_end - path_start));
    } else {
        path = thornhttp__strdup("/");
    }

    if (path == NULL) {
        free(host);
        free(userinfo);
        free(scheme);
        return THORNHTTP_ERR_OUT_OF_MEMORY;
    }

    if (query_start != NULL) {
        query = thornhttp__strndup(query_start + 1, (size_t)(end - query_start - 1));
        if (query == NULL) {
            free(host);
            free(userinfo);
            free(path);
            free(scheme);
            return THORNHTTP_ERR_OUT_OF_MEMORY;
        }
    }

    /*
     * Path and query are written verbatim into the request line, so raw
     * whitespace and control bytes would allow request-splitting.
     */
    if (!thornhttp__valid_target_component(path) ||
        (query != NULL && !thornhttp__valid_target_component(query))) {
        free(host);
        free(userinfo);
        free(path);
        free(query);
        free(scheme);
        return THORNHTTP_ERR_PARSE;
    }

    url->scheme = scheme;
    url->userinfo = userinfo;
    url->host = host;
    url->port = port;
    url->path = path;
    url->query = query;
    (void)is_https;
    return THORNHTTP_OK;
}

char *thornhttp_url_host_header(const thornhttp_url *url)
{
    int bracketed;
    int include_port;
    size_t length;
    char *header;

    if (url == NULL || url->host == NULL) {
        return NULL;
    }

    bracketed = strchr(url->host, ':') != NULL;
    include_port = 1;
    if (url->scheme != NULL && thornhttp__ascii_casecmp(url->scheme, "https") == 0) {
        include_port = (url->port != 443);
    } else {
        include_port = (url->port != 80);
    }

    length = strlen(url->host) + (bracketed ? 2u : 0u) + (include_port ? 6u : 0u) + 1u;
    header = malloc(length);
    if (header == NULL) {
        return NULL;
    }

    if (bracketed) {
        (void)snprintf(header, length, "[%s]", url->host);
    } else {
        (void)snprintf(header, length, "%s", url->host);
    }

    if (include_port) {
        size_t used = strlen(header);
        (void)snprintf(header + used, length - used, ":%u", (unsigned int)url->port);
    }

    return header;
}
