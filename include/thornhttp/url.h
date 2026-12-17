#ifndef THORNHTTP_URL_H
#define THORNHTTP_URL_H

#include "thornhttp/export.h"
#include "thornhttp/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Parsed absolute http:// or https:// URL.
 *
 * All string fields are owned by the structure. "http" and "https" are
 * supported. Other schemes return THORNHTTP_ERR_UNSUPPORTED.
 */
typedef struct thornhttp_url {
    char *scheme;
    char *userinfo; /* May be NULL. Not used by the client. */
    char *host;     /* IPv6 hosts are stored without brackets. */
    unsigned short port;
    char *path;     /* Always starts with '/'. */
    char *query;    /* Without the leading '?'. May be NULL. */
} thornhttp_url;

THORNHTTP_API void thornhttp_url_init(thornhttp_url *url);
THORNHTTP_API void thornhttp_url_free(thornhttp_url *url);

/*
 * Parses text into url. url must have been initialised with
 * thornhttp_url_init(); previous contents are released on success and on
 * failure the structure is left empty.
 */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_url_parse(const char *text, thornhttp_url *url);

/*
 * Returns "host" or "host:port" (and "[ipv6]" / "[ipv6]:port"), omitting the
 * default port (80 for http, 443 for https). The result must be freed with free().
 */
THORNHTTP_API char *thornhttp_url_host_header(const thornhttp_url *url);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_URL_H */
