# Upgrading `bloody-web`

This guide covers two upgrade paths:

1. Upgrading the Blood toolchain pinned by `workspace.blood` using `./scripts/upgrade-blood.sh`.
2. Migrating an application from the `bloody-web` v0.1 development line to `v1.0.0`.

`bloody-web` v1.0.0 targets Blood `0.0.26`; framework versions and Blood toolchain versions are independent.

## Upgrading the Blood Toolchain

The repository pins its Blood toolchain in `workspace.blood`:

```text
Workspace {
    toolchain: "0.0.26"
    ...
}
```

`./scripts/upgrade-blood.sh` is a safe dry-run/apply helper that reads the current pin from `workspace.blood`, checks installed toolchains, previews or applies migration steps, updates the CI workflow pin, and re-runs the verification gate.

### Prerequisites

- `blood` installed and available on `PATH` (the script prepends `~/.blood/bin` automatically).
- A clean Git working tree before `--apply` (the script refuses to run on dirty changes).
- Network access if the target toolchain is not installed yet (`blood toolchain install <VERSION>` runs automatically).
- A feature branch for the upgrade commit.

```sh
git checkout -b chore/blood-<VERSION>
```

### 1. Check current status and newer releases

```sh
./scripts/upgrade-blood.sh --check
```

This prints:

- the current pin from `workspace.blood`,
- installed toolchains (`blood toolchain list`),
- available update status (`blood update --check`).

If an update exists, install it with `blood update` or let the upgrade helper install the target version.

### 2. Dry-run preview (no file edits)

Pass the target version as `X.Y.Z` (without a leading `v`):

```sh
./scripts/upgrade-blood.sh 0.0.27
```

The dry-run:

- installs the target toolchain if missing,
- prints migration notes from `~/.blood/toolchains/v<VERSION>/share/migrations/` when available (`api-diff.txt`, `UPGRADE.md`),
- runs `blood pkg update --dry-run`,
- runs `blood rewrite --to <TARGET> --from <CURRENT>`,
- runs `blood check --all-errors`,
- runs `blood lint --fix --dry-run`.

Review every change the preview reports before applying.

### 3. Apply the upgrade

Ensure the working tree is clean, then run:

```sh
./scripts/upgrade-blood.sh 0.0.27 --apply
```

The apply mode:

- verifies `git status --porcelain` is empty,
- runs `blood pkg update`,
- runs `blood rewrite --to <TARGET> --from <CURRENT> --apply --allow-dirty`,
- runs `blood pkg lock` and `blood pkg fetch`,
- runs `blood lint --fix`,
- updates `BLOOD_VERSION` in `.github/workflows/ci.yml`,
- runs `./scripts/check-comments.sh`,
- syntax-checks `web_host/native/*.m` with `clang -fsyntax-only` on macOS,
- runs `blood check --all-errors`, `blood lint`, and `blood test` under the target toolchain.

### 4. Update the repository pin and metadata

After `--apply` succeeds, complete these manual updates (the script does not rewrite them all automatically):

1. Update `toolchain: "<NEW_VERSION>"` in `workspace.blood`.
2. Update `BLOOD_VERSION` references in `.github/workflows/*.yml` if any workflow was not covered.
3. Re-check `package.blood` manifests for explicit `caps` and `test_caps`.
4. Update the supported Blood toolchain table in `SECURITY.md`.
5. Add a `CHANGELOG.md` entry describing the toolchain bump and any source rewrites.

### 5. Verify and commit

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test

cd sdk && npm install && npm run typecheck && npm test && cd ..
python3 bench/run.py --quick --markdown
```

Review `git diff`, commit with a Conventional Commit (for example `chore(toolchain): upgrade blood to 0.0.27`), and tag only after CI is green on macOS, Linux, and Windows.

### Rollback

Because `--apply` requires a clean tree, rollback is a normal Git operation:

```sh
git restore .
git clean -fd
git checkout -
```

If the toolchain itself must be removed, use `blood toolchain list` and remove only the unused target version; keep the previous pinned version installed.

## v0.1 → v1.0.0 Migration Checklist

`v1.0.0` is the first stable release covering Waves 1–8: real OS WebView hosts, runtime ACL/CSP, dual-lane IPC, plugins, CLI/SDK/templates, packaging/updater planners, hybrid interop, and benchmarks.

### Toolchain and manifests

- [ ] Pin `toolchain: "0.0.26"` in `workspace.blood`.
- [ ] Set an explicit `caps` array in every `package.blood` (and `test_caps` for tests). Omitting `caps` grants all capabilities in Blood `0.0.26`.
- [ ] Declare `deps` explicitly; only packages that touch the native host should request `Dep { name: "web_host", allow_ffi: true }`.
- [ ] Keep `web_core` strictly headless: `caps: []`, zero FFI, zero OS UI imports.
- [ ] Bump your application package version to `1.0.0` and align `@bloody-web/api` in `package.json` to the version shipped with this release (currently `0.1.0` in `sdk/package.json`).

### Blood `0.0.26` source migration

- [ ] Replace removed `std.bytes.Writer` usage with `Vec<u8>` or `std.bytes.Bytes`.
- [ ] Remove `let mut`; `let` is mutable by default.
- [ ] Remove trailing semicolons and use leading-dot enum variants (`.Some`, `.None`).
- [ ] Put parameter mutability before the name (`mut out: RawWebEvent`, `@ptr title: [u8]`).
- [ ] Use `@target(os: "macos")` with a colon rather than `=`.
- [ ] Replace mutable globals with `std.hot`; use `{ CONST: CONST }` in struct patterns.
- [ ] Pin C-borrowed slices with `defer keep(v)` before they leave scope.
- [ ] Keep every `.blood`, `.h`, `.c`, and `.m` file to a 1–3 line English `//` header comment at the top and zero inline or block comments.

### Host and window lifecycle

- [ ] Open windows through `WebHostLive` + `web_host.WebWindow.open(config)`.
- [ ] Consume `WebWindow` handles with `move`, and always release them with `defer win.close()` or `errdefer`.
- [ ] Serve bundled app content from `bloody://localhost/` on macOS/Linux and `https://bloody.localhost/` on Windows.
- [ ] Route native events through `pump_with_handlers` or `pump_with_handlers_grants`; do not bypass the event loop.
- [ ] For hybrid `blood-ui` / `bloody-metal` embedding, attach overlays through `web_hybrid` using the native view handle from `WebWindow.native_view()`.

### Security and capabilities

- [ ] Keep handler effects explicit with `needs { ... }` and map failures to `WebError`.
- [ ] Register only intended commands in `CommandRegistry`, and apply `CommandAcl` allowlists with the default main-frame-only check.
- [ ] Restrict `OriginPolicy` to the app scheme plus an explicit dev port (`http://127.0.0.1:<port>`), never wildcard origins.
- [ ] Validate asset paths through `AssetRegistry` / `normalize_asset_path` and keep `DEFAULT_CSP` (or an equally strict CSP) on protocol responses.
- [ ] Scope filesystem plugins (`web_fs`, `web_store`) with `ScopedFsPolicy` roots and read-size limits.
- [ ] Restrict `web_shell` process programs and `SafeHttp` origins; use OS TLS delegation for production HTTPS instead of Blood's unaudited TLS.

### IPC and frontend SDK

- [ ] Use JSON-RPC envelopes `{ id, cmd, params }` over the control lane and keep request/response handling streaming via `std.json.Cursor`.
- [ ] Use the 16-byte binary frame header (`magic`, `version`, `flags`, `req_id`, `payload_len`) for binary payloads instead of Base64 or JSON escaping.
- [ ] Upgrade frontend code to the `@bloody-web/api` package shipped with this release (`invoke`, `invokeBinary`, `listen`, window controls, `BloodyRpcError` handling).
- [ ] Ensure HTML uses external module scripts and stylesheets with no inline scripts, styles, or event handlers so strict CSP works.
- [ ] Copy from `templates/react`, `templates/vue`, or `templates/vanilla` if starting a new frontend.

### Plugins and CLI

- [ ] Split legacy monolithic plugin code into the v1.0.0 packages: `web_fs` (`ScopedFs`), `web_store` (`KeyValueStore`), `web_desktop` (`DesktopHost`), and `web_shell` (`ShellBridge`, `SafeHttp`).
- [ ] Provide or consume the pure-Blood `Stub` layer for every plugin service in headless tests.
- [ ] Use CLI subcommands `bloody-web init [dir]`, `dev [url]`, `build [entry]`, and `codegen <source.blood>`.
- [ ] Use the `cli` packaging planners for macOS `.app`/`.dmg`, Linux `.deb`/AppImage, and Windows WiX/NSIS output, and the Ed25519 signed updater for release verification.
- [ ] Update any old `bloody-web` dev scripts to use the v1.0.0 CLI flags (`--out`, `--assets`, `--opt`, `--lto`, `--dev`).

### Final release verification

- [ ] Run the full verification gate:

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```

- [ ] Run SDK checks (`cd sdk && npm install && npm run typecheck && npm test`).
- [ ] Run `python3 bench/run.py --quick --markdown` and confirm no personal paths appear in generated output.
- [ ] Update `CHANGELOG.md`, `SECURITY.md`, and your app's release notes before tagging `v1.0.0`.
