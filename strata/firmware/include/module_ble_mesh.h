#pragma once
#include <stdint.h>

/* Optional host procedures. The first argument is the calling module's owner
 * token. Only background services may acquire a node or open commissioning.
 * Successful get/set returns a nonzero request id through the output pointer.
 * poll is nonblocking and returns MODULE_ERR_NOT_FOUND when the queue is empty.
 */
#define MODULE_PROC_MESH_START_V1 0x001C0001u
#define MODULE_PROC_MESH_JOIN_V1  0x001C0002u
#define MODULE_PROC_MESH_INFO_V1  0x001C0003u
#define MODULE_PROC_MESH_GET_V1   0x001C0004u
#define MODULE_PROC_MESH_SET_V1   0x001C0005u
#define MODULE_PROC_MESH_POLL_V1  0x001C0006u
#define MODULE_PROC_MESH_CLOSE_V1 0x001C0007u

enum { MODULE_MESH_STATUS = 1, MODULE_MESH_TIMEOUT, MODULE_MESH_ERROR };
typedef struct {
    uint16_t address;
    uint8_t started, provisioned, joining, have_oob;
    uint8_t reserved[2];
    uint32_t oob_number; /* Only the service that opened the window can read it. */
    uint8_t uuid[16];
} module_mesh_info_v1_t;
typedef struct {
    uint32_t id;
    int32_t code;
    uint16_t address;
    uint8_t kind, on, has_target, target, remaining, reserved;
} module_mesh_event_v1_t;

typedef int32_t (*module_mesh_start_fn_v1)(uint32_t owner);
typedef int32_t (*module_mesh_join_fn_v1)(uint32_t owner, uint16_t seconds);
typedef int32_t (*module_mesh_info_fn_v1)(uint32_t owner, module_mesh_info_v1_t *out);
typedef int32_t (*module_mesh_get_fn_v1)(uint32_t owner, uint16_t dst, uint16_t net_idx, uint16_t app_idx, uint32_t *id);
typedef int32_t (*module_mesh_set_fn_v1)(uint32_t owner, uint16_t dst, uint8_t on, uint16_t net_idx, uint16_t app_idx, uint32_t *id);
typedef int32_t (*module_mesh_poll_fn_v1)(uint32_t owner, module_mesh_event_v1_t *out);
typedef int32_t (*module_mesh_close_fn_v1)(uint32_t owner);

/* Stable optional procedure list used by the firmware and the module SDK. */
#define MODULE_BLE_MESH_PROCS(X) \
    X(MODULE_PROC_MESH_START_V1, start, module_mesh_start_fn_v1) \
    X(MODULE_PROC_MESH_JOIN_V1, join, module_mesh_join_fn_v1) \
    X(MODULE_PROC_MESH_INFO_V1, info, module_mesh_info_fn_v1) \
    X(MODULE_PROC_MESH_GET_V1, get, module_mesh_get_fn_v1) \
    X(MODULE_PROC_MESH_SET_V1, set, module_mesh_set_fn_v1) \
    X(MODULE_PROC_MESH_POLL_V1, poll, module_mesh_poll_fn_v1) \
    X(MODULE_PROC_MESH_CLOSE_V1, close, module_mesh_close_fn_v1)
