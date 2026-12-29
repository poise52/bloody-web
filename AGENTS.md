# Agent Instructions for `bloody-web`

## Verification Gate (Run Before Reporting Done)
```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```

## Architecture Boundaries
- `web_core/`: strictly headless pure Blood (`caps: []`, zero FFI, zero OS UI). Types, errors, IPC (`std.json.Cursor` + binary frames), ACL, protocol security, `WebView` service + `WebViewStub`.
- `web_host/`: native OS WebView host behind flat C23 `web_host/native/bw_abi.h` (`bw_*` symbols). Wraps opaque `u64` handles in `linear struct` + `WebHostLive`.
- `web_plugins/*`: separate workspace packages with explicit manifest `caps`, `service` + `Live` + pure-Blood `Stub`.
- `examples/*`: separate workspace members; `bench/` stays **outside** `workspace.blood`.
- Never allow two parallel workers to edit the same file. Never edit `workspace.blood` or `bw_abi.h` outside the assigned ticket.

## Strict Code Style & Blood `0.0.26` Rules
- **Comments (HARD RULE):** **1–3 line `//` English header comment at the very top of each `.blood`, `.h`, `.c`, `.m` file ONLY.** Zero inline `//` comments, zero `/* */` block comments, zero docblocks. Enforced by `./scripts/check-comments.sh`.
- **Blood `0.0.26` syntax:** Explicit `namespace <pkg>`, explicit `pub` / `priv`, no trailing `;`, no `let mut` (`let` is mutable by default), mutability before parameter name (`mut out: RawWebEvent`, `@ptr title: [u8]`), `.Some`/`.None` leading dots, no `catch { _ => ... }`.
- **Ownership & resources:** All native handles are `linear struct` consumed via destructuring (`let WebWindow { raw } = move w`) with `defer` / `errdefer` on every exit path. Moving out of a read parameter requires `move` on the param or `.clone()`.
- **0.0.26 gotchas:** `{ CONST: CONST }` in struct patterns; `std.bytes.Writer` removed (use `Vec<u8>`/`std.bytes.Bytes`); `@target(os: "macos")` uses `:` not `=`; pin C-borrowed slices with `defer keep(v)`; use `std.hot` instead of mutable globals; set `caps: [...]` explicitly on every package (omitting `caps` allows ALL!).
- **Hot paths & FFI:** Use `@repr(C)` POD event structs + ring-buffer polling; keep hot loops free of heap allocs and verify via `@budget(max_heap_allocs: 0)` on private test helpers. Never use `$ORIGIN` in Linux `ld_flags`. Do not use Blood's unaudited `tls` for production internet HTTPS.
- **Commits:** Conventional Commits (`feat(web_core): ...`), imperative lowercase, <=72 chars, no trailing period, no `--no-verify`, no AI attribution / `Co-authored-by`.

## Required Skills
- Always load `bloody-web-blood` before writing Blood or C23/Obj-C shim code.
- Load `ecc-verification` and `ecc-security` for all reviews, IPC, ACL, and FFI work.
- Load `ecc-performance` for hot paths/benchmarks; `ecc-typescript`/`ecc-react`/`ecc-vue`/`ecc-accessibility`/`ecc-e2e` for `sdk/`, `templates/`, and `e2e/`; `git-ci-release`/`git-hooks`/`git-repo-docs` for CI/release/docs.
