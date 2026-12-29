---
name: bloody-web-blood
description: Blood 0.0.26 language idioms, breaking traps, FFI/C23/Obj-C ARC rules, and bloody-web architecture guardrails for DeepSeek workers and reviewers.
---

# Blood `0.0.26` & `bloody-web` Guardrails

Read this BEFORE writing any `.blood`, `.h`, `.c`, or `.m` code in `bloody-web`. Do NOT fall back to Rust, Zig, or C++ syntax.

## 1. Hard Comment Rule (Zero Exceptions)

- Every `.blood`, `.h`, `.c`, and `.m` file MUST start on line 1 with a **1–3 line `//` header comment in English ONLY**.
- **ZERO** inline `//` comments anywhere after the top header.
- **ZERO** `/* ... */` block comments anywhere.
- Always run `./scripts/check-comments.sh` before finishing.

## 2. Blood `0.0.26` Syntax Cheat Sheet (Anti-Hallucination)

| Do THIS in Blood `0.0.26` | NEVER write (Rust/Zig/old Blood hallucination) |
| --- | --- |
| `let x = 1` then `x = 2` | `let mut x = 1` (`let` is mutable by default!) |
| No semicolons at end of statements | `let x = 1;` |
| `namespace web_core` at top of file | `mod web_core;` or `package web_core` |
| Explicit `pub` or `priv` on every item | Unqualified `fn foo()` or `struct Bar` |
| `mut out: RawWebEvent`, `@ptr buf: [u8]` | `out: &mut RawWebEvent`, `buf: *const u8` |
| `move w: WebWindow` + `let WebWindow { raw } = move w` | `Drop` trait or `fn close(self)` |
| `defer w.close()` / `errdefer handle.release()` | Manual cleanup on only the happy path |
| `.Some(v)`, `.None`, `.InvalidHandle` | `Option::Some(v)`, `None`, `WebErrorKind::InvalidHandle` |
| `fails { WebError }` + `fail WebError { ... }` + `?` | `Result<T, WebError>`, `Err(...)` |
| `try { ... } catch { err => ... }` (typed arms) | `catch { _ => ... }` silent wildcard swallow |
| `fn foo(move s: str)` or `s.clone()` when moving read param | Returning/storing a read parameter directly without `move`/`.clone()` |
| `Vec<u8>` or `std.bytes.Bytes` | `std.bytes.Writer` (removed in `0.0.26`!) |
| `{ CONST: CONST }` in struct/variant patterns | `{ CONST }` (binds a local variable in `0.0.26`!) |
| `@target(os: "macos")` | `@target(os = "macos")` |
| `std.hot` opaque `u64` box handles for C callbacks | Mutable global variables |
| `defer keep(buf)` when C retains pointer during call | Letting Blood free `buf` after its last Blood mention |
| `@derive(Copy)` on all-Copy POD structs | Leaving POD structs unmarked (`lint[unmarked_copy]`) |

## 3. Effect Services, Layers & Manifest Capabilities

- **Always set `caps` explicitly** in `package.blood` (`caps: []` denies all host access; **omitting `caps` allows ALL**!).
- Direct deps with FFI: `Dep { name: "web_host", allow_ffi: true }`.
- Transitive deps require a single merged workspace-root `Grant { via: ["direct", "transitive"], caps: [...], allow_ffi: true }` — never put `Grant` on a direct dep.
- Every `service` (`WebView`, plugin services) MUST have:
  1. `pub service Name { ... }`
  2. `pub layer NameLive: Name needs { ... } { ... }`
  3. `pub layer NameStub: Name { ... }` (100% pure Blood, zero FFI, tested headlessly in CI!)

## 4. Zero-Alloc Hot Paths (`@budget`)

- Parse JSON-RPC envelopes using `std.json.Cursor` (`Cursor.new([u8])`, `.field`, `.get_field`, `.as_str_raw`, `.as_u64`), NEVER `std.json.Value.get` (which clones).
- Attach `@budget(max_heap_allocs: 0)` to private test helper functions covering hot-path validators, binary IPC frame codecs, and event polling loops.

## 5. Native C23 / Objective-C ARC Shim Rules (`web_host/native/`)

- **Flat C23 ABI:** All exported functions start with `bw_` and are declared in `web_host/native/bw_abi.h` matching `ffi: Ffi { symbols: ["bw_*"] }`.
- **macOS (`bw_macos.m`):** `-std=c23 -fobjc-arc -O3`. Use `WKWebView` + `WKURLSchemeHandler` (`bloody://`) + `WKScriptMessageHandlerWithReply` (macOS 11+). Guard `webView.inspectable = YES` with `@available(macOS 13.3, *)`. Remove script message handlers in `bw_window_destroy` to avoid retain cycles. Avoid per-call `@autoreleasepool` in poll loops.
- **Linux (`bw_linux.c`):** Pure C23. Register `bloody` scheme as secure + CORS-enabled via `WebKitSecurityManager`. Blood refuses `$ORIGIN` in `ld_flags` and has no dynamic `pkg-config` in `package.blood`; prefer `dlopen("libwebkit2gtk-4.1.so.0")` / `libgtk-3.so.0` headerless shim for portable builds.
- **Windows (`bw_windows.c`):** Pure C23 COM (`#define COBJMACROS`, zero C++ runtime), STA `CoInitializeEx`, virtual host `https://bloody.localhost/` for native secure context, `-Wl,/SUBSYSTEM:WINDOWS` and `-Wl,/DELAYLOAD:WebView2Loader.dll`.
- **Desktop plugin caveat:** Blood's `ui.desktop` supports macOS & Windows only (no Linux) — provide a Linux GTK/xdg portal fallback in `web_plugins/*`.
- **TLS caveat:** Blood's `tls`/`std.crypto` is unaudited pre-alpha; use localhost-only for dev/HMR and OS TLS for production HTTPS.

## 6. Verification Command (Required Before Reporting Done)

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```
