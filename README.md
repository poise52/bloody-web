# bloody-web

**English** | [Русский](lang/README.ru.md)

**Cross-platform (macOS, Linux, Windows) desktop webview runtime in Blood `0.0.26` — compile-time capabilities, zero-alloc hot paths, tiny native binaries, and hybrid `blood-ui` / `bloody-metal` interop.**

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

`bloody-web` is a clean-architecture alternative to Tauri, Wails, and Electron built in Blood `0.0.26`. Frontends use any standard web stack (React, Vue, Svelte, Solid, Vanilla TS/HTML) rendered by the OS system WebView (`WKWebView`, `WebKit2GTK 4.1`, `WebView2`), while the backend runs compiled Blood code with linear handle safety (`linear struct`), algebraic effects (`service`/`layer`), and compile-time capability gates (`needs` + manifest `caps`/`Grant`).

> [!NOTE]
> **Distribution status:** `bloody-web` is currently source-only on GitHub and has **not yet been published** to external package registries (`npm` packages `@bloody-web/api`, `@bloody-web/cli`, `create-bloody-web`; tagged GitHub Releases / `blood.so`; Homebrew tap; Arch AUR; WinGet / Scoop / Chocolatey; NixOS FlakeHub / nixpkgs; Flathub / Snapcraft; SchemaStore; GitHub Marketplace). Until the first public release is published, clone this repository and link `sdk/` / `packages/cli/` locally via `file:` in `package.json` or build directly with `blood`.

## Documentation Index

| Document | Description |
| --- | --- |
| [docs/getting-started.md](docs/getting-started.md) | Install Blood, scaffold a project, run the dev loop, and build your first app |
| [docs/configuration.md](docs/configuration.md) | `bloody-web.json` schema, windows, security, bundle, and plugin settings |
| [docs/ipc-and-capabilities.md](docs/ipc-and-capabilities.md) | JSON-RPC and binary IPC lanes, `CommandRegistry`, ACL/CSP, and capabilities |
| [docs/plugins.md](docs/plugins.md) | Built-in plugin packages, service/layer/stub contracts, and capability matrix |
| [docs/frontends.md](docs/frontends.md) | Connector guide for Vanilla TS, React 19, Vue 3, Svelte 5, SolidJS, Nuxt 4, SvelteKit, Next.js, Astro, Angular, Qwik, HTMX, and WASM/Trunk |
| [docs/packaging-and-distribution.md](docs/packaging-and-distribution.md) | End-to-end macOS, Linux, Windows, Homebrew, Docker, GitHub Action, npm OIDC, and `blood pkg`/`blood.so` distribution |
| [docs/migration-from-tauri.md](docs/migration-from-tauri.md) | Side-by-side Tauri v2 → `bloody-web` cheatsheet with measured size and IPC advantages |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Clean architecture boundaries, `bw_abi.h` contract, dual-lane IPC, capability model, platform shims |
| [docs/benchmarks.md](docs/benchmarks.md) | Measured Apple Silicon benchmark report, methodology, and reference comparisons |
| [docs/upgrading.md](docs/upgrading.md) | Blood toolchain upgrade workflow and v0.1 → v1.0.0 migration checklist |
| [docs/PLAN.md](docs/PLAN.md) | Phase 0–8 roadmap and wave verification gates |
| [CHANGELOG.md](CHANGELOG.md) | Keep a Changelog release history |
| [SECURITY.md](SECURITY.md) | Security boundaries and vulnerability reporting |

## Architecture Overview

- **Headless core (`web_core/`)** — pure Blood with `caps: []` and zero FFI: typed errors, window models, streaming JSON-RPC router (`std.json.Cursor`), 16-byte binary IPC frame codec, asset registry with `std.compress` variants, CSP/origin/path ACL, event bus, and the `WebView` service plus pure-Blood `WebViewStub`.
- **Native host (`web_host/`)** — flat C23 ABI in `web_host/native/bw_abi.h` (`bw_*` symbols) behind Objective-C ARC (`bw_macos.m`), GTK3 + WebKit2GTK 4.1 (`bw_linux.c`), and pure C23 COM WebView2 (`bw_windows.c`). Opaque `u64` handles are wrapped in linear structs (`WebWindow`) with `defer`/`errdefer` cleanup and the `WebHostLive` layer.
- **Capability plugins (`web_plugins/*`)** — separate workspace packages with explicit manifest `caps`, `service` contracts, `Live` layers, and deterministic pure-Blood `Stub` implementations for headless CI.
- **Hybrid interop (`web_hybrid/`)** — child WebView overlays attached to native `NSView` / `GtkFixed` / `HWND` parents for `blood-ui` and `bloody-metal` viewports.
- **Developer tooling (`cli/`, `sdk/`, `templates/`)** — Blood CLI for project init/dev/build/codegen, packaging planners, and signed update verification; zero-dependency strict TypeScript SDK; Vite templates for React, Vue 3, Svelte 5, SolidJS, and Vanilla TypeScript.
- **Benchmarks (`bench/`)** — standalone Python 3 harness kept outside `workspace.blood`; measures real local binary size, test latency, and IPC microbenchmarks.

### Workspace Packages

| Path | Workspace member | Role |
| --- | :---: | --- |
| `web_core/` | Yes | Strictly headless pure Blood core: types, errors, IPC, binary frames, ACL/CSP, assets, events, `WebView` service + `WebViewStub` (`caps: []`, zero FFI) |
| `web_host/` | Yes | Platform WebView host behind flat C23 `bw_abi.h`, macOS/Linux/Windows shims, linear `WebWindow`, `WebHostLive` layer |
| `web_hybrid/` | Yes | Hybrid child WebView overlay types, hit routing, `HybridOverlay` service + stub for native view attachment |
| `web_plugins/web_fs/` | Yes | Scoped filesystem plugin (`caps: [.Fs]`) with path policy, `ScopedFs` service, live and stub layers |
| `web_plugins/web_store/` | Yes | Persistent key-value store plugin (`caps: [.Fs]`) with key/value validation and stub layer |
| `web_plugins/web_desktop/` | Yes | Dialog, clipboard, notification, and tray contracts with platform portal adapter and stub (`caps: []`) |
| `web_plugins/web_shell/` | Yes | Scoped process execution and safe HTTP plugin (`caps: [.Process, .Net]`) with OS TLS delegation policy |
| `cli/` | Yes | `bloody-web` CLI (`init`, `dev`, `build`, `codegen`), macOS `.app`/`.dmg`, Linux `.deb`/AppImage, Windows WiX/NSIS planners, Ed25519 signed updater |
| `sdk/` | No | `@bloody-web/api` strict TypeScript SDK: JSON-RPC client, binary frame codec, event bridge, window controls |
| `templates/` | No | Minimal strict-CSP Vite templates: `react/`, `vue/`, `svelte/`, `solid/`, `vanilla/` |
| `examples/hello_mac/` | Yes | macOS hello-world example serving embedded HTML/CSS/JS over `bloody://localhost` with live `ping` IPC |
| `bench/` | No | Reproducible benchmark runner (`bench/run.py`), quick/full modes, Markdown/JSON reports outside the workspace |

## Measured Benchmark Highlights

Quick run on this machine (`python3 bench/run.py --quick --markdown`), Apple M4 (10 CPUs, 16 GiB RAM), macOS Darwin 27.2.1 arm64, Blood `0.0.26`.

| Metric | Label | Measured value |
| --- | --- | --- |
| `examples/hello_mac` raw binary | measured | 207,262 bytes (202.40 KiB) |
| `examples/hello_mac` stripped binary | measured | 206,296 bytes (201.46 KiB) |
| Release build wall time | measured | 1565.15 ms |
| `web_core` test suite | measured | 47 passed / 47, 0 failed; 500.156 ms median |
| JSON-RPC parse ping | measured | 65.763 ns/op median, p95 65.881 ns; 0 allocs/op |
| JSON-RPC dispatch ping | measured | 91.334 ns/op median, p95 92.000 ns; 2 allocs/op, 96 B/op |
| Binary frame header decode (16 B) | measured | 1.699 ns/op median, p95 1.771 ns; 0 allocs/op |
| Pure-Blood benchmark harness peak RSS | measured | 1.95 MiB (2,048,000 bytes) |

Reference baselines are indicative published/community ranges and were **not** measured on this host; only the `bloody-web` row above is measured.

| Framework | Label | Binary size | Runtime footprint |
| --- | --- | --- | --- |
| `bloody-web` | measured | raw 202.40 KiB / stripped 201.46 KiB | 1.95 MiB peak RSS (pure-Blood bench harness; no GUI) |
| Tauri v2 | reference | ~2.5–10 MiB (platform/bundle dependent) | ~40–120 MiB RSS (OS WebView helper processes vary) |
| Wails v2 | reference | ~4–15 MiB (Go runtime + bindings) | ~60–180 MiB RSS (OS WebView helper processes vary) |
| Electron | reference | ~80–200+ MiB (bundled Chromium) | ~120–400+ MiB RSS (multi-process Chromium) |

See [docs/benchmarks.md](docs/benchmarks.md) and [bench/README.md](bench/README.md) for full methodology, caveats, and why reference rows are order-of-magnitude context rather than a same-machine comparison.

## Quickstart

Prerequisites: Blood `0.0.26` on `PATH` (standard install location `~/.blood/bin`), a C23/Objective-C compiler, and platform WebView development libraries for native builds (Cocoa/WebKit on macOS, GTK3 + WebKit2GTK 4.1 on Linux, WebView2 on Windows).

```sh
export PATH="$HOME/.blood/bin:$PATH"

# Headless core tests
blood test web_core --release

# Build the macOS embedded-assets example
blood build example_hello_mac.main --opt z --lto thin -o build/hello_mac

# Build the CLI
blood build cli.main -o build/bloody-web

# Run the benchmark report
python3 bench/run.py --quick --markdown
```

## Verification Gate

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```

For SDK changes:

```sh
cd sdk && npm install && npm run typecheck && npm test
```

## Git Hooks

```sh
git config --local core.hooksPath .githooks
```

Hooks enforce the 1–3 line English top-of-file `//` comment rule, zero inline comments, C23/Obj-C syntax checks, `blood check && blood lint`, optional `gitleaks`, home-path guards, and Conventional Commits without AI attribution.

## Project Policies

See the [Documentation Index](#documentation-index) above for all guides, plus [CHANGELOG.md](CHANGELOG.md) for release history and [SECURITY.md](SECURITY.md) for security boundaries and vulnerability reporting.
