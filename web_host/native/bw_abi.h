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

#define BW_FEAT_WINDOW_V2      1u
#define BW_FEAT_DESKTOP_NATIVE 2u
#define BW_FEAT_WAKE           4u
#define BW_FEAT_FILE_DROP      8u
#define BW_EVENT_CLOSE_REQUESTED 6u
#define BW_EVENT_FILE_DROP       7u
#define BW_EVENT_THEME_CHANGED   8u
#define BW_EVENT_TRAY_CLICK      9u
#define BW_THEME_SYSTEM 0u
#define BW_THEME_LIGHT  1u
#define BW_THEME_DARK   2u
#define BW_DIALOG_INFO    0u
#define BW_DIALOG_WARNING 1u
#define BW_DIALOG_ERROR   2u

typedef struct bw_rect {
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
} bw_rect;

typedef struct bw_monitor_info {
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
    uint32_t scale_x100;
    uint32_t is_primary;
} bw_monitor_info;

uint32_t bw_abi_features(void);
int32_t bw_window_show(bw_handle win);
int32_t bw_window_hide(bw_handle win);
int32_t bw_window_focus(bw_handle win);
int32_t bw_window_minimize(bw_handle win);
int32_t bw_window_unminimize(bw_handle win);
int32_t bw_window_maximize(bw_handle win);
int32_t bw_window_unmaximize(bw_handle win);
int32_t bw_window_set_fullscreen(bw_handle win, uint32_t enabled);
int32_t bw_window_center(bw_handle win);
int32_t bw_window_set_size(bw_handle win, uint32_t width, uint32_t height);
int32_t bw_window_set_position(bw_handle win, int32_t x, int32_t y);
int32_t bw_window_set_min_size(bw_handle win, uint32_t width, uint32_t height);
int32_t bw_window_set_max_size(bw_handle win, uint32_t width, uint32_t height);
int32_t bw_window_set_resizable(bw_handle win, uint32_t enabled);
int32_t bw_window_set_decorations(bw_handle win, uint32_t enabled);
int32_t bw_window_set_always_on_top(bw_handle win, uint32_t enabled);
int32_t bw_window_set_skip_taskbar(bw_handle win, uint32_t enabled);
int32_t bw_window_set_shadow(bw_handle win, uint32_t enabled);
int32_t bw_window_set_theme(bw_handle win, uint32_t theme);
int32_t bw_window_start_dragging(bw_handle win);
int32_t bw_window_open_devtools(bw_handle win);
int32_t bw_window_get_rect(bw_handle win, bw_rect *out);
uint32_t bw_window_get_scale_x100(bw_handle win);
uint32_t bw_window_get_theme(bw_handle win);
uint32_t bw_window_monitor_count(bw_handle win);
int32_t bw_window_get_monitor(bw_handle win, uint32_t index, bw_monitor_info *out);
int32_t bw_window_set_close_intercept(bw_handle win, uint32_t enabled);
int32_t bw_window_wake(bw_handle win);
int32_t bw_dialog_open_file(bw_handle win, const uint8_t *title, uint64_t title_len, uint32_t multiple, uint32_t directory, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len);
int32_t bw_dialog_save_file(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *default_name, uint64_t default_name_len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len);
int32_t bw_dialog_message(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len, uint32_t kind);
int32_t bw_clipboard_read(uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len);
int32_t bw_clipboard_write(const uint8_t *text, uint64_t text_len);
int32_t bw_notify_send(const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len);
int32_t bw_tray_set(bw_handle win, const uint8_t *tooltip, uint64_t tooltip_len, const uint8_t *menu_json, uint64_t menu_json_len);

#ifdef __cplusplus
}
#endif
