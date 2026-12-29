// Pure C23 Win32 and WebView2 COM implementation of the flat bw_abi.h contract.
// Non-Windows hosts compile the portable fallback in the #else branch below.

#include "bw_abi.h"

#ifndef BW_FEAT_WINDOW_V2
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
#endif

#include <stddef.h>

#ifdef _WIN32

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <objbase.h>
#include <WebView2.h>
#include <shellapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define BW_EVENT_RING_CAP 64u
#define BW_MAX_PROTOCOL_TASKS 64u
#define BW_MAX_IPC_CALLS 64u
#define BW_MAX_PUMP_EVENTS 256u
#define BW_WINDOW_MAGIC 0x42573155u
#define BW_MAX_URL_BYTES 65536u
#define BW_MAX_TITLE_BYTES 65536u
#define BW_MAX_SCRIPT_BYTES 4194304u
#define BW_MAX_MIME_BYTES 512u
#define BW_MAX_CSP_BYTES 8192u
#define BW_MAX_BODY_BYTES 33554432u
#define BW_MAX_ORIGIN_BYTES 1024u
#define BW_DIALOG_PATH_CHARS 32768u
#define BW_TRAY_CALLBACK_MSG (WM_APP + 2u)

typedef struct BwEventRing {
    bw_event slots[BW_EVENT_RING_CAP];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} BwEventRing;

typedef struct BwPendingRequest {
    int in_use;
    int delivered;
    uint64_t id;
    uint8_t *url;
    uint64_t url_len;
    ICoreWebView2WebResourceRequestedEventArgs *args;
} BwPendingRequest;

typedef struct BwPendingIpc {
    int in_use;
    int delivered;
    uint64_t call_id;
    uint64_t js_seq;
    uint8_t js_nonce[49];
    uint64_t js_nonce_len;
    uint8_t *origin;
    uint64_t origin_len;
    uint8_t *body;
    uint64_t body_len;
} BwPendingIpc;

typedef struct BwWindow {
    uint32_t magic;
    int closing;
    int com_initialized;
    LONG refs;
    uint32_t flags;
    uint64_t window_id;
    uint64_t next_request_id;
    uint64_t next_call_id;
    HWND hwnd;
    ICoreWebView2Environment *env;
    ICoreWebView2Controller *controller;
    ICoreWebView2 *webview;
    EventRegistrationToken res_token;
    EventRegistrationToken msg_token;
    int has_res_token;
    int has_msg_token;
    BwEventRing events;
    BwPendingRequest requests[BW_MAX_PROTOCOL_TASKS];
    BwPendingIpc ipcs[BW_MAX_IPC_CALLS];
    wchar_t *pending_url;
    bw_protocol_callback protocol_cb;
    void *protocol_ctx;
    bw_ipc_callback ipc_cb;
    void *ipc_ctx;
    int close_intercept;
    int theme;
    int is_fullscreen;
    DWORD saved_style;
    DWORD saved_ex_style;
    WINDOWPLACEMENT saved_placement;
    int has_saved_placement;
    uint32_t min_width;
    uint32_t min_height;
    uint32_t max_width;
    uint32_t max_height;
    NOTIFYICONDATAW tray_nid;
    int tray_active;
} BwWindow;

static uint64_t bw_window_id_counter = 0u;

static void bw_attach_webview(BwWindow *win, ICoreWebView2Controller *controller);
static ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *bw_controller_handler_create(BwWindow *win);

static void bw_window_retain(BwWindow *win) {
    if (win != NULL) {
        InterlockedIncrement(&win->refs);
    }
}

static void bw_window_release_ref(BwWindow *win) {
    if (win == NULL) {
        return;
    }
    if (InterlockedDecrement(&win->refs) == 0) {
        free(win);
    }
}

static BwWindow *bw_handle_resolve(bw_handle handle) {
    if (handle == 0u) {
        return NULL;
    }
    BwWindow *win = (BwWindow *)(uintptr_t)handle;
    if (win->magic != BW_WINDOW_MAGIC) {
        return NULL;
    }
    return win;
}

static BwWindow *bw_handle_to_window(bw_handle handle) {
    BwWindow *win = bw_handle_resolve(handle);
    if (win == NULL || win->closing != 0) {
        return NULL;
    }
    return win;
}

static void bw_push_event(BwWindow *win, uint32_t kind, uint32_t flags, uint32_t width, uint32_t height, uint64_t payload_len) {
    if (win == NULL || win->closing != 0) {
        return;
    }
    BwEventRing *ring = &win->events;
    if (ring->count == BW_EVENT_RING_CAP) {
        ring->tail = (ring->tail + 1u) % BW_EVENT_RING_CAP;
        ring->count--;
    }
    bw_event *ev = &ring->slots[ring->head];
    ev->kind = kind;
    ev->flags = flags;
    ev->width = width;
    ev->height = height;
    ev->window_id = win->window_id;
    ev->payload_len = payload_len;
    ring->head = (ring->head + 1u) % BW_EVENT_RING_CAP;
    ring->count++;
}

static uint8_t bw_lower_ascii(uint8_t c) {
    if (c >= (uint8_t)'A' && c <= (uint8_t)'Z') {
        return (uint8_t)(c + ((uint8_t)'a' - (uint8_t)'A'));
    }
    return c;
}

static int bw_ascii_eq_ci_range(const uint8_t *data, uint64_t len, const char *lit, size_t lit_len) {
    if (data == NULL || lit == NULL || len != (uint64_t)lit_len) {
        return 0;
    }
    for (size_t i = 0u; i < lit_len; i++) {
        if (bw_lower_ascii(data[i]) != bw_lower_ascii((uint8_t)lit[i])) {
            return 0;
        }
    }
    return 1;
}

static int bw_ascii_starts_with_ci(const uint8_t *data, uint64_t len, const char *prefix) {
    if (data == NULL || prefix == NULL) {
        return 0;
    }
    size_t plen = strlen(prefix);
    if (len < (uint64_t)plen) {
        return 0;
    }
    for (size_t i = 0u; i < plen; i++) {
        if (bw_lower_ascii(data[i]) != bw_lower_ascii((uint8_t)prefix[i])) {
            return 0;
        }
    }
    return 1;
}

static int bw_ascii_ends_with_ci(const uint8_t *data, uint64_t len, const char *suffix) {
    if (data == NULL || suffix == NULL) {
        return 0;
    }
    size_t slen = strlen(suffix);
    if (len < (uint64_t)slen) {
        return 0;
    }
    uint64_t offset = len - (uint64_t)slen;
    for (size_t i = 0u; i < slen; i++) {
        if (bw_lower_ascii(data[offset + (uint64_t)i]) != bw_lower_ascii((uint8_t)suffix[i])) {
            return 0;
        }
    }
    return 1;
}

static int bw_host_is_local(const uint8_t *host, uint64_t len) {
    if (bw_ascii_eq_ci_range(host, len, "localhost", 9u) != 0) {
        return 1;
    }
    if (bw_ascii_eq_ci_range(host, len, "127.0.0.1", 9u) != 0) {
        return 1;
    }
    if (bw_ascii_eq_ci_range(host, len, "::1", 3u) != 0) {
        return 1;
    }
    if (bw_ascii_eq_ci_range(host, len, "[::1]", 5u) != 0) {
        return 1;
    }
    if (len > 10u && bw_ascii_ends_with_ci(host, len, ".localhost") != 0) {
        return 1;
    }
    return 0;
}

static int bw_utf8_to_wide_alloc(const uint8_t *src, uint64_t len, wchar_t **out, int *out_len) {
    if (out == NULL) {
        return 0;
    }
    *out = NULL;
    if (src == NULL && len > 0u) {
        return 0;
    }
    if (len > 16u * 1024u * 1024u) {
        return 0;
    }
    for (uint64_t i = 0u; i < len; i++) {
        if (src[i] == 0u) {
            return 0;
        }
    }
    int n = 0;
    if (len > 0u) {
        n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)src, (int)len, NULL, 0);
        if (n <= 0) {
            return 0;
        }
    }
    wchar_t *buf = (wchar_t *)calloc((size_t)n + 1u, sizeof(wchar_t));
    if (buf == NULL) {
        return 0;
    }
    if (n > 0) {
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)src, (int)len, buf, n) != n) {
            free(buf);
            return 0;
        }
    }
    buf[n] = L'\0';
    *out = buf;
    if (out_len != NULL) {
        *out_len = n;
    }
    return 1;
}

static int bw_wide_to_utf8_alloc(const wchar_t *src, uint8_t **out, uint64_t *out_len) {
    if (src == NULL || out == NULL || out_len == NULL) {
        return 0;
    }
    *out = NULL;
    *out_len = 0u;
    int wlen = (int)wcslen(src);
    if (wlen <= 0) {
        uint8_t *empty = (uint8_t *)malloc(1u);
        if (empty == NULL) {
            return 0;
        }
        empty[0] = 0u;
        *out = empty;
        *out_len = 0u;
        return 1;
    }
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, wlen, NULL, 0, NULL, NULL);
    if (n <= 0) {
        return 0;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)n + 1u);
    if (buf == NULL) {
        return 0;
    }
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, src, wlen, (char *)buf, n, NULL, NULL) != n) {
        free(buf);
        return 0;
    }
    buf[n] = 0u;
    *out = buf;
    *out_len = (uint64_t)n;
    return 1;
}

static int bw_check_text_utf8(const uint8_t *data, uint64_t len) {
    if (len == 0u) {
        return 1;
    }
    if (data == NULL || len > 0x7FFFFFFFu) {
        return 0;
    }
    for (uint64_t i = 0u; i < len; i++) {
        uint8_t c = data[i];
        if (c == 0u || c < 0x20u || c == 0x7Fu) {
            return 0;
        }
    }
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, (int)len, NULL, 0) > 0 ? 1 : 0;
}

static int bw_origin_from_url_bytes(const uint8_t *url, uint64_t url_len, uint8_t **out, uint64_t *out_len) {
    if (out == NULL || out_len == NULL) {
        return 0;
    }
    *out = NULL;
    *out_len = 0u;
    if (url == NULL || url_len == 0u || url_len > BW_MAX_URL_BYTES) {
        return 0;
    }
    for (uint64_t i = 0u; i < url_len; i++) {
        uint8_t c = url[i];
        if (c == 0u || c < 0x20u || c == 0x7Fu) {
            return 0;
        }
    }
    uint64_t scheme_len = 0u;
    while (scheme_len < url_len && scheme_len < 16u) {
        uint8_t c = url[scheme_len];
        if (c == (uint8_t)':') {
            break;
        }
        if (!((c >= (uint8_t)'A' && c <= (uint8_t)'Z') || (c >= (uint8_t)'a' && c <= (uint8_t)'z'))) {
            return 0;
        }
        scheme_len++;
    }
    if (scheme_len == 0u || scheme_len >= 16u || scheme_len + 3u > url_len) {
        return 0;
    }
    if (url[scheme_len] != (uint8_t)':' || url[scheme_len + 1u] != (uint8_t)'/' || url[scheme_len + 2u] != (uint8_t)'/') {
        return 0;
    }
    int is_bloody = bw_ascii_eq_ci_range(url, scheme_len, "bloody", 6u);
    int is_https = bw_ascii_eq_ci_range(url, scheme_len, "https", 5u);
    int is_http = bw_ascii_eq_ci_range(url, scheme_len, "http", 4u);
    if (is_bloody == 0 && is_https == 0 && is_http == 0) {
        return 0;
    }
    uint64_t auth_start = scheme_len + 3u;
    if (auth_start >= url_len) {
        return 0;
    }
    uint64_t auth_end = auth_start;
    while (auth_end < url_len) {
        uint8_t c = url[auth_end];
        if (c == (uint8_t)'/' || c == (uint8_t)'?' || c == (uint8_t)'#') {
            break;
        }
        auth_end++;
    }
    if (auth_end == auth_start) {
        return 0;
    }
    for (uint64_t i = auth_start; i < auth_end; i++) {
        if (url[i] == (uint8_t)'@') {
            return 0;
        }
    }
    uint64_t host_start = auth_start;
    uint64_t host_end = auth_end;
    uint64_t port_start = 0u;
    uint64_t port_end = 0u;
    int has_port = 0;
    if (url[host_start] == (uint8_t)'[') {
        uint64_t close = host_start;
        while (close < auth_end && url[close] != (uint8_t)']') {
            close++;
        }
        if (close >= auth_end) {
            return 0;
        }
        host_end = close + 1u;
        if (host_end < auth_end) {
            if (url[host_end] != (uint8_t)':') {
                return 0;
            }
            has_port = 1;
            port_start = host_end + 1u;
            port_end = auth_end;
            if (port_start >= port_end) {
                return 0;
            }
        }
    } else {
        uint64_t colon = 0u;
        int found = 0;
        for (uint64_t i = host_start; i < auth_end; i++) {
            if (url[i] == (uint8_t)':') {
                if (found != 0) {
                    return 0;
                }
                colon = i;
                found = 1;
            }
        }
        if (found != 0) {
            host_end = colon;
            port_start = colon + 1u;
            port_end = auth_end;
            has_port = 1;
            if (port_start >= port_end) {
                return 0;
            }
        }
    }
    if (host_end <= host_start) {
        return 0;
    }
    if (has_port != 0) {
        if (port_end - port_start > 5u) {
            return 0;
        }
        unsigned long port = 0u;
        for (uint64_t i = port_start; i < port_end; i++) {
            uint8_t c = url[i];
            if (c < (uint8_t)'0' || c > (uint8_t)'9') {
                return 0;
            }
            port = port * 10u + (unsigned long)(c - (uint8_t)'0');
            if (port > 65535u) {
                return 0;
            }
        }
        if (is_bloody != 0) {
            return 0;
        }
        if (is_http != 0 && port == 80u) {
            has_port = 0;
        }
        if (is_https != 0 && port == 443u) {
            has_port = 0;
        }
    }
    if (is_bloody != 0) {
        if (bw_ascii_eq_ci_range(url + host_start, host_end - host_start, "localhost", 9u) == 0) {
            return 0;
        }
    } else {
        if (bw_host_is_local(url + host_start, host_end - host_start) == 0) {
            return 0;
        }
    }
    const char *scheme_name = is_bloody != 0 ? "bloody" : (is_https != 0 ? "https" : "http");
    uint64_t scheme_out_len = (uint64_t)strlen(scheme_name);
    uint64_t host_len = host_end - host_start;
    uint64_t cap = scheme_out_len + 3u + host_len + (has_port != 0 ? (port_end - port_start) + 1u : 0u) + 1u;
    uint8_t *buf = (uint8_t *)malloc((size_t)cap);
    if (buf == NULL) {
        return 0;
    }
    uint64_t pos = 0u;
    memcpy(buf + pos, scheme_name, (size_t)scheme_out_len);
    pos += scheme_out_len;
    buf[pos++] = (uint8_t)':';
    buf[pos++] = (uint8_t)'/';
    buf[pos++] = (uint8_t)'/';
    for (uint64_t i = host_start; i < host_end; i++) {
        buf[pos++] = bw_lower_ascii(url[i]);
    }
    if (has_port != 0) {
        buf[pos++] = (uint8_t)':';
        for (uint64_t i = port_start; i < port_end; i++) {
            buf[pos++] = url[i];
        }
    }
    buf[pos] = 0u;
    *out = buf;
    *out_len = pos;
    return 1;
}

static int bw_is_nonce_char(uint8_t c) {
    if (c >= (uint8_t)'A' && c <= (uint8_t)'Z') {
        return 1;
    }
    if (c >= (uint8_t)'a' && c <= (uint8_t)'z') {
        return 1;
    }
    if (c >= (uint8_t)'0' && c <= (uint8_t)'9') {
        return 1;
    }
    return 0;
}

static int bw_parse_ipc_envelope(const uint8_t *body, uint64_t body_len, uint8_t *out_nonce, uint64_t *out_nonce_len, uint64_t *out_seq, uint64_t *out_payload_offset) {
    if (out_nonce == NULL || out_nonce_len == NULL || out_seq == NULL || out_payload_offset == NULL) {
        return 0;
    }
    *out_nonce_len = 0u;
    *out_seq = 0u;
    *out_payload_offset = 0u;
    if (body == NULL || body_len < 10u) {
        return 0;
    }
    static const uint8_t prefix[] = "BWSEQ:";
    size_t plen = sizeof(prefix) - 1u;
    if (memcmp(body, prefix, plen) != 0) {
        return 0;
    }
    uint64_t i = (uint64_t)plen;
    uint64_t nonce_start = i;
    while (i < body_len && (i - nonce_start) < 48u && bw_is_nonce_char(body[i]) != 0) {
        i++;
    }
    uint64_t nonce_len = i - nonce_start;
    if (nonce_len == 0u || nonce_len > 48u) {
        return 0;
    }
    if (i >= body_len || body[i] != (uint8_t)':') {
        return 0;
    }
    i++;
    uint64_t seq = 0u;
    uint64_t digits = 0u;
    while (i < body_len && body[i] >= (uint8_t)'0' && body[i] <= (uint8_t)'9') {
        uint64_t d = (uint64_t)(body[i] - (uint8_t)'0');
        if (seq > (UINT64_MAX - d) / 10u) {
            return 0;
        }
        seq = seq * 10u + d;
        digits++;
        if (digits > 20u) {
            return 0;
        }
        i++;
    }
    if (digits == 0u || i >= body_len || body[i] != (uint8_t)':') {
        return 0;
    }
    if (seq == 0u) {
        return 0;
    }
    i++;
    memcpy(out_nonce, body + nonce_start, (size_t)nonce_len);
    out_nonce[nonce_len] = 0u;
    *out_nonce_len = nonce_len;
    *out_seq = seq;
    *out_payload_offset = i;
    return 1;
}

static int bw_map_url_wide(const uint8_t *url, uint64_t url_len, wchar_t **out) {
    if (out == NULL) {
        return 0;
    }
    *out = NULL;
    if (url == NULL || url_len == 0u || url_len > BW_MAX_URL_BYTES) {
        return 0;
    }
    for (uint64_t i = 0u; i < url_len; i++) {
        uint8_t c = url[i];
        if (c == 0u || c < 0x20u || c == 0x7Fu) {
            return 0;
        }
    }
    if (bw_ascii_eq_ci_range(url, url_len, "about:blank", 11u) != 0) {
        return bw_utf8_to_wide_alloc(url, url_len, out, NULL);
    }
    static const char bloody_prefix[] = "bloody://localhost";
    size_t bplen = sizeof(bloody_prefix) - 1u;
    if (bw_ascii_starts_with_ci(url, url_len, bloody_prefix) != 0) {
        if (url_len > (uint64_t)bplen) {
            uint8_t next = url[bplen];
            if (next != (uint8_t)'/' && next != (uint8_t)'?' && next != (uint8_t)'#') {
                return 0;
            }
        }
        static const char mapped[] = "https://bloody.localhost";
        size_t mlen = sizeof(mapped) - 1u;
        uint64_t suffix_len = url_len - (uint64_t)bplen;
        uint64_t total = (uint64_t)mlen + (suffix_len > 0u ? suffix_len : 1u);
        uint8_t *buf = (uint8_t *)malloc((size_t)total);
        if (buf == NULL) {
            return 0;
        }
        memcpy(buf, mapped, mlen);
        if (suffix_len > 0u) {
            memcpy(buf + mlen, url + bplen, (size_t)suffix_len);
        } else {
            buf[mlen] = (uint8_t)'/';
        }
        int ok = bw_utf8_to_wide_alloc(buf, total, out, NULL);
        free(buf);
        return ok;
    }
    if (bw_ascii_starts_with_ci(url, url_len, "https://") != 0 || bw_ascii_starts_with_ci(url, url_len, "http://") != 0) {
        uint8_t *origin = NULL;
        uint64_t origin_len = 0u;
        if (bw_origin_from_url_bytes(url, url_len, &origin, &origin_len) == 0) {
            return 0;
        }
        free(origin);
        return bw_utf8_to_wide_alloc(url, url_len, out, NULL);
    }
    return 0;
}

static int bw_virtual_to_bloody(const uint8_t *uri, uint64_t uri_len, uint8_t **out, uint64_t *out_len) {
    if (out == NULL || out_len == NULL) {
        return 0;
    }
    *out = NULL;
    *out_len = 0u;
    static const char virt[] = "https://bloody.localhost";
    size_t vlen = sizeof(virt) - 1u;
    if (uri == NULL || uri_len < (uint64_t)vlen) {
        return 0;
    }
    if (bw_ascii_starts_with_ci(uri, uri_len, virt) == 0) {
        return 0;
    }
    if (uri_len > (uint64_t)vlen) {
        uint8_t next = uri[vlen];
        if (next != (uint8_t)'/' && next != (uint8_t)'?' && next != (uint8_t)'#') {
            return 0;
        }
    }
    static const char bloody[] = "bloody://localhost";
    size_t blen = sizeof(bloody) - 1u;
    uint64_t suffix_len = uri_len - (uint64_t)vlen;
    uint64_t total = (uint64_t)blen + (suffix_len > 0u ? suffix_len : 1u);
    uint8_t *buf = (uint8_t *)malloc((size_t)total);
    if (buf == NULL) {
        return 0;
    }
    memcpy(buf, bloody, blen);
    if (suffix_len > 0u) {
        memcpy(buf + blen, uri + vlen, (size_t)suffix_len);
    } else {
        buf[blen] = (uint8_t)'/';
    }
    *out = buf;
    *out_len = total;
    return 1;
}

static IStream *bw_make_stream(const uint8_t *body, uint64_t body_len) {
    if (body_len > 0u && body == NULL) {
        return NULL;
    }
    if (body_len > 0xFFFFFFFFu) {
        return NULL;
    }
    if (body_len == 0u) {
        IStream *empty = NULL;
        if (FAILED(CreateStreamOnHGlobal(NULL, TRUE, &empty))) {
            return NULL;
        }
        return empty;
    }
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)body_len);
    if (block == NULL) {
        return NULL;
    }
    void *locked = GlobalLock(block);
    if (locked == NULL) {
        GlobalFree(block);
        return NULL;
    }
    memcpy(locked, body, (size_t)body_len);
    GlobalUnlock(block);
    IStream *stream = NULL;
    if (FAILED(CreateStreamOnHGlobal(block, TRUE, &stream))) {
        GlobalFree(block);
        return NULL;
    }
    return stream;
}

static void bw_respond_resource(BwWindow *win, ICoreWebView2WebResourceRequestedEventArgs *args, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len) {
    if (win == NULL || win->env == NULL || args == NULL) {
        return;
    }
    if (status == 0u) {
        status = 200u;
    }
    if (status < 100u || status > 599u) {
        status = 500u;
    }
    wchar_t *mime_w = NULL;
    if (mime_len > 0u && mime != NULL) {
        if (bw_utf8_to_wide_alloc(mime, mime_len, &mime_w, NULL) == 0) {
            mime_w = NULL;
        }
    }
    if (mime_w == NULL) {
        static const uint8_t default_mime[] = "application/octet-stream";
        if (bw_utf8_to_wide_alloc(default_mime, sizeof(default_mime) - 1u, &mime_w, NULL) == 0) {
            return;
        }
    }
    wchar_t *csp_w = NULL;
    if (csp_len > 0u && csp != NULL) {
        if (bw_utf8_to_wide_alloc(csp, csp_len, &csp_w, NULL) == 0) {
            csp_w = NULL;
        }
    }
    size_t cap = wcslen(mime_w) + (csp_w != NULL ? wcslen(csp_w) : 0u) + 512u;
    wchar_t *headers = (wchar_t *)calloc(cap, sizeof(wchar_t));
    if (headers == NULL) {
        free(mime_w);
        free(csp_w);
        return;
    }
    int wrote = 0;
    if (csp_w != NULL) {
        wrote = swprintf(headers, cap, L"Content-Type: %ls\r\nContent-Length: %llu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nContent-Security-Policy: %ls\r\n", mime_w, (unsigned long long)body_len, csp_w);
    } else {
        wrote = swprintf(headers, cap, L"Content-Type: %ls\r\nContent-Length: %llu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n", mime_w, (unsigned long long)body_len);
    }
    free(mime_w);
    free(csp_w);
    if (wrote < 0) {
        free(headers);
        return;
    }
    IStream *stream = bw_make_stream(body, body_len);
    if (stream == NULL) {
        free(headers);
        return;
    }
    const wchar_t *reason = L"OK";
    if (status == 400u) {
        reason = L"Bad Request";
    } else if (status == 403u) {
        reason = L"Forbidden";
    } else if (status == 404u) {
        reason = L"Not Found";
    } else if (status == 500u) {
        reason = L"Internal Server Error";
    } else if (status == 503u) {
        reason = L"Service Unavailable";
    } else if (status >= 400u) {
        reason = L"Error";
    }
    ICoreWebView2WebResourceResponse *response = NULL;
    HRESULT hr = ICoreWebView2Environment_CreateWebResourceResponse(win->env, stream, (int)status, reason, headers, &response);
    if (SUCCEEDED(hr) && response != NULL) {
        ICoreWebView2WebResourceRequestedEventArgs_put_Response(args, response);
        ICoreWebView2WebResourceResponse_Release(response);
    }
    stream->lpVtbl->Release(stream);
    free(headers);
}

static void bw_append_json_escaped(uint8_t *buf, uint64_t *pos, const uint8_t *data, uint64_t len) {
    static const uint8_t hex[] = "0123456789abcdef";
    uint64_t p = *pos;
    for (uint64_t i = 0u; i < len; i++) {
        uint8_t c = data[i];
        if (c == (uint8_t)'"') {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'"';
        } else if (c == (uint8_t)'\\') {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'\\';
        } else if (c == 0x08u) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'b';
        } else if (c == 0x0Cu) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'f';
        } else if (c == 0x0Au) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'n';
        } else if (c == 0x0Du) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'r';
        } else if (c == 0x09u) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'t';
        } else if (c < 0x20u) {
            buf[p++] = (uint8_t)'\\';
            buf[p++] = (uint8_t)'u';
            buf[p++] = (uint8_t)'0';
            buf[p++] = (uint8_t)'0';
            buf[p++] = hex[(c >> 4) & 15u];
            buf[p++] = hex[c & 15u];
        } else {
            buf[p++] = c;
        }
    }
    *pos = p;
}

static wchar_t *bw_build_reply_json(const uint8_t *nonce, uint64_t nonce_len, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    if ((body == NULL && body_len > 0u) || (nonce == NULL && nonce_len > 0u)) {
        return NULL;
    }
    if (body_len > BW_MAX_BODY_BYTES || nonce_len > 48u) {
        return NULL;
    }
    uint64_t cap = (body_len + nonce_len) * 6u + 192u;
    uint8_t *buf = (uint8_t *)malloc((size_t)cap);
    if (buf == NULL) {
        return NULL;
    }
    uint64_t pos = 0u;
    static const char prefix[] = "{\"__bloodyReply\":true,\"nonce\":\"";
    size_t plen = sizeof(prefix) - 1u;
    memcpy(buf + pos, prefix, plen);
    pos += (uint64_t)plen;
    bw_append_json_escaped(buf, &pos, nonce, nonce_len);
    static const char mid_nonce[] = "\",\"callId\":";
    size_t mnlen = sizeof(mid_nonce) - 1u;
    memcpy(buf + pos, mid_nonce, mnlen);
    pos += (uint64_t)mnlen;
    char num[32];
    int n = snprintf(num, sizeof(num), "%llu", (unsigned long long)call_id);
    if (n <= 0 || (size_t)n >= sizeof(num)) {
        free(buf);
        return NULL;
    }
    memcpy(buf + pos, num, (size_t)n);
    pos += (uint64_t)n;
    static const char mid_ok[] = ",\"ok\":true,\"body\":\"";
    static const char mid_err[] = ",\"ok\":false,\"body\":\"";
    const char *mid = ok != 0u ? mid_ok : mid_err;
    size_t mlen = strlen(mid);
    memcpy(buf + pos, mid, mlen);
    pos += (uint64_t)mlen;
    bw_append_json_escaped(buf, &pos, body, body_len);
    buf[pos++] = (uint8_t)'"';
    buf[pos++] = (uint8_t)'}';
    buf[pos] = 0u;
    wchar_t *wide = NULL;
    if (bw_utf8_to_wide_alloc(buf, pos, &wide, NULL) == 0) {
        free(buf);
        return NULL;
    }
    free(buf);
    return wide;
}

static void bw_clear_request(BwPendingRequest *slot) {
    if (slot == NULL) {
        return;
    }
    if (slot->args != NULL) {
        ICoreWebView2WebResourceRequestedEventArgs_Release(slot->args);
        slot->args = NULL;
    }
    free(slot->url);
    slot->url = NULL;
    slot->url_len = 0u;
    slot->id = 0u;
    slot->in_use = 0;
    slot->delivered = 0;
}

static void bw_clear_ipc(BwPendingIpc *slot) {
    if (slot == NULL) {
        return;
    }
    free(slot->origin);
    slot->origin = NULL;
    slot->origin_len = 0u;
    free(slot->body);
    slot->body = NULL;
    slot->body_len = 0u;
    slot->call_id = 0u;
    slot->js_seq = 0u;
    memset(slot->js_nonce, 0, sizeof(slot->js_nonce));
    slot->js_nonce_len = 0u;
    slot->in_use = 0;
    slot->delivered = 0;
}

static void bw_copy_wide_bounded(wchar_t *dst, size_t dst_cap, const wchar_t *src) {
    if (dst == NULL || dst_cap == 0u) {
        return;
    }
    dst[0] = L'\0';
    if (src == NULL) {
        return;
    }
    size_t n = 0u;
    while (n + 1u < dst_cap && src[n] != L'\0') {
        dst[n] = src[n];
        n++;
    }
    dst[n] = L'\0';
}

static int32_t bw_write_out_bytes(const uint8_t *data, uint64_t len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = len;
    if (len > out_cap) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (len > 0u) {
        if (out_buf == NULL) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        memcpy(out_buf, data, (size_t)len);
    }
    return BW_OK;
}

static uint32_t bw_system_theme_value(void) {
    DWORD value = 1u;
    DWORD size = (DWORD)sizeof(value);
    HKEY key = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0u, KEY_READ, &key) == ERROR_SUCCESS && key != NULL) {
        DWORD type = 0u;
        if (RegQueryValueExW(key, L"AppsUseLightTheme", NULL, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS || type != REG_DWORD) {
            value = 1u;
        }
        RegCloseKey(key);
    }
    return value == 0u ? BW_THEME_DARK : BW_THEME_LIGHT;
}

static void bw_apply_dark_title(HWND hwnd, uint32_t resolved) {
    if (hwnd == NULL) {
        return;
    }
    BOOL dark = resolved == BW_THEME_DARK ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20u, &dark, (DWORD)sizeof(dark));
    DwmSetWindowAttribute(hwnd, 19u, &dark, (DWORD)sizeof(dark));
}

typedef HRESULT (WINAPI *bw_get_dpi_for_monitor_fn)(HMONITOR, int, UINT *, UINT *);

static uint32_t bw_monitor_scale_x100(HMONITOR mon) {
    HMODULE shcore = GetModuleHandleW(L"shcore.dll");
    int loaded = 0;
    if (shcore == NULL) {
        shcore = LoadLibraryW(L"shcore.dll");
        loaded = 1;
    }
    if (shcore == NULL) {
        return 100u;
    }
    uint32_t scale = 100u;
    FARPROC proc = GetProcAddress(shcore, "GetDpiForMonitor");
    if (proc != NULL) {
        bw_get_dpi_for_monitor_fn fn = NULL;
        memcpy(&fn, &proc, sizeof(fn));
        UINT dx = 0u;
        UINT dy = 0u;
        if (SUCCEEDED(fn(mon, 0, &dx, &dy)) && dx > 0u) {
            uint64_t scaled = ((uint64_t)dx * 100u + 48u) / 96u;
            if (scaled < 25u) {
                scaled = 25u;
            }
            if (scaled > 1000u) {
                scaled = 1000u;
            }
            scale = (uint32_t)scaled;
        }
    }
    if (loaded != 0) {
        FreeLibrary(shcore);
    }
    return scale;
}

typedef struct BwMonitorEnumCtx {
    uint32_t count;
    uint32_t target;
    int found;
    int32_t x;
    int32_t y;
    uint32_t width;
    uint32_t height;
    uint32_t scale_x100;
    uint32_t is_primary;
} BwMonitorEnumCtx;

static BOOL CALLBACK bw_monitor_enum_cb(HMONITOR mon, HDC hdc, LPRECT rect, LPARAM lparam) {
    (void)hdc;
    (void)rect;
    BwMonitorEnumCtx *ctx = (BwMonitorEnumCtx *)(uintptr_t)lparam;
    if (ctx == NULL) {
        return TRUE;
    }
    MONITORINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = (DWORD)sizeof(mi);
    if (GetMonitorInfoW(mon, &mi) == 0) {
        ctx->count += 1u;
        return TRUE;
    }
    if (ctx->target == ctx->count) {
        int64_t w = (int64_t)mi.rcMonitor.right - (int64_t)mi.rcMonitor.left;
        int64_t h = (int64_t)mi.rcMonitor.bottom - (int64_t)mi.rcMonitor.top;
        ctx->x = (int32_t)mi.rcMonitor.left;
        ctx->y = (int32_t)mi.rcMonitor.top;
        ctx->width = w > 0 ? (uint32_t)w : 0u;
        ctx->height = h > 0 ? (uint32_t)h : 0u;
        ctx->scale_x100 = bw_monitor_scale_x100(mon);
        ctx->is_primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0 ? 1u : 0u;
        ctx->found = 1;
    }
    ctx->count += 1u;
    return ctx->found != 0 ? FALSE : TRUE;
}

static int bw_open_result_to_utf8(wchar_t *filebuf, uint32_t max_chars, uint8_t **out_utf8, uint64_t *out_len) {
    if (filebuf == NULL || out_utf8 == NULL || out_len == NULL) {
        return 0;
    }
    *out_utf8 = NULL;
    *out_len = 0u;
    size_t first = wcslen(filebuf);
    if (first + 1u >= (size_t)max_chars || filebuf[first + 1u] == L'\0') {
        return bw_wide_to_utf8_alloc(filebuf, out_utf8, out_len);
    }
    size_t dir_len = first;
    size_t total = 0u;
    size_t pos = dir_len + 1u;
    uint32_t count = 0u;
    while (pos < (size_t)max_chars && filebuf[pos] != L'\0') {
        size_t n = wcslen(filebuf + pos);
        if (n == 0u) {
            break;
        }
        total += (count > 0u ? 1u : 0u) + dir_len + 1u + n;
        count++;
        pos += n + 1u;
    }
    if (count == 0u) {
        return bw_wide_to_utf8_alloc(filebuf, out_utf8, out_len);
    }
    wchar_t *joined = (wchar_t *)malloc((total + 1u) * sizeof(wchar_t));
    if (joined == NULL) {
        return 0;
    }
    size_t jpos = 0u;
    pos = dir_len + 1u;
    uint32_t idx = 0u;
    while (pos < (size_t)max_chars && filebuf[pos] != L'\0') {
        size_t n = wcslen(filebuf + pos);
        if (n == 0u) {
            break;
        }
        if (idx > 0u) {
            joined[jpos++] = L'\n';
        }
        memcpy(joined + jpos, filebuf, dir_len * sizeof(wchar_t));
        jpos += dir_len;
        joined[jpos++] = L'\\';
        memcpy(joined + jpos, filebuf + pos, n * sizeof(wchar_t));
        jpos += n;
        idx++;
        pos += n + 1u;
    }
    joined[jpos] = L'\0';
    int ok = bw_wide_to_utf8_alloc(joined, out_utf8, out_len);
    free(joined);
    return ok;
}

static LRESULT CALLBACK bw_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    BwWindow *win = NULL;
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
        win = (BwWindow *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)win);
        if (win != NULL) {
            win->hwnd = hwnd;
        }
    } else {
        win = (BwWindow *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    }
    if (win == NULL) {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
    switch (msg) {
        case WM_SIZE: {
            uint32_t w = (uint32_t)LOWORD(lparam);
            uint32_t h = (uint32_t)HIWORD(lparam);
            if (win->controller != NULL && win->closing == 0) {
                RECT rc;
                rc.left = 0;
                rc.top = 0;
                rc.right = (LONG)w;
                rc.bottom = (LONG)h;
                ICoreWebView2Controller_put_Bounds(win->controller, rc);
            }
            bw_push_event(win, BW_EVENT_RESIZE, 0u, w, h, 0u);
            return 0;
        }
        case WM_SETFOCUS:
            bw_push_event(win, BW_EVENT_FOCUS, 1u, 0u, 0u, 0u);
            return 0;
        case WM_KILLFOCUS:
            bw_push_event(win, BW_EVENT_FOCUS, 0u, 0u, 0u, 0u);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)(uintptr_t)lparam;
            if (mmi != NULL) {
                if (win->min_width > 0u) {
                    mmi->ptMinTrackSize.x = (LONG)win->min_width;
                }
                if (win->min_height > 0u) {
                    mmi->ptMinTrackSize.y = (LONG)win->min_height;
                }
                if (win->max_width > 0u) {
                    mmi->ptMaxTrackSize.x = (LONG)win->max_width;
                }
                if (win->max_height > 0u) {
                    mmi->ptMaxTrackSize.y = (LONG)win->max_height;
                }
            }
            return 0;
        }
        case WM_SETTINGCHANGE: {
            if (win->theme == (int)BW_THEME_SYSTEM && lparam != 0) {
                const wchar_t *area = (const wchar_t *)(uintptr_t)lparam;
                if (wcscmp(area, L"ImmersiveColorSet") == 0) {
                    uint32_t resolved = bw_system_theme_value();
                    bw_apply_dark_title(hwnd, resolved);
                    bw_push_event(win, BW_EVENT_THEME_CHANGED, resolved, 0u, 0u, 0u);
                }
            }
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
        case BW_TRAY_CALLBACK_MSG: {
            UINT ev = (UINT)lparam;
            if (ev == WM_LBUTTONUP || ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU || ev == NIN_SELECT) {
                uint32_t flags = (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) ? 2u : 1u;
                bw_push_event(win, BW_EVENT_TRAY_CLICK, flags, 0u, 0u, 0u);
            }
            return 0;
        }
        case WM_CLOSE: {
            if (win->closing == 0) {
                RECT rc;
                uint32_t cw = 0u;
                uint32_t ch = 0u;
                if (win->hwnd != NULL && GetClientRect(win->hwnd, &rc) != 0) {
                    cw = rc.right > rc.left ? (uint32_t)(rc.right - rc.left) : 0u;
                    ch = rc.bottom > rc.top ? (uint32_t)(rc.bottom - rc.top) : 0u;
                }
                if (win->close_intercept != 0) {
                    bw_push_event(win, BW_EVENT_CLOSE_REQUESTED, 0u, cw, ch, 0u);
                    return 0;
                }
                bw_push_event(win, BW_EVENT_CLOSE, 0u, cw, ch, 0u);
                win->closing = 1;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY:
            win->hwnd = NULL;
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

static void bw_handle_resource_request(BwWindow *win, ICoreWebView2WebResourceRequestedEventArgs *args) {
    static const uint8_t plain_mime[] = "text/plain; charset=utf-8";
    static const uint8_t not_found[] = "Not Found";
    if (win == NULL || args == NULL) {
        return;
    }
    ICoreWebView2WebResourceRequest *request = NULL;
    if (FAILED(ICoreWebView2WebResourceRequestedEventArgs_get_Request(args, &request)) || request == NULL) {
        bw_respond_resource(win, args, 500u, plain_mime, sizeof(plain_mime) - 1u, NULL, 0u, not_found, sizeof(not_found) - 1u);
        return;
    }
    LPWSTR uri_w = NULL;
    HRESULT uri_hr = ICoreWebView2WebResourceRequest_get_Uri(request, &uri_w);
    ICoreWebView2WebResourceRequest_Release(request);
    uint8_t *uri_bytes = NULL;
    uint64_t uri_len = 0u;
    int ok = 0;
    if (SUCCEEDED(uri_hr) && uri_w != NULL) {
        if (bw_wide_to_utf8_alloc(uri_w, &uri_bytes, &uri_len) != 0) {
            ok = 1;
        }
    }
    if (uri_w != NULL) {
        CoTaskMemFree(uri_w);
    }
    if (ok == 0) {
        free(uri_bytes);
        bw_respond_resource(win, args, 500u, plain_mime, sizeof(plain_mime) - 1u, NULL, 0u, not_found, sizeof(not_found) - 1u);
        return;
    }
    uint8_t *url = NULL;
    uint64_t url_len = 0u;
    if (bw_virtual_to_bloody(uri_bytes, uri_len, &url, &url_len) == 0) {
        free(uri_bytes);
        bw_respond_resource(win, args, 403u, plain_mime, sizeof(plain_mime) - 1u, NULL, 0u, not_found, sizeof(not_found) - 1u);
        return;
    }
    free(uri_bytes);
    BwPendingRequest *slot = NULL;
    for (uint32_t i = 0u; i < BW_MAX_PROTOCOL_TASKS; i++) {
        if (win->requests[i].in_use == 0) {
            slot = &win->requests[i];
            break;
        }
    }
    if (slot == NULL) {
        free(url);
        bw_respond_resource(win, args, 503u, plain_mime, sizeof(plain_mime) - 1u, NULL, 0u, not_found, sizeof(not_found) - 1u);
        return;
    }
    memset(slot, 0, sizeof(*slot));
    slot->url = (uint8_t *)malloc((size_t)url_len);
    if (slot->url == NULL) {
        free(url);
        bw_respond_resource(win, args, 500u, plain_mime, sizeof(plain_mime) - 1u, NULL, 0u, not_found, sizeof(not_found) - 1u);
        return;
    }
    memcpy(slot->url, url, (size_t)url_len);
    slot->url_len = url_len;
    win->next_request_id += 1u;
    if (win->next_request_id == 0u) {
        win->next_request_id = 1u;
    }
    slot->id = win->next_request_id;
    ICoreWebView2WebResourceRequestedEventArgs_AddRef(args);
    slot->args = args;
    slot->in_use = 1;
    slot->delivered = 0;
    if (win->protocol_cb != NULL) {
        slot->delivered = 1;
        uint64_t req_id = slot->id;
        win->protocol_cb(win->protocol_ctx, (bw_handle)(uintptr_t)win, req_id, url, url_len);
        free(url);
        return;
    }
    bw_push_event(win, BW_EVENT_PROTOCOL_READY, 0u, 0u, 0u, url_len);
    free(url);
}

static void bw_handle_ipc_message(BwWindow *win, ICoreWebView2WebMessageReceivedEventArgs *args) {
    if (win == NULL || args == NULL || win->webview == NULL) {
        return;
    }
    LPWSTR source_w = NULL;
    if (FAILED(ICoreWebView2WebMessageReceivedEventArgs_get_Source(args, &source_w)) || source_w == NULL) {
        return;
    }
    uint8_t *source = NULL;
    uint64_t source_len = 0u;
    int source_ok = bw_wide_to_utf8_alloc(source_w, &source, &source_len);
    CoTaskMemFree(source_w);
    if (source_ok == 0) {
        free(source);
        return;
    }
    uint8_t *origin = NULL;
    uint64_t origin_len = 0u;
    int origin_ok = bw_origin_from_url_bytes(source, source_len, &origin, &origin_len);
    free(source);
    if (origin_ok == 0 || origin_len == 0u || origin_len > BW_MAX_ORIGIN_BYTES) {
        free(origin);
        return;
    }
    LPWSTR top_w = NULL;
    if (FAILED(ICoreWebView2_get_Source(win->webview, &top_w)) || top_w == NULL) {
        free(origin);
        return;
    }
    uint8_t *top_source = NULL;
    uint64_t top_source_len = 0u;
    int top_ok = bw_wide_to_utf8_alloc(top_w, &top_source, &top_source_len);
    CoTaskMemFree(top_w);
    if (top_ok == 0) {
        free(top_source);
        free(origin);
        return;
    }
    uint8_t *top_origin = NULL;
    uint64_t top_origin_len = 0u;
    int top_origin_ok = bw_origin_from_url_bytes(top_source, top_source_len, &top_origin, &top_origin_len);
    free(top_source);
    if (top_origin_ok == 0 || top_origin_len == 0u) {
        free(top_origin);
        free(origin);
        return;
    }
    int matches_top = (top_origin_len == origin_len && memcmp(top_origin, origin, (size_t)origin_len) == 0) ? 1 : 0;
    free(top_origin);
    if (matches_top == 0) {
        free(origin);
        return;
    }
    uint8_t *body = NULL;
    uint64_t body_len = 0u;
    int body_ok = 0;
    LPWSTR message_w = NULL;
    HRESULT str_hr = ICoreWebView2WebMessageReceivedEventArgs_TryGetWebMessageAsString(args, &message_w);
    if (SUCCEEDED(str_hr) && message_w != NULL) {
        body_ok = bw_wide_to_utf8_alloc(message_w, &body, &body_len);
        CoTaskMemFree(message_w);
    }
    if (body_ok == 0) {
        free(origin);
        free(body);
        return;
    }
    if (body_len > BW_MAX_BODY_BYTES + 32u) {
        free(origin);
        free(body);
        return;
    }
    uint8_t js_nonce[49];
    uint64_t js_nonce_len = 0u;
    uint64_t js_seq = 0u;
    uint64_t payload_offset = 0u;
    memset(js_nonce, 0, sizeof(js_nonce));
    if (bw_parse_ipc_envelope(body, body_len, js_nonce, &js_nonce_len, &js_seq, &payload_offset) == 0) {
        free(origin);
        free(body);
        return;
    }
    uint64_t payload_len = body_len - payload_offset;
    if (payload_len > BW_MAX_BODY_BYTES) {
        free(origin);
        free(body);
        return;
    }
    BwPendingIpc *slot = NULL;
    for (uint32_t i = 0u; i < BW_MAX_IPC_CALLS; i++) {
        if (win->ipcs[i].in_use == 0) {
            slot = &win->ipcs[i];
            break;
        }
    }
    if (slot == NULL) {
        free(origin);
        free(body);
        return;
    }
    memset(slot, 0, sizeof(*slot));
    slot->origin = (uint8_t *)malloc((size_t)origin_len);
    if (slot->origin == NULL) {
        free(origin);
        free(body);
        return;
    }
    memcpy(slot->origin, origin, (size_t)origin_len);
    slot->origin_len = origin_len;
    if (payload_len > 0u) {
        slot->body = (uint8_t *)malloc((size_t)payload_len);
        if (slot->body == NULL) {
            free(slot->origin);
            slot->origin = NULL;
            free(origin);
            free(body);
            return;
        }
        memcpy(slot->body, body + payload_offset, (size_t)payload_len);
        slot->body_len = payload_len;
    }
    win->next_call_id += 1u;
    if (win->next_call_id == 0u) {
        win->next_call_id = 1u;
    }
    slot->call_id = win->next_call_id;
    slot->js_seq = js_seq;
    memcpy(slot->js_nonce, js_nonce, (size_t)js_nonce_len);
    slot->js_nonce[js_nonce_len] = 0u;
    slot->js_nonce_len = js_nonce_len;
    slot->in_use = 1;
    slot->delivered = 0;
    const uint8_t *payload = body + payload_offset;
    if (win->ipc_cb != NULL) {
        slot->delivered = 1;
        uint64_t call_id = slot->call_id;
        win->ipc_cb(win->ipc_ctx, (bw_handle)(uintptr_t)win, call_id, origin, origin_len, payload, payload_len);
        free(origin);
        free(body);
        return;
    }
    bw_push_event(win, BW_EVENT_IPC_READY, 0u, 0u, 0u, payload_len);
    free(origin);
    free(body);
}

typedef struct BwEnvHandler {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler iface;
    LONG ref_count;
    BwWindow *win;
} BwEnvHandler;

static ULONG STDMETHODCALLTYPE bw_env_addref(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    BwEnvHandler *self = CONTAINING_RECORD(This, BwEnvHandler, iface);
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE bw_env_release(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    BwEnvHandler *self = CONTAINING_RECORD(This, BwEnvHandler, iface);
    ULONG count = (ULONG)InterlockedDecrement(&self->ref_count);
    if (count == 0u) {
        BwWindow *win = self->win;
        free(self);
        bw_window_release_ref(win);
    }
    return count;
}

static HRESULT STDMETHODCALLTYPE bw_env_qi(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This, REFIID riid, void **ppv) {
    if (ppv == NULL) {
        return E_POINTER;
    }
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppv = This;
        bw_env_addref(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE bw_env_invoke(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This, HRESULT errorCode, ICoreWebView2Environment *createdEnvironment) {
    BwEnvHandler *self = CONTAINING_RECORD(This, BwEnvHandler, iface);
    BwWindow *win = self->win;
    if (win == NULL || win->closing != 0 || FAILED(errorCode) || createdEnvironment == NULL || win->hwnd == NULL) {
        return S_OK;
    }
    ICoreWebView2Environment_AddRef(createdEnvironment);
    win->env = createdEnvironment;
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *handler = bw_controller_handler_create(win);
    if (handler == NULL) {
        return S_OK;
    }
    HRESULT hr = ICoreWebView2Environment_CreateCoreWebView2Controller(createdEnvironment, win->hwnd, handler);
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler_Release(handler);
    if (FAILED(hr)) {
        win->env = NULL;
        ICoreWebView2Environment_Release(createdEnvironment);
        bw_push_event(win, BW_EVENT_CLOSE, 0u, 0u, 0u, 0u);
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl bw_env_handler_vtbl = {
    .QueryInterface = bw_env_qi,
    .AddRef = bw_env_addref,
    .Release = bw_env_release,
    .Invoke = bw_env_invoke
};

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *bw_env_handler_create(BwWindow *win) {
    if (win == NULL) {
        return NULL;
    }
    BwEnvHandler *self = (BwEnvHandler *)calloc(1u, sizeof(BwEnvHandler));
    if (self == NULL) {
        return NULL;
    }
    self->iface.lpVtbl = &bw_env_handler_vtbl;
    self->ref_count = 1;
    self->win = win;
    bw_window_retain(win);
    return &self->iface;
}

typedef struct BwControllerHandler {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler iface;
    LONG ref_count;
    BwWindow *win;
} BwControllerHandler;

static ULONG STDMETHODCALLTYPE bw_controller_addref(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    BwControllerHandler *self = CONTAINING_RECORD(This, BwControllerHandler, iface);
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE bw_controller_release(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    BwControllerHandler *self = CONTAINING_RECORD(This, BwControllerHandler, iface);
    ULONG count = (ULONG)InterlockedDecrement(&self->ref_count);
    if (count == 0u) {
        BwWindow *win = self->win;
        free(self);
        bw_window_release_ref(win);
    }
    return count;
}

static HRESULT STDMETHODCALLTYPE bw_controller_qi(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This, REFIID riid, void **ppv) {
    if (ppv == NULL) {
        return E_POINTER;
    }
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppv = This;
        bw_controller_addref(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE bw_controller_invoke(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This, HRESULT errorCode, ICoreWebView2Controller *createdController) {
    BwControllerHandler *self = CONTAINING_RECORD(This, BwControllerHandler, iface);
    BwWindow *win = self->win;
    if (win == NULL || win->closing != 0 || FAILED(errorCode) || createdController == NULL) {
        return S_OK;
    }
    bw_attach_webview(win, createdController);
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl bw_controller_handler_vtbl = {
    .QueryInterface = bw_controller_qi,
    .AddRef = bw_controller_addref,
    .Release = bw_controller_release,
    .Invoke = bw_controller_invoke
};

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *bw_controller_handler_create(BwWindow *win) {
    if (win == NULL) {
        return NULL;
    }
    BwControllerHandler *self = (BwControllerHandler *)calloc(1u, sizeof(BwControllerHandler));
    if (self == NULL) {
        return NULL;
    }
    self->iface.lpVtbl = &bw_controller_handler_vtbl;
    self->ref_count = 1;
    self->win = win;
    bw_window_retain(win);
    return &self->iface;
}

typedef struct BwResHandler {
    ICoreWebView2WebResourceRequestedEventHandler iface;
    LONG ref_count;
    BwWindow *win;
} BwResHandler;

static ULONG STDMETHODCALLTYPE bw_res_addref(ICoreWebView2WebResourceRequestedEventHandler *This) {
    BwResHandler *self = CONTAINING_RECORD(This, BwResHandler, iface);
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE bw_res_release(ICoreWebView2WebResourceRequestedEventHandler *This) {
    BwResHandler *self = CONTAINING_RECORD(This, BwResHandler, iface);
    ULONG count = (ULONG)InterlockedDecrement(&self->ref_count);
    if (count == 0u) {
        BwWindow *win = self->win;
        free(self);
        bw_window_release_ref(win);
    }
    return count;
}

static HRESULT STDMETHODCALLTYPE bw_res_qi(ICoreWebView2WebResourceRequestedEventHandler *This, REFIID riid, void **ppv) {
    if (ppv == NULL) {
        return E_POINTER;
    }
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2WebResourceRequestedEventHandler)) {
        *ppv = This;
        bw_res_addref(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE bw_res_invoke(ICoreWebView2WebResourceRequestedEventHandler *This, ICoreWebView2 *sender, ICoreWebView2WebResourceRequestedEventArgs *args) {
    (void)sender;
    BwResHandler *self = CONTAINING_RECORD(This, BwResHandler, iface);
    BwWindow *win = self->win;
    if (win == NULL || win->closing != 0 || args == NULL) {
        return S_OK;
    }
    bw_handle_resource_request(win, args);
    return S_OK;
}

static ICoreWebView2WebResourceRequestedEventHandlerVtbl bw_res_handler_vtbl = {
    .QueryInterface = bw_res_qi,
    .AddRef = bw_res_addref,
    .Release = bw_res_release,
    .Invoke = bw_res_invoke
};

static ICoreWebView2WebResourceRequestedEventHandler *bw_res_handler_create(BwWindow *win) {
    if (win == NULL) {
        return NULL;
    }
    BwResHandler *self = (BwResHandler *)calloc(1u, sizeof(BwResHandler));
    if (self == NULL) {
        return NULL;
    }
    self->iface.lpVtbl = &bw_res_handler_vtbl;
    self->ref_count = 1;
    self->win = win;
    bw_window_retain(win);
    return &self->iface;
}

typedef struct BwMsgHandler {
    ICoreWebView2WebMessageReceivedEventHandler iface;
    LONG ref_count;
    BwWindow *win;
} BwMsgHandler;

static ULONG STDMETHODCALLTYPE bw_msg_addref(ICoreWebView2WebMessageReceivedEventHandler *This) {
    BwMsgHandler *self = CONTAINING_RECORD(This, BwMsgHandler, iface);
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE bw_msg_release(ICoreWebView2WebMessageReceivedEventHandler *This) {
    BwMsgHandler *self = CONTAINING_RECORD(This, BwMsgHandler, iface);
    ULONG count = (ULONG)InterlockedDecrement(&self->ref_count);
    if (count == 0u) {
        BwWindow *win = self->win;
        free(self);
        bw_window_release_ref(win);
    }
    return count;
}

static HRESULT STDMETHODCALLTYPE bw_msg_qi(ICoreWebView2WebMessageReceivedEventHandler *This, REFIID riid, void **ppv) {
    if (ppv == NULL) {
        return E_POINTER;
    }
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2WebMessageReceivedEventHandler)) {
        *ppv = This;
        bw_msg_addref(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE bw_msg_invoke(ICoreWebView2WebMessageReceivedEventHandler *This, ICoreWebView2 *sender, ICoreWebView2WebMessageReceivedEventArgs *args) {
    (void)sender;
    BwMsgHandler *self = CONTAINING_RECORD(This, BwMsgHandler, iface);
    BwWindow *win = self->win;
    if (win == NULL || win->closing != 0 || args == NULL) {
        return S_OK;
    }
    bw_handle_ipc_message(win, args);
    return S_OK;
}

static ICoreWebView2WebMessageReceivedEventHandlerVtbl bw_msg_handler_vtbl = {
    .QueryInterface = bw_msg_qi,
    .AddRef = bw_msg_addref,
    .Release = bw_msg_release,
    .Invoke = bw_msg_invoke
};

static ICoreWebView2WebMessageReceivedEventHandler *bw_msg_handler_create(BwWindow *win) {
    if (win == NULL) {
        return NULL;
    }
    BwMsgHandler *self = (BwMsgHandler *)calloc(1u, sizeof(BwMsgHandler));
    if (self == NULL) {
        return NULL;
    }
    self->iface.lpVtbl = &bw_msg_handler_vtbl;
    self->ref_count = 1;
    self->win = win;
    bw_window_retain(win);
    return &self->iface;
}

static void bw_attach_webview(BwWindow *win, ICoreWebView2Controller *controller) {
    if (win == NULL || controller == NULL || win->closing != 0) {
        return;
    }
    ICoreWebView2Controller_AddRef(controller);
    win->controller = controller;
    RECT rc;
    if (win->hwnd != NULL && GetClientRect(win->hwnd, &rc) != 0) {
        ICoreWebView2Controller_put_Bounds(controller, rc);
    }
    ICoreWebView2Controller_put_IsVisible(controller, TRUE);
    if ((win->flags & 4u) != 0u) {
        ICoreWebView2Controller2 *controller2 = NULL;
        if (SUCCEEDED(ICoreWebView2Controller_QueryInterface(controller, &IID_ICoreWebView2Controller2, (void **)&controller2)) && controller2 != NULL) {
            COREWEBVIEW2_COLOR background = { 0u, 0u, 0u, 0u };
            ICoreWebView2Controller2_put_DefaultBackgroundColor(controller2, background);
            ICoreWebView2Controller2_Release(controller2);
        }
    }
    ICoreWebView2 *webview = NULL;
    if (FAILED(ICoreWebView2Controller_get_CoreWebView2(controller, &webview)) || webview == NULL) {
        return;
    }
    win->webview = webview;
    ICoreWebView2Settings *settings = NULL;
    if (SUCCEEDED(ICoreWebView2_get_Settings(webview, &settings)) && settings != NULL) {
        ICoreWebView2Settings_put_AreDevToolsEnabled(settings, (win->flags & 8u) != 0u ? TRUE : FALSE);
        ICoreWebView2Settings_put_IsStatusBarEnabled(settings, FALSE);
        ICoreWebView2Settings_put_AreDefaultScriptDialogsEnabled(settings, FALSE);
        ICoreWebView2Settings_Release(settings);
    }
    ICoreWebView2_AddWebResourceRequestedFilter(webview, L"https://bloody.localhost/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    ICoreWebView2WebResourceRequestedEventHandler *res_handler = bw_res_handler_create(win);
    if (res_handler != NULL) {
        EventRegistrationToken token;
        memset(&token, 0, sizeof(token));
        if (SUCCEEDED(ICoreWebView2_add_WebResourceRequested(webview, res_handler, &token))) {
            win->res_token = token;
            win->has_res_token = 1;
        }
        ICoreWebView2WebResourceRequestedEventHandler_Release(res_handler);
    }
    ICoreWebView2WebMessageReceivedEventHandler *msg_handler = bw_msg_handler_create(win);
    if (msg_handler != NULL) {
        EventRegistrationToken token;
        memset(&token, 0, sizeof(token));
        if (SUCCEEDED(ICoreWebView2_add_WebMessageReceived(webview, msg_handler, &token))) {
            win->msg_token = token;
            win->has_msg_token = 1;
        }
        ICoreWebView2WebMessageReceivedEventHandler_Release(msg_handler);
    }
    static const wchar_t bootstrap[] =
        L"(function(){"
        L"if(window!==window.top){return;}"
        L"var docNonce=(function(){"
        L"var bytes=new Uint8Array(16);"
        L"var hex='0123456789abcdef';"
        L"var out='';"
        L"try{if(window.crypto&&typeof window.crypto.getRandomValues==='function'){window.crypto.getRandomValues(bytes);}else{for(var i=0;i<16;i++){bytes[i]=Math.floor(Math.random()*256);}}}catch(err){for(var i=0;i<16;i++){bytes[i]=Math.floor(Math.random()*256);}}"
        L"for(var i=0;i<bytes.length;i++){out+=hex[(bytes[i]>>4)&15]+hex[bytes[i]&15];}"
        L"return out;"
        L"})();"
        L"var pending={};"
        L"var nextSeq=1;"
        L"function deliver(m){"
        L"if(!m||typeof m!=='object'||m.__bloodyReply!==true){return;}"
        L"if(m.nonce!==docNonce){return;}"
        L"var entry=pending[m.callId];"
        L"if(!entry){return;}"
        L"delete pending[m.callId];"
        L"if(m.ok){entry.resolve(m.body);}else{entry.reject(new Error(typeof m.body==='string'&&m.body.length>0?m.body:'ipc error'));}"
        L"}"
        L"if(window.chrome&&window.chrome.webview&&typeof window.chrome.webview.addEventListener==='function'){"
        L"window.chrome.webview.addEventListener('message',function(event){deliver(event.data);});"
        L"}"
        L"window.__BLOODY_POST__=function(payload){"
        L"return new Promise(function(resolve,reject){"
        L"if(!window.chrome||!window.chrome.webview||typeof window.chrome.webview.postMessage!=='function'){reject(new Error('bloody ipc unavailable'));return;}"
        L"var seq=nextSeq++;"
        L"pending[seq]={resolve:resolve,reject:reject};"
        L"var jsonText;"
        L"try{jsonText=JSON.stringify(payload);}catch(err){delete pending[seq];reject(err instanceof Error?err:new Error(String(err)));return;}"
        L"if(typeof jsonText!=='string'){jsonText='null';}"
        L"try{window.chrome.webview.postMessage('BWSEQ:'+docNonce+':'+seq+':'+jsonText);}catch(err){delete pending[seq];reject(err instanceof Error?err:new Error(String(err)));}"
        L"});"
        L"};"
        L"})();";
    ICoreWebView2_AddScriptToExecuteOnDocumentCreated(webview, bootstrap, NULL);
    if (win->pending_url != NULL) {
        ICoreWebView2_Navigate(webview, win->pending_url);
    }
}

static void bw_window_teardown(BwWindow *win) {
    if (win == NULL) {
        return;
    }
    win->closing = 1;
    win->magic = 0u;
    if (win->webview != NULL) {
        if (win->has_msg_token != 0) {
            ICoreWebView2_remove_WebMessageReceived(win->webview, win->msg_token);
            win->has_msg_token = 0;
        }
        if (win->has_res_token != 0) {
            ICoreWebView2_remove_WebResourceRequested(win->webview, win->res_token);
            win->has_res_token = 0;
        }
        ICoreWebView2_Release(win->webview);
        win->webview = NULL;
    }
    for (uint32_t i = 0u; i < BW_MAX_PROTOCOL_TASKS; i++) {
        bw_clear_request(&win->requests[i]);
    }
    for (uint32_t i = 0u; i < BW_MAX_IPC_CALLS; i++) {
        bw_clear_ipc(&win->ipcs[i]);
    }
    free(win->pending_url);
    win->pending_url = NULL;
    if (win->tray_active != 0) {
        Shell_NotifyIconW(NIM_DELETE, &win->tray_nid);
        memset(&win->tray_nid, 0, sizeof(win->tray_nid));
        win->tray_active = 0;
    }
    if (win->controller != NULL) {
        ICoreWebView2Controller_Close(win->controller);
        ICoreWebView2Controller_Release(win->controller);
        win->controller = NULL;
    }
    if (win->env != NULL) {
        ICoreWebView2Environment_Release(win->env);
        win->env = NULL;
    }
    if (win->hwnd != NULL && IsWindow(win->hwnd) != 0) {
        SetWindowLongPtrW(win->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(win->hwnd);
    }
    win->hwnd = NULL;
    win->protocol_cb = NULL;
    win->protocol_ctx = NULL;
    win->ipc_cb = NULL;
    win->ipc_ctx = NULL;
    if (win->com_initialized != 0) {
        CoUninitialize();
        win->com_initialized = 0;
    }
    bw_window_release_ref(win);
}

static int bw_get_user_data_folder(wchar_t *out, size_t cap) {
    if (out == NULL || cap < 32u) {
        return 0;
    }
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", out, (DWORD)cap);
    if (n == 0u || (size_t)n >= cap) {
        DWORD t = GetTempPathW((DWORD)cap, out);
        if (t == 0u || (size_t)t >= cap) {
            return 0;
        }
    }
    size_t len = 0u;
    while (len < cap && out[len] != L'\0') {
        len++;
    }
    static const wchar_t suffix[] = L"\\bloody-web-webview2";
    size_t slen = sizeof(suffix) / sizeof(suffix[0]) - 1u;
    if (len + slen + 1u > cap) {
        return 0;
    }
    for (size_t i = 0u; i < slen; i++) {
        out[len + i] = suffix[i];
    }
    out[len + slen] = L'\0';
    CreateDirectoryW(out, NULL);
    return 1;
}

uint32_t bw_abi_version(void) {
    return 1u;
}

bw_handle bw_window_create(uint32_t width, uint32_t height, uint32_t flags, const uint8_t *title, uint64_t title_len, const uint8_t *url, uint64_t url_len) {
    if (title_len > BW_MAX_TITLE_BYTES || url_len > BW_MAX_URL_BYTES) {
        return 0u;
    }
    if ((title_len > 0u && title == NULL) || (url_len > 0u && url == NULL)) {
        return 0u;
    }
    if (width == 0u) {
        width = 1024u;
    }
    if (height == 0u) {
        height = 720u;
    }
    if (width > 16384u) {
        width = 16384u;
    }
    if (height > 16384u) {
        height = 16384u;
    }
    BwWindow *win = (BwWindow *)calloc(1u, sizeof(BwWindow));
    if (win == NULL) {
        return 0u;
    }
    win->magic = BW_WINDOW_MAGIC;
    win->refs = 1;
    win->flags = flags;
    bw_window_id_counter += 1u;
    if (bw_window_id_counter == 0u) {
        bw_window_id_counter = 1u;
    }
    win->window_id = bw_window_id_counter;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(co_hr)) {
        win->magic = 0u;
        free(win);
        return 0u;
    }
    win->com_initialized = 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    static const uint8_t default_title[] = "bloody-web";
    const uint8_t *title_src = (title != NULL && title_len > 0u) ? title : default_title;
    uint64_t title_src_len = (title != NULL && title_len > 0u) ? title_len : (uint64_t)(sizeof(default_title) - 1u);
    wchar_t *wide_title = NULL;
    if (bw_utf8_to_wide_alloc(title_src, title_src_len, &wide_title, NULL) == 0) {
        bw_window_teardown(win);
        return 0u;
    }
    if (url_len > 0u) {
        if (bw_map_url_wide(url, url_len, &win->pending_url) == 0) {
            free(wide_title);
            bw_window_teardown(win);
            return 0u;
        }
    }
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = bw_wnd_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"BloodyWebViewWindow";
    if (RegisterClassExW(&wc) == 0u && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        free(wide_title);
        bw_window_teardown(win);
        return 0u;
    }
    DWORD style = 0u;
    if ((flags & 2u) != 0u) {
        style = WS_POPUP | WS_THICKFRAME | WS_CAPTION;
    } else if ((flags & 1u) != 0u) {
        style = WS_OVERLAPPEDWINDOW;
    } else {
        style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    }
    RECT wr;
    wr.left = 0;
    wr.top = 0;
    wr.right = (LONG)width;
    wr.bottom = (LONG)height;
    AdjustWindowRectEx(&wr, style, FALSE, 0u);
    HWND hwnd = CreateWindowExW(0u, L"BloodyWebViewWindow", wide_title, style | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top, NULL, NULL, GetModuleHandleW(NULL), win);
    free(wide_title);
    if (hwnd == NULL) {
        bw_window_teardown(win);
        return 0u;
    }
    win->hwnd = hwnd;
    wchar_t data_dir[1024];
    if (bw_get_user_data_folder(data_dir, 1024u) == 0) {
        bw_window_teardown(win);
        return 0u;
    }
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *handler = bw_env_handler_create(win);
    if (handler == NULL) {
        bw_window_teardown(win);
        return 0u;
    }
    HRESULT env_hr = CreateCoreWebView2EnvironmentWithOptions(NULL, data_dir, NULL, handler);
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler_Release(handler);
    if (FAILED(env_hr)) {
        bw_window_teardown(win);
        return 0u;
    }
    return (bw_handle)(uintptr_t)win;
}

uint32_t bw_window_pump(bw_handle win_handle) {
    BwWindow *win = bw_handle_resolve(win_handle);
    if (win == NULL || win->closing != 0) {
        return 0u;
    }
    MSG msg;
    int quit = 0;
    for (uint32_t i = 0u; i < BW_MAX_PUMP_EVENTS; i++) {
        if (PeekMessageW(&msg, NULL, 0u, 0u, PM_REMOVE) == 0) {
            break;
        }
        if (msg.message == WM_QUIT) {
            quit = 1;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (quit == 0 && win->closing == 0) ? 1u : 0u;
}

uint32_t bw_window_poll_event(bw_handle win_handle, bw_event *out) {
    if (out == NULL) {
        return 0u;
    }
    memset(out, 0, sizeof(*out));
    BwWindow *win = bw_handle_resolve(win_handle);
    if (win == NULL || win->events.count == 0u) {
        return 0u;
    }
    *out = win->events.slots[win->events.tail];
    win->events.tail = (win->events.tail + 1u) % BW_EVENT_RING_CAP;
    win->events.count--;
    return 1u;
}

int32_t bw_window_eval_js(bw_handle win_handle, const uint8_t *script, uint64_t script_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (script == NULL && script_len > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (script_len > BW_MAX_SCRIPT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (win->webview == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    wchar_t *wide = NULL;
    if (bw_utf8_to_wide_alloc(script, script_len, &wide, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    HRESULT hr = ICoreWebView2_ExecuteScript(win->webview, wide, NULL);
    free(wide);
    return SUCCEEDED(hr) ? BW_OK : BW_ERR_EVAL_FAILED;
}

int32_t bw_window_navigate(bw_handle win_handle, const uint8_t *url, uint64_t url_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (url == NULL || url_len == 0u || url_len > BW_MAX_URL_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *mapped = NULL;
    if (bw_map_url_wide(url, url_len, &mapped) == 0) {
        return BW_ERR_PROTOCOL_REJECTED;
    }
    free(win->pending_url);
    win->pending_url = mapped;
    for (uint32_t i = 0u; i < BW_MAX_IPC_CALLS; i++) {
        bw_clear_ipc(&win->ipcs[i]);
    }
    if (win->webview == NULL) {
        return BW_OK;
    }
    HRESULT hr = ICoreWebView2_Navigate(win->webview, mapped);
    return SUCCEEDED(hr) ? BW_OK : BW_ERR_WINDOW_FAILED;
}

int32_t bw_window_set_title(bw_handle win_handle, const uint8_t *title, uint64_t title_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (title == NULL && title_len > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TITLE_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *wide = NULL;
    if (bw_utf8_to_wide_alloc(title, title_len, &wide, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (win->hwnd == NULL) {
        free(wide);
        return BW_ERR_WINDOW_FAILED;
    }
    SetWindowTextW(win->hwnd, wide);
    free(wide);
    return BW_OK;
}

uint64_t bw_window_native_view(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL || win->hwnd == NULL) {
        return 0u;
    }
    return (uint64_t)(uintptr_t)win->hwnd;
}

void bw_window_destroy(bw_handle win_handle) {
    BwWindow *win = bw_handle_resolve(win_handle);
    if (win == NULL) {
        return;
    }
    bw_window_teardown(win);
}

int32_t bw_window_set_protocol_handler(bw_handle win_handle, bw_protocol_callback cb, void *ctx) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    win->protocol_cb = cb;
    win->protocol_ctx = ctx;
    return BW_OK;
}

int32_t bw_window_set_ipc_handler(bw_handle win_handle, bw_ipc_callback cb, void *ctx) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    win->ipc_cb = cb;
    win->ipc_ctx = ctx;
    return BW_OK;
}

uint32_t bw_window_poll_protocol_request(bw_handle win_handle, uint64_t *out_req_id, uint8_t *url_buf, uint64_t url_cap, uint64_t *out_url_len) {
    if (out_req_id != NULL) {
        *out_req_id = 0u;
    }
    if (out_url_len != NULL) {
        *out_url_len = 0u;
    }
    if (out_req_id == NULL || out_url_len == NULL) {
        return BW_POLL_INVALID;
    }
    if (url_buf == NULL && url_cap > 0u) {
        return BW_POLL_INVALID;
    }
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_POLL_INVALID;
    }
    for (uint32_t i = 0u; i < BW_MAX_PROTOCOL_TASKS; i++) {
        BwPendingRequest *slot = &win->requests[i];
        if (slot->in_use == 0 || slot->delivered != 0) {
            continue;
        }
        if (slot->url_len > url_cap) {
            *out_req_id = slot->id;
            *out_url_len = slot->url_len;
            return BW_POLL_TRUNCATED;
        }
        if (slot->url_len > 0u && url_buf != NULL) {
            memcpy(url_buf, slot->url, (size_t)slot->url_len);
        }
        *out_req_id = slot->id;
        *out_url_len = slot->url_len;
        slot->delivered = 1;
        return BW_POLL_READY;
    }
    return BW_POLL_NONE;
}

int32_t bw_window_respond_protocol(bw_handle win_handle, uint64_t req_id, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (req_id == 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (mime_len > BW_MAX_MIME_BYTES || csp_len > BW_MAX_CSP_BYTES || body_len > BW_MAX_BODY_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((mime_len > 0u && mime == NULL) || (csp_len > 0u && csp == NULL) || (body_len > 0u && body == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (bw_check_text_utf8(mime, mime_len) == 0 || bw_check_text_utf8(csp, csp_len) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    for (uint32_t i = 0u; i < BW_MAX_PROTOCOL_TASKS; i++) {
        BwPendingRequest *slot = &win->requests[i];
        if (slot->in_use == 0 || slot->id != req_id) {
            continue;
        }
        if (slot->args != NULL) {
            bw_respond_resource(win, slot->args, status, mime, mime_len, csp, csp_len, body, body_len);
        }
        bw_clear_request(slot);
        return BW_OK;
    }
    return BW_ERR_STALE_REQUEST;
}

uint32_t bw_window_poll_ipc(bw_handle win_handle, uint64_t *out_call_id, uint8_t *origin_buf, uint64_t origin_cap, uint64_t *out_origin_len, uint8_t *body_buf, uint64_t body_cap, uint64_t *out_body_len) {
    if (out_call_id != NULL) {
        *out_call_id = 0u;
    }
    if (out_origin_len != NULL) {
        *out_origin_len = 0u;
    }
    if (out_body_len != NULL) {
        *out_body_len = 0u;
    }
    if (out_call_id == NULL || out_origin_len == NULL || out_body_len == NULL) {
        return BW_POLL_INVALID;
    }
    if ((origin_buf == NULL && origin_cap > 0u) || (body_buf == NULL && body_cap > 0u)) {
        return BW_POLL_INVALID;
    }
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_POLL_INVALID;
    }
    for (uint32_t i = 0u; i < BW_MAX_IPC_CALLS; i++) {
        BwPendingIpc *slot = &win->ipcs[i];
        if (slot->in_use == 0 || slot->delivered != 0) {
            continue;
        }
        if (slot->origin_len > origin_cap || slot->body_len > body_cap) {
            *out_call_id = slot->call_id;
            *out_origin_len = slot->origin_len;
            *out_body_len = slot->body_len;
            return BW_POLL_TRUNCATED;
        }
        if (slot->origin_len > 0u && origin_buf != NULL) {
            memcpy(origin_buf, slot->origin, (size_t)slot->origin_len);
        }
        if (slot->body_len > 0u && body_buf != NULL) {
            memcpy(body_buf, slot->body, (size_t)slot->body_len);
        }
        *out_call_id = slot->call_id;
        *out_origin_len = slot->origin_len;
        *out_body_len = slot->body_len;
        slot->delivered = 1;
        return BW_POLL_READY;
    }
    return BW_POLL_NONE;
}

int32_t bw_window_respond_ipc(bw_handle win_handle, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (call_id == 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (body_len > BW_MAX_BODY_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (body_len > 0u && body == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    BwPendingIpc *slot = NULL;
    for (uint32_t i = 0u; i < BW_MAX_IPC_CALLS; i++) {
        if (win->ipcs[i].in_use != 0 && win->ipcs[i].call_id == call_id) {
            slot = &win->ipcs[i];
            break;
        }
    }
    if (slot == NULL) {
        return BW_ERR_STALE_REQUEST;
    }
    wchar_t *json = bw_build_reply_json(slot->js_nonce, slot->js_nonce_len, slot->js_seq, ok, body, body_len);
    if (json == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_ERR_WINDOW_FAILED;
    if (win->webview != NULL) {
        HRESULT hr = ICoreWebView2_PostWebMessageAsJson(win->webview, json);
        rc = SUCCEEDED(hr) ? BW_OK : BW_ERR_WINDOW_FAILED;
    }
    bw_clear_ipc(slot);
    free(json);
    return rc;
}

uint32_t bw_abi_features(void) {
    return BW_FEAT_WINDOW_V2 | BW_FEAT_DESKTOP_NATIVE | BW_FEAT_WAKE;
}

int32_t bw_window_show(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_SHOW);
    return BW_OK;
}

int32_t bw_window_hide(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_HIDE);
    return BW_OK;
}

int32_t bw_window_focus(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (IsIconic(win->hwnd) != 0) {
        ShowWindow(win->hwnd, SW_RESTORE);
    }
    SetForegroundWindow(win->hwnd);
    return BW_OK;
}

int32_t bw_window_minimize(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_MINIMIZE);
    return BW_OK;
}

int32_t bw_window_unminimize(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_RESTORE);
    return BW_OK;
}

int32_t bw_window_maximize(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_MAXIMIZE);
    return BW_OK;
}

int32_t bw_window_unmaximize(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ShowWindow(win->hwnd, SW_RESTORE);
    return BW_OK;
}

int32_t bw_window_set_fullscreen(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    HWND hwnd = win->hwnd;
    if (enabled != 0u) {
        if (win->is_fullscreen != 0) {
            return BW_OK;
        }
        win->saved_style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
        win->saved_ex_style = (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        win->saved_placement.length = (UINT)sizeof(WINDOWPLACEMENT);
        win->has_saved_placement = GetWindowPlacement(hwnd, &win->saved_placement) != 0 ? 1 : 0;
        MONITORINFO mi;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = (DWORD)sizeof(mi);
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (mon == NULL || GetMonitorInfoW(mon, &mi) == 0) {
            return BW_ERR_WINDOW_FAILED;
        }
        LONG_PTR style = (LONG_PTR)win->saved_style;
        style &= ~(LONG_PTR)(WS_OVERLAPPEDWINDOW | WS_POPUP);
        style |= (LONG_PTR)(WS_POPUP | WS_VISIBLE);
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        win->is_fullscreen = 1;
        return BW_OK;
    }
    if (win->is_fullscreen == 0) {
        return BW_OK;
    }
    SetWindowLongPtrW(hwnd, GWL_STYLE, (LONG_PTR)win->saved_style);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, (LONG_PTR)win->saved_ex_style);
    if (win->has_saved_placement != 0) {
        SetWindowPlacement(hwnd, &win->saved_placement);
    }
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    win->is_fullscreen = 0;
    win->has_saved_placement = 0;
    return BW_OK;
}

int32_t bw_window_center(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    RECT rc;
    if (GetWindowRect(win->hwnd, &rc) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    HMONITOR mon = MonitorFromWindow(win->hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = (DWORD)sizeof(mi);
    if (mon == NULL || GetMonitorInfoW(mon, &mi) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    int32_t ww = (int32_t)(rc.right - rc.left);
    int32_t wh = (int32_t)(rc.bottom - rc.top);
    int32_t work_w = (int32_t)(mi.rcWork.right - mi.rcWork.left);
    int32_t work_h = (int32_t)(mi.rcWork.bottom - mi.rcWork.top);
    int32_t x = (int32_t)mi.rcWork.left + (work_w - ww) / 2;
    int32_t y = (int32_t)mi.rcWork.top + (work_h - wh) / 2;
    if (SetWindowPos(win->hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_window_set_size(bw_handle win_handle, uint32_t width, uint32_t height) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width == 0u || height == 0u || width > 65535u || height > 65535u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (SetWindowPos(win->hwnd, NULL, 0, 0, (int)width, (int)height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_window_set_position(bw_handle win_handle, int32_t x, int32_t y) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (SetWindowPos(win->hwnd, NULL, (int)x, (int)y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_window_set_min_size(bw_handle win_handle, uint32_t width, uint32_t height) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width > 1000000u || height > 1000000u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    win->min_width = width;
    win->min_height = height;
    return BW_OK;
}

int32_t bw_window_set_max_size(bw_handle win_handle, uint32_t width, uint32_t height) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width > 1000000u || height > 1000000u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    win->max_width = width;
    win->max_height = height;
    return BW_OK;
}

int32_t bw_window_set_resizable(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    LONG_PTR style = GetWindowLongPtrW(win->hwnd, GWL_STYLE);
    if (enabled != 0u) {
        style |= (LONG_PTR)(WS_THICKFRAME | WS_MAXIMIZEBOX);
    } else {
        style &= ~(LONG_PTR)(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }
    SetWindowLongPtrW(win->hwnd, GWL_STYLE, style);
    SetWindowPos(win->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return BW_OK;
}

int32_t bw_window_set_decorations(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    LONG_PTR style = GetWindowLongPtrW(win->hwnd, GWL_STYLE);
    LONG_PTR frame = (LONG_PTR)(WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME);
    if (enabled != 0u) {
        style |= frame;
    } else {
        style &= ~frame;
    }
    SetWindowLongPtrW(win->hwnd, GWL_STYLE, style);
    SetWindowPos(win->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return BW_OK;
}

int32_t bw_window_set_always_on_top(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    HWND after = enabled != 0u ? HWND_TOPMOST : HWND_NOTOPMOST;
    if (SetWindowPos(win->hwnd, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_window_set_skip_taskbar(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    LONG_PTR ex = GetWindowLongPtrW(win->hwnd, GWL_EXSTYLE);
    if (enabled != 0u) {
        ex |= (LONG_PTR)WS_EX_TOOLWINDOW;
        ex &= ~(LONG_PTR)WS_EX_APPWINDOW;
    } else {
        ex &= ~(LONG_PTR)WS_EX_TOOLWINDOW;
        ex |= (LONG_PTR)WS_EX_APPWINDOW;
    }
    SetWindowLongPtrW(win->hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(win->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return BW_OK;
}

int32_t bw_window_set_shadow(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    enum DWMNCRENDERINGPOLICY policy = enabled != 0u ? DWMNCRP_ENABLED : DWMNCRP_DISABLED;
    HRESULT hr = DwmSetWindowAttribute(win->hwnd, DWMWA_NCRENDERING_POLICY, &policy, (DWORD)sizeof(policy));
    if (FAILED(hr)) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_window_set_theme(bw_handle win_handle, uint32_t theme) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (theme > BW_THEME_DARK) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    win->theme = (int)theme;
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    uint32_t resolved = theme == BW_THEME_SYSTEM ? bw_system_theme_value() : theme;
    bw_apply_dark_title(win->hwnd, resolved);
    return BW_OK;
}

int32_t bw_window_start_dragging(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    ReleaseCapture();
    SendMessageW(win->hwnd, WM_NCLBUTTONDOWN, (WPARAM)HTCAPTION, 0);
    return BW_OK;
}

int32_t bw_window_open_devtools(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->webview == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    HRESULT hr = ICoreWebView2_OpenDevToolsWindow(win->webview);
    return SUCCEEDED(hr) ? BW_OK : BW_ERR_WINDOW_FAILED;
}

int32_t bw_window_get_rect(bw_handle win_handle, bw_rect *out) {
    if (out == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    memset(out, 0, sizeof(*out));
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    RECT rc;
    if (GetWindowRect(win->hwnd, &rc) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    int64_t w = (int64_t)rc.right - (int64_t)rc.left;
    int64_t h = (int64_t)rc.bottom - (int64_t)rc.top;
    out->x = (int32_t)rc.left;
    out->y = (int32_t)rc.top;
    out->width = w > 0 ? (uint32_t)w : 0u;
    out->height = h > 0 ? (uint32_t)h : 0u;
    return BW_OK;
}

uint32_t bw_window_get_scale_x100(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL || win->hwnd == NULL) {
        return 0u;
    }
    UINT dpi = GetDpiForWindow(win->hwnd);
    if (dpi == 0u) {
        dpi = 96u;
    }
    uint64_t scaled = ((uint64_t)dpi * 100u + 48u) / 96u;
    if (scaled == 0u) {
        return 100u;
    }
    return (uint32_t)scaled;
}

uint32_t bw_window_get_theme(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return 0u;
    }
    return (uint32_t)win->theme;
}

uint32_t bw_window_monitor_count(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return 0u;
    }
    BwMonitorEnumCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.target = UINT32_MAX;
    EnumDisplayMonitors(NULL, NULL, bw_monitor_enum_cb, (LPARAM)(uintptr_t)&ctx);
    return ctx.count;
}

int32_t bw_window_get_monitor(bw_handle win_handle, uint32_t index, bw_monitor_info *out) {
    if (out == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    memset(out, 0, sizeof(*out));
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    BwMonitorEnumCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.target = index;
    EnumDisplayMonitors(NULL, NULL, bw_monitor_enum_cb, (LPARAM)(uintptr_t)&ctx);
    if (ctx.found == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    out->x = ctx.x;
    out->y = ctx.y;
    out->width = ctx.width;
    out->height = ctx.height;
    out->scale_x100 = ctx.scale_x100;
    out->is_primary = ctx.is_primary;
    return BW_OK;
}

int32_t bw_window_set_close_intercept(bw_handle win_handle, uint32_t enabled) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    win->close_intercept = enabled != 0u ? 1 : 0;
    return BW_OK;
}

int32_t bw_window_wake(bw_handle win_handle) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (PostMessageW(win->hwnd, WM_NULL, 0, 0) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_dialog_open_file(bw_handle win_handle, const uint8_t *title, uint64_t title_len, uint32_t multiple, uint32_t directory, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title == NULL && title_len > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TITLE_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    wchar_t *title_w = NULL;
    if (title_len > 0u && bw_utf8_to_wide_alloc(title, title_len, &title_w, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (directory != 0u) {
        BROWSEINFOW bi;
        memset(&bi, 0, sizeof(bi));
        bi.hwndOwner = win->hwnd;
        bi.lpszTitle = title_w != NULL ? title_w : L"Select Folder";
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
        free(title_w);
        if (pidl == NULL) {
            return BW_OK;
        }
        wchar_t *folder = (wchar_t *)calloc((size_t)BW_DIALOG_PATH_CHARS, sizeof(wchar_t));
        if (folder == NULL) {
            CoTaskMemFree((LPVOID)(uintptr_t)pidl);
            return BW_ERR_WINDOW_FAILED;
        }
        BOOL got = SHGetPathFromIDListW(pidl, folder);
        CoTaskMemFree((LPVOID)(uintptr_t)pidl);
        if (got == 0) {
            free(folder);
            return BW_ERR_WINDOW_FAILED;
        }
        uint8_t *utf8 = NULL;
        uint64_t utf8_len = 0u;
        if (bw_wide_to_utf8_alloc(folder, &utf8, &utf8_len) == 0) {
            free(folder);
            return BW_ERR_WINDOW_FAILED;
        }
        free(folder);
        int32_t rc = bw_write_out_bytes(utf8, utf8_len, out_buf, out_cap, out_len);
        free(utf8);
        return rc;
    }
    wchar_t *filebuf = (wchar_t *)calloc((size_t)BW_DIALOG_PATH_CHARS + 2u, sizeof(wchar_t));
    if (filebuf == NULL) {
        free(title_w);
        return BW_ERR_WINDOW_FAILED;
    }
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = (DWORD)sizeof(ofn);
    ofn.hwndOwner = win->hwnd;
    ofn.lpstrFilter = L"All Files\0*.*\0\0";
    ofn.lpstrFile = filebuf;
    ofn.nMaxFile = BW_DIALOG_PATH_CHARS;
    ofn.lpstrTitle = title_w != NULL ? title_w : L"Open";
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (multiple != 0u) {
        ofn.Flags |= OFN_ALLOWMULTISELECT;
    }
    BOOL ok = GetOpenFileNameW(&ofn);
    free(title_w);
    if (ok == 0) {
        DWORD err = CommDlgExtendedError();
        free(filebuf);
        if (err == 0u) {
            return BW_OK;
        }
        return BW_ERR_WINDOW_FAILED;
    }
    uint8_t *utf8 = NULL;
    uint64_t utf8_len = 0u;
    if (bw_open_result_to_utf8(filebuf, BW_DIALOG_PATH_CHARS, &utf8, &utf8_len) == 0) {
        free(filebuf);
        return BW_ERR_WINDOW_FAILED;
    }
    free(filebuf);
    int32_t rc = bw_write_out_bytes(utf8, utf8_len, out_buf, out_cap, out_len);
    free(utf8);
    return rc;
}

int32_t bw_dialog_save_file(bw_handle win_handle, const uint8_t *title, uint64_t title_len, const uint8_t *default_name, uint64_t default_name_len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((title == NULL && title_len > 0u) || (default_name == NULL && default_name_len > 0u)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TITLE_BYTES || default_name_len > BW_MAX_TITLE_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    wchar_t *title_w = NULL;
    if (title_len > 0u && bw_utf8_to_wide_alloc(title, title_len, &title_w, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *name_w = NULL;
    if (default_name_len > 0u && bw_utf8_to_wide_alloc(default_name, default_name_len, &name_w, NULL) == 0) {
        free(title_w);
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *filebuf = (wchar_t *)calloc((size_t)BW_DIALOG_PATH_CHARS + 2u, sizeof(wchar_t));
    if (filebuf == NULL) {
        free(title_w);
        free(name_w);
        return BW_ERR_WINDOW_FAILED;
    }
    if (name_w != NULL) {
        size_t nlen = wcslen(name_w);
        if (nlen >= (size_t)BW_DIALOG_PATH_CHARS) {
            free(title_w);
            free(name_w);
            free(filebuf);
            return BW_ERR_INVALID_PAYLOAD;
        }
        memcpy(filebuf, name_w, (nlen + 1u) * sizeof(wchar_t));
    }
    free(name_w);
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = (DWORD)sizeof(ofn);
    ofn.hwndOwner = win->hwnd;
    ofn.lpstrFilter = L"All Files\0*.*\0\0";
    ofn.lpstrFile = filebuf;
    ofn.nMaxFile = BW_DIALOG_PATH_CHARS;
    ofn.lpstrTitle = title_w != NULL ? title_w : L"Save";
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    BOOL ok = GetSaveFileNameW(&ofn);
    free(title_w);
    if (ok == 0) {
        DWORD err = CommDlgExtendedError();
        free(filebuf);
        if (err == 0u) {
            return BW_OK;
        }
        return BW_ERR_WINDOW_FAILED;
    }
    uint8_t *utf8 = NULL;
    uint64_t utf8_len = 0u;
    if (bw_wide_to_utf8_alloc(filebuf, &utf8, &utf8_len) == 0) {
        free(filebuf);
        return BW_ERR_WINDOW_FAILED;
    }
    free(filebuf);
    int32_t rc = bw_write_out_bytes(utf8, utf8_len, out_buf, out_cap, out_len);
    free(utf8);
    return rc;
}

int32_t bw_dialog_message(bw_handle win_handle, const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len, uint32_t kind) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if ((title == NULL && title_len > 0u) || (body == NULL && body_len > 0u)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TITLE_BYTES || body_len > BW_MAX_BODY_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    UINT flags = MB_OK | MB_SETFOREGROUND;
    if (kind == BW_DIALOG_INFO) {
        flags |= MB_ICONINFORMATION;
    } else if (kind == BW_DIALOG_WARNING) {
        flags |= MB_ICONWARNING;
    } else if (kind == BW_DIALOG_ERROR) {
        flags |= MB_ICONERROR;
    } else {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *title_w = NULL;
    if (title_len > 0u && bw_utf8_to_wide_alloc(title, title_len, &title_w, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *body_w = NULL;
    if (body_len > 0u && bw_utf8_to_wide_alloc(body, body_len, &body_w, NULL) == 0) {
        free(title_w);
        return BW_ERR_INVALID_PAYLOAD;
    }
    int r = MessageBoxW(win->hwnd, body_w != NULL ? body_w : L"", title_w != NULL ? title_w : L"", flags);
    free(title_w);
    free(body_w);
    if (r == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_clipboard_read(uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (OpenClipboard(NULL) == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    HGLOBAL mem = (HGLOBAL)GetClipboardData(CF_UNICODETEXT);
    if (mem == NULL) {
        CloseClipboard();
        return BW_OK;
    }
    wchar_t *w = (wchar_t *)GlobalLock(mem);
    if (w == NULL) {
        CloseClipboard();
        return BW_ERR_WINDOW_FAILED;
    }
    uint8_t *utf8 = NULL;
    uint64_t utf8_len = 0u;
    int ok = bw_wide_to_utf8_alloc(w, &utf8, &utf8_len);
    GlobalUnlock(mem);
    CloseClipboard();
    if (ok == 0) {
        free(utf8);
        return BW_ERR_WINDOW_FAILED;
    }
    int32_t rc = bw_write_out_bytes(utf8, utf8_len, out_buf, out_cap, out_len);
    free(utf8);
    return rc;
}

int32_t bw_clipboard_write(const uint8_t *text, uint64_t text_len) {
    if (text == NULL && text_len > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (text_len > 16u * 1024u * 1024u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *wide = NULL;
    int wlen = 0;
    if (bw_utf8_to_wide_alloc(text, text_len, &wide, &wlen) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (OpenClipboard(NULL) == 0) {
        free(wide);
        return BW_ERR_WINDOW_FAILED;
    }
    int32_t rc = BW_OK;
    if (EmptyClipboard() == 0) {
        rc = BW_ERR_WINDOW_FAILED;
    } else {
        SIZE_T bytes = ((SIZE_T)wlen + 1u) * sizeof(wchar_t);
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (mem == NULL) {
            rc = BW_ERR_WINDOW_FAILED;
        } else {
            void *dst = GlobalLock(mem);
            if (dst == NULL) {
                GlobalFree(mem);
                rc = BW_ERR_WINDOW_FAILED;
            } else {
                memcpy(dst, wide, (size_t)bytes);
                GlobalUnlock(mem);
                if (SetClipboardData(CF_UNICODETEXT, mem) == NULL) {
                    GlobalFree(mem);
                    rc = BW_ERR_WINDOW_FAILED;
                }
            }
        }
    }
    CloseClipboard();
    free(wide);
    return rc;
}

int32_t bw_notify_send(const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len) {
    if ((title == NULL && title_len > 0u) || (body == NULL && body_len > 0u)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > 4096u || body_len > 65535u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *title_w = NULL;
    if (title_len > 0u && bw_utf8_to_wide_alloc(title, title_len, &title_w, NULL) == 0) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    wchar_t *body_w = NULL;
    if (body_len > 0u && bw_utf8_to_wide_alloc(body, body_len, &body_w, NULL) == 0) {
        free(title_w);
        return BW_ERR_INVALID_PAYLOAD;
    }
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = (DWORD)sizeof(nid);
    nid.hWnd = GetForegroundWindow();
    if (nid.hWnd == NULL) {
        nid.hWnd = GetDesktopWindow();
    }
    nid.uID = 0x4257u;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    nid.uTimeout = 5000u;
    bw_copy_wide_bounded(nid.szInfoTitle, 64u, title_w);
    bw_copy_wide_bounded(nid.szInfo, 256u, body_w);
    free(title_w);
    free(body_w);
    BOOL ok = Shell_NotifyIconW(NIM_MODIFY, &nid);
    if (ok == 0) {
        ok = Shell_NotifyIconW(NIM_ADD, &nid);
    }
    if (ok == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    return BW_OK;
}

int32_t bw_tray_set(bw_handle win_handle, const uint8_t *tooltip, uint64_t tooltip_len, const uint8_t *menu_json, uint64_t menu_json_len) {
    BwWindow *win = bw_handle_to_window(win_handle);
    if (win == NULL) {
        return BW_ERR_INVALID_HANDLE;
    }
    if ((tooltip == NULL && tooltip_len > 0u) || (menu_json == NULL && menu_json_len > 0u)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (tooltip_len > BW_MAX_TITLE_BYTES || menu_json_len > 65536u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (win->hwnd == NULL) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (tooltip_len == 0u && menu_json_len == 0u) {
        if (win->tray_active != 0) {
            Shell_NotifyIconW(NIM_DELETE, &win->tray_nid);
            memset(&win->tray_nid, 0, sizeof(win->tray_nid));
            win->tray_active = 0;
        }
        return BW_OK;
    }
    wchar_t *tip_w = NULL;
    if (tooltip_len > 0u) {
        if (bw_utf8_to_wide_alloc(tooltip, tooltip_len, &tip_w, NULL) == 0) {
            return BW_ERR_INVALID_PAYLOAD;
        }
    }
    if (menu_json_len > 0u && bw_check_text_utf8(menu_json, menu_json_len) == 0) {
        free(tip_w);
        return BW_ERR_INVALID_PAYLOAD;
    }
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = (DWORD)sizeof(nid);
    nid.hWnd = win->hwnd;
    nid.uID = 1u;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    nid.uCallbackMessage = BW_TRAY_CALLBACK_MSG;
    nid.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    if (tip_w != NULL) {
        bw_copy_wide_bounded(nid.szTip, 128u, tip_w);
    } else {
        bw_copy_wide_bounded(nid.szTip, 128u, L"bloody-web");
    }
    free(tip_w);
    BOOL ok = 0;
    if (win->tray_active != 0) {
        ok = Shell_NotifyIconW(NIM_MODIFY, &nid);
        if (ok == 0) {
            ok = Shell_NotifyIconW(NIM_ADD, &nid);
        }
    } else {
        ok = Shell_NotifyIconW(NIM_ADD, &nid);
    }
    if (ok == 0) {
        return BW_ERR_WINDOW_FAILED;
    }
    win->tray_nid = nid;
    win->tray_active = 1;
    return BW_OK;
}

#else

uint32_t bw_abi_version(void) {
    return 1u;
}

bw_handle bw_window_create(uint32_t width, uint32_t height, uint32_t flags, const uint8_t *title, uint64_t title_len, const uint8_t *url, uint64_t url_len) {
    (void)width;
    (void)height;
    (void)flags;
    (void)title;
    (void)title_len;
    (void)url;
    (void)url_len;
    return 0u;
}

uint32_t bw_window_pump(bw_handle win) {
    (void)win;
    return 0u;
}

uint32_t bw_window_poll_event(bw_handle win, bw_event *out) {
    (void)win;
    if (out != NULL) {
        out->kind = BW_EVENT_NONE;
        out->flags = 0u;
        out->width = 0u;
        out->height = 0u;
        out->window_id = 0u;
        out->payload_len = 0u;
    }
    return 0u;
}

int32_t bw_window_eval_js(bw_handle win, const uint8_t *script, uint64_t script_len) {
    (void)win;
    (void)script;
    (void)script_len;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_navigate(bw_handle win, const uint8_t *url, uint64_t url_len) {
    (void)win;
    (void)url;
    (void)url_len;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_title(bw_handle win, const uint8_t *title, uint64_t title_len) {
    (void)win;
    (void)title;
    (void)title_len;
    return BW_ERR_INVALID_HANDLE;
}

uint64_t bw_window_native_view(bw_handle win) {
    (void)win;
    return 0u;
}

void bw_window_destroy(bw_handle win) {
    (void)win;
}

int32_t bw_window_set_protocol_handler(bw_handle win, bw_protocol_callback cb, void *ctx) {
    (void)win;
    (void)cb;
    (void)ctx;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_ipc_handler(bw_handle win, bw_ipc_callback cb, void *ctx) {
    (void)win;
    (void)cb;
    (void)ctx;
    return BW_ERR_INVALID_HANDLE;
}

uint32_t bw_window_poll_protocol_request(bw_handle win, uint64_t *out_req_id, uint8_t *url_buf, uint64_t url_cap, uint64_t *out_url_len) {
    (void)win;
    (void)url_buf;
    (void)url_cap;
    if (out_req_id != NULL) {
        *out_req_id = 0u;
    }
    if (out_url_len != NULL) {
        *out_url_len = 0u;
    }
    return BW_POLL_INVALID;
}

int32_t bw_window_respond_protocol(bw_handle win, uint64_t req_id, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len) {
    (void)win;
    (void)req_id;
    (void)status;
    (void)mime;
    (void)mime_len;
    (void)csp;
    (void)csp_len;
    (void)body;
    (void)body_len;
    return BW_ERR_INVALID_HANDLE;
}

uint32_t bw_window_poll_ipc(bw_handle win, uint64_t *out_call_id, uint8_t *origin_buf, uint64_t origin_cap, uint64_t *out_origin_len, uint8_t *body_buf, uint64_t body_cap, uint64_t *out_body_len) {
    (void)win;
    (void)origin_buf;
    (void)origin_cap;
    (void)body_buf;
    (void)body_cap;
    if (out_call_id != NULL) {
        *out_call_id = 0u;
    }
    if (out_origin_len != NULL) {
        *out_origin_len = 0u;
    }
    if (out_body_len != NULL) {
        *out_body_len = 0u;
    }
    return BW_POLL_INVALID;
}

int32_t bw_window_respond_ipc(bw_handle win, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    (void)win;
    (void)call_id;
    (void)ok;
    (void)body;
    (void)body_len;
    return BW_ERR_INVALID_HANDLE;
}

uint32_t bw_abi_features(void) {
    return 0u;
}

int32_t bw_window_show(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_hide(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_focus(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_minimize(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_unminimize(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_maximize(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_unmaximize(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_fullscreen(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_center(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_size(bw_handle win, uint32_t width, uint32_t height) {
    (void)win;
    (void)width;
    (void)height;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_position(bw_handle win, int32_t x, int32_t y) {
    (void)win;
    (void)x;
    (void)y;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_min_size(bw_handle win, uint32_t width, uint32_t height) {
    (void)win;
    (void)width;
    (void)height;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_max_size(bw_handle win, uint32_t width, uint32_t height) {
    (void)win;
    (void)width;
    (void)height;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_resizable(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_decorations(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_always_on_top(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_skip_taskbar(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_shadow(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_theme(bw_handle win, uint32_t theme) {
    (void)win;
    (void)theme;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_start_dragging(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_open_devtools(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_get_rect(bw_handle win, bw_rect *out) {
    (void)win;
    if (out != NULL) {
        out->x = 0;
        out->y = 0;
        out->width = 0u;
        out->height = 0u;
    }
    return BW_ERR_INVALID_HANDLE;
}

uint32_t bw_window_get_scale_x100(bw_handle win) {
    (void)win;
    return 0u;
}

uint32_t bw_window_get_theme(bw_handle win) {
    (void)win;
    return 0u;
}

uint32_t bw_window_monitor_count(bw_handle win) {
    (void)win;
    return 0u;
}

int32_t bw_window_get_monitor(bw_handle win, uint32_t index, bw_monitor_info *out) {
    (void)win;
    (void)index;
    if (out != NULL) {
        out->x = 0;
        out->y = 0;
        out->width = 0u;
        out->height = 0u;
        out->scale_x100 = 0u;
        out->is_primary = 0u;
    }
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_set_close_intercept(bw_handle win, uint32_t enabled) {
    (void)win;
    (void)enabled;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_window_wake(bw_handle win) {
    (void)win;
    return BW_ERR_INVALID_HANDLE;
}

int32_t bw_dialog_open_file(bw_handle win, const uint8_t *title, uint64_t title_len, uint32_t multiple, uint32_t directory, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    (void)win;
    (void)title;
    (void)title_len;
    (void)multiple;
    (void)directory;
    (void)out_buf;
    (void)out_cap;
    if (out_len != NULL) {
        *out_len = 0u;
    }
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_dialog_save_file(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *default_name, uint64_t default_name_len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    (void)win;
    (void)title;
    (void)title_len;
    (void)default_name;
    (void)default_name_len;
    (void)out_buf;
    (void)out_cap;
    if (out_len != NULL) {
        *out_len = 0u;
    }
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_dialog_message(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len, uint32_t kind) {
    (void)win;
    (void)title;
    (void)title_len;
    (void)body;
    (void)body_len;
    (void)kind;
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_clipboard_read(uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    (void)out_buf;
    (void)out_cap;
    if (out_len != NULL) {
        *out_len = 0u;
    }
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_clipboard_write(const uint8_t *text, uint64_t text_len) {
    (void)text;
    (void)text_len;
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_notify_send(const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len) {
    (void)title;
    (void)title_len;
    (void)body;
    (void)body_len;
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_tray_set(bw_handle win, const uint8_t *tooltip, uint64_t tooltip_len, const uint8_t *menu_json, uint64_t menu_json_len) {
    (void)win;
    (void)tooltip;
    (void)tooltip_len;
    (void)menu_json;
    (void)menu_json_len;
    return BW_ERR_NOT_IMPLEMENTED;
}

#endif
