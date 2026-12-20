#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Synchronous worker APIs. All strings are NUL terminated and only borrowed
 * during the call. NULL ca_pem selects the firmware trust bundle. A custom PEM
 * replaces it. HTTPS/TLS always check the server name. Zero timeout selects
 * 10000 ms per network operation (maximum 60000 ms), not a transaction deadline.
 *
 * IDs are private to the owner and protocol. Use one operation at a time per ID.
 * Concurrent close invalidates it immediately and defers cleanup until any
 * outstanding call returns. It does not interrupt a blocking SDK call.
 * read/write return a byte count or a negative MODULE_ERR_*. Read with a
 * nonempty buffer until 0 (EOF). BUSY means in use or retryable I/O.
 * Other functions return MODULE_OK or a negative error, except tls.available.
 */
typedef uint32_t module_http_client_v1_t;
typedef uint32_t module_tls_client_v1_t;

typedef struct {
    const char *url;      /* absolute http:// or https:// URL, up to 2048 bytes */
    const char *ca_pem;   /* optional, HTTPS only */
    uint32_t timeout_ms;
} module_http_config_v1_t;

enum {
    MODULE_HTTP_GET = 0, MODULE_HTTP_POST, MODULE_HTTP_PUT, MODULE_HTTP_PATCH,
    MODULE_HTTP_DELETE, MODULE_HTTP_HEAD, MODULE_HTTP_OPTIONS,
    MODULE_HTTP_CHUNKED = -1  /* open body_length */
};

typedef struct {
    int64_t content_length; /* -1 if unknown, may describe the resource on HEAD */
    int32_t status;         /* HTTP status, including redirects and errors */
    uint32_t chunked;       /* nonzero for Transfer-Encoding: chunked */
} module_http_response_v1_t;

/* create -> [set_header] -> open -> [write]* -> fetch_headers -> [get_header]
 * -> read until EOF -> open again or close. No automatic redirects. Headers
 * persist across open calls. reset abandons the old transaction and replaces
 * the URL, trust configuration and headers. Use reset or close after I/O errors.
 * set_header with value=NULL removes a header. Host and framing are automatic.
 * Expect and interim 1xx responses are unsupported.
 * open accepts an exact body length or MODULE_HTTP_CHUNKED. Each write sends
 * the full supplied block on success. fetch_headers ends a chunked upload.
 * get_header matches names case-insensitively, occurrence starts at 0. required
 * includes the NUL. Pass NULL/0 to query, short buffers return NO_MEMORY.
 * Response header storage is bounded to 16 KiB including bookkeeping.
 */
typedef int32_t (*module_http_create_v1_t)(uint32_t owner, const module_http_config_v1_t *config, module_http_client_v1_t *out);
typedef int32_t (*module_http_set_header_v1_t)(uint32_t owner, module_http_client_v1_t id, const char *name, const char *value);
typedef int32_t (*module_http_open_v1_t)(uint32_t owner, module_http_client_v1_t id, int32_t method, int32_t body_length);
typedef int32_t (*module_http_write_v1_t)(uint32_t owner, module_http_client_v1_t id, const void *data, uint32_t len);
typedef int32_t (*module_http_fetch_headers_v1_t)(uint32_t owner, module_http_client_v1_t id, module_http_response_v1_t *out);
typedef int32_t (*module_http_get_header_v1_t)(uint32_t owner, module_http_client_v1_t id, const char *name, uint32_t occurrence,
                                               char *dst, uint32_t capacity, uint32_t *required);
typedef int32_t (*module_http_read_v1_t)(uint32_t owner, module_http_client_v1_t id, void *dst, uint32_t capacity);
typedef int32_t (*module_http_reset_v1_t)(uint32_t owner, module_http_client_v1_t id, const module_http_config_v1_t *config);
typedef int32_t (*module_http_close_v1_t)(uint32_t owner, module_http_client_v1_t id);

#define MODULE_PROC_HTTP_CREATE_V1          0x00210001u
#define MODULE_PROC_HTTP_SET_HEADER_V1      0x00210002u
#define MODULE_PROC_HTTP_OPEN_V1            0x00210003u
#define MODULE_PROC_HTTP_WRITE_V1           0x00210004u
#define MODULE_PROC_HTTP_FETCH_HEADERS_V1   0x00210005u
#define MODULE_PROC_HTTP_GET_HEADER_V1      0x00210006u
#define MODULE_PROC_HTTP_READ_V1            0x00210007u
#define MODULE_PROC_HTTP_RESET_V1           0x00210008u
#define MODULE_PROC_HTTP_CLOSE_V1           0x00210009u

#define MODULE_NET_HTTP_PROCS(X) \
    X(MODULE_PROC_HTTP_CREATE_V1, create, module_http_create_v1_t) \
    X(MODULE_PROC_HTTP_SET_HEADER_V1, set_header, module_http_set_header_v1_t) \
    X(MODULE_PROC_HTTP_OPEN_V1, open, module_http_open_v1_t) \
    X(MODULE_PROC_HTTP_WRITE_V1, write, module_http_write_v1_t) \
    X(MODULE_PROC_HTTP_FETCH_HEADERS_V1, fetch_headers, module_http_fetch_headers_v1_t) \
    X(MODULE_PROC_HTTP_GET_HEADER_V1, get_header, module_http_get_header_v1_t) \
    X(MODULE_PROC_HTTP_READ_V1, read, module_http_read_v1_t) \
    X(MODULE_PROC_HTTP_RESET_V1, reset, module_http_reset_v1_t) \
    X(MODULE_PROC_HTTP_CLOSE_V1, close, module_http_close_v1_t)

typedef struct {
    const char *host;     /* server name without scheme or port */
    const char *ca_pem;
    uint32_t timeout_ms;
    uint16_t port;
    uint16_t reserved;    /* zero */
} module_tls_config_v1_t;

/* TLS writes can be partial. Retry BUSY writes with the same data and length.
 * available returns decrypted bytes already buffered, not socket readiness.
 * Close after EOF or any non-retryable I/O error.
 */
typedef int32_t (*module_tls_connect_v1_t)(uint32_t owner, const module_tls_config_v1_t *config, module_tls_client_v1_t *out);
typedef int32_t (*module_tls_read_v1_t)(uint32_t owner, module_tls_client_v1_t id, void *dst, uint32_t capacity);
typedef int32_t (*module_tls_write_v1_t)(uint32_t owner, module_tls_client_v1_t id, const void *data, uint32_t len);
typedef int32_t (*module_tls_available_v1_t)(uint32_t owner, module_tls_client_v1_t id);
typedef int32_t (*module_tls_close_v1_t)(uint32_t owner, module_tls_client_v1_t id);

#define MODULE_PROC_TLS_CONNECT_V1         0x00220001u
#define MODULE_PROC_TLS_READ_V1            0x00220002u
#define MODULE_PROC_TLS_WRITE_V1           0x00220003u
#define MODULE_PROC_TLS_AVAILABLE_V1       0x00220004u
#define MODULE_PROC_TLS_CLOSE_V1           0x00220005u

#define MODULE_NET_TLS_PROCS(X) \
    X(MODULE_PROC_TLS_CONNECT_V1, connect, module_tls_connect_v1_t) \
    X(MODULE_PROC_TLS_READ_V1, read, module_tls_read_v1_t) \
    X(MODULE_PROC_TLS_WRITE_V1, write, module_tls_write_v1_t) \
    X(MODULE_PROC_TLS_AVAILABLE_V1, available, module_tls_available_v1_t) \
    X(MODULE_PROC_TLS_CLOSE_V1, close, module_tls_close_v1_t)

#ifdef __cplusplus
}
#endif
