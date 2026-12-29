// Linux GTK3 + WebKit2GTK 4.1 C23 shim implementing the flat bw_abi contract.
// Loads GTK, WebKit, GLib, and GObject dynamically at runtime without distro headers or rpaths.
#define _POSIX_C_SOURCE 200809L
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
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#define BW_MAX_WINDOWS 32u
#define BW_EVENT_RING_CAP 64u
#define BW_PROTO_QUEUE_CAP 64u
#define BW_IPC_QUEUE_CAP 64u
#define BW_TEXT_MAX 65536u
#define BW_URI_MAX 65536u
#define BW_SCRIPT_MAX 4194304u
#define BW_BODY_MAX 33554432u
#define BW_CT_MAX 512u
#define BW_CSP_MAX 8192u
#define BW_ORIGIN_MAX 1024u
#define BW_TOKEN_BYTES 16u
#define BW_TOKEN_LEN 32u
#define BW_TOKEN_SIZE 33u
#define BW_DOC_NONCE_MAX 48u
#define BW_DOC_NONCE_SIZE 49u
#define BW_INJECT_TOP_FRAME 1
#define BW_USER_SCRIPT_DOCUMENT_START 0
#define BW_SOUP_HEADERS_RESPONSE 1

typedef void (*BwSignalHandler)(void);
typedef void (*BwAsyncCallback)(void *source, void *res, void *data);
typedef void (*BwUriSchemeCallback)(void *request, void *user_data);

typedef struct BwApi {
    void *(*g_object_ref)(void *object);
    void (*g_object_unref)(void *object);
    void (*g_free)(void *mem);
    void (*g_error_free)(void *error);
    void *(*g_bytes_new)(const void *data, size_t size);
    void (*g_bytes_unref)(void *bytes);
    void *(*g_memory_input_stream_new_from_bytes)(void *bytes);
    int (*g_main_context_iteration)(void *context, int may_block);
    unsigned long (*g_signal_connect_data)(void *instance, const char *signal, BwSignalHandler handler, void *data, void *destroy_notify, int connect_flags);
    int (*gtk_init_check)(int *argc, char ***argv);
    void *(*gtk_window_new)(int window_type);
    void (*gtk_window_set_default_size)(void *window, int width, int height);
    void (*gtk_window_set_title)(void *window, const char *title);
    void (*gtk_window_set_resizable)(void *window, int resizable);
    void (*gtk_container_add)(void *container, void *widget);
    void (*gtk_widget_show_all)(void *widget);
    void (*gtk_widget_destroy)(void *widget);
    void *(*webkit_web_context_new)(void);
    void *(*webkit_web_context_get_security_manager)(void *context);
    void (*webkit_web_context_register_uri_scheme)(void *context, const char *scheme, BwUriSchemeCallback callback, void *user_data, void *destroy_notify);
    void (*webkit_security_manager_register_uri_scheme_as_secure)(void *manager, const char *scheme);
    void (*webkit_security_manager_register_uri_scheme_as_cors_enabled)(void *manager, const char *scheme);
    void *(*webkit_web_view_new_with_context)(void *context);
    void *(*webkit_web_view_get_user_content_manager)(void *web_view);
    const char *(*webkit_web_view_get_uri)(void *web_view);
    void (*webkit_web_view_load_uri)(void *web_view, const char *uri);
    void (*webkit_web_view_run_javascript)(void *web_view, const char *script, void *cancellable, BwAsyncCallback callback, void *user_data);
    void *(*webkit_web_view_run_javascript_finish)(void *web_view, void *result, void **error);
    void (*webkit_javascript_result_unref)(void *result);
    void *(*webkit_javascript_result_get_js_value)(void *result);
    char *(*jsc_value_to_string)(void *value);
    int (*webkit_user_content_manager_register_script_message_handler)(void *manager, const char *name);
    void (*webkit_user_content_manager_unregister_script_message_handler)(void *manager, const char *name);
    void (*webkit_user_content_manager_add_script)(void *manager, void *script);
    void (*webkit_user_content_manager_remove_all_scripts)(void *manager);
    void *(*webkit_user_script_new)(const char *source, int injected_frames, int injection_time, const char *const *whitelist, const char *const *blacklist);
    void (*webkit_user_script_unref)(void *script);
    const char *(*webkit_uri_scheme_request_get_uri)(void *request);
    const char *(*webkit_uri_scheme_request_get_http_method)(void *request);
    void (*webkit_uri_scheme_request_finish)(void *request, void *stream, int64_t stream_length, const char *content_type);
    void *(*webkit_uri_scheme_response_new)(void *stream, int64_t stream_length);
    void (*webkit_uri_scheme_response_set_status)(void *response, uint32_t status_code, const char *reason_phrase);
    void (*webkit_uri_scheme_response_set_content_type)(void *response, const char *content_type);
    void (*webkit_uri_scheme_response_set_http_headers)(void *response, void *headers);
    void (*webkit_uri_scheme_request_finish_with_response)(void *request, void *response);
    void *(*soup_message_headers_new)(int type);
    void (*soup_message_headers_append)(void *hdrs, const char *name, const char *value);
    void (*soup_message_headers_unref)(void *hdrs);
    void (*g_object_set)(void *object, const char *first_property_name, ...);
    void *(*g_main_context_default)(void);
    void (*g_main_context_wakeup)(void *context);
    void (*g_slist_free)(void *list);
    void (*gtk_widget_show)(void *widget);
    void (*gtk_widget_hide)(void *widget);
    void (*gtk_window_present)(void *window);
    void (*gtk_window_iconify)(void *window);
    void (*gtk_window_deiconify)(void *window);
    void (*gtk_window_maximize)(void *window);
    void (*gtk_window_unmaximize)(void *window);
    void (*gtk_window_fullscreen)(void *window);
    void (*gtk_window_unfullscreen)(void *window);
    void (*gtk_window_set_position)(void *window, int position);
    int (*gtk_window_get_position)(void *window, int *root_x, int *root_y);
    void (*gtk_window_move)(void *window, int x, int y);
    void (*gtk_window_resize)(void *window, int width, int height);
    void (*gtk_window_get_size)(void *window, int *width, int *height);
    void (*gtk_window_set_geometry_hints)(void *window, void *geometry_widget, const void *geometry, int geom_mask);
    void (*gtk_window_set_decorated)(void *window, int setting);
    void (*gtk_window_set_keep_above)(void *window, int setting);
    void (*gtk_window_set_skip_taskbar_hint)(void *window, int setting);
    void (*gtk_window_begin_move_drag)(void *window, int button, int root_x, int root_y, uint32_t timestamp);
    void *(*gtk_widget_get_window)(void *widget);
    void *(*gtk_settings_get_default)(void);
    void *(*gtk_clipboard_get_for_display)(void *display, void *atom);
    char *(*gtk_clipboard_wait_for_text)(void *clipboard);
    void (*gtk_clipboard_set_text)(void *clipboard, const char *text, int len);
    void (*gtk_clipboard_store)(void *clipboard);
    void *(*gtk_file_chooser_dialog_new)(const char *title, void *parent, int action, const char *first_button_text, ...);
    void (*gtk_file_chooser_set_select_multiple)(void *chooser, int select_multiple);
    void (*gtk_file_chooser_set_current_name)(void *chooser, const char *name);
    void (*gtk_file_chooser_set_do_overwrite_confirmation)(void *chooser, int do_overwrite_confirmation);
    char *(*gtk_file_chooser_get_filename)(void *chooser);
    void *(*gtk_file_chooser_get_filenames)(void *chooser);
    int (*gtk_dialog_run)(void *dialog);
    void *(*gtk_message_dialog_new)(void *parent, int flags, int type, int buttons, const char *message, ...);
    void *(*gdk_display_get_default)(void);
    void *(*gdk_atom_intern_static_string)(const char *atom_name);
    int (*gdk_display_get_n_monitors)(void *display);
    void *(*gdk_display_get_monitor)(void *display, int monitor_num);
    void (*gdk_monitor_get_geometry)(void *monitor, void *geometry);
    int (*gdk_monitor_get_scale_factor)(void *monitor);
    int (*gdk_monitor_is_primary)(void *monitor);
    int (*gdk_window_get_scale_factor)(void *window);
    void *(*webkit_web_view_get_inspector)(void *web_view);
    void (*webkit_web_inspector_show)(void *inspector);
    int (*notify_init)(const char *app_name);
    void *(*notify_notification_new)(const char *summary, const char *body, const char *icon);
    int (*notify_notification_show)(void *notification, void **error);
} BwApi;

typedef struct BwAllocation {
    int x;
    int y;
    int width;
    int height;
} BwAllocation;

typedef struct BwGdkRect {
    int x;
    int y;
    int width;
    int height;
} BwGdkRect;

typedef struct BwGeometry {
    int min_width;
    int min_height;
    int max_width;
    int max_height;
    int base_width;
    int base_height;
    int width_inc;
    int height_inc;
    double min_aspect;
    double max_aspect;
    int base_x;
    int base_y;
    int gravity;
} BwGeometry;

typedef struct BwList {
    void *data;
    struct BwList *next;
} BwList;

typedef struct BwProtoPending {
    int in_use;
    int delivered;
    uint64_t request_id;
    void *request;
    uint8_t *url;
    uint64_t url_len;
} BwProtoPending;

typedef struct BwIpcPending {
    int in_use;
    int delivered;
    uint64_t call_id;
    uint64_t js_seq;
    char doc_nonce[BW_DOC_NONCE_SIZE];
    uint8_t *origin;
    uint64_t origin_len;
    uint8_t *body;
    uint64_t body_len;
} BwIpcPending;

typedef struct BwEventRing {
    bw_event items[BW_EVENT_RING_CAP];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} BwEventRing;

typedef struct BwWindow {
    bw_handle handle;
    int alive;
    int closing;
    uint32_t width;
    uint32_t height;
    void *gtk_window;
    void *webview;
    void *ucm;
    void *context;
    char ipc_token[BW_TOKEN_SIZE];
    BwEventRing events;
    BwProtoPending proto_slots[BW_PROTO_QUEUE_CAP];
    BwIpcPending ipc_slots[BW_IPC_QUEUE_CAP];
    uint64_t next_protocol_id;
    uint64_t next_call_id;
    bw_protocol_callback protocol_cb;
    void *protocol_ctx;
    bw_ipc_callback ipc_cb;
    void *ipc_ctx;
    uint32_t theme;
    int close_intercept;
    uint32_t min_width;
    uint32_t min_height;
    uint32_t max_width;
    uint32_t max_height;
    char *tray_tooltip;
    char *tray_menu;
} BwWindow;

typedef struct BwSlot {
    uint32_t generation;
    int active;
    BwWindow *win;
} BwSlot;

static BwApi g_api;
static int g_api_loaded = 0;
static int g_api_ok = 0;
static int g_gtk_inited = 0;
static BwSlot g_slots[BW_MAX_WINDOWS];
static void *g_clipboard_atom = NULL;
static int g_notify_ready = 0;

static int bw_bind_req(void *lib, const char *name, void *slot, size_t slot_size) {
    if (lib == NULL || name == NULL || slot == NULL) return 0;
    if (slot_size > sizeof(void *)) return 0;
    void *sym = dlsym(lib, name);
    if (sym == NULL) return 0;
    memset(slot, 0, slot_size);
    memcpy(slot, &sym, slot_size);
    return 1;
}

static void bw_bind_opt(void *lib, const char *name, void *slot, size_t slot_size) {
    if (lib == NULL || name == NULL || slot == NULL) return;
    if (slot_size > sizeof(void *)) return;
    void *sym = dlsym(lib, name);
    if (sym == NULL) return;
    memset(slot, 0, slot_size);
    memcpy(slot, &sym, slot_size);
}

static int bw_api_load(void) {
    if (g_api_loaded != 0) return g_api_ok;
    g_api_loaded = 1;
    g_api_ok = 0;
    void *gtk = dlopen("libgtk-3.so.0", RTLD_NOW | RTLD_LOCAL);
    if (gtk == NULL) return 0;
    void *webkit = dlopen("libwebkit2gtk-4.1.so.0", RTLD_NOW | RTLD_LOCAL);
    if (webkit == NULL) return 0;
    void *gobj = dlopen("libgobject-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (gobj == NULL) return 0;
    void *glib = dlopen("libglib-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (glib == NULL) return 0;
    void *gio = dlopen("libgio-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    void *jsc = dlopen("libjavascriptcoregtk-4.1.so.0", RTLD_NOW | RTLD_LOCAL);
    void *gio_lib = gio != NULL ? gio : gtk;
    void *jsc_lib = jsc != NULL ? jsc : webkit;
    if (!bw_bind_req(gobj, "g_object_ref", &g_api.g_object_ref, sizeof(g_api.g_object_ref))) return 0;
    if (!bw_bind_req(gobj, "g_object_unref", &g_api.g_object_unref, sizeof(g_api.g_object_unref))) return 0;
    if (!bw_bind_req(gobj, "g_signal_connect_data", &g_api.g_signal_connect_data, sizeof(g_api.g_signal_connect_data))) return 0;
    if (!bw_bind_req(glib, "g_free", &g_api.g_free, sizeof(g_api.g_free))) return 0;
    if (!bw_bind_req(glib, "g_error_free", &g_api.g_error_free, sizeof(g_api.g_error_free))) return 0;
    if (!bw_bind_req(glib, "g_bytes_new", &g_api.g_bytes_new, sizeof(g_api.g_bytes_new))) return 0;
    if (!bw_bind_req(glib, "g_bytes_unref", &g_api.g_bytes_unref, sizeof(g_api.g_bytes_unref))) return 0;
    if (!bw_bind_req(glib, "g_main_context_iteration", &g_api.g_main_context_iteration, sizeof(g_api.g_main_context_iteration))) return 0;
    if (!bw_bind_req(gio_lib, "g_memory_input_stream_new_from_bytes", &g_api.g_memory_input_stream_new_from_bytes, sizeof(g_api.g_memory_input_stream_new_from_bytes))) return 0;
    if (!bw_bind_req(gtk, "gtk_init_check", &g_api.gtk_init_check, sizeof(g_api.gtk_init_check))) return 0;
    if (!bw_bind_req(gtk, "gtk_window_new", &g_api.gtk_window_new, sizeof(g_api.gtk_window_new))) return 0;
    if (!bw_bind_req(gtk, "gtk_window_set_default_size", &g_api.gtk_window_set_default_size, sizeof(g_api.gtk_window_set_default_size))) return 0;
    if (!bw_bind_req(gtk, "gtk_window_set_title", &g_api.gtk_window_set_title, sizeof(g_api.gtk_window_set_title))) return 0;
    if (!bw_bind_req(gtk, "gtk_container_add", &g_api.gtk_container_add, sizeof(g_api.gtk_container_add))) return 0;
    if (!bw_bind_req(gtk, "gtk_widget_show_all", &g_api.gtk_widget_show_all, sizeof(g_api.gtk_widget_show_all))) return 0;
    if (!bw_bind_req(gtk, "gtk_widget_destroy", &g_api.gtk_widget_destroy, sizeof(g_api.gtk_widget_destroy))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_context_new", &g_api.webkit_web_context_new, sizeof(g_api.webkit_web_context_new))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_context_get_security_manager", &g_api.webkit_web_context_get_security_manager, sizeof(g_api.webkit_web_context_get_security_manager))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_context_register_uri_scheme", &g_api.webkit_web_context_register_uri_scheme, sizeof(g_api.webkit_web_context_register_uri_scheme))) return 0;
    if (!bw_bind_req(webkit, "webkit_security_manager_register_uri_scheme_as_secure", &g_api.webkit_security_manager_register_uri_scheme_as_secure, sizeof(g_api.webkit_security_manager_register_uri_scheme_as_secure))) return 0;
    if (!bw_bind_req(webkit, "webkit_security_manager_register_uri_scheme_as_cors_enabled", &g_api.webkit_security_manager_register_uri_scheme_as_cors_enabled, sizeof(g_api.webkit_security_manager_register_uri_scheme_as_cors_enabled))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_view_new_with_context", &g_api.webkit_web_view_new_with_context, sizeof(g_api.webkit_web_view_new_with_context))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_view_get_user_content_manager", &g_api.webkit_web_view_get_user_content_manager, sizeof(g_api.webkit_web_view_get_user_content_manager))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_view_load_uri", &g_api.webkit_web_view_load_uri, sizeof(g_api.webkit_web_view_load_uri))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_view_run_javascript", &g_api.webkit_web_view_run_javascript, sizeof(g_api.webkit_web_view_run_javascript))) return 0;
    if (!bw_bind_req(webkit, "webkit_web_view_run_javascript_finish", &g_api.webkit_web_view_run_javascript_finish, sizeof(g_api.webkit_web_view_run_javascript_finish))) return 0;
    if (!bw_bind_req(webkit, "webkit_javascript_result_unref", &g_api.webkit_javascript_result_unref, sizeof(g_api.webkit_javascript_result_unref))) return 0;
    if (!bw_bind_req(webkit, "webkit_javascript_result_get_js_value", &g_api.webkit_javascript_result_get_js_value, sizeof(g_api.webkit_javascript_result_get_js_value))) return 0;
    if (!bw_bind_req(jsc_lib, "jsc_value_to_string", &g_api.jsc_value_to_string, sizeof(g_api.jsc_value_to_string))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_content_manager_register_script_message_handler", &g_api.webkit_user_content_manager_register_script_message_handler, sizeof(g_api.webkit_user_content_manager_register_script_message_handler))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_content_manager_unregister_script_message_handler", &g_api.webkit_user_content_manager_unregister_script_message_handler, sizeof(g_api.webkit_user_content_manager_unregister_script_message_handler))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_content_manager_add_script", &g_api.webkit_user_content_manager_add_script, sizeof(g_api.webkit_user_content_manager_add_script))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_content_manager_remove_all_scripts", &g_api.webkit_user_content_manager_remove_all_scripts, sizeof(g_api.webkit_user_content_manager_remove_all_scripts))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_script_new", &g_api.webkit_user_script_new, sizeof(g_api.webkit_user_script_new))) return 0;
    if (!bw_bind_req(webkit, "webkit_user_script_unref", &g_api.webkit_user_script_unref, sizeof(g_api.webkit_user_script_unref))) return 0;
    if (!bw_bind_req(webkit, "webkit_uri_scheme_request_get_uri", &g_api.webkit_uri_scheme_request_get_uri, sizeof(g_api.webkit_uri_scheme_request_get_uri))) return 0;
    if (!bw_bind_req(webkit, "webkit_uri_scheme_request_finish", &g_api.webkit_uri_scheme_request_finish, sizeof(g_api.webkit_uri_scheme_request_finish))) return 0;
    void *soup = dlopen("libsoup-3.0.so.0", RTLD_NOW | RTLD_LOCAL);
    bw_bind_opt(webkit, "webkit_uri_scheme_request_get_http_method", &g_api.webkit_uri_scheme_request_get_http_method, sizeof(g_api.webkit_uri_scheme_request_get_http_method));
    bw_bind_opt(webkit, "webkit_web_view_get_uri", &g_api.webkit_web_view_get_uri, sizeof(g_api.webkit_web_view_get_uri));
    bw_bind_opt(gtk, "gtk_window_set_resizable", &g_api.gtk_window_set_resizable, sizeof(g_api.gtk_window_set_resizable));
    bw_bind_opt(webkit, "webkit_uri_scheme_response_new", &g_api.webkit_uri_scheme_response_new, sizeof(g_api.webkit_uri_scheme_response_new));
    bw_bind_opt(webkit, "webkit_uri_scheme_response_set_status", &g_api.webkit_uri_scheme_response_set_status, sizeof(g_api.webkit_uri_scheme_response_set_status));
    bw_bind_opt(webkit, "webkit_uri_scheme_response_set_content_type", &g_api.webkit_uri_scheme_response_set_content_type, sizeof(g_api.webkit_uri_scheme_response_set_content_type));
    bw_bind_opt(webkit, "webkit_uri_scheme_response_set_http_headers", &g_api.webkit_uri_scheme_response_set_http_headers, sizeof(g_api.webkit_uri_scheme_response_set_http_headers));
    bw_bind_opt(webkit, "webkit_uri_scheme_request_finish_with_response", &g_api.webkit_uri_scheme_request_finish_with_response, sizeof(g_api.webkit_uri_scheme_request_finish_with_response));
    if (soup != NULL) {
        bw_bind_opt(soup, "soup_message_headers_new", &g_api.soup_message_headers_new, sizeof(g_api.soup_message_headers_new));
        bw_bind_opt(soup, "soup_message_headers_append", &g_api.soup_message_headers_append, sizeof(g_api.soup_message_headers_append));
        bw_bind_opt(soup, "soup_message_headers_unref", &g_api.soup_message_headers_unref, sizeof(g_api.soup_message_headers_unref));
    }
    void *gdk = dlopen("libgdk-3.so.0", RTLD_NOW | RTLD_LOCAL);
    if (gdk == NULL) gdk = gtk;
    void *notify = dlopen("libnotify.so.4", RTLD_NOW | RTLD_LOCAL);
    bw_bind_opt(gobj, "g_object_set", &g_api.g_object_set, sizeof(g_api.g_object_set));
    bw_bind_opt(glib, "g_main_context_default", &g_api.g_main_context_default, sizeof(g_api.g_main_context_default));
    bw_bind_opt(glib, "g_main_context_wakeup", &g_api.g_main_context_wakeup, sizeof(g_api.g_main_context_wakeup));
    bw_bind_opt(glib, "g_slist_free", &g_api.g_slist_free, sizeof(g_api.g_slist_free));
    bw_bind_opt(gtk, "gtk_widget_show", &g_api.gtk_widget_show, sizeof(g_api.gtk_widget_show));
    bw_bind_opt(gtk, "gtk_widget_hide", &g_api.gtk_widget_hide, sizeof(g_api.gtk_widget_hide));
    bw_bind_opt(gtk, "gtk_window_present", &g_api.gtk_window_present, sizeof(g_api.gtk_window_present));
    bw_bind_opt(gtk, "gtk_window_iconify", &g_api.gtk_window_iconify, sizeof(g_api.gtk_window_iconify));
    bw_bind_opt(gtk, "gtk_window_deiconify", &g_api.gtk_window_deiconify, sizeof(g_api.gtk_window_deiconify));
    bw_bind_opt(gtk, "gtk_window_maximize", &g_api.gtk_window_maximize, sizeof(g_api.gtk_window_maximize));
    bw_bind_opt(gtk, "gtk_window_unmaximize", &g_api.gtk_window_unmaximize, sizeof(g_api.gtk_window_unmaximize));
    bw_bind_opt(gtk, "gtk_window_fullscreen", &g_api.gtk_window_fullscreen, sizeof(g_api.gtk_window_fullscreen));
    bw_bind_opt(gtk, "gtk_window_unfullscreen", &g_api.gtk_window_unfullscreen, sizeof(g_api.gtk_window_unfullscreen));
    bw_bind_opt(gtk, "gtk_window_set_position", &g_api.gtk_window_set_position, sizeof(g_api.gtk_window_set_position));
    bw_bind_opt(gtk, "gtk_window_get_position", &g_api.gtk_window_get_position, sizeof(g_api.gtk_window_get_position));
    bw_bind_opt(gtk, "gtk_window_move", &g_api.gtk_window_move, sizeof(g_api.gtk_window_move));
    bw_bind_opt(gtk, "gtk_window_resize", &g_api.gtk_window_resize, sizeof(g_api.gtk_window_resize));
    bw_bind_opt(gtk, "gtk_window_get_size", &g_api.gtk_window_get_size, sizeof(g_api.gtk_window_get_size));
    bw_bind_opt(gtk, "gtk_window_set_geometry_hints", &g_api.gtk_window_set_geometry_hints, sizeof(g_api.gtk_window_set_geometry_hints));
    bw_bind_opt(gtk, "gtk_window_set_decorated", &g_api.gtk_window_set_decorated, sizeof(g_api.gtk_window_set_decorated));
    bw_bind_opt(gtk, "gtk_window_set_keep_above", &g_api.gtk_window_set_keep_above, sizeof(g_api.gtk_window_set_keep_above));
    bw_bind_opt(gtk, "gtk_window_set_skip_taskbar_hint", &g_api.gtk_window_set_skip_taskbar_hint, sizeof(g_api.gtk_window_set_skip_taskbar_hint));
    bw_bind_opt(gtk, "gtk_window_begin_move_drag", &g_api.gtk_window_begin_move_drag, sizeof(g_api.gtk_window_begin_move_drag));
    bw_bind_opt(gtk, "gtk_widget_get_window", &g_api.gtk_widget_get_window, sizeof(g_api.gtk_widget_get_window));
    bw_bind_opt(gtk, "gtk_settings_get_default", &g_api.gtk_settings_get_default, sizeof(g_api.gtk_settings_get_default));
    bw_bind_opt(gtk, "gtk_clipboard_get_for_display", &g_api.gtk_clipboard_get_for_display, sizeof(g_api.gtk_clipboard_get_for_display));
    bw_bind_opt(gtk, "gtk_clipboard_wait_for_text", &g_api.gtk_clipboard_wait_for_text, sizeof(g_api.gtk_clipboard_wait_for_text));
    bw_bind_opt(gtk, "gtk_clipboard_set_text", &g_api.gtk_clipboard_set_text, sizeof(g_api.gtk_clipboard_set_text));
    bw_bind_opt(gtk, "gtk_clipboard_store", &g_api.gtk_clipboard_store, sizeof(g_api.gtk_clipboard_store));
    bw_bind_opt(gtk, "gtk_file_chooser_dialog_new", &g_api.gtk_file_chooser_dialog_new, sizeof(g_api.gtk_file_chooser_dialog_new));
    bw_bind_opt(gtk, "gtk_file_chooser_set_select_multiple", &g_api.gtk_file_chooser_set_select_multiple, sizeof(g_api.gtk_file_chooser_set_select_multiple));
    bw_bind_opt(gtk, "gtk_file_chooser_set_current_name", &g_api.gtk_file_chooser_set_current_name, sizeof(g_api.gtk_file_chooser_set_current_name));
    bw_bind_opt(gtk, "gtk_file_chooser_set_do_overwrite_confirmation", &g_api.gtk_file_chooser_set_do_overwrite_confirmation, sizeof(g_api.gtk_file_chooser_set_do_overwrite_confirmation));
    bw_bind_opt(gtk, "gtk_file_chooser_get_filename", &g_api.gtk_file_chooser_get_filename, sizeof(g_api.gtk_file_chooser_get_filename));
    bw_bind_opt(gtk, "gtk_file_chooser_get_filenames", &g_api.gtk_file_chooser_get_filenames, sizeof(g_api.gtk_file_chooser_get_filenames));
    bw_bind_opt(gtk, "gtk_dialog_run", &g_api.gtk_dialog_run, sizeof(g_api.gtk_dialog_run));
    bw_bind_opt(gtk, "gtk_message_dialog_new", &g_api.gtk_message_dialog_new, sizeof(g_api.gtk_message_dialog_new));
    bw_bind_opt(gdk, "gdk_display_get_default", &g_api.gdk_display_get_default, sizeof(g_api.gdk_display_get_default));
    bw_bind_opt(gdk, "gdk_atom_intern_static_string", &g_api.gdk_atom_intern_static_string, sizeof(g_api.gdk_atom_intern_static_string));
    bw_bind_opt(gdk, "gdk_display_get_n_monitors", &g_api.gdk_display_get_n_monitors, sizeof(g_api.gdk_display_get_n_monitors));
    bw_bind_opt(gdk, "gdk_display_get_monitor", &g_api.gdk_display_get_monitor, sizeof(g_api.gdk_display_get_monitor));
    bw_bind_opt(gdk, "gdk_monitor_get_geometry", &g_api.gdk_monitor_get_geometry, sizeof(g_api.gdk_monitor_get_geometry));
    bw_bind_opt(gdk, "gdk_monitor_get_scale_factor", &g_api.gdk_monitor_get_scale_factor, sizeof(g_api.gdk_monitor_get_scale_factor));
    bw_bind_opt(gdk, "gdk_monitor_is_primary", &g_api.gdk_monitor_is_primary, sizeof(g_api.gdk_monitor_is_primary));
    bw_bind_opt(gdk, "gdk_window_get_scale_factor", &g_api.gdk_window_get_scale_factor, sizeof(g_api.gdk_window_get_scale_factor));
    bw_bind_opt(webkit, "webkit_web_view_get_inspector", &g_api.webkit_web_view_get_inspector, sizeof(g_api.webkit_web_view_get_inspector));
    bw_bind_opt(webkit, "webkit_web_inspector_show", &g_api.webkit_web_inspector_show, sizeof(g_api.webkit_web_inspector_show));
    if (notify != NULL) {
        bw_bind_opt(notify, "notify_init", &g_api.notify_init, sizeof(g_api.notify_init));
        bw_bind_opt(notify, "notify_notification_new", &g_api.notify_notification_new, sizeof(g_api.notify_notification_new));
        bw_bind_opt(notify, "notify_notification_show", &g_api.notify_notification_show, sizeof(g_api.notify_notification_show));
    }
    g_api_ok = 1;
    return 1;
}

static int bw_gtk_ready(void) {
    if (bw_api_load() == 0) return 0;
    if (g_gtk_inited != 0) return 1;
    int argc = 1;
    char arg0[] = "bloody-web";
    char *argv_arr[2] = { arg0, NULL };
    char **argv = argv_arr;
    if (g_api.gtk_init_check(&argc, &argv) == 0) return 0;
    g_gtk_inited = 1;
    return 1;
}

static char bw_lower(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 'a');
    return c;
}

static int bw_prefix_ci(const char *s, const char *prefix) {
    if (s == NULL || prefix == NULL) return 0;
    while (*prefix != '\0') {
        if (*s == '\0' || bw_lower(*s) != *prefix) return 0;
        ++s;
        ++prefix;
    }
    return 1;
}

static char *bw_dup_text(const uint8_t *data, uint64_t len, uint64_t max_len) {
    if (len > max_len) return NULL;
    if (len > (uint64_t)(SIZE_MAX - 1u)) return NULL;
    if (len > 0u && data == NULL) return NULL;
    if (len > 0u && memchr(data, 0, (size_t)len) != NULL) return NULL;
    char *out = (char *)malloc((size_t)len + 1u);
    if (out == NULL) return NULL;
    if (len > 0u) memcpy(out, data, (size_t)len);
    out[len] = '\0';
    return out;
}

static int bw_has_crlf(const uint8_t *bytes, uint64_t len) {
    if (bytes == NULL) return len > 0u;
    for (uint64_t i = 0u; i < len; ++i) {
        uint8_t b = bytes[i];
        if (b == 0u || b == 10u || b == 13u) return 1;
    }
    return 0;
}

static uint64_t bw_mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30u)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27u)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31u);
}

static int bw_fill_fallback_bytes(uint8_t *out, size_t len) {
    if (out == NULL || len == 0u) return 0;
    struct timespec ts;
    uint64_t seed = 0u;
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
        seed ^= ((uint64_t)ts.tv_sec << 32u) ^ (uint64_t)ts.tv_nsec;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        seed ^= ((uint64_t)ts.tv_sec << 32u) ^ (uint64_t)ts.tv_nsec;
    }
    seed ^= (uint64_t)getpid();
    seed ^= (uint64_t)getppid() << 16u;
    seed ^= (uint64_t)(uintptr_t)out;
    seed ^= (uint64_t)(uintptr_t)&ts;
    size_t pos = 0u;
    while (pos < len) {
        seed = bw_mix64(seed ^ ((uint64_t)pos << 17u));
        uint64_t value = seed;
        for (size_t i = 0u; i < 8u && pos < len; ++i) {
            out[pos] = (uint8_t)(value & 0xffu);
            value >>= 8u;
            ++pos;
        }
    }
    return 1;
}

static int bw_random_bytes(uint8_t *out, size_t len) {
    if (out == NULL || len == 0u) return 0;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        size_t got = 0u;
        while (got < len) {
            ssize_t n = read(fd, out + got, len - got);
            if (n < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (n == 0) break;
            got += (size_t)n;
        }
        close(fd);
        if (got == len) return 1;
    }
    return bw_fill_fallback_bytes(out, len);
}

static void bw_hex_encode(const uint8_t *in, size_t len, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0u; i < len; ++i) {
        out[i * 2u] = digits[(in[i] >> 4u) & 0x0fu];
        out[i * 2u + 1u] = digits[in[i] & 0x0fu];
    }
    out[len * 2u] = '\0';
}

static int bw_const_time_eq(const char *a, const char *b, size_t len) {
    if (a == NULL || b == NULL) return 0;
    uint8_t diff = 0u;
    for (size_t i = 0u; i < len; ++i) {
        diff |= (uint8_t)((uint8_t)a[i] ^ (uint8_t)b[i]);
    }
    return diff == 0u ? 1 : 0;
}

static int bw_is_local_host(const char *host, size_t len) {
    char buf[64];
    if (host == NULL || len == 0u || len >= sizeof(buf)) return 0;
    for (size_t i = 0u; i < len; ++i) buf[i] = bw_lower(host[i]);
    buf[len] = '\0';
    if (strcmp(buf, "localhost") == 0 || strcmp(buf, "127.0.0.1") == 0 || strcmp(buf, "::1") == 0 || strcmp(buf, "[::1]") == 0) return 1;
    size_t suffix = 10u;
    if (len > suffix && strcmp(buf + len - suffix, ".localhost") == 0) return 1;
    return 0;
}

static int bw_is_allowed_url(const char *url) {
    if (url == NULL || url[0] == '\0') return 0;
    if (bw_prefix_ci(url, "bloody://")) {
        const char *host = url + 9;
        const char *end = host;
        while (*end != '\0' && *end != '/' && *end != '?' && *end != '#') ++end;
        char buf[32];
        size_t hlen = (size_t)(end - host);
        if (hlen == 0u || hlen >= sizeof(buf)) return 0;
        for (size_t i = 0u; i < hlen; ++i) buf[i] = bw_lower(host[i]);
        buf[hlen] = '\0';
        return strcmp(buf, "localhost") == 0;
    }
    if (bw_prefix_ci(url, "about:")) {
        return strcmp(url + 6, "blank") == 0;
    }
    if (bw_prefix_ci(url, "http://") || bw_prefix_ci(url, "https://")) {
        const char *sep = strstr(url, "://");
        if (sep == NULL) return 0;
        const char *host = sep + 3;
        if (strstr(host, "\\") != NULL) return 0;
        const char *end = host;
        if (*host == '[') {
            const char *close = strchr(host, ']');
            if (close == NULL) return 0;
            end = close + 1;
            if (*end != '\0' && *end != '/' && *end != '?' && *end != '#' && *end != ':') return 0;
        } else {
            while (*end != '\0' && *end != '/' && *end != ':' && *end != '?' && *end != '#') ++end;
        }
        return bw_is_local_host(host, (size_t)(end - host));
    }
    return 0;
}

static int bw_origin_from_uri(const char *uri, uint8_t *dst, uint64_t cap, uint64_t *out_len) {
    if (out_len != NULL) *out_len = 0u;
    if (uri == NULL || dst == NULL || cap == 0u) return 0;
    const char *sep = strstr(uri, "://");
    if (sep == NULL) return 0;
    size_t slen = (size_t)(sep - uri);
    if (slen == 0u || slen >= 16u) return 0;
    char scheme[16];
    for (size_t i = 0u; i < slen; ++i) scheme[i] = bw_lower(uri[i]);
    scheme[slen] = '\0';
    const char *host = sep + 3;
    const char *tail = host;
    while (*tail != '\0' && *tail != '/' && *tail != '?' && *tail != '#') ++tail;
    const char *port = NULL;
    const char *host_end = tail;
    if (*host == '[') {
        const char *close = strchr(host, ']');
        if (close == NULL || close >= tail) return 0;
        host_end = close + 1;
        if (host_end < tail) {
            if (*host_end != ':') return 0;
            port = host_end;
        }
    } else {
        for (const char *p = host; p < tail; ++p) {
            if (*p == ':') {
                if (p + 1 < tail && *(p + 1) == ':') continue;
                port = p;
                host_end = p;
                break;
            }
        }
    }
    size_t hlen = (size_t)(host_end - host);
    if (scheme[0] == 'b') {
        if (strcmp(scheme, "bloody") != 0) return 0;
        char hbuf[64];
        if (hlen == 0u || hlen >= sizeof(hbuf)) return 0;
        for (size_t i = 0u; i < hlen; ++i) hbuf[i] = bw_lower(host[i]);
        hbuf[hlen] = '\0';
        if (strcmp(hbuf, "localhost") != 0) return 0;
    } else if (scheme[0] == 'h') {
        if (strcmp(scheme, "http") != 0 && strcmp(scheme, "https") != 0) return 0;
        if (!bw_is_local_host(host, hlen)) return 0;
    } else {
        return 0;
    }
    size_t pos = 0u;
    for (size_t i = 0u; i < slen; ++i) {
        if (pos + 1u >= (size_t)cap) return 0;
        dst[pos++] = (uint8_t)scheme[i];
    }
    const char *mid = "://";
    for (size_t i = 0u; mid[i] != '\0'; ++i) {
        if (pos + 1u >= (size_t)cap) return 0;
        dst[pos++] = (uint8_t)mid[i];
    }
    for (size_t i = 0u; i < hlen; ++i) {
        if (pos + 1u >= (size_t)cap) return 0;
        dst[pos++] = (uint8_t)bw_lower(host[i]);
    }
    if (port != NULL) {
        for (const char *p = port; p < tail; ++p) {
            if (pos + 1u >= (size_t)cap) return 0;
            dst[pos++] = (uint8_t)bw_lower(*p);
        }
    }
    if (pos >= (size_t)cap) return 0;
    dst[pos] = 0u;
    if (out_len != NULL) *out_len = (uint64_t)pos;
    return 1;
}

static BwWindow *bw_lookup(bw_handle win) {
    if (win == 0u) return NULL;
    uint32_t idx = (uint32_t)(win & 0xffffffffu);
    uint32_t gen = (uint32_t)(win >> 32);
    if (idx == 0u || idx > BW_MAX_WINDOWS || gen == 0u) return NULL;
    BwSlot *slot = &g_slots[idx - 1u];
    if (slot->active == 0 || slot->win == NULL) return NULL;
    if (slot->generation != gen) return NULL;
    return slot->win;
}

static int32_t bw_get_widget(bw_handle win, void **out_widget) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->gtk_window == NULL) return BW_ERR_WINDOW_FAILED;
    if (out_widget != NULL) *out_widget = w->gtk_window;
    return BW_OK;
}

static int32_t bw_get_window(bw_handle win, BwWindow **out_win, void **out_widget) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->gtk_window == NULL) return BW_ERR_WINDOW_FAILED;
    if (out_win != NULL) *out_win = w;
    if (out_widget != NULL) *out_widget = w->gtk_window;
    return BW_OK;
}

static void bw_push_event(BwWindow *w, uint32_t kind, uint32_t flags, uint32_t width, uint32_t height, uint64_t payload_len) {
    if (w == NULL || w->alive == 0) return;
    BwEventRing *ring = &w->events;
    if (ring->count == BW_EVENT_RING_CAP) {
        ring->head = (ring->head + 1u) % BW_EVENT_RING_CAP;
        ring->count -= 1u;
    }
    bw_event *ev = &ring->items[ring->tail];
    ev->kind = kind;
    ev->flags = flags;
    ev->width = width;
    ev->height = height;
    ev->window_id = (uint64_t)w->handle;
    ev->payload_len = payload_len;
    ring->tail = (ring->tail + 1u) % BW_EVENT_RING_CAP;
    ring->count += 1u;
}

static void bw_send_empty_response(void *request) {
    if (request == NULL) return;
    if (g_api.g_bytes_new == NULL || g_api.g_memory_input_stream_new_from_bytes == NULL) return;
    if (g_api.webkit_uri_scheme_request_finish == NULL) return;
    void *bytes = g_api.g_bytes_new("", 0u);
    if (bytes == NULL) return;
    void *stream = g_api.g_memory_input_stream_new_from_bytes(bytes);
    if (stream != NULL) {
        g_api.webkit_uri_scheme_request_finish(request, stream, 0, "text/plain");
        if (g_api.g_object_unref != NULL) g_api.g_object_unref(stream);
    }
    if (g_api.g_bytes_unref != NULL) g_api.g_bytes_unref(bytes);
}

static void bw_clear_proto_slot(BwProtoPending *slot) {
    if (slot == NULL) return;
    if (slot->request != NULL && g_api.g_object_unref != NULL) g_api.g_object_unref(slot->request);
    free(slot->url);
    slot->url = NULL;
    slot->url_len = 0u;
    slot->request = NULL;
    slot->request_id = 0u;
    slot->delivered = 0;
    slot->in_use = 0;
}

static void bw_clear_ipc_slot(BwIpcPending *slot) {
    if (slot == NULL) return;
    free(slot->origin);
    free(slot->body);
    slot->origin = NULL;
    slot->origin_len = 0u;
    slot->body = NULL;
    slot->body_len = 0u;
    slot->call_id = 0u;
    slot->js_seq = 0u;
    memset(slot->doc_nonce, 0, sizeof(slot->doc_nonce));
    slot->delivered = 0;
    slot->in_use = 0;
}

static char *bw_build_bootstrap_script(const char *token) {
    if (token == NULL) return NULL;
    static const char *prefix =
        "(function(){"
        "if(window!==window.top){return;}"
        "var token=\"";
    static const char *suffix =
        "\";"
        "var docNonce=(function(){"
        "var c=window.crypto;"
        "if(c&&typeof c.getRandomValues==='function'){"
        "var b=new Uint8Array(16);"
        "c.getRandomValues(b);"
        "var s='';"
        "for(var i=0;i<16;i++){s+=('0'+b[i].toString(16)).slice(-2);}"
        "return s;"
        "}"
        "var t=(Date.now?Date.now():new Date().getTime()).toString(36);"
        "var r='';"
        "for(var j=0;j<4;j++){r+=Math.floor(Math.random()*4294967296).toString(36);}"
        "return (t+r).slice(0,32);"
        "})();"
        "var pending={};"
        "var nextSeq=1;"
        "var handler=window.webkit&&window.webkit.messageHandlers?window.webkit.messageHandlers.bloody:null;"
        "window.__BLOODY_POST__=function(payload){"
        "return new Promise(function(resolve,reject){"
        "if(!handler||typeof handler.postMessage!=='function'){reject(new Error('bloody ipc unavailable'));return;}"
        "var seq=nextSeq++;"
        "pending[seq]={resolve:resolve,reject:reject};"
        "var body;"
        "try{body=JSON.stringify(payload);}catch(err){delete pending[seq];reject(err instanceof Error?err:new Error(String(err)));return;}"
        "if(typeof body!=='string'){body='null';}"
        "try{handler.postMessage(token+'\\n'+docNonce+'\\n'+seq+'\\n'+body);}catch(err){delete pending[seq];reject(err instanceof Error?err:new Error(String(err)));}"
        "});"
        "};"
        "window.__BLOODY_IPC_REPLY__=function(nonce,seq,ok,body){"
        "if(typeof nonce!=='string'||nonce!==docNonce){return;}"
        "var entry=pending[seq];"
        "if(!entry){return;}"
        "delete pending[seq];"
        "if(ok){entry.resolve(body);}"
        "else{entry.reject(new Error(typeof body==='string'&&body.length>0?body:'ipc error'));}"
        "};"
        "})();";
    size_t prefix_len = strlen(prefix);
    size_t token_len = strlen(token);
    size_t suffix_len = strlen(suffix);
    if (token_len != BW_TOKEN_LEN) return NULL;
    if (prefix_len > SIZE_MAX - token_len) return NULL;
    size_t mid = prefix_len + token_len;
    if (mid > SIZE_MAX - suffix_len) return NULL;
    size_t total = mid + suffix_len + 1u;
    char *out = (char *)malloc(total);
    if (out == NULL) return NULL;
    memcpy(out, prefix, prefix_len);
    memcpy(out + prefix_len, token, token_len);
    memcpy(out + prefix_len + token_len, suffix, suffix_len);
    out[prefix_len + token_len + suffix_len] = '\0';
    return out;
}

static int bw_parse_ipc_frame(const char *text, size_t len, const char *token, char *out_nonce, size_t nonce_cap, uint64_t *out_seq, size_t *out_body_offset) {
    if (text == NULL || len == 0u || token == NULL || out_nonce == NULL || out_seq == NULL || out_body_offset == NULL) return 0;
    if (nonce_cap == 0u) return 0;
    memset(out_nonce, 0, nonce_cap);
    if (len <= (size_t)BW_TOKEN_LEN) return 0;
    if (bw_const_time_eq(text, token, (size_t)BW_TOKEN_LEN) == 0) return 0;
    if (text[BW_TOKEN_LEN] != '\n') return 0;
    size_t i = (size_t)BW_TOKEN_LEN + 1u;
    size_t nonce_start = i;
    while (i < len && text[i] != '\n') {
        char c = text[i];
        int valid = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-';
        if (valid == 0) return 0;
        ++i;
    }
    size_t nonce_len = i - nonce_start;
    if (nonce_len == 0u || nonce_len > (size_t)BW_DOC_NONCE_MAX) return 0;
    if (nonce_len + 1u > nonce_cap) return 0;
    if (i >= len || text[i] != '\n') return 0;
    memcpy(out_nonce, text + nonce_start, nonce_len);
    out_nonce[nonce_len] = '\0';
    ++i;
    uint64_t seq = 0u;
    size_t digits = 0u;
    while (i < len && text[i] >= '0' && text[i] <= '9') {
        uint64_t d = (uint64_t)(text[i] - '0');
        if (seq > (UINT64_MAX - d) / 10u) return 0;
        seq = seq * 10u + d;
        ++digits;
        ++i;
    }
    if (digits == 0u || i >= len || text[i] != '\n') return 0;
    if (seq == 0u) return 0;
    *out_seq = seq;
    *out_body_offset = i + 1u;
    return 1;
}

static void bw_ucm_teardown(BwWindow *w) {
    if (w == NULL || w->ucm == NULL) return;
    if (g_api.webkit_user_content_manager_remove_all_scripts != NULL) {
        g_api.webkit_user_content_manager_remove_all_scripts(w->ucm);
    }
    if (g_api.webkit_user_content_manager_unregister_script_message_handler != NULL) {
        g_api.webkit_user_content_manager_unregister_script_message_handler(w->ucm, "bloody");
    }
    w->ucm = NULL;
}

static void bw_on_size_allocate(void *widget, void *allocation, void *user_data) {
    (void)widget;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL || w->alive == 0 || allocation == NULL) return;
    const BwAllocation *alloc = (const BwAllocation *)allocation;
    if (alloc->width <= 0 || alloc->height <= 0) return;
    uint32_t nw = (uint32_t)alloc->width;
    uint32_t nh = (uint32_t)alloc->height;
    if (nw == w->width && nh == w->height) return;
    w->width = nw;
    w->height = nh;
    bw_push_event(w, BW_EVENT_RESIZE, 0u, nw, nh, 0u);
}

static int bw_on_delete_event(void *widget, void *event, void *user_data) {
    (void)widget;
    (void)event;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL || w->alive == 0) return 0;
    if (w->close_intercept != 0) {
        bw_push_event(w, BW_EVENT_CLOSE_REQUESTED, 0u, w->width, w->height, 0u);
        return 1;
    }
    w->closing = 1;
    bw_push_event(w, BW_EVENT_CLOSE, 0u, w->width, w->height, 0u);
    return 1;
}

static int bw_on_focus_in(void *widget, void *event, void *user_data) {
    (void)widget;
    (void)event;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL || w->alive == 0) return 0;
    bw_push_event(w, BW_EVENT_FOCUS, 1u, 0u, 0u, 0u);
    return 0;
}

static int bw_on_focus_out(void *widget, void *event, void *user_data) {
    (void)widget;
    (void)event;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL || w->alive == 0) return 0;
    bw_push_event(w, BW_EVENT_FOCUS, 0u, 0u, 0u, 0u);
    return 0;
}

static void bw_on_destroy(void *widget, void *user_data) {
    (void)widget;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL) return;
    if (w->alive != 0 && w->closing == 0) {
        w->closing = 1;
        bw_push_event(w, BW_EVENT_CLOSE, 0u, w->width, w->height, 0u);
    }
    w->gtk_window = NULL;
    w->webview = NULL;
    w->ucm = NULL;
}

static void bw_on_script_message(void *manager, void *js_result, void *user_data) {
    (void)manager;
    BwWindow *w = (BwWindow *)user_data;
    if (w == NULL || w->alive == 0 || js_result == NULL) return;
    if (g_api.webkit_javascript_result_get_js_value == NULL) return;
    if (g_api.jsc_value_to_string == NULL) return;
    void *value = g_api.webkit_javascript_result_get_js_value(js_result);
    if (value == NULL) return;
    char *text = g_api.jsc_value_to_string(value);
    if (text == NULL) return;
    size_t raw_len = strlen(text);
    char doc_nonce[BW_DOC_NONCE_SIZE];
    uint64_t js_seq = 0u;
    size_t body_offset = 0u;
    if (bw_parse_ipc_frame(text, raw_len, w->ipc_token, doc_nonce, sizeof(doc_nonce), &js_seq, &body_offset) == 0) {
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    size_t len = raw_len - body_offset;
    if ((uint64_t)len > (uint64_t)BW_BODY_MAX) {
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    const char *uri = NULL;
    if (g_api.webkit_web_view_get_uri != NULL && w->webview != NULL) uri = g_api.webkit_web_view_get_uri(w->webview);
    if (uri == NULL || bw_is_allowed_url(uri) == 0) {
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    uint8_t origin[BW_ORIGIN_MAX];
    uint64_t origin_len = 0u;
    if (bw_origin_from_uri(uri, origin, sizeof(origin), &origin_len) == 0) {
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    BwIpcPending *slot = NULL;
    for (uint32_t i = 0u; i < BW_IPC_QUEUE_CAP; ++i) {
        if (w->ipc_slots[i].in_use == 0) {
            slot = &w->ipc_slots[i];
            break;
        }
    }
    if (slot == NULL) {
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    uint8_t *origin_copy = (uint8_t *)malloc((size_t)origin_len);
    uint8_t *body_copy = NULL;
    if (len > 0u) body_copy = (uint8_t *)malloc(len);
    if (origin_copy == NULL || (len > 0u && body_copy == NULL)) {
        free(origin_copy);
        free(body_copy);
        if (g_api.g_free != NULL) g_api.g_free(text);
        return;
    }
    memcpy(origin_copy, origin, (size_t)origin_len);
    if (len > 0u) memcpy(body_copy, text + body_offset, len);
    if (g_api.g_free != NULL) g_api.g_free(text);
    w->next_call_id += 1u;
    if (w->next_call_id == 0u) w->next_call_id = 1u;
    slot->in_use = 1;
    slot->delivered = 0;
    slot->call_id = w->next_call_id;
    slot->js_seq = js_seq;
    memcpy(slot->doc_nonce, doc_nonce, sizeof(slot->doc_nonce));
    slot->origin = origin_copy;
    slot->origin_len = origin_len;
    slot->body = body_copy;
    slot->body_len = (uint64_t)len;
    bw_ipc_callback cb = w->ipc_cb;
    void *ctx = w->ipc_ctx;
    if (cb != NULL) {
        slot->delivered = 1;
        cb(ctx, w->handle, slot->call_id, slot->origin, slot->origin_len, slot->body, slot->body_len);
    } else {
        bw_push_event(w, BW_EVENT_IPC_READY, 0u, 0u, 0u, slot->body_len);
    }
}

static void bw_uri_scheme_cb(void *request, void *user_data) {
    BwWindow *w = (BwWindow *)user_data;
    if (request == NULL) return;
    if (w == NULL || w->alive == 0) {
        bw_send_empty_response(request);
        return;
    }
    const char *uri = NULL;
    if (g_api.webkit_uri_scheme_request_get_uri != NULL) uri = g_api.webkit_uri_scheme_request_get_uri(request);
    if (uri == NULL || bw_prefix_ci(uri, "bloody://") == 0) {
        bw_send_empty_response(request);
        return;
    }
    const char *host = uri + 9;
    const char *slash = strchr(host, '/');
    size_t hlen = slash != NULL ? (size_t)(slash - host) : strlen(host);
    if (bw_is_local_host(host, hlen) == 0 && hlen != 0u) {
        bw_send_empty_response(request);
        return;
    }
    if (hlen != 0u) {
        char hbuf[32];
        if (hlen >= sizeof(hbuf)) {
            bw_send_empty_response(request);
            return;
        }
        for (size_t i = 0u; i < hlen; ++i) hbuf[i] = bw_lower(host[i]);
        hbuf[hlen] = '\0';
        if (strcmp(hbuf, "localhost") != 0) {
            bw_send_empty_response(request);
            return;
        }
    }
    size_t uri_len = strlen(uri);
    if ((uint64_t)uri_len > (uint64_t)BW_URI_MAX) {
        bw_send_empty_response(request);
        return;
    }
    BwProtoPending *slot = NULL;
    for (uint32_t i = 0u; i < BW_PROTO_QUEUE_CAP; ++i) {
        if (w->proto_slots[i].in_use == 0) {
            slot = &w->proto_slots[i];
            break;
        }
    }
    if (slot == NULL) {
        bw_send_empty_response(request);
        return;
    }
    void *ref = NULL;
    if (g_api.g_object_ref != NULL) ref = g_api.g_object_ref(request);
    if (ref == NULL) {
        bw_send_empty_response(request);
        return;
    }
    uint8_t *url_copy = (uint8_t *)malloc(uri_len > 0u ? uri_len : 1u);
    if (url_copy == NULL) {
        if (g_api.g_object_unref != NULL) g_api.g_object_unref(ref);
        bw_send_empty_response(request);
        return;
    }
    if (uri_len > 0u) memcpy(url_copy, uri, uri_len);
    w->next_protocol_id += 1u;
    if (w->next_protocol_id == 0u) w->next_protocol_id = 1u;
    slot->in_use = 1;
    slot->delivered = 0;
    slot->request = ref;
    slot->request_id = w->next_protocol_id;
    slot->url = url_copy;
    slot->url_len = (uint64_t)uri_len;
    bw_protocol_callback cb = w->protocol_cb;
    void *ctx = w->protocol_ctx;
    if (cb != NULL) {
        slot->delivered = 1;
        cb(ctx, w->handle, slot->request_id, slot->url, slot->url_len);
    } else {
        bw_push_event(w, BW_EVENT_PROTOCOL_READY, 0u, 0u, 0u, slot->url_len);
    }
}

static void bw_eval_done(void *source, void *res, void *data) {
    if (source != NULL && res != NULL && g_api.webkit_web_view_run_javascript_finish != NULL) {
        void *err = NULL;
        void *jr = g_api.webkit_web_view_run_javascript_finish(source, res, &err);
        if (jr != NULL && g_api.webkit_javascript_result_unref != NULL) {
            g_api.webkit_javascript_result_unref(jr);
        }
        if (err != NULL && g_api.g_error_free != NULL) {
            g_api.g_error_free(err);
        }
    }
    free(data);
}

static int32_t bw_eval_bytes(BwWindow *w, const uint8_t *script, uint64_t len) {
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->webview == NULL) return BW_ERR_WINDOW_FAILED;
    if (g_api.webkit_web_view_run_javascript == NULL) return BW_ERR_HOST_UNAVAILABLE;
    if (len > (uint64_t)BW_SCRIPT_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (len > 0u && script == NULL) return BW_ERR_INVALID_PAYLOAD;
    if (len > 0u && memchr(script, 0, (size_t)len) != NULL) return BW_ERR_INVALID_PAYLOAD;
    if (len > (uint64_t)(SIZE_MAX - 1u)) return BW_ERR_INVALID_PAYLOAD;
    char *copy = (char *)malloc((size_t)len + 1u);
    if (copy == NULL) return BW_ERR_HOST_UNAVAILABLE;
    if (len > 0u) memcpy(copy, script, (size_t)len);
    copy[len] = '\0';
    g_api.webkit_web_view_run_javascript(w->webview, copy, NULL, bw_eval_done, copy);
    return BW_OK;
}

static int32_t bw_send_ipc_reply(BwWindow *w, const char *doc_nonce, uint64_t js_seq, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    if (doc_nonce == NULL) return BW_ERR_INVALID_PAYLOAD;
    size_t nonce_len = strlen(doc_nonce);
    if (nonce_len == 0u || nonce_len > (size_t)BW_DOC_NONCE_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (body_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (body_len > 0u && body == NULL) return BW_ERR_INVALID_PAYLOAD;
    if (body_len > ((uint64_t)SIZE_MAX - 512u) / 4u) return BW_ERR_INVALID_PAYLOAD;
    size_t cap = 512u + nonce_len + (size_t)body_len * 4u;
    char *script = (char *)malloc(cap);
    if (script == NULL) return BW_ERR_HOST_UNAVAILABLE;
    int n = snprintf(script, cap, "(function(){if(window.__BLOODY_IPC_REPLY__){window.__BLOODY_IPC_REPLY__(\"%s\",%llu,%u,\"", doc_nonce, (unsigned long long)js_seq, (unsigned int)(ok != 0u ? 1u : 0u));
    if (n < 0 || (size_t)n >= cap) {
        free(script);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    size_t pos = (size_t)n;
    static const char hex[] = "0123456789abcdef";
    uint64_t i = 0u;
    while (i < body_len) {
        uint8_t b = body[i];
        if (b == '\\' || b == '"') {
            script[pos] = '\\';
            script[pos + 1u] = (char)b;
            pos += 2u;
            i += 1u;
        } else if (b < 0x20u || b == 0x7fu) {
            script[pos] = '\\';
            script[pos + 1u] = 'x';
            script[pos + 2u] = hex[(b >> 4u) & 0x0fu];
            script[pos + 3u] = hex[b & 0x0fu];
            pos += 4u;
            i += 1u;
        } else if (b == 0xe2u && i + 2u < body_len && body[i + 1u] == 0x80u && (body[i + 2u] == 0xa8u || body[i + 2u] == 0xa9u)) {
            script[pos] = '\\';
            script[pos + 1u] = 'u';
            script[pos + 2u] = '2';
            script[pos + 3u] = '0';
            script[pos + 4u] = '2';
            script[pos + 5u] = body[i + 2u] == 0xa8u ? '8' : '9';
            pos += 6u;
            i += 3u;
        } else {
            script[pos] = (char)b;
            pos += 1u;
            i += 1u;
        }
    }
    const char *suffix = "\");}})()";
    size_t slen = strlen(suffix);
    if (pos + slen + 1u > cap) {
        free(script);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    memcpy(script + pos, suffix, slen + 1u);
    int32_t rc = bw_eval_bytes(w, (const uint8_t *)script, (uint64_t)(pos + slen));
    free(script);
    return rc;
}

uint32_t bw_abi_version(void) {
    return 1u;
}

bw_handle bw_window_create(uint32_t width, uint32_t height, uint32_t flags, const uint8_t *title, uint64_t title_len, const uint8_t *url, uint64_t url_len) {
    if (bw_api_load() == 0) return 0u;
    if (width > 16384u || height > 16384u) return 0u;
    if (title_len > (uint64_t)BW_TEXT_MAX || url_len > (uint64_t)BW_URI_MAX) return 0u;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    if (title_s == NULL) return 0u;
    char *url_s = bw_dup_text(url, url_len, (uint64_t)BW_URI_MAX);
    if (url_s == NULL) {
        free(title_s);
        return 0u;
    }
    if (url_s[0] != '\0' && bw_is_allowed_url(url_s) == 0) {
        free(title_s);
        free(url_s);
        return 0u;
    }
    int slot_idx = -1;
    for (uint32_t i = 0u; i < BW_MAX_WINDOWS; ++i) {
        if (g_slots[i].active == 0) {
            slot_idx = (int)i;
            break;
        }
    }
    if (slot_idx < 0) {
        free(title_s);
        free(url_s);
        return 0u;
    }
    BwSlot *slot = &g_slots[(uint32_t)slot_idx];
    uint32_t gen = slot->generation + 1u;
    if (gen == 0u) gen = 1u;
    bw_handle handle = ((uint64_t)gen << 32) | (uint64_t)((uint32_t)slot_idx + 1u);
    BwWindow *w = (BwWindow *)calloc(1u, sizeof(BwWindow));
    if (w == NULL) {
        free(title_s);
        free(url_s);
        return 0u;
    }
    w->handle = handle;
    w->alive = 1;
    w->width = width == 0u ? 1024u : width;
    w->height = height == 0u ? 720u : height;
    uint8_t token_raw[BW_TOKEN_BYTES];
    if (bw_random_bytes(token_raw, sizeof(token_raw)) == 0) {
        free(title_s);
        free(url_s);
        free(w);
        return 0u;
    }
    bw_hex_encode(token_raw, sizeof(token_raw), w->ipc_token);
    memset(token_raw, 0, sizeof(token_raw));
    slot->active = 1;
    slot->generation = gen;
    slot->win = w;
    int webview_added = 0;
    if (g_gtk_inited == 0) {
        int argc = 1;
        char arg0[] = "bloody-web";
        char *argv_arr[2] = { arg0, NULL };
        char **argv = argv_arr;
        if (g_api.gtk_init_check(&argc, &argv) == 0) goto fail;
        g_gtk_inited = 1;
    }
    void *ctx = g_api.webkit_web_context_new();
    if (ctx == NULL) goto fail;
    w->context = ctx;
    void *sec = g_api.webkit_web_context_get_security_manager(ctx);
    if (sec == NULL) goto fail;
    g_api.webkit_web_context_register_uri_scheme(ctx, "bloody", bw_uri_scheme_cb, w, NULL);
    g_api.webkit_security_manager_register_uri_scheme_as_secure(sec, "bloody");
    g_api.webkit_security_manager_register_uri_scheme_as_cors_enabled(sec, "bloody");
    void *gtk_window = g_api.gtk_window_new(0);
    if (gtk_window == NULL) goto fail;
    w->gtk_window = gtk_window;
    if (g_api.gtk_window_set_resizable != NULL) {
        g_api.gtk_window_set_resizable(gtk_window, (flags & 1u) != 0u ? 1 : 0);
    }
    void *webview = g_api.webkit_web_view_new_with_context(ctx);
    if (webview == NULL) goto fail;
    w->webview = webview;
    g_api.gtk_container_add(gtk_window, webview);
    webview_added = 1;
    g_api.gtk_window_set_default_size(gtk_window, (int)w->width, (int)w->height);
    g_api.gtk_window_set_title(gtk_window, title_s[0] != '\0' ? title_s : "bloody-web");
    g_api.g_signal_connect_data(gtk_window, "size-allocate", (BwSignalHandler)bw_on_size_allocate, w, NULL, 0);
    g_api.g_signal_connect_data(gtk_window, "delete-event", (BwSignalHandler)bw_on_delete_event, w, NULL, 0);
    g_api.g_signal_connect_data(gtk_window, "focus-in-event", (BwSignalHandler)bw_on_focus_in, w, NULL, 0);
    g_api.g_signal_connect_data(gtk_window, "focus-out-event", (BwSignalHandler)bw_on_focus_out, w, NULL, 0);
    g_api.g_signal_connect_data(gtk_window, "destroy", (BwSignalHandler)bw_on_destroy, w, NULL, 0);
    void *ucm = g_api.webkit_web_view_get_user_content_manager(webview);
    if (ucm != NULL) {
        w->ucm = ucm;
        if (g_api.webkit_user_content_manager_register_script_message_handler(ucm, "bloody") != 0) {
            g_api.g_signal_connect_data(ucm, "script-message-received::bloody", (BwSignalHandler)bw_on_script_message, w, NULL, 0);
        }
        char *bootstrap = bw_build_bootstrap_script(w->ipc_token);
        if (bootstrap != NULL) {
            void *user_script = g_api.webkit_user_script_new(bootstrap, BW_INJECT_TOP_FRAME, BW_USER_SCRIPT_DOCUMENT_START, NULL, NULL);
            free(bootstrap);
            if (user_script != NULL) {
                g_api.webkit_user_content_manager_add_script(ucm, user_script);
                g_api.webkit_user_script_unref(user_script);
            }
        }
    }
    g_api.gtk_widget_show_all(gtk_window);
    if (url_s[0] != '\0') g_api.webkit_web_view_load_uri(webview, url_s);
    free(title_s);
    free(url_s);
    bw_push_event(w, BW_EVENT_IPC_READY, 0u, 0u, 0u, 0u);
    return handle;
fail:
    slot->active = 0;
    slot->win = NULL;
    w->alive = 0;
    if (w->gtk_window != NULL && g_api.gtk_widget_destroy != NULL) {
        g_api.gtk_widget_destroy(w->gtk_window);
    } else if (w->webview != NULL && webview_added == 0 && g_api.g_object_unref != NULL) {
        g_api.g_object_unref(w->webview);
    }
    if (w->context != NULL && g_api.g_object_unref != NULL) g_api.g_object_unref(w->context);
    free(w);
    free(title_s);
    free(url_s);
    return 0u;
}

uint32_t bw_window_pump(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return 0u;
    if (g_api.g_main_context_iteration != NULL) {
        for (int i = 0; i < 16; ++i) {
            if (g_api.g_main_context_iteration(NULL, 0) == 0) break;
        }
    }
    return w->closing == 0 ? 1u : 0u;
}

uint32_t bw_window_poll_event(bw_handle win, bw_event *out) {
    if (out == NULL) return 0u;
    memset(out, 0, sizeof(*out));
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return 0u;
    BwEventRing *ring = &w->events;
    if (ring->count == 0u) return 0u;
    *out = ring->items[ring->head];
    ring->head = (ring->head + 1u) % BW_EVENT_RING_CAP;
    ring->count -= 1u;
    return 1u;
}

int32_t bw_window_eval_js(bw_handle win, const uint8_t *script, uint64_t script_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL) return BW_ERR_INVALID_HANDLE;
    return bw_eval_bytes(w, script, script_len);
}

int32_t bw_window_navigate(bw_handle win, const uint8_t *url, uint64_t url_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->webview == NULL) return BW_ERR_WINDOW_FAILED;
    if (url == NULL || url_len == 0u || url_len > (uint64_t)BW_URI_MAX) return BW_ERR_INVALID_PAYLOAD;
    char *url_s = bw_dup_text(url, url_len, (uint64_t)BW_URI_MAX);
    if (url_s == NULL) return BW_ERR_INVALID_PAYLOAD;
    if (bw_is_allowed_url(url_s) == 0) {
        free(url_s);
        return BW_ERR_PROTOCOL_REJECTED;
    }
    if (g_api.webkit_web_view_load_uri == NULL) {
        free(url_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    for (uint32_t i = 0u; i < BW_IPC_QUEUE_CAP; ++i) {
        if (w->ipc_slots[i].in_use != 0) bw_clear_ipc_slot(&w->ipc_slots[i]);
    }
    g_api.webkit_web_view_load_uri(w->webview, url_s);
    free(url_s);
    return BW_OK;
}

int32_t bw_window_set_title(bw_handle win, const uint8_t *title, uint64_t title_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->gtk_window == NULL) return BW_ERR_WINDOW_FAILED;
    if (title_len > (uint64_t)BW_TEXT_MAX) return BW_ERR_INVALID_PAYLOAD;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    if (title_s == NULL) return BW_ERR_INVALID_PAYLOAD;
    if (g_api.gtk_window_set_title == NULL) {
        free(title_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    g_api.gtk_window_set_title(w->gtk_window, title_s);
    free(title_s);
    return BW_OK;
}

uint64_t bw_window_native_view(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return 0u;
    return (uint64_t)(uintptr_t)w->webview;
}

void bw_window_destroy(bw_handle win) {
    if (win == 0u) return;
    uint32_t idx = (uint32_t)(win & 0xffffffffu);
    uint32_t gen = (uint32_t)(win >> 32);
    if (idx == 0u || idx > BW_MAX_WINDOWS || gen == 0u) return;
    BwSlot *slot = &g_slots[idx - 1u];
    if (slot->active == 0 || slot->win == NULL || slot->generation != gen) return;
    BwWindow *w = slot->win;
    slot->active = 0;
    slot->win = NULL;
    w->alive = 0;
    w->protocol_cb = NULL;
    w->protocol_ctx = NULL;
    w->ipc_cb = NULL;
    w->ipc_ctx = NULL;
    for (uint32_t i = 0u; i < BW_PROTO_QUEUE_CAP; ++i) {
        BwProtoPending *p = &w->proto_slots[i];
        if (p->in_use != 0) {
            if (p->request != NULL) bw_send_empty_response(p->request);
            bw_clear_proto_slot(p);
        }
    }
    for (uint32_t i = 0u; i < BW_IPC_QUEUE_CAP; ++i) {
        BwIpcPending *p = &w->ipc_slots[i];
        if (p->in_use != 0) bw_clear_ipc_slot(p);
    }
    bw_ucm_teardown(w);
    if (w->gtk_window != NULL && g_api.gtk_widget_destroy != NULL) {
        g_api.gtk_widget_destroy(w->gtk_window);
    }
    w->gtk_window = NULL;
    w->webview = NULL;
    w->ucm = NULL;
    if (w->context != NULL && g_api.g_object_unref != NULL) g_api.g_object_unref(w->context);
    w->context = NULL;
    free(w->tray_tooltip);
    free(w->tray_menu);
    w->tray_tooltip = NULL;
    w->tray_menu = NULL;
    free(w);
}

int32_t bw_window_set_protocol_handler(bw_handle win, bw_protocol_callback cb, void *ctx) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    w->protocol_cb = cb;
    w->protocol_ctx = ctx;
    return BW_OK;
}

int32_t bw_window_set_ipc_handler(bw_handle win, bw_ipc_callback cb, void *ctx) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    w->ipc_cb = cb;
    w->ipc_ctx = ctx;
    return BW_OK;
}

uint32_t bw_window_poll_protocol_request(bw_handle win, uint64_t *out_req_id, uint8_t *url_buf, uint64_t url_cap, uint64_t *out_url_len) {
    if (out_req_id != NULL) *out_req_id = 0u;
    if (out_url_len != NULL) *out_url_len = 0u;
    if (out_req_id == NULL || out_url_len == NULL) return BW_POLL_INVALID;
    if (url_buf == NULL && url_cap > 0u) return BW_POLL_INVALID;
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_POLL_INVALID;
    BwProtoPending *best = NULL;
    for (uint32_t i = 0u; i < BW_PROTO_QUEUE_CAP; ++i) {
        BwProtoPending *p = &w->proto_slots[i];
        if (p->in_use == 0 || p->delivered != 0) continue;
        if (best == NULL || p->request_id < best->request_id) best = p;
    }
    if (best == NULL) return BW_POLL_NONE;
    if (best->url_len > url_cap) {
        *out_req_id = best->request_id;
        *out_url_len = best->url_len;
        return BW_POLL_TRUNCATED;
    }
    if (best->url_len > 0u && url_buf != NULL) {
        memcpy(url_buf, best->url, (size_t)best->url_len);
    }
    *out_req_id = best->request_id;
    *out_url_len = best->url_len;
    best->delivered = 1;
    return BW_POLL_READY;
}

static int bw_protocol_response_available(void) {
    return g_api.webkit_uri_scheme_response_new != NULL
        && g_api.webkit_uri_scheme_request_finish_with_response != NULL
        && g_api.webkit_uri_scheme_response_set_status != NULL
        && g_api.webkit_uri_scheme_response_set_content_type != NULL
        && g_api.webkit_uri_scheme_response_set_http_headers != NULL
        && g_api.soup_message_headers_new != NULL
        && g_api.soup_message_headers_append != NULL
        && g_api.soup_message_headers_unref != NULL;
}

static int bw_finish_protocol_response(void *request, void *stream, uint64_t body_len, const char *content_type, const char *csp, uint32_t status) {
    void *response = g_api.webkit_uri_scheme_response_new(stream, (int64_t)body_len);
    if (response == NULL) return 0;
    g_api.webkit_uri_scheme_response_set_status(response, status == 0u ? 200u : status, NULL);
    g_api.webkit_uri_scheme_response_set_content_type(response, content_type);
    void *headers = g_api.soup_message_headers_new(BW_SOUP_HEADERS_RESPONSE);
    if (headers != NULL) {
        g_api.soup_message_headers_append(headers, "Content-Type", content_type);
        if (csp != NULL && csp[0] != '\0') {
            g_api.soup_message_headers_append(headers, "Content-Security-Policy", csp);
        }
        g_api.soup_message_headers_append(headers, "Cache-Control", "no-store");
        g_api.soup_message_headers_append(headers, "X-Content-Type-Options", "nosniff");
        g_api.webkit_uri_scheme_response_set_http_headers(response, headers);
        headers = NULL;
    }
    if (headers != NULL && g_api.soup_message_headers_unref != NULL) g_api.soup_message_headers_unref(headers);
    g_api.webkit_uri_scheme_request_finish_with_response(request, response);
    if (g_api.g_object_unref != NULL) g_api.g_object_unref(response);
    return 1;
}

int32_t bw_window_respond_protocol(bw_handle win, uint64_t req_id, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (req_id == 0u) return BW_ERR_INVALID_PAYLOAD;
    if (mime_len > (uint64_t)BW_CT_MAX || csp_len > (uint64_t)BW_CSP_MAX || body_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    if ((mime_len > 0u && mime == NULL) || (csp_len > 0u && csp == NULL) || (body_len > 0u && body == NULL)) return BW_ERR_INVALID_PAYLOAD;
    if (mime_len > 0u && (bw_has_crlf(mime, mime_len) != 0 || memchr(mime, 0, (size_t)mime_len) != NULL)) return BW_ERR_INVALID_PAYLOAD;
    if (csp_len > 0u && (bw_has_crlf(csp, csp_len) != 0 || memchr(csp, 0, (size_t)csp_len) != NULL)) return BW_ERR_INVALID_PAYLOAD;
    char *ct = bw_dup_text(mime, mime_len, (uint64_t)BW_CT_MAX);
    if (ct == NULL) return BW_ERR_INVALID_PAYLOAD;
    char *csp_s = bw_dup_text(csp, csp_len, (uint64_t)BW_CSP_MAX);
    if (csp_s == NULL) {
        free(ct);
        return BW_ERR_INVALID_PAYLOAD;
    }
    const char *actual_ct = ct[0] != '\0' ? ct : "application/octet-stream";
    BwProtoPending *slot = NULL;
    for (uint32_t i = 0u; i < BW_PROTO_QUEUE_CAP; ++i) {
        BwProtoPending *p = &w->proto_slots[i];
        if (p->in_use != 0 && p->request_id == req_id) {
            slot = p;
            break;
        }
    }
    if (slot == NULL) {
        free(ct);
        free(csp_s);
        return BW_ERR_STALE_REQUEST;
    }
    void *request = slot->request;
    int use_response = bw_protocol_response_available();
    if (request == NULL || g_api.g_bytes_new == NULL || g_api.g_memory_input_stream_new_from_bytes == NULL || (use_response == 0 && g_api.webkit_uri_scheme_request_finish == NULL)) {
        free(ct);
        free(csp_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    void *bytes = g_api.g_bytes_new(body_len > 0u ? (const void *)body : (const void *)"", (size_t)body_len);
    if (bytes == NULL) {
        free(ct);
        free(csp_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    void *stream = g_api.g_memory_input_stream_new_from_bytes(bytes);
    if (stream == NULL) {
        if (g_api.g_bytes_unref != NULL) g_api.g_bytes_unref(bytes);
        free(ct);
        free(csp_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    int finished = 0;
    if (use_response != 0) {
        finished = bw_finish_protocol_response(request, stream, body_len, actual_ct, csp_s, status);
    }
    if (finished == 0 && g_api.webkit_uri_scheme_request_finish != NULL) {
        g_api.webkit_uri_scheme_request_finish(request, stream, (int64_t)body_len, actual_ct);
        finished = 1;
    }
    if (g_api.g_object_unref != NULL) g_api.g_object_unref(stream);
    if (g_api.g_bytes_unref != NULL) g_api.g_bytes_unref(bytes);
    free(ct);
    free(csp_s);
    if (finished == 0) return BW_ERR_HOST_UNAVAILABLE;
    bw_clear_proto_slot(slot);
    return BW_OK;
}

uint32_t bw_window_poll_ipc(bw_handle win, uint64_t *out_call_id, uint8_t *origin_buf, uint64_t origin_cap, uint64_t *out_origin_len, uint8_t *body_buf, uint64_t body_cap, uint64_t *out_body_len) {
    if (out_call_id != NULL) *out_call_id = 0u;
    if (out_origin_len != NULL) *out_origin_len = 0u;
    if (out_body_len != NULL) *out_body_len = 0u;
    if (out_call_id == NULL || out_origin_len == NULL || out_body_len == NULL) return BW_POLL_INVALID;
    if ((origin_buf == NULL && origin_cap > 0u) || (body_buf == NULL && body_cap > 0u)) return BW_POLL_INVALID;
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_POLL_INVALID;
    BwIpcPending *best = NULL;
    for (uint32_t i = 0u; i < BW_IPC_QUEUE_CAP; ++i) {
        BwIpcPending *p = &w->ipc_slots[i];
        if (p->in_use == 0 || p->delivered != 0) continue;
        if (best == NULL || p->call_id < best->call_id) best = p;
    }
    if (best == NULL) return BW_POLL_NONE;
    if (best->origin_len > origin_cap || best->body_len > body_cap) {
        *out_call_id = best->call_id;
        *out_origin_len = best->origin_len;
        *out_body_len = best->body_len;
        return BW_POLL_TRUNCATED;
    }
    if (best->origin_len > 0u && origin_buf != NULL) memcpy(origin_buf, best->origin, (size_t)best->origin_len);
    if (best->body_len > 0u && body_buf != NULL) memcpy(body_buf, best->body, (size_t)best->body_len);
    *out_call_id = best->call_id;
    *out_origin_len = best->origin_len;
    *out_body_len = best->body_len;
    best->delivered = 1;
    return BW_POLL_READY;
}

int32_t bw_window_respond_ipc(bw_handle win, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (call_id == 0u) return BW_ERR_INVALID_PAYLOAD;
    if (body_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (body_len > 0u && body == NULL) return BW_ERR_INVALID_PAYLOAD;
    BwIpcPending *slot = NULL;
    for (uint32_t i = 0u; i < BW_IPC_QUEUE_CAP; ++i) {
        BwIpcPending *p = &w->ipc_slots[i];
        if (p->in_use != 0 && p->call_id == call_id) {
            slot = p;
            break;
        }
    }
    if (slot == NULL) return BW_ERR_STALE_REQUEST;
    int32_t rc = bw_send_ipc_reply(w, slot->doc_nonce, slot->js_seq, ok, body, body_len);
    if (rc == BW_OK) bw_clear_ipc_slot(slot);
    return rc;
}

static void bw_apply_center(void *widget) {
    if (widget == NULL) return;
    int width = 0;
    int height = 0;
    if (g_api.gtk_window_get_size != NULL) g_api.gtk_window_get_size(widget, &width, &height);
    if (width <= 0) width = 640;
    if (height <= 0) height = 480;
    if (g_api.gdk_display_get_default != NULL && g_api.gdk_display_get_monitor != NULL && g_api.gdk_monitor_get_geometry != NULL && g_api.gtk_window_move != NULL) {
        void *display = g_api.gdk_display_get_default();
        if (display != NULL) {
            void *monitor = g_api.gdk_display_get_monitor(display, 0);
            if (monitor != NULL) {
                BwGdkRect rect;
                memset(&rect, 0, sizeof(rect));
                g_api.gdk_monitor_get_geometry(monitor, &rect);
                int x = rect.x + (rect.width - width) / 2;
                int y = rect.y + (rect.height - height) / 2;
                g_api.gtk_window_move(widget, x, y);
                return;
            }
        }
    }
    if (g_api.gtk_window_set_position != NULL) g_api.gtk_window_set_position(widget, 1);
}

static void bw_apply_size_hints(BwWindow *w) {
    if (w == NULL || w->gtk_window == NULL) return;
    if (g_api.gtk_window_set_geometry_hints == NULL) return;
    BwGeometry geom;
    memset(&geom, 0, sizeof(geom));
    geom.min_width = w->min_width > 0u ? (int)w->min_width : 0;
    geom.min_height = w->min_height > 0u ? (int)w->min_height : 0;
    geom.max_width = w->max_width > 0u ? (int)w->max_width : 2147483647;
    geom.max_height = w->max_height > 0u ? (int)w->max_height : 2147483647;
    g_api.gtk_window_set_geometry_hints(w->gtk_window, NULL, &geom, 2 | 4);
}

static int32_t bw_dialog_parent(bw_handle win, void **out_parent) {
    if (out_parent != NULL) *out_parent = NULL;
    if (win == 0u) return BW_OK;
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->gtk_window == NULL) return BW_ERR_WINDOW_FAILED;
    if (out_parent != NULL) *out_parent = w->gtk_window;
    return BW_OK;
}

static void *bw_get_clipboard(void) {
    if (g_api.gdk_display_get_default == NULL || g_api.gdk_atom_intern_static_string == NULL || g_api.gtk_clipboard_get_for_display == NULL) return NULL;
    void *display = g_api.gdk_display_get_default();
    if (display == NULL) return NULL;
    if (g_clipboard_atom == NULL) {
        g_clipboard_atom = g_api.gdk_atom_intern_static_string("CLIPBOARD");
        if (g_clipboard_atom == NULL) return NULL;
    }
    return g_api.gtk_clipboard_get_for_display(display, g_clipboard_atom);
}

static uint64_t bw_list_total(BwList *list) {
    uint64_t total = 0u;
    uint32_t index = 0u;
    for (BwList *node = list; node != NULL; node = node->next) {
        if (node->data == NULL) continue;
        const char *text = (const char *)node->data;
        uint64_t len = (uint64_t)strlen(text);
        if (index > 0u) total += 1u;
        total += len;
        index += 1u;
    }
    return total;
}

static void bw_list_copy(BwList *list, uint8_t *out, uint64_t cap) {
    uint64_t pos = 0u;
    uint32_t index = 0u;
    for (BwList *node = list; node != NULL; node = node->next) {
        if (node->data == NULL) continue;
        const char *text = (const char *)node->data;
        uint64_t len = (uint64_t)strlen(text);
        if (index > 0u) {
            if (out != NULL && pos < cap) out[pos] = (uint8_t)'\n';
            pos += 1u;
        }
        for (uint64_t i = 0u; i < len; ++i) {
            if (out != NULL && pos < cap) out[pos] = (uint8_t)text[i];
            pos += 1u;
        }
        index += 1u;
    }
}

static void bw_free_filenames(BwList *list) {
    for (BwList *node = list; node != NULL; node = node->next) {
        if (node->data != NULL && g_api.g_free != NULL) g_api.g_free(node->data);
    }
    if (list != NULL && g_api.g_slist_free != NULL) g_api.g_slist_free(list);
}

static uint32_t bw_scale_from_monitor(void *display) {
    if (display == NULL) return 100u;
    if (g_api.gdk_display_get_monitor == NULL || g_api.gdk_monitor_get_scale_factor == NULL) return 100u;
    void *monitor = g_api.gdk_display_get_monitor(display, 0);
    if (monitor == NULL) return 100u;
    int factor = g_api.gdk_monitor_get_scale_factor(monitor);
    if (factor <= 0 || factor >= 1000) return 100u;
    return (uint32_t)factor * 100u;
}

uint32_t bw_abi_features(void) {
    return BW_FEAT_WINDOW_V2 | BW_FEAT_DESKTOP_NATIVE | BW_FEAT_WAKE;
}

int32_t bw_window_show(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_widget_show == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_widget_show(widget);
    return BW_OK;
}

int32_t bw_window_hide(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_widget_hide == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_widget_hide(widget);
    return BW_OK;
}

int32_t bw_window_focus(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_present == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_present(widget);
    return BW_OK;
}

int32_t bw_window_minimize(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_iconify == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_iconify(widget);
    return BW_OK;
}

int32_t bw_window_unminimize(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_deiconify == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_deiconify(widget);
    return BW_OK;
}

int32_t bw_window_maximize(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_maximize == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_maximize(widget);
    return BW_OK;
}

int32_t bw_window_unmaximize(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_unmaximize == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_unmaximize(widget);
    return BW_OK;
}

int32_t bw_window_set_fullscreen(bw_handle win, uint32_t enabled) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (enabled != 0u) {
        if (g_api.gtk_window_fullscreen == NULL) return BW_ERR_HOST_UNAVAILABLE;
        g_api.gtk_window_fullscreen(widget);
    } else {
        if (g_api.gtk_window_unfullscreen == NULL) return BW_ERR_HOST_UNAVAILABLE;
        g_api.gtk_window_unfullscreen(widget);
    }
    return BW_OK;
}

int32_t bw_window_center(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    bw_apply_center(widget);
    return BW_OK;
}

int32_t bw_window_set_size(bw_handle win, uint32_t width, uint32_t height) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (width == 0u || height == 0u || width > 16384u || height > 16384u) return BW_ERR_INVALID_PAYLOAD;
    if (g_api.gtk_window_resize == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_resize(widget, (int)width, (int)height);
    return BW_OK;
}

int32_t bw_window_set_position(bw_handle win, int32_t x, int32_t y) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_move == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_move(widget, (int)x, (int)y);
    return BW_OK;
}

int32_t bw_window_set_min_size(bw_handle win, uint32_t width, uint32_t height) {
    BwWindow *w = NULL;
    void *widget = NULL;
    int32_t rc = bw_get_window(win, &w, &widget);
    if (rc != BW_OK) return rc;
    (void)widget;
    if (width > 16384u || height > 16384u) return BW_ERR_INVALID_PAYLOAD;
    if ((width == 0u) != (height == 0u)) return BW_ERR_INVALID_PAYLOAD;
    w->min_width = width;
    w->min_height = height;
    bw_apply_size_hints(w);
    return BW_OK;
}

int32_t bw_window_set_max_size(bw_handle win, uint32_t width, uint32_t height) {
    BwWindow *w = NULL;
    void *widget = NULL;
    int32_t rc = bw_get_window(win, &w, &widget);
    if (rc != BW_OK) return rc;
    (void)widget;
    if (width > 16384u || height > 16384u) return BW_ERR_INVALID_PAYLOAD;
    if ((width == 0u) != (height == 0u)) return BW_ERR_INVALID_PAYLOAD;
    w->max_width = width;
    w->max_height = height;
    bw_apply_size_hints(w);
    return BW_OK;
}

int32_t bw_window_set_resizable(bw_handle win, uint32_t enabled) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_set_resizable == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_set_resizable(widget, enabled != 0u ? 1 : 0);
    return BW_OK;
}

int32_t bw_window_set_decorations(bw_handle win, uint32_t enabled) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_set_decorated == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_set_decorated(widget, enabled != 0u ? 1 : 0);
    return BW_OK;
}

int32_t bw_window_set_always_on_top(bw_handle win, uint32_t enabled) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_set_keep_above == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_set_keep_above(widget, enabled != 0u ? 1 : 0);
    return BW_OK;
}

int32_t bw_window_set_skip_taskbar(bw_handle win, uint32_t enabled) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_set_skip_taskbar_hint == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_set_skip_taskbar_hint(widget, enabled != 0u ? 1 : 0);
    return BW_OK;
}

int32_t bw_window_set_shadow(bw_handle win, uint32_t enabled) {
    (void)enabled;
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    (void)widget;
    return BW_OK;
}

int32_t bw_window_set_theme(bw_handle win, uint32_t theme) {
    BwWindow *w = NULL;
    void *widget = NULL;
    int32_t rc = bw_get_window(win, &w, &widget);
    if (rc != BW_OK) return rc;
    (void)widget;
    if (theme != BW_THEME_SYSTEM && theme != BW_THEME_LIGHT && theme != BW_THEME_DARK) return BW_ERR_INVALID_PAYLOAD;
    w->theme = theme;
    if (g_api.gtk_settings_get_default != NULL && g_api.g_object_set != NULL) {
        void *settings = g_api.gtk_settings_get_default();
        if (settings != NULL) {
            int dark = theme == BW_THEME_DARK ? 1 : 0;
            g_api.g_object_set(settings, "gtk-application-prefer-dark-theme", dark, (const char *)NULL);
        }
    }
    return BW_OK;
}

int32_t bw_window_start_dragging(bw_handle win) {
    void *widget = NULL;
    int32_t rc = bw_get_widget(win, &widget);
    if (rc != BW_OK) return rc;
    if (g_api.gtk_window_begin_move_drag == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.gtk_window_begin_move_drag(widget, 1, 0, 0, 0u);
    return BW_OK;
}

int32_t bw_window_open_devtools(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (w->webview == NULL) return BW_ERR_WINDOW_FAILED;
    if (g_api.webkit_web_view_get_inspector == NULL || g_api.webkit_web_inspector_show == NULL) return BW_ERR_HOST_UNAVAILABLE;
    void *inspector = g_api.webkit_web_view_get_inspector(w->webview);
    if (inspector == NULL) return BW_ERR_WINDOW_FAILED;
    g_api.webkit_web_inspector_show(inspector);
    return BW_OK;
}

int32_t bw_window_get_rect(bw_handle win, bw_rect *out) {
    if (out == NULL) return BW_ERR_INVALID_PAYLOAD;
    BwWindow *w = NULL;
    void *widget = NULL;
    int32_t rc = bw_get_window(win, &w, &widget);
    if (rc != BW_OK) return rc;
    memset(out, 0, sizeof(*out));
    int x = 0;
    int y = 0;
    int width = (int)w->width;
    int height = (int)w->height;
    if (g_api.gtk_window_get_position != NULL) g_api.gtk_window_get_position(widget, &x, &y);
    if (g_api.gtk_window_get_size != NULL) g_api.gtk_window_get_size(widget, &width, &height);
    out->x = (int32_t)x;
    out->y = (int32_t)y;
    out->width = width > 0 ? (uint32_t)width : 0u;
    out->height = height > 0 ? (uint32_t)height : 0u;
    return BW_OK;
}

uint32_t bw_window_get_scale_x100(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return 0u;
    if (w->gtk_window != NULL && g_api.gtk_widget_get_window != NULL && g_api.gdk_window_get_scale_factor != NULL) {
        void *gdk_window = g_api.gtk_widget_get_window(w->gtk_window);
        if (gdk_window != NULL) {
            int factor = g_api.gdk_window_get_scale_factor(gdk_window);
            if (factor > 0 && factor < 1000) return (uint32_t)factor * 100u;
        }
    }
    if (g_api.gdk_display_get_default != NULL) {
        void *display = g_api.gdk_display_get_default();
        uint32_t scale = bw_scale_from_monitor(display);
        if (scale != 0u) return scale;
    }
    return 100u;
}

uint32_t bw_window_get_theme(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_THEME_SYSTEM;
    if (w->theme > BW_THEME_DARK) return BW_THEME_SYSTEM;
    return w->theme;
}

uint32_t bw_window_monitor_count(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return 0u;
    if (g_api.gdk_display_get_default == NULL || g_api.gdk_display_get_n_monitors == NULL) return 0u;
    void *display = g_api.gdk_display_get_default();
    if (display == NULL) return 0u;
    int count = g_api.gdk_display_get_n_monitors(display);
    if (count <= 0) return 0u;
    return (uint32_t)count;
}

int32_t bw_window_get_monitor(bw_handle win, uint32_t index, bw_monitor_info *out) {
    if (out == NULL) return BW_ERR_INVALID_PAYLOAD;
    memset(out, 0, sizeof(*out));
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (g_api.gdk_display_get_default == NULL || g_api.gdk_display_get_n_monitors == NULL || g_api.gdk_display_get_monitor == NULL || g_api.gdk_monitor_get_geometry == NULL) return BW_ERR_HOST_UNAVAILABLE;
    void *display = g_api.gdk_display_get_default();
    if (display == NULL) return BW_ERR_HOST_UNAVAILABLE;
    int count = g_api.gdk_display_get_n_monitors(display);
    if (count <= 0 || index >= (uint32_t)count) return BW_ERR_INVALID_PAYLOAD;
    void *monitor = g_api.gdk_display_get_monitor(display, (int)index);
    if (monitor == NULL) return BW_ERR_WINDOW_FAILED;
    BwGdkRect rect;
    memset(&rect, 0, sizeof(rect));
    g_api.gdk_monitor_get_geometry(monitor, &rect);
    out->x = (int32_t)rect.x;
    out->y = (int32_t)rect.y;
    out->width = rect.width > 0 ? (uint32_t)rect.width : 0u;
    out->height = rect.height > 0 ? (uint32_t)rect.height : 0u;
    uint32_t scale = 100u;
    if (g_api.gdk_monitor_get_scale_factor != NULL) {
        int factor = g_api.gdk_monitor_get_scale_factor(monitor);
        if (factor > 0 && factor < 1000) scale = (uint32_t)factor * 100u;
    }
    out->scale_x100 = scale;
    out->is_primary = 0u;
    if (g_api.gdk_monitor_is_primary != NULL) {
        int primary = g_api.gdk_monitor_is_primary(monitor);
        out->is_primary = primary != 0 ? 1u : 0u;
    }
    return BW_OK;
}

int32_t bw_window_set_close_intercept(bw_handle win, uint32_t enabled) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    w->close_intercept = enabled != 0u ? 1 : 0;
    return BW_OK;
}

int32_t bw_window_wake(bw_handle win) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (g_api.g_main_context_default == NULL || g_api.g_main_context_wakeup == NULL) return BW_ERR_HOST_UNAVAILABLE;
    void *context = g_api.g_main_context_default();
    if (context == NULL) return BW_ERR_HOST_UNAVAILABLE;
    g_api.g_main_context_wakeup(context);
    return BW_OK;
}

int32_t bw_dialog_open_file(bw_handle win, const uint8_t *title, uint64_t title_len, uint32_t multiple, uint32_t directory, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) return BW_ERR_INVALID_PAYLOAD;
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) return BW_ERR_INVALID_PAYLOAD;
    if (title_len > (uint64_t)BW_TEXT_MAX) return BW_ERR_INVALID_PAYLOAD;
    void *parent = NULL;
    int32_t prc = bw_dialog_parent(win, &parent);
    if (prc != BW_OK) return prc;
    if (bw_gtk_ready() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_file_chooser_dialog_new == NULL || g_api.gtk_dialog_run == NULL || g_api.gtk_widget_destroy == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    if (title_s == NULL) return BW_ERR_INVALID_PAYLOAD;
    int action = directory != 0u ? 2 : 0;
    const char *accept_label = directory != 0u ? "_Select" : "_Open";
    void *dialog = g_api.gtk_file_chooser_dialog_new(title_s[0] != '\0' ? title_s : "Open", parent, action, "_Cancel", -6, accept_label, -3, (const char *)NULL);
    free(title_s);
    if (dialog == NULL) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_file_chooser_set_select_multiple != NULL) {
        g_api.gtk_file_chooser_set_select_multiple(dialog, multiple != 0u ? 1 : 0);
    }
    int response = g_api.gtk_dialog_run(dialog);
    if (response != -3) {
        g_api.gtk_widget_destroy(dialog);
        return BW_OK;
    }
    int32_t result = BW_OK;
    if (multiple != 0u && g_api.gtk_file_chooser_get_filenames != NULL) {
        BwList *list = (BwList *)g_api.gtk_file_chooser_get_filenames(dialog);
        if (list == NULL) {
            g_api.gtk_widget_destroy(dialog);
            return BW_OK;
        }
        uint64_t total = bw_list_total(list);
        if (total > out_cap) {
            *out_len = total;
            result = BW_ERR_INVALID_PAYLOAD;
        } else {
            bw_list_copy(list, out_buf, out_cap);
            *out_len = total;
        }
        bw_free_filenames(list);
    } else if (g_api.gtk_file_chooser_get_filename != NULL) {
        char *path = g_api.gtk_file_chooser_get_filename(dialog);
        if (path != NULL) {
            uint64_t total = (uint64_t)strlen(path);
            if (total > out_cap) {
                *out_len = total;
                result = BW_ERR_INVALID_PAYLOAD;
            } else {
                if (total > 0u && out_buf != NULL) memcpy(out_buf, path, (size_t)total);
                *out_len = total;
            }
            if (g_api.g_free != NULL) g_api.g_free(path);
        }
    }
    g_api.gtk_widget_destroy(dialog);
    return result;
}

int32_t bw_dialog_save_file(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *default_name, uint64_t default_name_len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) return BW_ERR_INVALID_PAYLOAD;
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) return BW_ERR_INVALID_PAYLOAD;
    if (title_len > (uint64_t)BW_TEXT_MAX || default_name_len > (uint64_t)BW_TEXT_MAX) return BW_ERR_INVALID_PAYLOAD;
    void *parent = NULL;
    int32_t prc = bw_dialog_parent(win, &parent);
    if (prc != BW_OK) return prc;
    if (bw_gtk_ready() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_file_chooser_dialog_new == NULL || g_api.gtk_dialog_run == NULL || g_api.gtk_widget_destroy == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    char *name_s = bw_dup_text(default_name, default_name_len, (uint64_t)BW_TEXT_MAX);
    if (title_s == NULL || name_s == NULL) {
        free(title_s);
        free(name_s);
        return BW_ERR_INVALID_PAYLOAD;
    }
    void *dialog = g_api.gtk_file_chooser_dialog_new(title_s[0] != '\0' ? title_s : "Save", parent, 1, "_Cancel", -6, "_Save", -3, (const char *)NULL);
    free(title_s);
    if (dialog == NULL) {
        free(name_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    if (name_s[0] != '\0' && g_api.gtk_file_chooser_set_current_name != NULL) {
        g_api.gtk_file_chooser_set_current_name(dialog, name_s);
    }
    free(name_s);
    if (g_api.gtk_file_chooser_set_do_overwrite_confirmation != NULL) {
        g_api.gtk_file_chooser_set_do_overwrite_confirmation(dialog, 1);
    }
    int response = g_api.gtk_dialog_run(dialog);
    if (response != -3) {
        g_api.gtk_widget_destroy(dialog);
        return BW_OK;
    }
    int32_t result = BW_OK;
    if (g_api.gtk_file_chooser_get_filename != NULL) {
        char *path = g_api.gtk_file_chooser_get_filename(dialog);
        if (path != NULL) {
            uint64_t total = (uint64_t)strlen(path);
            if (total > out_cap) {
                *out_len = total;
                result = BW_ERR_INVALID_PAYLOAD;
            } else {
                if (total > 0u && out_buf != NULL) memcpy(out_buf, path, (size_t)total);
                *out_len = total;
            }
            if (g_api.g_free != NULL) g_api.g_free(path);
        }
    }
    g_api.gtk_widget_destroy(dialog);
    return result;
}

int32_t bw_dialog_message(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len, uint32_t kind) {
    if (title_len > (uint64_t)BW_TEXT_MAX || body_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    int mtype = 0;
    if (kind == BW_DIALOG_INFO) {
        mtype = 0;
    } else if (kind == BW_DIALOG_WARNING) {
        mtype = 1;
    } else if (kind == BW_DIALOG_ERROR) {
        mtype = 3;
    } else {
        return BW_ERR_INVALID_PAYLOAD;
    }
    void *parent = NULL;
    int32_t prc = bw_dialog_parent(win, &parent);
    if (prc != BW_OK) return prc;
    if (bw_gtk_ready() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_message_dialog_new == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    char *body_s = bw_dup_text(body, body_len, (uint64_t)BW_BODY_MAX);
    if (title_s == NULL || body_s == NULL) {
        free(title_s);
        free(body_s);
        return BW_ERR_INVALID_PAYLOAD;
    }
    void *dialog = g_api.gtk_message_dialog_new(parent, 0, mtype, 1, "%s", body_s);
    free(body_s);
    if (dialog == NULL) {
        free(title_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    if (title_s[0] != '\0' && g_api.gtk_window_set_title != NULL) {
        g_api.gtk_window_set_title(dialog, title_s);
    }
    free(title_s);
    if (g_api.gtk_dialog_run != NULL) g_api.gtk_dialog_run(dialog);
    if (g_api.gtk_widget_destroy != NULL) g_api.gtk_widget_destroy(dialog);
    return BW_OK;
}

int32_t bw_clipboard_read(uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (out_len == NULL) return BW_ERR_INVALID_PAYLOAD;
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) return BW_ERR_INVALID_PAYLOAD;
    if (bw_gtk_ready() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_clipboard_wait_for_text == NULL) return BW_ERR_HOST_UNAVAILABLE;
    void *clipboard = bw_get_clipboard();
    if (clipboard == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *text = g_api.gtk_clipboard_wait_for_text(clipboard);
    if (text == NULL) {
        *out_len = 0u;
        return BW_OK;
    }
    uint64_t total = (uint64_t)strlen(text);
    int32_t result = BW_OK;
    if (total > out_cap) {
        *out_len = total;
        result = BW_ERR_INVALID_PAYLOAD;
    } else {
        if (total > 0u && out_buf != NULL) memcpy(out_buf, text, (size_t)total);
        *out_len = total;
    }
    if (g_api.g_free != NULL) g_api.g_free(text);
    return result;
}

int32_t bw_clipboard_write(const uint8_t *text, uint64_t text_len) {
    if (text_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (text_len > 0u && text == NULL) return BW_ERR_INVALID_PAYLOAD;
    if (bw_gtk_ready() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.gtk_clipboard_set_text == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *text_s = bw_dup_text(text, text_len, (uint64_t)BW_BODY_MAX);
    if (text_s == NULL) return BW_ERR_INVALID_PAYLOAD;
    void *clipboard = bw_get_clipboard();
    if (clipboard == NULL) {
        free(text_s);
        return BW_ERR_HOST_UNAVAILABLE;
    }
    g_api.gtk_clipboard_set_text(clipboard, text_s, (int)text_len);
    if (g_api.gtk_clipboard_store != NULL) g_api.gtk_clipboard_store(clipboard);
    free(text_s);
    return BW_OK;
}

int32_t bw_notify_send(const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len) {
    if (title_len > (uint64_t)BW_TEXT_MAX || body_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    if (bw_api_load() == 0) return BW_ERR_HOST_UNAVAILABLE;
    if (g_api.notify_init == NULL || g_api.notify_notification_new == NULL || g_api.notify_notification_show == NULL) return BW_ERR_HOST_UNAVAILABLE;
    char *title_s = bw_dup_text(title, title_len, (uint64_t)BW_TEXT_MAX);
    char *body_s = bw_dup_text(body, body_len, (uint64_t)BW_BODY_MAX);
    if (title_s == NULL || body_s == NULL) {
        free(title_s);
        free(body_s);
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (g_notify_ready == 0) {
        if (g_api.notify_init("bloody-web") == 0) {
            free(title_s);
            free(body_s);
            return BW_ERR_HOST_UNAVAILABLE;
        }
        g_notify_ready = 1;
    }
    void *notification = g_api.notify_notification_new(title_s, body_s, NULL);
    free(title_s);
    free(body_s);
    if (notification == NULL) return BW_ERR_HOST_UNAVAILABLE;
    void *error = NULL;
    int shown = g_api.notify_notification_show(notification, &error);
    if (error != NULL && g_api.g_error_free != NULL) g_api.g_error_free(error);
    if (g_api.g_object_unref != NULL) g_api.g_object_unref(notification);
    return shown != 0 ? BW_OK : BW_ERR_HOST_UNAVAILABLE;
}

int32_t bw_tray_set(bw_handle win, const uint8_t *tooltip, uint64_t tooltip_len, const uint8_t *menu_json, uint64_t menu_json_len) {
    BwWindow *w = bw_lookup(win);
    if (w == NULL || w->alive == 0) return BW_ERR_INVALID_HANDLE;
    if (tooltip_len > (uint64_t)BW_TEXT_MAX || menu_json_len > (uint64_t)BW_BODY_MAX) return BW_ERR_INVALID_PAYLOAD;
    char *tooltip_s = bw_dup_text(tooltip, tooltip_len, (uint64_t)BW_TEXT_MAX);
    char *menu_s = bw_dup_text(menu_json, menu_json_len, (uint64_t)BW_BODY_MAX);
    if (tooltip_s == NULL || menu_s == NULL) {
        free(tooltip_s);
        free(menu_s);
        return BW_ERR_INVALID_PAYLOAD;
    }
    free(w->tray_tooltip);
    free(w->tray_menu);
    w->tray_tooltip = tooltip_s;
    w->tray_menu = menu_s;
    return BW_OK;
}
