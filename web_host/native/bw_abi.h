// Flat C23 cross-platform WebView ABI shared by macOS, Linux, and Windows shims.
// Additive extension adds optional protocol/IPC callbacks plus main-thread polling and reply APIs.
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t bw_handle;

enum {
    BW_EVENT_NONE = 0,
    BW_EVENT_RESIZE = 1,
    BW_EVENT_FOCUS = 2,
    BW_EVENT_CLOSE = 3,
    BW_EVENT_IPC_READY = 4,
    BW_EVENT_PROTOCOL_READY = 5
};

enum {
    BW_POLL_NONE = 0,
    BW_POLL_READY = 1,
    BW_POLL_TRUNCATED = 2,
    BW_POLL_INVALID = 3
};

enum {
    BW_OK = 0,
    BW_ERR_HOST_UNAVAILABLE = 1,
    BW_ERR_INVALID_HANDLE = 2,
    BW_ERR_INVALID_ORIGIN = 3,
    BW_ERR_PERMISSION_DENIED = 4,
    BW_ERR_PROTOCOL_REJECTED = 5,
    BW_ERR_INVALID_PAYLOAD = 6,
    BW_ERR_WINDOW_FAILED = 7,
    BW_ERR_EVAL_FAILED = 8,
    BW_ERR_NOT_IMPLEMENTED = 9,
    BW_ERR_STALE_REQUEST = 10
};

typedef struct bw_event {
    uint32_t kind;
    uint32_t flags;
    uint32_t width;
    uint32_t height;
    uint64_t window_id;
    uint64_t payload_len;
} bw_event;

typedef void (*bw_protocol_callback)(void *ctx, bw_handle win, uint64_t request_id, const uint8_t *url, uint64_t url_len);
typedef void (*bw_ipc_callback)(void *ctx, bw_handle win, uint64_t call_id, const uint8_t *origin, uint64_t origin_len, const uint8_t *body, uint64_t body_len);

uint32_t bw_abi_version(void);
bw_handle bw_window_create(uint32_t width, uint32_t height, uint32_t flags, const uint8_t *title, uint64_t title_len, const uint8_t *url, uint64_t url_len);
uint32_t bw_window_pump(bw_handle win);
uint32_t bw_window_poll_event(bw_handle win, bw_event *out);
int32_t bw_window_eval_js(bw_handle win, const uint8_t *script, uint64_t script_len);
int32_t bw_window_navigate(bw_handle win, const uint8_t *url, uint64_t url_len);
int32_t bw_window_set_title(bw_handle win, const uint8_t *title, uint64_t title_len);
uint64_t bw_window_native_view(bw_handle win);
void bw_window_destroy(bw_handle win);
int32_t bw_window_set_protocol_handler(bw_handle win, bw_protocol_callback cb, void *ctx);
int32_t bw_window_set_ipc_handler(bw_handle win, bw_ipc_callback cb, void *ctx);
uint32_t bw_window_poll_protocol_request(bw_handle win, uint64_t *out_req_id, uint8_t *url_buf, uint64_t url_cap, uint64_t *out_url_len);
int32_t bw_window_respond_protocol(bw_handle win, uint64_t req_id, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len);
uint32_t bw_window_poll_ipc(bw_handle win, uint64_t *out_call_id, uint8_t *origin_buf, uint64_t origin_cap, uint64_t *out_origin_len, uint8_t *body_buf, uint64_t body_cap, uint64_t *out_body_len);
int32_t bw_window_respond_ipc(bw_handle win, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len);

#ifdef __cplusplus
}
#endif
