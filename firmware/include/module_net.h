#pragma once
/* Included by module_abi.h after the V1 socket, netif and mDNS types.
 * open/accept use the existing socket descriptors. Close via net.close or
 * socket.close. A module must stop its workers before destroy returns.
 * DNS and mDNS queries block the calling worker, never call them in an ISR. */
enum {
    MODULE_NET_OPT_ERROR = 100, /* SO_ERROR, read clears it */
    MODULE_NET_OPT_TCP_KEEP_IDLE, MODULE_NET_OPT_TCP_KEEP_INTERVAL, MODULE_NET_OPT_TCP_KEEP_COUNT
};
typedef struct {
    uint32_t size;
    module_netif_snapshot_t snapshot;
    uint8_t netmask[4], gateway[4], dns[3][4];
    uint8_t bssid[6], channel, has_ap;
    int32_t rssi;
    char ssid[33], hostname[65];
} module_net_info_v1_t;

typedef struct {
    char instance[65], hostname[65];
    uint8_t ipv4[4], has_ipv4, txt_truncated;
    uint16_t port, txt_length;
    /* DNS-SD format: one length byte followed by key[=value], no trailing NUL. */
    uint8_t txt[256];
} module_net_service_v1_t;

typedef int32_t (*module_net_resolve_v1_t)(const char *hostname, uint8_t ipv4[4]);
typedef int32_t (*module_net_open_v1_t)(uint32_t owner, uint32_t type, int32_t *fd);
typedef int32_t (*module_net_accept_v1_t)(uint32_t owner, int32_t listener, int32_t *fd, module_socket_addr_t *peer);
typedef int32_t (*module_net_connect_timeout_v1_t)(int32_t fd, const module_socket_addr_t *peer, uint32_t timeout_ms);
typedef int32_t (*module_net_nonblocking_v1_t)(int32_t fd, int32_t enabled);
typedef int32_t (*module_net_getpeername_v1_t)(int32_t fd, module_socket_addr_t *peer);
typedef int32_t (*module_net_get_option_v1_t)(int32_t fd, uint32_t option, int32_t *value);
typedef int32_t (*module_net_last_errno_v1_t)(void);
typedef int32_t (*module_net_pending_bytes_v1_t)(int32_t fd, uint32_t *bytes);
typedef int32_t (*module_net_keepalive_v1_t)(int32_t fd, uint32_t idle_s, uint32_t interval_s, uint32_t count);
typedef int32_t (*module_net_join_multicast_v1_t)(int32_t fd, const uint8_t group[4], const uint8_t local[4]);
typedef int32_t (*module_net_leave_multicast_v1_t)(int32_t fd, const uint8_t group[4], const uint8_t local[4]);
typedef int32_t (*module_net_interface_info_v1_t)(uint32_t netif, module_net_info_v1_t *info);
typedef int32_t (*module_net_mdns_host_v1_t)(const char *hostname, uint32_t timeout_ms, uint8_t ipv4[4]);
typedef int32_t (*module_net_mdns_browse_v1_t)(const char *service, const char *protocol, uint32_t timeout_ms, module_net_service_v1_t *items, uint32_t capacity, uint32_t *count);
typedef int32_t (*module_net_mdns_register_v1_t)(uint32_t owner, const char *instance, const char *service, const char *protocol, uint16_t port, const module_mdns_txt_record_t *txt, size_t count, module_mdns_service_handle_t *handle);
typedef int32_t (*module_net_close_v1_t)(uint32_t owner, int32_t fd);

#define MODULE_PROC_NET_RESOLVE_V1 0x00200001u
#define MODULE_PROC_NET_OPEN_V1 0x00200002u
#define MODULE_PROC_NET_ACCEPT_V1 0x00200003u
#define MODULE_PROC_NET_CONNECT_TIMEOUT_V1 0x00200004u
#define MODULE_PROC_NET_NONBLOCKING_V1 0x00200005u
#define MODULE_PROC_NET_GETPEERNAME_V1 0x00200006u
#define MODULE_PROC_NET_GET_OPTION_V1 0x00200007u
#define MODULE_PROC_NET_LAST_ERRNO_V1 0x00200008u
#define MODULE_PROC_NET_PENDING_BYTES_V1 0x00200009u
#define MODULE_PROC_NET_KEEPALIVE_V1 0x0020000Au
#define MODULE_PROC_NET_JOIN_MULTICAST_V1 0x0020000Bu
#define MODULE_PROC_NET_LEAVE_MULTICAST_V1 0x0020000Cu
#define MODULE_PROC_NET_INTERFACE_INFO_V1 0x0020000Du
#define MODULE_PROC_NET_MDNS_HOST_V1 0x0020000Eu
#define MODULE_PROC_NET_MDNS_BROWSE_V1 0x0020000Fu
#define MODULE_PROC_NET_MDNS_REGISTER_V1 0x00200010u
#define MODULE_PROC_NET_CLOSE_V1 0x00200011u

#define MODULE_NET_NET_PROCS(X) \
    X(MODULE_PROC_NET_RESOLVE_V1, resolve, module_net_resolve_v1_t) \
    X(MODULE_PROC_NET_OPEN_V1, open, module_net_open_v1_t) \
    X(MODULE_PROC_NET_ACCEPT_V1, accept, module_net_accept_v1_t) \
    X(MODULE_PROC_NET_CONNECT_TIMEOUT_V1, connect_timeout, module_net_connect_timeout_v1_t) \
    X(MODULE_PROC_NET_NONBLOCKING_V1, nonblocking, module_net_nonblocking_v1_t) \
    X(MODULE_PROC_NET_GETPEERNAME_V1, getpeername, module_net_getpeername_v1_t) \
    X(MODULE_PROC_NET_GET_OPTION_V1, get_option, module_net_get_option_v1_t) \
    X(MODULE_PROC_NET_LAST_ERRNO_V1, last_errno, module_net_last_errno_v1_t) \
    X(MODULE_PROC_NET_PENDING_BYTES_V1, pending_bytes, module_net_pending_bytes_v1_t) \
    X(MODULE_PROC_NET_KEEPALIVE_V1, keepalive, module_net_keepalive_v1_t) \
    X(MODULE_PROC_NET_JOIN_MULTICAST_V1, join_multicast, module_net_join_multicast_v1_t) \
    X(MODULE_PROC_NET_LEAVE_MULTICAST_V1, leave_multicast, module_net_leave_multicast_v1_t) \
    X(MODULE_PROC_NET_INTERFACE_INFO_V1, interface_info, module_net_interface_info_v1_t) \
    X(MODULE_PROC_NET_MDNS_HOST_V1, mdns_host, module_net_mdns_host_v1_t) \
    X(MODULE_PROC_NET_MDNS_BROWSE_V1, mdns_browse, module_net_mdns_browse_v1_t) \
    X(MODULE_PROC_NET_MDNS_REGISTER_V1, mdns_register, module_net_mdns_register_v1_t) \
    X(MODULE_PROC_NET_CLOSE_V1, close, module_net_close_v1_t)
