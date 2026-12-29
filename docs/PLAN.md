# `bloody-web` Engineering Roadmap (Phases 0–8)

This roadmap takes `bloody-web` from the Phase-0 compiling skeleton to a production cross-platform Tauri/Wails/Electron replacement written in Blood `0.0.26`. Every phase is partitioned into parallel **DeepSeek worker waves** followed by a mandatory **Reviewer verification gate**.

## Target KPIs vs Tauri / Wails / Electron

| Metric | Electron | Wails v2 | Tauri v2 | `bloody-web` Target |
| --- | --- | --- | --- | --- |
| Minimal Hello Binary (macOS arm64, stripped) | ~120 MB | ~8–12 MB | ~2.5–4 MB | **< 800 KiB** |
| Cold Start to First Paint (Apple Silicon) | ~600–1200 ms | ~150–300 ms | ~120–250 ms | **< 100 ms** |
| Idle RSS (empty app) | ~120–200 MB | ~35–55 MB | ~30–45 MB | **< 30 MB** |
| IPC Round-Trip Latency (small JSON-RPC) | ~0.4–1.0 ms | ~0.3–0.6 ms | ~0.2–0.5 ms | **< 0.15 ms** |
| Binary Frame Dispatch Alloc Count | N/A | >0 | >0 | **0 heap allocs (`@budget`)** |
| Capability Enforcement | Runtime only | Runtime only | Config + Runtime | **Compile-time (`needs`/`caps`) + Runtime ACL** |

## Phase Summary & Wave Cadence

| Phase / Wave | Milestone | Parallel DeepSeek Workers | Mandatory Reviewer Gate |
| --- | --- | :---: | --- |
| **Phase 0 (Done)** | Repo scaffold, `web_core` + `web_host` skeleton, `bw_abi.h`, OpenCode + Reviewer setup | 0 (scaffold complete) | `check-comments.sh`, `clang -fsyntax-only`, `blood check && blood lint && blood test` |
| **Wave 1 (Phase 1)** | **macOS MVP:** Real `WKWebView` + `WKURLSchemeHandler` (`bloody://localhost`) + `WKScriptMessageHandler` + JSON-RPC `std.json.Cursor` router + `examples/hello_mac` | **3 workers** | Live macOS window opens, loads bundled HTML/JS, round-trips `ping`/`echo` IPC, 0 leaks, 0 warnings |
| **Wave 2 (Phase 2)** | **Security & Binary Fast Path:** Runtime ACL (`web_core/acl.blood`), CSP builder, asset bundler (`std.compress`), zero-alloc 16-byte binary IPC lane (`@budget(max_heap_allocs: 0)`), Event bus | **3 workers** | Security audit (`ecc-security`), traversal/origin fuzz tests, `@budget(max_heap_allocs: 0)` green |
| **Wave 3 (Phase 3)** | **Linux & Windows Native Shims:** `bw_linux.c` (GTK3 + WebKit2GTK 4.1) & `bw_windows.c` (pure C23 COM `COBJMACROS` WebView2 + `https://bloody.localhost/`), CI matrix | **3 workers** | Cross-platform C23 syntax checks, Linux/Windows CI jobs green, ABI parity verified |
| **Wave 4 (Phase 4)** | **Frontend SDK, CLI & Dev Experience:** `@bloody-web/api` TypeScript SDK (`sdk/`), `cli/` (`bloody-web init/dev/build/codegen`), typed TS bindings generator from Blood command signatures, Vite/React/Vue/Svelte templates + Playwright E2E | **4 workers** | TS strict typecheck (`ecc-typescript`), React/Vue template smoke tests, Playwright E2E (`ecc-e2e`) |
| **Wave 5 (Phase 5)** | **Core Capability Plugins (`web_plugins/*`):** `fs`, `dialog`, `clipboard`, `tray`, `menu`, `shell`, `kv`/`bsqlite`, `http` (OS TLS note) — each with manifest `caps` + pure-Blood `Stub` | **4 workers** | Compile-time `caps` isolation tests, `Stub` CI tests, `ecc-security` audit per plugin |
| **Wave 6 (Phase 6)** | **Production Bundler & Updater:** macOS `.app`/`.dmg` + ad-hoc/Developer ID signing, Linux AppImage/deb, Windows `.msi`/NSIS + PE icon/version, signed delta updater | **3 workers** | Reproducible package builds, SHA-pinned release workflow (`git-ci-release`), signature verification |
| **Wave 7 (Phase 7)** | **Hybrid `blood-ui` & `bloody-metal` Interop:** `web_hybrid/` child WebView attachment over `CAMetalLayer`/native views, zero-copy `IOSurface` frame bridge, example hybrid editor | **2 workers** | 120 Hz Metal viewport + overlaid WebView HUD with 0 frame drops |
| **Wave 8 (Phase 8)** | **Benchmarks, Hardening & 1.0 Release:** `bench/run.py` reproducible suite (binary size, cold start, idle RSS, JSON-RPC & binary IPC throughput vs Tauri/Wails/Electron), docs polish, `v1.0.0` | **2 workers** | Reproducible `bench/results.json`, 0 lint/security issues, full docs & release notes |

## Execution Workflow Per Wave

1. **Before launching workers:** Ensure `main` is green (`./scripts/check-comments.sh && blood check && blood lint && blood test`).
2. **Spawn parallel workers** with strictly non-overlapping file ownership per wave.
3. **Never allow two workers to edit the same file** (`workspace.blood` and `bw_abi.h` edits are owned exclusively by one ticket per wave).
4. **Run the Reviewer agent** (`.opencode/agents/reviewer.md`) after all workers in the wave finish. Reviewer executes `ecc-verification` + `ecc-security` + `./scripts/check-comments.sh` + `clang -fsyntax-only` + `blood check && blood lint && blood test`.
5. **Reject & bounce** any defect directly back to the owning worker until Reviewer reports `APPROVE (0 defects)`.
6. **Commit with Conventional Commits** (no AI attribution) and advance to the next wave.
