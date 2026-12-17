#ifndef THORNHTTP_CLIENT_H
#define THORNHTTP_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "thornhttp/export.h"
#include "thornhttp/request.h"
#include "thornhttp/response.h"
#include "thornhttp/status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct thornhttp_client_config {
    unsigned int connect_timeout_ms; /* 0 means wait indefinitely. */
    unsigned int io_timeout_ms;      /* 0 means wait indefinitely. */
    size_t max_header_bytes;         /* 0 uses the library default. */
    size_t max_body_bytes;           /* 0 means unlimited. */
    const char *user_agent;          /* NULL uses "thornhttp/<version>". */
    int verify_peer;                 /* HTTPS only. Default 1 (verify). */
    const char *ca_file;             /* HTTPS only. Optional CA bundle path. */
    const char *ca_path;             /* HTTPS only. Optional CA directory. */
} thornhttp_client_config;

typedef struct thornhttp_client {
    thornhttp_client_config config;
    intptr_t socket_handle;
    int wsa_started;
    void *tls_ctx;
    void *tls_ssl;
} thornhttp_client;

THORNHTTP_API void thornhttp_client_config_init(thornhttp_client_config *config);

/*
 * Initialises a client. config may be NULL for defaults. Every successful
 * initialisation must be paired with thornhttp_client_cleanup().
 */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_client_init(thornhttp_client *client, const thornhttp_client_config *config);

THORNHTTP_API void thornhttp_client_cleanup(thornhttp_client *client);

/*
 * Performs one blocking HTTP/1.1 request.
 *
 * response must have been initialised with thornhttp_response_init(). The
 * connection is closed after the response is read. On failure the response
 * may contain partial data and must still be released.
 */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_client_perform(thornhttp_client *client, const thornhttp_request *request,
                         thornhttp_response *response);

/*
 * Convenience helpers. These initialise response themselves; the caller only
 * needs to call thornhttp_response_free() afterwards.
 */
THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_get(const char *url, thornhttp_response *response);

THORN_NODISCARD THORNHTTP_API thornhttp_status
thornhttp_post(const char *url, const void *body, size_t body_len,
               const char *content_type, thornhttp_response *response);

#ifdef __cplusplus
}
#endif

#endif /* THORNHTTP_CLIENT_H */
