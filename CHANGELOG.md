# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-29

First stable release of `bloody-web`, covering Waves 1–8 on Blood `0.0.26`.

### Added

- **Wave 1 — macOS MVP and headless core:** real `WKWebView` host with `WKURLSchemeHandler` (`bloody://localhost`), `WKScriptMessageHandler` JSON-RPC bridge, streaming `std.json.Cursor` router, typed `WebError`/`WebErrorKind` models, `WebView` service + pure-Blood `WebViewStub`, and the embedded-assets `examples/hello_mac` app.
- **Wave 2 — Security and binary fast path:** runtime command ACL with origin allowlist, main-frame-only default, command and scoped-path validation; default-deny CSP builder; compressed asset store (`std.compress` gzip/zstd/deflate variants); 16-byte `@repr(C)` binary IPC frame codec with zero-allocation header validation; event bus.
- **Wave 3 — Linux and Windows native shims:** GTK3 + WebKit2GTK 4.1 shim (`bw_linux.c`) and pure C23 COM WebView2 shim (`bw_windows.c`, `https://bloody.localhost/`) behind the shared `bw_abi.h`; cross-platform CI matrix for macOS, Linux, and Windows.
- **Wave 4 — Frontend SDK, CLI, and templates:** `@bloody-web/api` strict TypeScript SDK (JSON-RPC client, binary frame codec, event bridge, window controls); `cli` with `init`, `dev`, `build`, and `codegen` subcommands plus typed TypeScript binding generation; Vite strict-CSP templates for React, Vue 3, and Vanilla TypeScript with SDK unit tests.
- **Wave 5 — Capability plugins:** `web_plugins/web_fs` (`ScopedFs` with root policy and read limits), `web_plugins/web_store` (`KeyValueStore`), `web_plugins/web_desktop` (dialogs, clipboard, notifications, tray), and `web_plugins/web_shell` (`ShellBridge`, `SafeHttp`) — each with explicit manifest `caps`/`test_caps`, live layer, and pure-Blood stub.
- **Wave 6 — Bundlers and updater:** macOS `.app`/`.dmg` planning with `Info.plist` and `codesign`/`hdiutil` command plans, Linux `.deb`/AppImage staging, Windows WiX/NSIS installer manifests, and Ed25519-signed update manifest verification with strict semver ordering; SHA-pinned CI and release workflows with artifact attestations.
- **Wave 7 — Hybrid interop:** `web_hybrid` package with native-view child WebView attachment, overlay rectangles, hit-region pass-through routing, `HybridOverlay` service + pure-Blood stub, and linear `OverlayHandle` lifecycle.
- **Wave 8 — Benchmarks, docs, and 1.0 polish:** standalone `bench/run.py` harness (binary size, test latency, IPC microbenchmarks, host metadata, Markdown/JSON output, measured vs reference labels); bilingual English/Russian README; benchmark report, upgrading runbook, and 1.0.0 changelog.

### Changed

- Standardized all packages on Blood `0.0.26` syntax, explicit `namespace`, explicit `pub`/`priv`, explicit `caps`/`test_caps`, and `@derive(Copy)` on POD structs.
- Unified native handles as opaque `u64` values wrapped in linear Blood structs with `defer`/`errdefer` cleanup and idempotent destroy paths.
- Added `./scripts/check-comments.sh` and Git hooks enforcing top-of-file English `//` header comments, zero inline/block comments, home-path guards, and Conventional Commits without AI attribution.

### Security

- Enforced compile-time capabilities (`needs` + manifest `caps`/`Grant`) alongside runtime ACL checks for every WebView command invocation.
- Default-deny CSP, path traversal rejection, secure custom-protocol origins, scoped plugin policies, and OS TLS delegation policy for production HTTPS.
- Added `SECURITY.md` describing boundaries, supported toolchain versions, and private vulnerability reporting.

### Performance

- Zero-allocation binary frame header parsing and streaming JSON-RPC parsing on the control lane.
- Pure-Blood headless tests and benchmark harness run without a GUI or WebView runtime.
- Measured on Apple M4 (Blood `0.0.26`, quick mode): stripped `examples/hello_mac` binary 201.46 KiB; 47/47 `web_core` tests in 500.156 ms median; binary frame header decode 1.699 ns/op (0 allocs/op); JSON-RPC parse ping 65.763 ns/op (0 allocs/op); dispatch ping 91.334 ns/op (2 allocs/op, 96 B/op); benchmark harness peak RSS 1.95 MiB.

### Documentation

- Replaced the phase-0 README with an architecture overview, workspace package table, measured benchmark highlights, quickstart, and verification gate commands.
- Added Russian README (`lang/README.ru.md`), full benchmark report (`docs/benchmarks.md`), and upgrade/migration runbook (`docs/upgrading.md`).
