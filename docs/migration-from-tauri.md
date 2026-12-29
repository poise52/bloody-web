# Migrating from Tauri v2 to bloody-web

`bloody-web` deliberately mirrors Tauri v2's mental model — a Rust/Tauri desktop shell becomes a compiled Blood shell, `tauri.conf.json` becomes `bloody-web.json`, Cargo plugins become capability-gated Blood packages, and `@tauri-apps/api` becomes `@bloody-web/api` — while moving capability enforcement to compile time and replacing the Rust runtime layer with a flat C23 `bw_*` ABI.

This cheatsheet is side-by-side: every section shows the Tauri v2 shape on the left/top and the `bloody-web` equivalent on the right/bottom.

## Quick mapping table

| Tauri v2 | bloody-web | Notes |
| --- | --- | --- |
| `tauri.conf.json` | `bloody-web.json` | Same schema family: `productName`, `version`, `identifier`, `build`, `app`, `bundle` |
| `Cargo.toml` dependencies | `package.blood` (`Package { caps, test_caps, deps }`) | Explicit compile-time capabilities; `caps` omitted = all allowed in Blood `0.0.26` |
| `Cargo.toml` `[features]` | `build.features` + Blood compile-time flags | Packages you do not link cost zero binary size and zero capabilities |
| `src-tauri/Cargo.toml` app manifest | `package.blood` app package | `Dep { name: "web_core" }`, `Dep { name: "web_host", allow_ffi: true }` |
| `capabilities/*.json` | manifest `caps`/`Grant` + `app.security` + `CommandAcl` | Compile-time effects plus runtime ACL/CSP |
| `#[tauri::command]` | `web_core.CommandRegistry.register*` handler | Typed `fn(IpcCall) -> HandlerOutcome` |
| `tauri::generate_handler![...]` | `commands.register(...)` / `register_public(...)` | Duplicate names are rejected at registration |
| `tauri::State<T>` managed state | service layers (`provide`/`with` effect handlers) | `Live` layers for OS work, pure-Blood `Stub` layers for tests |
| `AppHandle` / `WebviewWindow` | `web_host.WebWindow` (`linear struct` + `defer close`) | Raw `u64` handle consumed with `move` |
| `invoke("cmd", args)` from JS | `invoke("cmd", args)` from `@bloody-web/api` | Same JSON-RPC envelope `{ id, cmd, params }` |
| `@tauri-apps/api/core` | `@bloody-web/api` | Zero-dependency strict ESM TypeScript SDK |
| `@tauri-apps/api/event` | `listen`, `once`, `emit`, `emitTo` | Same event bridge concept |
| `@tauri-apps/api/window` | `getCurrentWindow()`, `WebviewWindow`, `getByLabel` | Window controls match Tauri method names closely |
| `tauri://localhost` / `http://tauri.localhost` | `bloody://localhost` (macOS/Linux), `https://bloody.localhost` (Windows) | Custom scheme registered secure + CORS-enabled |
| `tauri dev` | `bloody-web dev http://localhost:<port>` | Localhost-only dev URL validation |
| `tauri build` | `bloody-web build app.main --assets dist --out build/app --opt z --lto thin` | Planner validates config, collects assets, emits bundle plans |
| `tauri-plugin-*` crates | `web_plugins/web_*` workspace packages | Each has a pure-Blood `Stub` layer for headless CI |
| `cargo tauri icon` | Supply `bundle.icon` paths (`.icns`, `.ico`, `.png`) | `cli/icon.blood` handles icon planning/validation |

---

## 1. `tauri.conf.json` → `bloody-web.json`

The schema fields intentionally overlap. A Tauri v2 config:

```json
{
  "$schema": "https://schema.tauri.app/config/2",
  "productName": "My App",
  "version": "0.1.0",
  "identifier": "com.example.myapp",
  "build": {
    "beforeDevCommand": "npm run dev",
    "devUrl": "http://localhost:1420",
    "beforeBuildCommand": "npm run build",
    "frontendDist": "../dist"
  },
  "app": {
    "windows": [
      {
        "title": "My App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ],
    "security": {
      "csp": "default-src 'self'; script-src 'self'; style-src 'self'"
    }
  },
  "bundle": {
    "active": true,
    "targets": "all",
    "icon": ["icons/32x32.png", "icons/icon.icns", "icons/icon.ico"],
    "macOS": { "minimumSystemVersion": "11.0" },
    "windows": { "webviewInstallMode": { "type": "downloadBootstrapper" } }
  }
}
```

becomes:

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "My App",
  "version": "0.1.0",
  "identifier": "com.example.myapp",
  "mainBinaryName": "my-app",
  "build": {
    "beforeDevCommand": "npm run dev",
    "devUrl": "http://localhost:5173",
    "beforeBuildCommand": "npm run build",
    "frontendDist": "dist",
    "entry": "app.main"
  },
  "app": {
    "windows": [
      {
        "label": "main",
        "title": "My App",
        "url": "index.html",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ],
    "security": {
      "csp": "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:",
      "mainFrameOnly": true,
      "allowedOrigins": ["bloody://localhost", "https://bloody.localhost"],
      "capabilities": []
    }
  },
  "bundle": {
    "active": true,
    "targets": ["app", "dmg", "deb", "appimage", "msi", "nsis"],
    "icon": ["icons/icon.icns", "icons/icon.ico", "icons/icon.png"],
    "macOS": { "minimumSystemVersion": "11.0", "hardenedRuntime": true },
    "windows": { "webviewInstallMode": { "type": "downloadBootstrapper", "silent": true } }
  }
}
```

Field-by-field notes:

| Tauri field | bloody-web behavior |
| --- | --- |
| `build.frontendDist` | Relative to the project root; `../dist` from `src-tauri` becomes `dist` |
| `build.devUrl` | Must be localhost (`127.0.0.1`, `localhost`, or `::1`); rejected otherwise |
| `app.windows[].label` | Used by IPC routing and ACL; defaults to `main`, must be unique |
| `app.windows[].transparent` | Requires `app.macOSPrivateApi: true` on macOS (not App Store eligible) |
| `app.security.capabilities` | Names cross-checked against `package.blood` `caps` at config parse time |
| `bundle.targets` | Enum: `all`, `app`, `dmg`, `deb`, `rpm`, `appimage`, `msi`, `nsis` |
| `plugins.*` | Per-plugin config keyed by plugin name (`fs`, `store`, `desktop`, `shell`) |
| Legacy flat keys | `name`, `entry`, `dev.url`, `dev.allowed_origins` are still accepted for older configs |
| Extra metadata | `mainBinaryName`, `bundle.publisher`, `bundle.homepage`, `bundle.licenseFile`, `bundle.category`, `share` updater artifacts |

The config parser (`cli/config.blood`) enforces SemVer version, reverse-DNS identifier, valid window labels, no `..` in URLs/asset scopes, no control/backslash characters, and capability cross-checks.

---

## 2. `Cargo.toml` → `package.blood` + capabilities and `Grant`

Tauri v2 app manifest:

```toml
[package]
name = "my-app"
version = "0.1.0"
edition = "2021"

[lib]
name = "my_app_lib"
crate-type = ["staticlib", "cdylib", "rlib"]

[build-dependencies]
tauri-build = { version = "2", features = [] }

[dependencies]
tauri = { version = "2", features = [] }
tauri-plugin-fs = "2"
tauri-plugin-dialog = "2"
tauri-plugin-store = "2"
serde = { version = "1", features = ["derive"] }
serde_json = "1"
```

becomes `package.blood`:

```blood
Package {
    name: "my_app"
    version: "0.1.0"
    caps: [.Fs]
    test_caps: []
    deps: [
        Dep { name: "web_core" }
        Dep { name: "web_host", allow_ffi: true }
        Dep { name: "web_fs" }
        Dep { name: "web_store" }
        Dep { name: "web_desktop" }
    ]
}
```

And workspace root `workspace.blood` (when plugins pull transitive dependencies):

```blood
Workspace {
    toolchain: "0.0.26"
    members: [
        "web_core"
        "web_host"
        "web_plugins/web_fs"
        "web_plugins/web_store"
        "web_plugins/web_desktop"
        "my_app"
    ]
}
```

Capability rules that replace Tauri `capabilities/*.json`:

1. **`caps` is explicit.** In Blood `0.0.26`, omitting `caps` allows **all** host capabilities. List exactly what the app needs:
   - filesystem read/write: `.Fs` (`web_fs`, `web_store`, `web_window_state`, `web_log`, `web_sql`, `web_autostart`)
   - process spawn/open: `.Process` (`web_shell`, `web_opener`, `web_process`, `web_secrets`)
   - network: `.Net` (`web_shell` safe HTTP)
   - environment: `.Env` (`web_os`)
2. **`test_caps` is explicit too.** Use `[]` unless tests exercise host effects.
3. **`allow_ffi: true` only on direct FFI deps.** In practice `web_host` and `web_hybrid`.
4. **Direct vs transitive grants.** Never put `Grant` on a direct dependency. If a dependency itself pulls FFI/transitive capability packages, declare one merged workspace-root grant:

```blood
Grant {
    via: ["direct", "transitive"]
    caps: [.Fs]
    allow_ffi: true
}
```

5. **Runtime allowlist still applies.** `bloody-web.json` `app.security.capabilities` names capabilities requested by the WebView; the CLI rejects any name not listed in `package.blood` `caps`. Then `CommandAcl` allowlists individual commands per window, with main-frame-only default.
6. **`Cargo.lock` equivalent.** After adding packages run `blood pkg lock` and commit the lockfile; CI runs `blood pkg fetch`. Use `blood pkg update` only for deliberate upgrades.

---

## 3. `#[tauri::command]` → `CommandRegistry`

Tauri v2 command registration:

```rust
#[tauri::command]
fn greet(name: &str) -> String {
    format!("Hello, {name}!")
}

#[tauri::command]
fn read_note(path: String) -> Result<String, String> {
    std::fs::read_to_string(&path).map_err(|e| e.to_string())
}

fn main() {
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![greet, read_note])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
```

becomes Blood handlers plus registration in the `CommandRegistry`:

```blood
namespace my_app

priv fn greet_handler(call: web_core.IpcCall) -> web_core.HandlerOutcome {
    let _ = call
    web_core.HandlerOutcome.Ok { body: "\"Hello from Blood!\"" }
}

priv fn read_note_handler(call: web_core.IpcCall) -> web_core.HandlerOutcome {
    if !call.has_params {
        return .InvalidParams { message: "missing params" }
    }
    let _ = call.params
    .Ok { body: "{\"note\":\"ok\"}" }
}

priv fn run() -> u8 needs { web_host.WebHostSys } {
    let assets = web_core.AssetRegistry.new()
    let commands = web_core.CommandRegistry.new()
    if !commands.register_public("greet", .None, greet_handler) {
        return 1
    }
    if !commands.register("read_note", "fs:read", .Object, read_note_handler) {
        return 1
    }
    let config = web_core.WindowConfig.default_window("My App", "bloody://localhost/")
    let win = try {
        web_host.WebWindow.open(config)?
    } catch {
        web_core.WebError { .. } => return 1,
    }
    defer win.close()
    let policy = web_core.OriginPolicy.default()
    let acl = web_core.CommandAcl.new(win.raw())
    acl.set_main_frame_only(true)
    if !acl.allow("greet") {
        return 1
    }
    if !acl.allow("read_note") {
        return 1
    }
    let grants: [str] = ["fs:read"]
    while win.pump_with_security(assets, commands, policy, acl, grants) {}
    0
}

pub fn main() -> u8 {
    provide { web_host.WebHostSys } {
        run()
    }
}
```

Differences to account for:

- **Handlers return `HandlerOutcome`** (`Ok { body }`, `InvalidParams { message }`, `PermissionDenied { message }`) instead of returning `Result<impl Serialize, E>`. Serialize JSON into `body` (use `web_core.json_escape` or a pre-sized buffer); `body` is inserted as the JSON-RPC `result` value.
- **Parameter validation is declarative.** `ParamKind` values are `.None`, `.Any`, `.Object`, `.Array`, `.Text`, `.Number`, `.Boolean`; invalid shapes fail with `ERR_CODE_INVALID_PARAMS` before the handler runs.
- **Permissions are explicit.** `register(name, permission, params, handler)` requires the permission string to appear in the `grants` slice passed to `dispatch`/`pump_with_security`; `register_public` uses an empty permission.
- **Errors map to JSON-RPC codes.** `-32600` invalid request, `-32601` method not found, `-32602` invalid params, `-32001` permission denied. The SDK surfaces them as `BloodyRpcError` with matching numeric codes.
- **Window lifetime is linear.** `WebWindow` is a `linear struct`; always consume it with `defer win.close()` (or `errdefer` on early-failure paths) and never leak the raw `u64`.
- **No macro registry.** Order of registration is explicit and deterministic; duplicate command names return `false` so the app fails fast at startup.
- **Async/streaming.** For long-running operations use `web_core.StreamChannel`/`TargetedEventRouter` or `Channel`/`cancelCommand` on the SDK side instead of Tauri's `Channel`/`ipc::Channel` types.

Frontend call stays almost identical:

```ts
import { invoke } from "@bloody-web/api";

const greeting = await invoke<string>("greet", {});
const note = await invoke<string>("read_note", { path: "notes/today.md" });
```

---

## 4. `@tauri-apps/api` → `@bloody-web/api`

Replace Tauri JS packages with one zero-dependency strict ESM package:

```sh
npm uninstall @tauri-apps/api @tauri-apps/plugin-fs @tauri-apps/plugin-dialog
npm install @bloody-web/api
npm install -D @bloody-web/cli
```

Import mapping:

| Tauri v2 import | bloody-web import |
| --- | --- |
| `import { invoke } from "@tauri-apps/api/core"` | `import { invoke, invokeWithId, cancelCommand, Channel } from "@bloody-web/api"` |
| `import { listen, once, emit, emitTo } from "@tauri-apps/api/event"` | `import { listen, once, emit, emitTo } from "@bloody-web/api"` |
| `import { getCurrentWindow, getAllWindows, Window } from "@tauri-apps/api/window"` | `import { getCurrentWindow, getAllWindows, getByLabel, createWindow, WebviewWindow } from "@bloody-web/api"` |
| `import { getCurrentWebview } from "@tauri-apps/api/webview"` | `import { getCurrentWindow } from "@bloody-web/api"` (window + WebView are one handle) |
| `import { isTauri } from "@tauri-apps/api/core"` | `import { isNativeAvailable } from "@bloody-web/api"` |
| `import { invoke } from "@tauri-apps/plugin-fs"` | `import { fs } from "@bloody-web/api"` |
| `import { open, save, message, ask, confirm } from "@tauri-apps/plugin-dialog"` | `import { dialog } from "@bloody-web/api"` |
| `import { writeText, readText } from "@tauri-apps/plugin-clipboard-manager"` | `import { clipboard } from "@bloody-web/api"` |
| `import { isPermissionGranted, requestPermission, sendNotification } from "@tauri-apps/plugin-notification"` | `import { notification } from "@bloody-web/api"` |
| `import { Command } from "@tauri-apps/plugin-shell"` | `import { shell, opener } from "@bloody-web/api"` |
| `import { fetch as httpFetch } from "@tauri-apps/plugin-http"` | `import { http } from "@bloody-web/api"` |
| `import { load } from "@tauri-apps/plugin-store"` | `import { store } from "@bloody-web/api"` |
| `import Database from "@tauri-apps/plugin-sql"` | `import { sql } from "@bloody-web/api"` |
| `import { platform, version, arch, hostname } from "@tauri-apps/plugin-os"` | `import { os } from "@bloody-web/api"` |
| `import { exit, relaunch } from "@tauri-apps/plugin-process"` | `import { process } from "@bloody-web/api"` |
| `import { register, unregister, isRegistered } from "@tauri-apps/plugin-global-shortcut"` | `import { shortcuts } from "@bloody-web/api"` |
| `import { check } from "@tauri-apps/plugin-updater"` | `import { updater } from "@bloody-web/api"` |
| `import { warn, error } from "@tauri-apps/plugin-log"` | `import { log } from "@bloody-web/api"` |
| `import { saveWindowState, restoreStateCurrent } from "@tauri-apps/plugin-window-state"` | `import { windowState } from "@bloody-web/api"` |
| `import { get } from "tauri-plugin-keyring-api"` / stronghold | `import { secrets } from "@bloody-web/api"` |
| tray icons/menus | `import { tray } from "@bloody-web/api"` |
| `window.__TAURI_INTERNALS__` / `window.__TAURI__` | `window.__BLOODY_POST__` / `window.__BLOODY_WINDOW__` / `window.__BLOODY_EMIT__` |
| `withGlobalTauri: true` | `build.withGlobalTauri` in `bloody-web.json` |
| `convertFileSrc(path)` | Use the SDK binary/frame lane or `fs.readFile`, not file-system URLs |

Side-by-side example:

```ts
// Tauri v2
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { getCurrentWindow } from "@tauri-apps/api/window";
import { open } from "@tauri-apps/plugin-dialog";

const unlisten = await listen<string>("progress", (event) => console.log(event.payload));
const path = await open({ multiple: false });
const text = await invoke<string>("read_note", { path });
await getCurrentWindow().setTitle(`Loaded ${text.length} chars`);
unlisten();
```

```ts
// bloody-web
import { invoke, listen, getCurrentWindow, dialog } from "@bloody-web/api";

const unlisten = listen<string>("progress", (payload) => console.log(payload));
const path = await dialog.open({ multiple: false });
const text = await invoke<string>("read_note", { path });
await getCurrentWindow().setTitle(`Loaded ${text.length} chars`);
unlisten();
```

SDK behaviors worth knowing:

- `invoke` is transport-aware: it uses `window.__BLOODY_POST__` or `webkit.messageHandlers.bloody.postMessage` in the native shell, mock callbacks in tests (`setMockInvokeCallback`), and rejects with `TransportUnavailable` otherwise.
- `invoke` supports `timeoutMs` / `timeout` and `AbortSignal`; `invokeWithId` + `cancelCommand` expose cancellation.
- `listen` returns a plain unsubscribe function (no promise awaiting an unlisten handle); it chains any pre-existing `window.__BLOODY_EMIT__` safely.
- `BloodyRpcError` exposes `code`, `message`, and `data`; `isBloodyRpcError` narrows unknown errors.
- `invokeBinary` + `encodeBinaryFrame`/`decodeBinaryFrame` provide the 16-byte-header binary lane for large payloads.
- `update` events can be sent by Blood via `web_core.EventBus`; window close/file-drop events are exposed through `WebviewWindow.onCloseRequested` and `onFileDrop`.

---

## 5. Plugins mapping

| Tauri v2 plugin / crate | Tauri JS package | bloody-web package | Manifest `caps` | SDK export |
| --- | --- | --- | --- | --- |
| `tauri-plugin-fs` | `@tauri-apps/plugin-fs` | `web_plugins/web_fs` (`web_fs`) | `[.Fs]` | `fs` |
| `tauri-plugin-dialog` | `@tauri-apps/plugin-dialog` | `web_plugins/web_desktop` (`web_desktop`) | `[]` | `dialog` |
| `tauri-plugin-notification` | `@tauri-apps/plugin-notification` | `web_plugins/web_desktop` | `[]` | `notification` |
| `tauri-plugin-clipboard-manager` | `@tauri-apps/plugin-clipboard-manager` | `web_plugins/web_desktop` | `[]` | `clipboard` |
| Tauri tray (`TrayIconBuilder`) | n/a | `web_plugins/web_desktop` | `[]` | `tray` |
| `tauri-plugin-store` | `@tauri-apps/plugin-store` | `web_plugins/web_store` (`web_store`) | `[.Fs]` | `store` |
| `tauri-plugin-shell` | `@tauri-apps/plugin-shell` | `web_plugins/web_shell` (`web_shell`) | `[.Process, .Net]` | `shell` (execute/open) + sidecar service |
| `tauri-plugin-http` | `@tauri-apps/plugin-http` | `web_plugins/web_shell` (`SafeHttp`) | `[.Net]` | `http` |
| `tauri-plugin-opener` | `@tauri-apps/plugin-opener` | `web_plugins/web_opener` (`web_opener`) | `[.Process]` | `opener` |
| `tauri-plugin-os` | `@tauri-apps/plugin-os` | `web_plugins/web_os` (`web_os`) | `[.Env]` | `os` |
| `tauri-plugin-process` | `@tauri-apps/plugin-process` | `web_plugins/web_process` (`web_process`) | `[.Fs, .Process]` | `process` |
| `tauri-plugin-sql` | `@tauri-apps/plugin-sql` | `web_plugins/web_sql` (`web_sql`) | `[.Fs]` | `sql` |
| `tauri-plugin-updater` | `@tauri-apps/plugin-updater` | `cli/updater.blood` signed updater | manifest `caps` per app | `updater` |
| `tauri-plugin-log` | `@tauri-apps/plugin-log` | `web_plugins/web_log` (`web_log`) | `[.Fs]` | `log` |
| `tauri-plugin-global-shortcut` | `@tauri-apps/plugin-global-shortcut` | `web_plugins/web_shortcuts` | `[]` | `shortcuts` |
| `tauri-plugin-window-state` | `@tauri-apps/plugin-window-state` | `web_plugins/web_window_state` | `[.Fs]` | `windowState` |
| `tauri-plugin-deep-link` | `@tauri-apps/plugin-deep-link` | `web_plugins/web_deep_link` | `[]` | Blood `DeepLinkHost` service (wrap with your own command) |
| `tauri-plugin-autostart` | `@tauri-apps/plugin-autostart` | `web_plugins/web_autostart` | `[.Fs]` | Blood `Autostart` service (wrap with your own command) |
| `tauri-plugin-stronghold` / keyring | community package | `web_plugins/web_secrets` | `[.Process]` | `secrets` |
| `tauri-plugin-single-instance` | n/a | `web_plugins/web_process` (`SingleInstance`) | `[.Fs, .Process]` | `process` |
| `tauri-plugin-sidecar` | `@tauri-apps/plugin-shell` sidecar | `web_plugins/web_shell` (`Sidecar`) | `[.Process]` | `shell` / sidecar service |

Every `bloody-web` plugin package ships:

- a `package.blood` with explicit `caps`/`test_caps`,
- a `service` contract (`ScopedFs`, `DesktopHost`, `ShellBridge`, `SafeHttp`, `KeyValueStore`, etc.),
- a `Live` layer that performs OS work under declared effects, and
- a deterministic pure-Blood `Stub` layer so headless tests pass on any CI OS without a WebView.

Plugin config moves from `plugins` in `tauri.conf.json` (or per-plugin config) to the same `plugins` object in `bloody-web.json`:

```json
{
  "plugins": {
    "fs": {
      "readOnly": false,
      "scope": ["$APPDATA/notes/**"]
    },
    "store": {
      "path": "store.json",
      "autoSave": true,
      "debounceMs": 100
    },
    "desktop": {
      "tray": true,
      "notifications": true,
      "clipboard": true,
      "globalShortcut": false
    },
    "shell": {
      "open": true,
      "execute": false,
      "allow": ["https://example.com/**"],
      "deny": []
    }
  }
}
```

Notes:

- `web_fs` scopes are enforced by `ScopedFsPolicy` roots and read-size limits; reject `..` traversal and absolute-path escapes.
- `web_store` persists JSON under the app data directory; keys and values are validated.
- `web_desktop` is pure contract code (`caps: []`) with a portal-backed adapter and a stub; Linux desktop features that lack a portal fallback should be feature-detected.
- `web_shell` separates `ShellBridge` (`Process`) from `SafeHttp` (`Net`): production HTTPS must delegate to OS TLS, not Blood's unaudited `tls` implementation.
- `web_secrets` uses the OS keychain (macOS Keychain, Windows Credential Manager, freedesktop secret service) via argv-safe process bridges, never logging secret values.
- The `updater` capability validates Ed25519-signed update manifests before installation; configure keys per release channel instead of Tauri's minisign updater keys.

---

## 6. Security model differences

| Concern | Tauri v2 | bloody-web |
| --- | --- | --- |
| Capability location | `capabilities/*.json` + `tauri.conf.json` | Compile-time `package.blood` `caps`/`Grant` + `bloody-web.json` `app.security` + runtime `CommandAcl` |
| Capability enforcement | Runtime only | Compile-time effects (`needs`) **and** runtime ACL |
| Origin / scheme | `tauri://localhost`, `http://tauri.localhost` | `bloody://localhost` (macOS/Linux), `https://bloody.localhost` (Windows) |
| IPC command gating | Permission identifiers in capability files | Handler permission string + `grants` + `CommandAcl.allow(cmd)` + window label |
| Frame restriction | Configurable | `acl.set_main_frame_only(true)` default; `app.security.mainFrameOnly` |
| CSP | `app.security.csp` | `app.security.csp` + `devCsp`, injected on custom protocol responses |
| Asset protocol scope | `app.security.assetProtocol` | `app.security.assetProtocol` with relative/`$VAR`-anchored, `..`-free scopes |
| Remote navigation | Allowlist config | Denied by default; `allowRemoteNavigation` opt-in plus exact `allowedOrigins` |
| Plugin isolation | Shared process, runtime permissions | Separate Blood workspace package; unlinked plugin = zero code/capability |
| FFI exposure | Rust runtime | Flat C23 `bw_abi.h`; only `web_host`/`web_hybrid` set `allow_ffi: true` |
| TLS | Rust TLS stack | OS TLS delegation policy; Blood `tls` only for localhost dev/HMR |

---

## 7. Build, bundle, and measured advantages

Command equivalents:

```sh
# Tauri v2
cargo tauri dev
cargo tauri build

# bloody-web
npm run dev            # frontend dev server on 127.0.0.1
bloody-web dev http://localhost:5173
npm run build
bloody-web build app.main --assets dist --out build/app --opt z --lto thin
```

### Measured binary size and hot-path IPC

Measured on this repository's Apple M4 host (10 CPUs, 16 GiB RAM), macOS Darwin 27.2.1 arm64, Blood `0.0.26` (`python3 bench/run.py --quick --markdown`):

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

Reference Tauri v2 ranges (published/community context, **not** measured on this host): ~2.5–10 MiB binary/bundle depending on platform and features, ~40–120 MiB RSS depending on WebView helper processes. Electron is ~80–200+ MiB packaged and ~120–400+ MiB RSS. Only the `bloody-web` rows above are measured; see `docs/benchmarks.md` for methodology, caveats, and why a true comparison must build both apps with the same frontend and hardware.

Why the numbers differ:

- **No Rust runtime layer.** The Blood core compiles to a tiny native binary that links the OS WebView (`WKWebView`, `WebKit2GTK 4.1`, `WebView2`) and embeds compressed static assets via `std.compress`.
- **Compile-time capability stripping.** Packages not linked (and unused plugin stubs) contribute no code; capability grants are checked by the Blood compiler, not shipped as JSON policy interpreted at runtime.
- **Streaming JSON-RPC parsing.** `std.json.Cursor` parses envelopes without building a DOM; the hot path measured 0 heap allocations for parse and 2 small allocations (96 B) for full dispatch with a response body.
- **Zero-alloc binary lane.** The 16-byte `@repr(C)` frame header decodes in 1.699 ns/op with 0 allocations, letting large payloads bypass Base64/JSON escaping.
- **No `@autoreleasepool` churn.** The macOS shim keeps polling paths allocation-free and avoids per-call `@autoreleasepool` in hot loops, with retain-cycle cleanup on window destroy.

---

## 8. Migration checklist

- [ ] Convert `tauri.conf.json` to `bloody-web.json`; fix `frontendDist` to be root-relative; add `entry`/`mainBinaryName`; narrow `bundle.targets`.
- [ ] Replace `Cargo.toml` dependencies with `package.blood` `deps`; set explicit `caps` and `test_caps` (never omit `caps`).
- [ ] Move Tauri `capabilities/*.json` permissions into `CommandRegistry` permission strings + `CommandAcl.allow(...)` + `grants` + `app.security`.
- [ ] Port every `#[tauri::command]` to a `fn(IpcCall) -> web_core.HandlerOutcome` handler and register it with `CommandRegistry.register`/`register_public`.
- [ ] Replace `tauri::Builder` setup with `WebWindow.open` + `pump_with_security`; always `defer win.close()` on the linear `WebWindow`.
- [ ] Swap `@tauri-apps/*` imports for `@bloody-web/api`; replace `window.__TAURI_INTERNALS__` checks with `isNativeAvailable()`.
- [ ] Map each Tauri plugin to its `web_plugins/web_*` package; configure it under `plugins` in `bloody-web.json`; add the matching `caps`.
- [ ] Verify strict CSP HTML (external module scripts/styles only) and no wildcard origins.
- [ ] Run `blood pkg lock && blood pkg fetch`, then the verification gate: `./scripts/check-comments.sh`, `clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m`, `blood check && blood lint && blood test`.
- [ ] Run SDK checks (`cd sdk && npm install && npm run typecheck && npm test`) and `python3 bench/run.py --quick --markdown` to record your own measured numbers.
