#include "thornhttp/thornhttp.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    thornhttp_response response;
    thornhttp_status status;
    size_t index;
    size_t count;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <http-url>\n", argv[0]);
        return 2;
    }

    thornhttp_response_init(&response);
    status = thornhttp_get(argv[1], &response);
    if (status != THORNHTTP_OK) {
        fprintf(stderr, "request failed: %s\n", thornhttp_status_string(status));
        thornhttp_response_free(&response);
        return 1;
    }

    printf("HTTP/%d.%d %d %s\n", response.http_major, response.http_minor,
           response.status_code, response.reason == NULL ? "" : response.reason);

    count = thornhttp_headers_count(&response.headers);
    for (index = 0; index < count; ++index) {
        const thornhttp_header *header = thornhttp_headers_at(&response.headers, index);

        if (header != NULL) {
            printf("%s: %s\n", header->name, header->value);
        }
    }

    putchar('\n');

    if (response.body_len > 0 && response.body != NULL) {
        (void)fwrite(response.body, 1, response.body_len, stdout);
        putchar('\n');
    }

    thornhttp_response_free(&response);
    return 0;
}
