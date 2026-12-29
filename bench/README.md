# bloody-web benchmark suite

`bench/` is an independent benchmark harness that stays outside the root `workspace.blood`. It measures real local `bloody-web` metrics using only the Python 3 standard library (zero external pip dependencies) and the installed Blood toolchain.

## Quick start

```sh
python3 bench/run.py --quick --markdown
```

Other output modes:

```sh
python3 bench/run.py --quick --json
python3 bench/run.py --quick --no-baselines
python3 bench/run.py --markdown
```

If `blood` is not already on `PATH`, the runner also checks `BLOOD_BIN` and the standard `~/.blood/bin/blood` install location. A build failure (for example, the macOS-only `examples/hello_mac` host on Linux) is recorded as unavailable without aborting the remaining measurements; the process exits non-zero only when the pure-Blood test or microbenchmark runs fail.

## What is measured

### 1. Binary size (`measured`)

Builds the embedded-assets example with the production flags:

```sh
blood build example_hello_mac.main --opt z --lto thin -o <tmp>/example_hello_mac
```

The build output is written to an ephemeral temporary directory (`<tmp>`), never into the repository. The harness records:

- **Raw binary size**: exact byte size of the freshly built executable.
- **Stripped binary size**: exact byte size after copying the executable and running `strip` (macOS) or `strip --strip-all` (Linux) on the copy.
- Build wall time and the normalized command line.

### 2. Pure Blood test suite latency (`measured`)

Runs the headless `web_core` test suite in release mode with verdict caching disabled so each run executes the tests:

```sh
BLOOD_NO_VERDICT_CACHE=1 blood test web_core --release --format=json
```

One warm-up invocation primes the compiler/object cache and is excluded from statistics. Measured wall-clock runs follow:

- `--quick`: 1 measured run
- default/full: 3 measured runs

Reported values: per-run milliseconds, min, median, and mean wall latency, plus executed/passed/failed/skipped counts parsed from Blood's JSON output.

### 3. IPC microbenchmarks (`measured`)

`bench/run.py` creates a temporary workspace under `<tmp>` outside the root `workspace.blood`, copies the current `web_core` source package into it (excluding test files), and generates a tiny pure-Blood `ipc_bench` package with explicit `caps: []` and `test_caps: []`. The package is compiled and executed with Blood's statistical benchmark harness:

```sh
blood bench --samples N --warmup-ms W --min-ms M --format=json
```

The three measured microbenchmarks exercise real `web_core` code:

| Benchmark | Path exercised |
| --- | --- |
| `bench_ipc_parse_ping` | `web_core.parse_jsonrpc_request` streaming JSON-RPC envelope parse |
| `bench_ipc_dispatch_ping` | `web_core.CommandRegistry.dispatch` parse + route + handler response |
| `bench_binary_frame_header_decode` | `web_core.BinaryFrameHeader.parse_header` fixed 16-byte binary IPC header |

Reported values per benchmark: median/min/mean/p95 ns per iteration, allocations per iteration, heap bytes per iteration, buffer copies per iteration, and process peak RSS. Settings:

- `--quick`: `--samples 2 --warmup-ms 10 --min-ms 25`
- default/full: `--samples 5 --warmup-ms 100 --min-ms 250`

Because the benchmark runs against a fresh copy of the current `web_core` sources, it measures the same code as the repository without editing or adding the benchmark package to the root workspace.

## Hardware and OS metadata capture

Every report captures reproducible host context without printing personal paths:

- OS family, product version (for example `sw_vers -productVersion` on macOS or `PRETTY_NAME` from `/etc/os-release` on Linux), kernel release/version, and CPU architecture.
- CPU model and logical CPU count.
- Total physical memory in bytes.
- Blood version string from `blood --version` and Python version.
- UTC generation timestamp, schema version (`bloody-web-bench/v1`), and run mode (`quick` or `full`).

All emitted strings pass through a sanitizer that replaces the repository root with `<repo>`, the temporary directory with `<tmp>`, and personal home paths with `~` or `<home>/...`. No generated output contains absolute personal paths.

## Side-by-side baselines (`measured` vs `reference`)

Markdown and JSON reports optionally include a comparison table with three reference frameworks: **Tauri v2**, **Wails v2**, and **Electron**. Each row is explicitly labeled:

- `measured`: the `bloody-web` row is produced by this run on the current host (binary size from the build above; runtime footprint is the peak RSS of the pure-Blood benchmark harness process, not a GUI WebView process).
- `reference`: indicative published/community ranges for Tauri v2, Wails v2, and Electron. These rows are **not** measured on this machine and are never mixed into measured statistics.

Reference rows are intended for order-of-magnitude context only: they span multiple platforms, bundle strategies, frontend payloads, and WebView engines. For strict comparisons, measure the competitor apps on the same hardware/OS with the same frontend payload. Suppress the table with `--no-baselines`.

Published/community reference sources used for the approximate ranges:

- Tauri v2: <https://v2.tauri.app/> and <https://github.com/tauri-apps/tauri>
- Wails v2: <https://wails.io/> and <https://github.com/wailsapp/wails>
- Electron: <https://www.electronjs.org/docs/latest/tutorial/application-distribution>

## Reproducible methodology notes

1. Run from any directory; the script anchors the repository root relative to `bench/run.py`.
2. Use release builds and disable verdict caching for test timings (`BLOOD_NO_VERDICT_CACHE=1`).
3. Use the same machine, power mode, and thermal state for comparisons; the report includes the hardware/OS metadata needed to compare runs.
4. Binary output and generated Blood benchmark workspaces live in a temporary directory and are removed when the run finishes. No files outside `bench/` are modified by the harness in the repository.
5. JSON output is stable and machine-readable for CI ingestion; Markdown output is suitable for pull-request comments and release notes.
