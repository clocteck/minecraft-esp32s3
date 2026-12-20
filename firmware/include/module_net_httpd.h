#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Shared system HTTP server. Exact paths beneath /mod/, no wildcards, query
 * string or dot segments in registrations. Route, request and peer handles
 * are opaque, owner-specific and invalidated by unroute or module unload. */
enum {
    MODULE_HTTPD_GET = 1, MODULE_HTTPD_HEAD, MODULE_HTTPD_POST, MODULE_HTTPD_PUT,
    MODULE_HTTPD_DELETE, MODULE_HTTPD_PATCH, MODULE_HTTPD_OPTIONS, MODULE_HTTPD_WS
};
enum {
    MODULE_HTTPD_REQUEST = 1, MODULE_HTTPD_WS_OPEN, MODULE_HTTPD_WS_FRAME, MODULE_HTTPD_WS_CLOSED
};
enum {
    MODULE_HTTPD_WS_CONTINUATION = 0, MODULE_HTTPD_WS_TEXT = 1, MODULE_HTTPD_WS_BINARY = 2
};
#define MODULE_HTTPD_MAX_BODY 131072u
#define MODULE_HTTPD_MAX_FRAME 32768u

typedef struct {
    uint32_t size;             /* Set to sizeof(*out) before poll. */
    uint32_t id;               /* Request for HTTP, peer for WebSocket. */
    uint32_t length;           /* Request body or WS frame bytes. */
    uint32_t dropped;          /* WS events lost since last successful poll. */
    uint8_t kind, method, opcode, final;
    uint16_t query_offset;     /* Offset after '?' in uri, or zero if absent. */
    char uri[513];             /* Raw URI for REQUEST and WS_OPEN. */
} module_httpd_event_v1_t;

typedef struct {
    const char *name;
    const char *value;
} module_httpd_header_v1_t;

typedef struct {
    const char *status;        /* e.g. "201 Created". NULL defaults to 200 OK. */
    const char *content_type;  /* NULL defaults to application/octet-stream. */
    const module_httpd_header_v1_t *headers;
    uint32_t header_count;     /* <= 8. Host controls Content-Length and framing. */
} module_httpd_response_v1_t;

typedef int32_t (*module_httpd_route_v1_t)(uint32_t owner, uint8_t method, const char *path, uint32_t *route);
typedef int32_t (*module_httpd_close_v1_t)(uint32_t owner, uint32_t id);
/* Nonblocking. NOT_FOUND means empty. For WS_FRAME provide a binary buffer.
 * NO_MEMORY leaves the frame queued and reports the required out->length. */
typedef int32_t (*module_httpd_poll_v1_t)(uint32_t owner, uint32_t route, module_httpd_event_v1_t *out,
                                         void *frame, uint32_t capacity);
/* HTTP headers/body are available until first send/chunk. Header capacity
 * includes the NUL. read copies at most capacity bytes from the given offset. */
typedef int32_t (*module_httpd_get_header_v1_t)(uint32_t owner, uint32_t request, const char *name,
                                               char *out, uint32_t capacity);
typedef int32_t (*module_httpd_read_v1_t)(uint32_t owner, uint32_t request, uint32_t offset,
                                         void *out, uint32_t capacity, uint32_t *copied);
/* send completes a request. For streaming, use chunk with response metadata
 * on the first call only, then NULL. A zero length chunk ends the response.
 * BUSY means retry after the preceding chunk. All input is copied before
 * return. OK denotes submission, not peer delivery. Respond within 3 seconds
 * of dispatch and between chunks. HEAD uses send with NULL and entity length. */
typedef int32_t (*module_httpd_send_v1_t)(uint32_t owner, uint32_t request,
                                         const module_httpd_response_v1_t *response,
                                         const void *data, uint32_t length);
/* One outgoing complete text or binary frame per peer at a time. */
typedef int32_t (*module_httpd_ws_send_v1_t)(uint32_t owner, uint32_t peer, uint8_t opcode,
                                            const void *data, uint32_t length);

#define MODULE_PROC_HTTPD_ROUTE_V1    0x00230001u
#define MODULE_PROC_HTTPD_UNROUTE_V1  0x00230002u
#define MODULE_PROC_HTTPD_POLL_V1     0x00230003u
#define MODULE_PROC_HTTPD_HEADER_V1   0x00230004u
#define MODULE_PROC_HTTPD_READ_V1     0x00230005u
#define MODULE_PROC_HTTPD_SEND_V1     0x00230006u
#define MODULE_PROC_HTTPD_CHUNK_V1    0x00230007u
#define MODULE_PROC_HTTPD_WS_SEND_V1  0x00230008u
#define MODULE_PROC_HTTPD_WS_CLOSE_V1 0x00230009u

#define MODULE_NET_HTTPD_PROCS(X) \
    X(MODULE_PROC_HTTPD_ROUTE_V1, route, module_httpd_route_v1_t) \
    X(MODULE_PROC_HTTPD_UNROUTE_V1, unroute, module_httpd_close_v1_t) \
    X(MODULE_PROC_HTTPD_POLL_V1, poll, module_httpd_poll_v1_t) \
    X(MODULE_PROC_HTTPD_HEADER_V1, header, module_httpd_get_header_v1_t) \
    X(MODULE_PROC_HTTPD_READ_V1, read, module_httpd_read_v1_t) \
    X(MODULE_PROC_HTTPD_SEND_V1, send, module_httpd_send_v1_t) \
    X(MODULE_PROC_HTTPD_CHUNK_V1, chunk, module_httpd_send_v1_t) \
    X(MODULE_PROC_HTTPD_WS_SEND_V1, ws_send, module_httpd_ws_send_v1_t) \
    X(MODULE_PROC_HTTPD_WS_CLOSE_V1, ws_close, module_httpd_close_v1_t)

#ifdef __cplusplus
}
#endif
