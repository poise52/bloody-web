# `bloody-web` Benchmarks

This document records the measured quick-mode benchmark run on Apple Silicon, explains how each number was produced, and compares `bloody-web` honestly against Tauri v2, Wails v2, and Electron.

## Reproducing

```sh
python3 bench/run.py --quick --markdown
```

Full mode (3 measured test runs and 5 benchmark samples instead of quick mode's 1 test run and 2 samples):

```sh
python3 bench/run.py --markdown
```

JSON output for CI ingestion:

```sh
python3 bench/run.py --quick --json
```

The harness lives outside `workspace.blood`, uses only the Python 3 standard library, writes temporary build and benchmark workspaces under the OS temporary directory, and never modifies repository sources.

## Quick Run Report (Measured)

- Schema: `bloody-web-bench/v1`
- Mode: `quick`
- Generated (UTC): `2026-12-29T19:19:01Z`

### Host and toolchain

| Field | Value |
| --- | --- |
| OS | Darwin 27.2.1 arm64 |
| Kernel/version | Darwin Kernel Version 27.2.0: Wed Oct 14 23:47:07 PDT 2026; root:xnu-13432.41.4~25/RELEASE_ARM64_T8132 |
| CPU model | Apple M4 |
| CPU count | 10 |
| Memory | 16.00 GiB |
| Blood | blood 0.0.26 (#26b18274, store vintage #33f2e756) |
| Python | 3.14.7 |

### Binary size (measured)

Build command: `blood build example_hello_mac.main --opt z --lto thin -o <tmp>/example_hello_mac`

| Metric | Label | Bytes | Human |
| --- | --- | ---: | --- |
| Raw binary | measured | 207262 | 202.40 KiB |
| Stripped binary (`strip`) | measured | 206296 | 201.46 KiB |

Build wall time: 1565.15 ms

### Pure Blood test suite latency (measured)

Command: `blood test web_core --release` (release mode, `BLOOD_NO_VERDICT_CACHE=1`)

| Metric | Value | Label |
| --- | --- | --- |
| Suite | `web_core` | measured |
| Tests executed / passed / failed | 47 / 47 / 0 | measured |
| Median wall latency (1 run(s) after warmup) | 500.156 ms | measured |
| Min / mean wall latency | 500.156 / 500.156 ms | measured |
| Individual runs | 500.156 ms | measured |

### IPC microbenchmarks (measured)

Command: `blood bench --samples 2 --warmup-ms 10 --min-ms 25 --format=json`

Workspace: temporary workspace with copied `web_core` and pure-Blood `ipc_bench` package

| Benchmark | Label | Median ns/op | p95 ns/op | Alloc/op | Heap B/op | Copies/op |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `bench_binary_frame_header_decode` | measured | 1.699 | 1.771 | 0.00 | 0.00 | 0.00 |
| `bench_ipc_dispatch_ping` | measured | 91.334 | 92.000 | 2.00 | 96.00 | 0.00 |
| `bench_ipc_parse_ping` | measured | 65.763 | 65.881 | 0.00 | 0.00 | 0.00 |

Peak RSS of benchmark harness: 1.95 MiB (2048000 bytes)  
Benchmark process wall time: 1021.68 ms

### Side-by-side baselines (measured vs reference)

Reference rows are indicative published/community ranges and were **not** measured on this host; only the `bloody-web` row is measured by this run.

| Framework | Label | Implementation | Binary size | Runtime footprint | Source |
| --- | --- | --- | --- | --- | --- |
| bloody-web | measured | Blood 0.0.26 + OS WebView (WKWebView/WebKit2GTK/WebView2) | raw 202.40 KiB / stripped 201.46 KiB | 1.95 MiB peak RSS (pure-Blood bench harness; no GUI) | measured on this host by `bench/run.py` |
| Tauri v2 | reference | Rust runtime + OS WebView (WRY/TAO) | ~2.5-10 MiB (app binary/bundle varies by platform) | ~40-120 MiB RSS (OS WebView helper processes vary) | https://v2.tauri.app/ and https://github.com/tauri-apps/tauri |
| Wails v2 | reference | Go runtime + OS WebView (WKWebView/WebKit2GTK/WebView2) | ~4-15 MiB (Go runtime and bindings; platform dependent) | ~60-180 MiB RSS (OS WebView helper processes vary) | https://wails.io/ and https://github.com/wailsapp/wails |
| Electron | reference | Node.js runtime + bundled Chromium | ~80-200+ MiB (packaged app; installer ~60-120 MiB) | ~120-400+ MiB RSS (multi-process Chromium) | https://www.electronjs.org/docs/latest/tutorial/application-distribution |

## Methodology

### Binary size

`bench/run.py` builds `examples/hello_mac` from the workspace with production-oriented flags (`--opt z --lto thin`), copying the output into an ephemeral directory. It records the exact raw byte size and the byte size after `strip` on a separate copy. This binary includes embedded HTML, JavaScript, and CSS assets and the real macOS host shim, but it is a minimal example rather than a full production application bundle with icons, metadata, and frontend build artifacts.

### Test suite latency

The headless `web_core` test suite runs in release mode with `BLOOD_NO_VERDICT_CACHE=1` so every measured invocation executes tests rather than reading cached verdicts. One warm-up invocation primes compiler and object caches and is excluded. Quick mode performs one measured run (shown as median, min, and mean of that single run); full mode performs three measured runs.

### IPC microbenchmarks

The harness creates a temporary workspace outside the repository, copies the current `web_core` source package, and generates a pure-Blood `ipc_bench` package with explicit `caps: []` and `test_caps: []`. It then runs `blood bench` against three real code paths:

- `bench_ipc_parse_ping`: `web_core.parse_jsonrpc_request`, the streaming JSON-RPC envelope parser.
- `bench_ipc_dispatch_ping`: `web_core.CommandRegistry.dispatch`, including parse, route, and handler response.
- `bench_binary_frame_header_decode`: `web_core.BinaryFrameHeader.parse_header`, decoding the fixed 16-byte binary IPC header.

Reported columns are median and p95 nanoseconds per operation, allocations per operation, heap bytes per operation, and buffer copies per operation. Quick mode uses `--samples 2 --warmup-ms 10 --min-ms 25`; full mode uses `--samples 5 --warmup-ms 100 --min-ms 250`. These are Blood-side microbenchmarks: they do not include browser JavaScript parsing, WebView process IPC serialization, or OS window compositing.

### Host metadata

The report captures OS version, kernel version, architecture, CPU model, logical CPU count, total memory, Blood version, Python version, UTC timestamp, schema version, and run mode. Emitted strings are sanitized so repository roots, temporary directories, and personal home paths never appear in reports.

## Honest Interpretation and Limitations

1. **Measured row only for `bloody-web`.** Tauri v2, Wails v2, and Electron figures are reference ranges from published documentation and community reports across multiple platforms and application configurations. They were not built or measured on this Apple M4 host.
2. **Runtime footprint is not a full GUI app.** The measured 1.95 MiB peak RSS belongs to the pure-Blood benchmark harness process without a native window or WebView helper process. A real `bloody-web` GUI app also pays OS WebView process overhead (WKWebView, WebKit2GTK, or WebView2), just as Tauri and Wails do. Electron additionally ships and runs its own Chromium and Node.js runtime.
3. **Binary size measures the minimal example.** The 201.46 KiB stripped binary is a tiny embedded-assets macOS example. Real applications grow with compiled Blood code, frontend assets, and packaging metadata. Still, because `bloody-web` links the OS WebView rather than bundling a browser engine, its baseline is in a different class from Electron's 80–200+ MiB packaged runtime and substantially smaller than typical Tauri/Wails base binaries.
4. **IPC numbers are hot-path microbenchmarks.** The 65.763 ns/op parse and 91.334 ns/op dispatch figures describe pure Blood parsing/routing on the harness process, not end-to-end JavaScript-to-native round trips. The 16-byte binary frame header decode is 1.699 ns/op with zero allocations and zero heap bytes; JSON-RPC ping dispatch performs two small allocations (96 bytes) per operation.
5. **Same-machine comparisons require measuring competitors.** For a strict comparison, build Tauri v2, Wails v2, and Electron apps with the same frontend payload, hardware, power mode, and thermal state, measure cold start, idle RSS with the WebView helper processes included, and end-to-end IPC round-trip latency. The benchmark harness is intentionally structured so reference rows are clearly labeled and never mixed into measured statistics.
6. **Quick-mode variance.** Quick mode uses one measured test run and two benchmark samples with a 25 ms minimum measurement window, so treat small differences as indicative and run full mode for release-quality numbers.
