#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* All calls are synchronous, copy input, and use the caller's module owner_token.
 * Status is a MODULE_* result. A poll of an empty queue returns MODULE_ERR_NOT_FOUND.
 * UUID strings are 4 hex digits, or a canonical 128-bit UUID. */
#define MODULE_PROC_BLE_ADV_START_V1         0x001B0001u
#define MODULE_PROC_BLE_ADV_STOP_V1          0x001B0002u
#define MODULE_PROC_BLE_GATTS_REGISTER_V1    0x001B0003u
#define MODULE_PROC_BLE_GATTS_UNREGISTER_V1  0x001B0004u
#define MODULE_PROC_BLE_GATTS_READ_V1        0x001B0005u
#define MODULE_PROC_BLE_GATTS_WRITE_V1       0x001B0006u
#define MODULE_PROC_BLE_GATTS_NOTIFY_V1      0x001B0007u
#define MODULE_PROC_BLE_PERIPHERAL_POLL_V1   0x001B0008u
#define MODULE_PROC_BLE_PERIPHERAL_DISCONNECT_V1 0x001B0009u
#define MODULE_PROC_BLE_ADV_UPDATE_V1        0x001B000Au

#define MODULE_BLE_GATTS_MAX_CHARS 6u
#define MODULE_BLE_GATTS_MAX_VALUE 256u
typedef struct {
    uint32_t interval_us;       /* 20,000..10,240,000 */
    uint32_t duration_ms;       /* 0 for continuous, maximum 655350 */
    uint8_t connectable;
    uint8_t adv_len, rsp_len, reserved;
    uint8_t adv_data[31], rsp_data[31];
} module_ble_adv_v1_t;

typedef struct {
    const char *uuid;
    const void *value;          /* initial value, NULL is allowed for zero length */
    uint16_t value_len;
    uint16_t flags;             /* READ=2, WRITE_NO_RESPONSE=4, WRITE=8, NOTIFY=16, INDICATE=32 */
} module_ble_gatts_char_v1_t;

enum {
    MODULE_BLE_PERIPH_ADV_DONE = 1, MODULE_BLE_PERIPH_CONNECTED,
    MODULE_BLE_PERIPH_DISCONNECTED, MODULE_BLE_PERIPH_WRITE,
    MODULE_BLE_PERIPH_SUBSCRIBE, MODULE_BLE_PERIPH_NOTIFY_TX,
    MODULE_BLE_PERIPH_MTU, MODULE_BLE_PERIPH_REPEAT_PAIRING, MODULE_BLE_PERIPH_SECURITY
};
/* CONNECTED, REPEAT_PAIRING and SECURITY include a uint32 little-endian link
 * in data[0..3], for peer_info / recover_pairing. The link expires on disconnect.
 * REPEAT_PAIRING.status is 0 when accepted; SECURITY.status is the SMP outcome. */
typedef struct {
    uint32_t dropped;           /* missed events since previous poll */
    int32_t status;             /* NimBLE reason/status */
    uint16_t conn_handle, value_handle, data_len;
    uint8_t kind, flags;        /* subscription bit0 notify, bit1 indicate */
    uint8_t data[MODULE_BLE_GATTS_MAX_VALUE];
} module_ble_peripheral_event_v1_t;

typedef int32_t (*module_ble_adv_start_v1_t)(uint32_t, const module_ble_adv_v1_t *);
typedef int32_t (*module_ble_adv_stop_v1_t)(uint32_t);
/* For each payload, NULL + zero preserves it; non-NULL + zero clears it.
 * Requires this owner's active set; interval, connectability and expiry stay unchanged. */
typedef int32_t (*module_ble_adv_update_v1_t)(uint32_t, const void *, uint8_t, const void *, uint8_t);
typedef int32_t (*module_ble_gatts_register_v1_t)(uint32_t, const char *, const module_ble_gatts_char_v1_t *, uint16_t, uint16_t *, uint16_t *);
typedef int32_t (*module_ble_gatts_unregister_v1_t)(uint32_t, uint16_t);
typedef int32_t (*module_ble_gatts_read_v1_t)(uint32_t, uint16_t, void *, uint16_t, uint16_t *);
typedef int32_t (*module_ble_gatts_write_v1_t)(uint32_t, uint16_t, const void *, uint16_t);
typedef int32_t (*module_ble_gatts_notify_v1_t)(uint32_t, uint16_t, uint16_t, uint8_t);
typedef int32_t (*module_ble_peripheral_poll_v1_t)(uint32_t, module_ble_peripheral_event_v1_t *);
typedef int32_t (*module_ble_peripheral_disconnect_v1_t)(uint32_t, uint16_t);

/* X(proc ID, firmware function in namespace ble_peripheral, public function type). */
#define MODULE_BLE_PERIPHERAL_PROCS(X) \
    X(MODULE_PROC_BLE_ADV_START_V1, adv_start, module_ble_adv_start_v1_t) \
    X(MODULE_PROC_BLE_ADV_STOP_V1, adv_stop, module_ble_adv_stop_v1_t) \
    X(MODULE_PROC_BLE_GATTS_REGISTER_V1, gatts_register, module_ble_gatts_register_v1_t) \
    X(MODULE_PROC_BLE_GATTS_UNREGISTER_V1, gatts_unregister, module_ble_gatts_unregister_v1_t) \
    X(MODULE_PROC_BLE_GATTS_READ_V1, gatts_read, module_ble_gatts_read_v1_t) \
    X(MODULE_PROC_BLE_GATTS_WRITE_V1, gatts_write, module_ble_gatts_write_v1_t) \
    X(MODULE_PROC_BLE_GATTS_NOTIFY_V1, gatts_notify, module_ble_gatts_notify_v1_t) \
    X(MODULE_PROC_BLE_PERIPHERAL_POLL_V1, peripheral_poll, module_ble_peripheral_poll_v1_t) \
    X(MODULE_PROC_BLE_PERIPHERAL_DISCONNECT_V1, disconnect, module_ble_peripheral_disconnect_v1_t) \
    X(MODULE_PROC_BLE_ADV_UPDATE_V1, adv_update, module_ble_adv_update_v1_t)

#ifdef __cplusplus
}
#endif
