# ThornHTTP

ThornHTTP is a small, dependency-light HTTP/1.1 client library written in C99
and built on [ThornLib](../ThornLib). It provides a blocking request/response
API plus a standalone incremental response parser.

## Features

- HTTP/1.1 client over plain TCP (`http://`).
- Optional HTTPS (`https://`) via OpenSSL when available (TLS 1.2+, SNI, peer verification).
- `GET`, `HEAD`, `POST`, `PUT`, `DELETE`, `PATCH`, and `OPTIONS`.
- Request headers with CR/LF injection validation.
- Response parsing for:
  - `Content-Length` bodies,
  - chunked transfer encoding (including extensions and trailers),
  - bodies delimited by connection close,
  - `1xx`, `204`, and `304` responses without a body.
- Connect and I/O timeouts.
- Configurable limits for header and body sizes.
- IPv4, IPv6, and host names via `getaddrinfo`.
- CMake package export and pkg-config metadata.
- No global state; clients are independent and re-entrant.

## Limitations

- No redirects, retries, proxies, cookies, or authentication helpers.
- One request per connection; connections are not pooled or reused.
- Request and response bodies are held in memory.
- The API blocks the calling thread. Run requests on a worker thread if the
  caller must stay responsive.
- HTTPS requires OpenSSL at build time (`THORNHTTP_ENABLE_TLS=ON`, default). If
  built without TLS, `https://` URLs return `THORNHTTP_ERR_UNSUPPORTED`.
- Windows support is implemented but the end-to-end socket tests are POSIX
  only and are skipped there.

## Requirements

- CMake 3.21 or newer.
- A C99 compiler.
- ThornLib 0.1 or newer.
- OpenSSL (optional, for HTTPS).

ThornLib is resolved without any path configuration:

1. A consuming superproject that already provides the `Thorn::thorn` target.
2. An installed `ThornLib` package found by `find_package(ThornLib 0.1)`.
3. A source build of the published `v0.1.0` Git tag via `FetchContent`.

CMake searches the standard prefixes and `CMAKE_PREFIX_PATH`, so install
ThornLib or let your package manager (Nix, vcpkg, …) provide it. Local
overrides belong in the environment or a `CMakeUserPresets.json`, never in
the project files.

## Building

Using the bundled presets:

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Other presets are `release`, `shared`, and `asan`. A manual build looks like:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
    -DTHORNHTTP_WARNINGS_AS_ERRORS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Options:

| Option | Default | Purpose |
| --- | --- | --- |
| `THORNHTTP_BUILD_TESTS` | `ON` when top-level | Build the unit and integration tests |
| `THORNHTTP_BUILD_EXAMPLES` | `ON` when top-level | Build `examples/fetch` |
| `THORNHTTP_WARNINGS_AS_ERRORS` | `OFF` | Turn compiler warnings into errors |
| `THORNHTTP_ENABLE_SANITIZERS` | `OFF` | Build with ASan and UBSan |
| `THORNHTTP_ENABLE_TLS` | `ON` | Enable HTTPS via OpenSSL (falls back to off if not found) |
| `THORNHTTP_INSTALL` | `ON` when top-level | Generate install and package rules |
| `THORNHTTP_INSTALL_PKGCONFIG` | `ON` | Install `thornhttp.pc` |

With Nix:

```sh
nix develop
nix build
```

The flake takes ThornLib from `github:GuildedThorn/ThornLib`. For local work,
override the input without editing any file:

```sh
nix develop --override-input thornlib path:../ThornLib
nix build --override-input thornlib path:../ThornLib
```

## Usage

Fetch a URL:

```c
#include <stdio.h>

#include "thornhttp/thornhttp.h"

int main(void)
{
    thornhttp_response response;
    thornhttp_status status;

    status = thornhttp_get("https://example.com/", &response);
    if (status != THORNHTTP_OK) {
        fprintf(stderr, "request failed: %s\n", thornhttp_status_string(status));
        return 1;
    }

    printf("HTTP/%d.%d %d %s\n", response.http_major, response.http_minor,
           response.status_code, response.reason);

    if (response.body_len > 0) {
        (void)fwrite(response.body, 1, response.body_len, stdout);
    }

    thornhttp_response_free(&response);
    return 0;
}
```

Build a custom request:

```c
thornhttp_client_config config;
thornhttp_client client;
thornhttp_request request;
thornhttp_response response;
thornhttp_status status;

thornhttp_client_config_init(&config);
config.connect_timeout_ms = 5000;
config.io_timeout_ms = 10000;
config.max_body_bytes = 1024 * 1024;
/* HTTPS (when TLS enabled): config.verify_peer = 1; config.ca_file = NULL; */

thornhttp_request_init(&request);
status = thornhttp_request_set_url(&request, "https://example.com/api/items");
if (status == THORNHTTP_OK) {
    request.method = THORNHTTP_POST;
    status = thornhttp_request_set_body(&request, payload, payload_len);
}
if (status == THORNHTTP_OK) {
    status = thornhttp_request_set_header(&request, "Content-Type",
                                          "application/json");
}
if (status == THORNHTTP_OK) {
    status = thornhttp_client_init(&client, &config);
}
if (status == THORNHTTP_OK) {
    status = thornhttp_client_perform(&client, &request, &response);
    thornhttp_client_cleanup(&client);
}

thornhttp_request_free(&request);
if (status != THORNHTTP_OK) {
    fprintf(stderr, "request failed: %s\n", thornhttp_status_string(status));
    thornhttp_response_free(&response);
    return 1;
}

/* ... use response ... */
thornhttp_response_free(&response);
```

Most API functions are marked `THORN_NODISCARD` through ThornLib. Check every
returned `thornhttp_status`.

Parse a response without a network connection:

```c
thornhttp_response response;

thornhttp_response_init(&response);
status = thornhttp_response_parse(raw_bytes, raw_length, &response);
/* ... */
thornhttp_response_free(&response);
```

## Defaults

| Setting | Default |
| --- | --- |
| Connect timeout | 10 seconds |
| I/O timeout | 30 seconds |
| Maximum header bytes | 64 KiB |
| Maximum body bytes | 32 MiB |
| User-Agent | `thornhttp/<version>` |
| TLS verify peer | on (HTTPS) |

Set a timeout to `0` to wait indefinitely. Set `max_body_bytes` to `0` for no
body limit. A `max_header_bytes` of `0` uses the library default.

## Installing and consuming

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build
cmake --install build
```

With CMake:

```cmake
find_package(ThornHTTP 0.1 REQUIRED)
target_link_libraries(app PRIVATE ThornHTTP::thornhttp)
```

With pkg-config:

```sh
pkg-config --cflags --libs thornhttp
```

The pkg-config file requires `thorn`, so ThornLib's metadata must be installed
in the same prefix.

## Project layout

```
include/thornhttp/   Public headers
src/                 Implementation and internal parser
tests/               Unit tests and POSIX loopback integration tests
examples/            fetch example
cmake/               Warnings, sanitizers, package templates
```

## License

GPL-3.0. See [LICENSE](LICENSE).
