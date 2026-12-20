#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Owner-scoped central links, one outstanding GATT request per link.
 * Connect takes a 1..60000 ms timeout and returns a generation, never an HCI handle.
 * IRQ 7 denotes connection, IRQ 8 denotes disconnection or an initiation failure.
 * Disconnect preserves the terminal event. Close abandons the link and suppresses
 * future events. During pending initiation its own result drains asynchronously.
 * Commands copy inputs; inspect the NimBLE status on completion. A write without
 * response returns after local submission, with no WRITE_DONE. RSSI and parameter
 * update submission also return synchronously. There is no implied peer ACK.
 * Poll requires out->size = sizeof(*out). It returns MODULE_ERR_NOT_FOUND for an
 * empty queue and MODULE_ERR_BAD_STATE for unknown/foreign links. Its optional
 * dropped output counts lost events since the previous poll. IRQ 27 reports
 * connection parameter updates. A terminal poll releases the link ID. */
typedef uint32_t module_ble_link_v1_t;
struct module_ble_event_t; /* defined in module_abi.h */

/* IRQ 7 and peripheral CONNECT/REPEAT_PAIRING/SECURITY carry a link ID in
 * data[0..3]. A compatibility session keeps its original event.session value. */
static inline module_ble_link_v1_t module_ble_event_link_v1(const uint8_t *data, uint16_t len) {
    if (!data || len != 4) return 0;
    return ((uint32_t)data[3] << 24) | ((uint32_t)data[2] << 16) | ((uint32_t)data[1] << 8) | data[0];
}

/* Printable Bluetooth byte order. Unknown address: type 0xff, empty string. */
typedef struct {
    uint8_t addr_type;
    char address[18];
    uint8_t reserved;
} module_ble_identity_v1_t;

typedef struct {
    module_ble_identity_v1_t identity, ota;
    uint8_t identity_known, has_bond; /* has_bond is valid when identity_known */
    uint8_t encrypted, authenticated, bonded, key_size; /* current connection */
    uint8_t reserved[2];
} module_ble_peer_info_v1_t;

#define MODULE_PROC_BLE_LINK_CONNECT_V1      0x001D0001u
#define MODULE_PROC_BLE_LINK_CLOSE_V1        0x001D0002u
#define MODULE_PROC_BLE_LINK_POLL_V1         0x001D0003u
#define MODULE_PROC_BLE_LINK_SERVICES_V1     0x001D0004u
#define MODULE_PROC_BLE_LINK_CHARS_V1        0x001D0005u
#define MODULE_PROC_BLE_LINK_DESCS_V1        0x001D0006u
#define MODULE_PROC_BLE_LINK_READ_V1         0x001D0007u
#define MODULE_PROC_BLE_LINK_WRITE_V1        0x001D0008u
#define MODULE_PROC_BLE_LINK_SUBSCRIBE_V1    0x001D0009u
#define MODULE_PROC_BLE_LINK_PAIR_V1         0x001D000Au

#define MODULE_PROC_BLE_LINK_DISCONNECT_V1   0x001D000Bu
#define MODULE_PROC_BLE_LINK_READ_LONG_V1    0x001D000Cu
#define MODULE_PROC_BLE_LINK_WRITE_LONG_V1   0x001D000Du
#define MODULE_PROC_BLE_LINK_MTU_V1          0x001D000Eu
#define MODULE_PROC_BLE_LINK_PARAMS_V1       0x001D000Fu
#define MODULE_PROC_BLE_LINK_RSSI_V1         0x001D0010u
#define MODULE_PROC_BLE_GET_LOCAL_IDENTITY_V1 0x001D0011u
#define MODULE_PROC_BLE_LINK_PEER_INFO_V1     0x001D0012u
#define MODULE_PROC_BLE_LINK_RECOVER_PAIRING_V1 0x001D0013u

typedef int32_t (*module_ble_get_local_identity_v1_t)(uint32_t owner, module_ble_identity_v1_t *out);
typedef int32_t (*module_ble_link_peer_info_v1_t)(uint32_t owner, module_ble_link_v1_t link,
                                                 module_ble_peer_info_v1_t *out);

typedef int32_t (*module_ble_link_connect_v1_t)(uint32_t owner, uint8_t addr_type, const char *peer,
                                               uint32_t timeout_ms, module_ble_link_v1_t *out);
typedef int32_t (*module_ble_link_simple_v1_t)(uint32_t owner, module_ble_link_v1_t link);
typedef int32_t (*module_ble_link_poll_v1_t)(uint32_t owner, module_ble_link_v1_t link, struct module_ble_event_t *out, uint32_t *dropped);
typedef int32_t (*module_ble_link_range_v1_t)(uint32_t owner, module_ble_link_v1_t link, uint16_t start, uint16_t end);
typedef int32_t (*module_ble_link_services_v1_t)(uint32_t, module_ble_link_v1_t, const char *uuid);
typedef int32_t (*module_ble_link_chars_v1_t)(uint32_t, module_ble_link_v1_t, uint16_t, uint16_t, const char *uuid);
typedef int32_t (*module_ble_link_write_long_v1_t)(uint32_t, module_ble_link_v1_t, uint16_t, const void *, uint16_t);
typedef int32_t (*module_ble_link_params_v1_t)(uint32_t, module_ble_link_v1_t, uint16_t, uint16_t, uint16_t, uint16_t);
typedef int32_t (*module_ble_link_rssi_v1_t)(uint32_t, module_ble_link_v1_t, int16_t *);
typedef int32_t (*module_ble_link_read_v1_t)(uint32_t owner, module_ble_link_v1_t link, uint16_t handle);
typedef int32_t (*module_ble_link_write_v1_t)(uint32_t owner, module_ble_link_v1_t link, uint16_t handle,
                                             const void *bytes, uint16_t len, uint8_t with_response);
/* CCCD handle from descriptor discovery; bits 0=off, 1=notify, 2=indicate, 3=both. */
typedef int32_t (*module_ble_link_subscribe_v1_t)(uint32_t owner, module_ble_link_v1_t link, uint16_t cccd, uint8_t bits);

#define MODULE_BLE_LINK_PROCS(X) \
    X(MODULE_PROC_BLE_LINK_CONNECT_V1, connect, module_ble_link_connect_v1_t) \
    X(MODULE_PROC_BLE_LINK_CLOSE_V1, close, module_ble_link_simple_v1_t) \
    X(MODULE_PROC_BLE_LINK_POLL_V1, poll, module_ble_link_poll_v1_t) \
    X(MODULE_PROC_BLE_LINK_SERVICES_V1, services, module_ble_link_services_v1_t) \
    X(MODULE_PROC_BLE_LINK_CHARS_V1, characteristics, module_ble_link_chars_v1_t) \
    X(MODULE_PROC_BLE_LINK_DESCS_V1, descriptors, module_ble_link_range_v1_t) \
    X(MODULE_PROC_BLE_LINK_READ_V1, read, module_ble_link_read_v1_t) \
    X(MODULE_PROC_BLE_LINK_WRITE_V1, write, module_ble_link_write_v1_t) \
    X(MODULE_PROC_BLE_LINK_SUBSCRIBE_V1, subscribe, module_ble_link_subscribe_v1_t) \
    X(MODULE_PROC_BLE_LINK_PAIR_V1, pair, module_ble_link_simple_v1_t) \
    X(MODULE_PROC_BLE_LINK_DISCONNECT_V1, disconnect, module_ble_link_simple_v1_t) \
    X(MODULE_PROC_BLE_LINK_READ_LONG_V1, read_long, module_ble_link_range_v1_t) \
    X(MODULE_PROC_BLE_LINK_WRITE_LONG_V1, write_long, module_ble_link_write_long_v1_t) \
    X(MODULE_PROC_BLE_LINK_MTU_V1, exchange_mtu, module_ble_link_simple_v1_t) \
    X(MODULE_PROC_BLE_LINK_PARAMS_V1, params, module_ble_link_params_v1_t) \
    X(MODULE_PROC_BLE_LINK_RSSI_V1, rssi, module_ble_link_rssi_v1_t) \
    X(MODULE_PROC_BLE_GET_LOCAL_IDENTITY_V1, get_local_identity, module_ble_get_local_identity_v1_t) \
    X(MODULE_PROC_BLE_LINK_PEER_INFO_V1, peer_info, module_ble_link_peer_info_v1_t) \
    X(MODULE_PROC_BLE_LINK_RECOVER_PAIRING_V1, recover_pairing, module_ble_link_simple_v1_t)

#ifdef __cplusplus
}
#endif
