# `bloody-web` Architecture Specification

`bloody-web` mirrors the clean architecture of `bloody-metal`: strict separation between a pure headless Blood core (`web_core`), thin platform shims behind a flat C23 ABI (`web_host`), opt-in capability-gated plugins (`web_plugins/*`), developer tooling (`cli`, `sdk`), and a pure-Blood `Stub` layer so every core and IPC test runs headlessly in CI without an OS display server.

## 1. Package Dependency DAG

```mermaid
flowchart TD
    APP["User App (Blood + Any Web Frontend)"] --> CLI["cli (dev / build / bundle / codegen)"]
    APP --> CORE["web_core (Pure Blood, 0 FFI)"]
    APP --> HOST["web_host (C23 bw_abi + OS WebView)"]
    APP --> PLUGINS["web_plugins/* (fs, dialog, tray, clip, shell, http, kv, sql)"]
    HOST --> CORE
    PLUGINS --> CORE
    HYBRID["web_hybrid (blood-ui / bloody-metal bridge)"] --> HOST
    HYBRID --> CORE
    FRONTEND["Frontend (React/Vue/Svelte/Solid/Vanilla)"] -. "IPC (JSON-RPC + Binary)" .-> SDK["sdk (@bloody-web/api TS)"]
    SDK -. "window.bloody / custom scheme" .-> HOST
```

### Hard Boundary Rules

1. **`web_core/` MUST NEVER import FFI, AppKit, GTK, Win32, or OS windowing.** It holds pure value types, typed errors (`WebError` / `WebErrorKind`), zero-alloc path/origin/frame validators, IPC JSON-RPC (`std.json.Cursor`) + binary frame codec, capability ACL matcher, custom protocol asset registry, and the `WebView` effect `service` + `WebViewStub` layer.
2. **`web_host/` owns ALL native OS code under `web_host/native/`** behind a single flat C23 header (`web_host/native/bw_abi.h`). Every OS handle is exposed as an opaque `uint64_t` (`bw_handle`) and wrapped in a Blood `linear struct` (`WebWindow`, future `WebTray`, `WebMenu`) consumed via `move` + `defer`/`errdefer`.
3. **`web_plugins/*` are independent workspace packages** that declare explicit manifest `caps` (e.g. `.Fs`, `.Process`, `.Net`) and expose Blood `service` contracts + `Stub` layers. An app that does not link a plugin pays zero binary size and holds zero OS capabilities for it.
4. **Pure-Blood `Stub` parity:** Every `service` (`WebView`, `IpcTransport`, `AssetResolver`, and every plugin service) MUST ship a deterministic pure-Blood `*Stub` layer so headless tests pass on any OS without a GUI or WebView runtime.

## 2. Flat C23 Cross-Platform ABI (`web_host/native/bw_abi.h`)

All platform shims implement the exact same `bw_*` C23 symbols so Blood `web_host/ffi.blood` remains 100% OS-agnostic:

| Symbol | Purpose | Hot-Path Constraint |
| --- | --- | --- |
| `bw_abi_version()` | Returns ABI version (`1`) | Constant return |
| `bw_window_create(...)` | Creates OS window + WebView (`WKWebView` / `WebKitWebView` / `WebView2`) | Main thread; returns `0` on failure |
| `bw_window_pump(win)` | Pumps one non-blocking UI event iteration | Zero heap allocs |
| `bw_window_poll_event(win, *out)` | Pops next typed event from fixed-size ring buffer | Zero heap allocs (`@budget(max_heap_allocs: 0)`) |
| `bw_window_eval_js(win, ptr, len)` | Schedules JS evaluation in main frame | Validates non-null ptr & bounds |
| `bw_window_navigate(win, ptr, len)` | Navigates to allowed scheme/origin | Scheme allowlist enforced in Blood first |
| `bw_window_set_title(win, ptr, len)` | Sets native window title (UTF-8) | Bounds-checked copy |
| `bw_window_native_view(win)` | Returns native view/HWND/NSView/GtkWidget handle as `u64` | Enables `blood-ui` / `bloody-metal` hybrid attachment |
| `bw_window_destroy(win)` | Destroys WebView & window, releases native retain/COM refs | Idempotent on `0`; called via linear `WebWindow.close(move w)` |

Planned Wave 1–3 ABI extensions (additive only; bump `bw_abi_version` on breaking layout changes):
- `bw_protocol_register(win, scheme, cb, ctx)` — custom protocol request bridge (`bloody://localhost` on macOS/Linux, `https://bloody.localhost` virtual host on Windows).
- `bw_ipc_set_handler(win, cb, ctx)` & `bw_ipc_post_binary(win, ptr, len)` — bidirectional JS <-> Blood IPC and zero-copy binary fast path.
- `bw_window_attach_child(parent_native_view, rect, ...)` — embeds a child WebView overlay inside a native `blood-ui` or `bloody-metal` `NSView`/`HWND`/`GtkFixed` surface.

## 3. Platform Shim Matrix

| Platform | Shim Source | Engine & APIs | Link / Compiler Constraints |
| --- | --- | --- | --- |
| **macOS** | `web_host/native/bw_macos.m` | `Cocoa` (`NSWindow`) + `WebKit` (`WKWebView`, `WKURLSchemeHandler`, `WKScriptMessageHandlerWithReply` on macOS 11+, `WKUserScript`, `inspectable` guarded `@available(macOS 13.3, *)`) | `-std=c23 -fobjc-arc -O3`; no per-call `@autoreleasepool` in hot loops; zero stray retain/release |
| **Linux** | `web_host/native/bw_linux.c` | `GTK3` + `WebKit2GTK 4.1` (`webkit_web_context_register_uri_scheme` + `webkit_security_manager_register_uri_scheme_as_secure` + `_as_cors_enabled`, `webkit_user_content_manager_register_script_message_handler`) | Pure C23; Blood has no dynamic `pkg-config` in `package.blood` and refuses `$ORIGIN` — prefer headerless `dlopen("libwebkit2gtk-4.1.so.0")` / `libgtk-3.so.0` shim for distro/arch portability |
| **Windows** | `web_host/native/bw_windows.c` | Win32 + WebView2 via **pure C23 COM (`#define COBJMACROS`)** — zero C++ runtime dependency; STA `CoInitializeEx` + Per-Monitor-V2 DPI | `-Wl,/SUBSYSTEM:WINDOWS`, `-Wl,/DELAYLOAD:WebView2Loader.dll`; virtual host `https://bloody.localhost/` for native secure context; PE metadata via `package.blood` `windows: Windows { ... }` |

## 4. Dual-Lane IPC Protocol

1. **Control Lane (JSON-RPC 2.0 over `std.json.Cursor`):**
   - Frontend invokes `invoke(cmd, args)` -> shim delivers UTF-8 slice -> Blood parses request envelope using streaming `std.json.Cursor` without materializing intermediate DOM trees.
   - Dispatches into typed Blood handlers; responses serialize back via pre-sized byte buffer (`bw_window_eval_js` / message reply callback).
2. **Binary Fast Path (Zero-Alloc Frame Lane):**
   - Header layout (`16` bytes, `@repr(C)`): `magic: u32`, `version: u16`, `flags: u16`, `req_id: u32`, `payload_len: u32`.
   - Transports raw bytes (images, audio, file chunks, GPU readbacks from `bloody-metal`) over custom protocol `POST bloody://localhost/__bw_bin/<cmd>` or shared memory buffer without Base64 encoding or JSON escaping.
   - Header validation and routing pass `@budget(max_heap_allocs: 0)`.

## 5. Defense-in-Depth Capability Model

`bloody-web` combines **two** complementary enforcement layers:

1. **Compile-Time Capabilities (Blood `needs` + manifest `caps`/`Grant`):**
   - Blood handlers declare exact effects: `fn read_note(path: str) -> str needs { FsRead } fails { WebError }`.
   - Package manifests (`package.blood`) declare only required `caps` and scoped `Grant` rules; the Blood compiler rejects ambient privilege escalation at build time.
2. **Runtime WebView Capability ACL (`web_core/acl.blood`):**
   - Untrusted web frames cannot call arbitrary Blood handlers.
   - Every IPC call validates: (a) window label, (b) exact origin allowlist (`bloody://localhost`, `https://bloody.localhost`, or dev `http://127.0.0.1:<port>`), (c) main-frame-only check by default, (d) command allowlist, and (e) scoped path/URL pattern checks (`is_safe_asset_path`, canonical root prefix).
   - Default-deny CSP injected on all custom protocol responses; remote `http://`/`https://` navigation blocked unless explicitly granted.

## 6. Hybrid `blood-ui` / `bloody-metal` Mode

Upstream `pkg/ui` (`ui.Window`) and `bloody-metal`'s `metal_window.Window` keep raw platform views private (`host_handle()` / private `raw: u64`). `bloody-web` solves hybrid embedding cleanly via a tagged `RawParentHandle` (`MacNsView(u64)` / `GtkContainer(u64)` / `WinHwnd(u64)`) and `WebView.attach(parent, bounds)`:
- **WebView-in-Native:** Mount a transparent/interactive `WKWebView` (`drawsBackground = NO`), `GtkOverlay`, or child `ICoreWebView2Controller` over a `bloody-metal` `CAMetalLayer` viewport inside `bloody-web`'s hybrid host window (`Window.raw_parent_handle()`), hosting headless `metal` directly without touching `metal_window`.
- **Native-in-WebView:** Reserve a layout rect in HTML/CSS and composite a `bloody-metal` `CAMetalLayer` sibling view underneath/above with zero-copy `IOSurface` sharing or zero-alloc binary IPC frames.
- **Direct `pkg/ui` / `metal_window` adapter:** Optional companion package once upstream exposes raw view handles, or via `ui`'s `ExternalSlot` texture upload bridge.
