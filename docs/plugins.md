# Plugins

`web_plugins/*` are independent workspace packages. Each declares explicit manifest `caps`, exposes Blood `service` contracts with `Live` layers, and ships a deterministic pure-Blood `Stub` layer so tests run headlessly on any OS without a display server or WebView runtime. An app that does not link a plugin pays zero binary size and holds none of that plugin's capabilities.

All 14 plugins depend only on `web_core` and declare `test_caps: []` in `package.blood`. Only `Live` layers declare `needs { std.sys.* }`; `Stub` layers declare no capabilities.

## Plugin Matrix

| Package (`web_plugins/...`) | Manifest `caps` | Service(s) | Layers (`Live` / `Stub`) | TypeScript SDK namespace |
| --- | --- | --- | --- | --- |
| `web_fs` | `[.Fs]` | `ScopedFs` | `ScopedFsLive(policy)` / `ScopedFsStub(policy)` | `fs` |
| `web_store` | `[.Fs]` | `KeyValueStore`, `JsonStore` | `KeyValueStoreLive(root)`, `JsonStoreLive(root)` / `KeyValueStoreStub`, `JsonStoreStub` | `store` |
| `web_desktop` | `[]` | `DesktopHost` | `DesktopHostPortal` / `DesktopHostStub` | `dialog`, `clipboard`, `notification`, `tray` |
| `web_shell` | `[.Process, .Net]` | `ShellBridge`, `SafeHttp`, `Sidecar` | `ShellBridgeLive(policy)`, `SafeHttpLive(policy)`, `SidecarLive` / `ShellBridgeStub(policy)`, `SafeHttpStub(policy)`, `SidecarStub` | `shell`, `http` |
| `web_os` | `[.Env]` | `OsInfo` | `OsInfoLive` / `OsInfoStub` | `os` |
| `web_process` | `[.Fs, .Process]` | `AppProcess`, `AppProcessStubCtrl`, `SingleInstance` | `AppProcessLive`, `SingleInstanceLive` / `AppProcessStub`, `SingleInstanceStub` | `process` |
| `web_log` | `[.Fs]` | `WebLog` | `WebLogLive(config)` / `WebLogStub` | `log` |
| `web_window_state` | `[.Fs]` | `WindowStateStore` | `WindowStateStoreLive(root)` / `WindowStateStoreStub` | `windowState` |
| `web_shortcuts` | `[]` | `GlobalShortcutHost` | `GlobalShortcutStub` (pure registry, no OS live layer) | `shortcuts` |
| `web_opener` | `[.Process]` | `Opener` | `OpenerLive(policy)` / `OpenerStub(policy)` | `opener` |
| `web_sql` | `[.Fs]` | `SqlDatabase` | `SqlDatabaseStub(policy)` (pure in-memory engine, no OS live layer) | `sql` |
| `web_deep_link` | `[]` | `DeepLinkHost` | `DeepLinkLive` / `DeepLinkStub` | no typed wrapper; use `invoke` |
| `web_autostart` | `[.Fs]` | `Autostart` | `AutostartLive(platform, dir)` / `AutostartStub` | no typed wrapper; use `invoke` |
| `web_secrets` | `[.Process]` | `SecretStore` | `SecretStoreLive(backend)` / `SecretStoreStub` | `secrets` |

## Adding a Plugin to an App

Add the package path and list its capability in `package.blood`:

```sh
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_plugins/web_fs
```

```blood
// Manifest fragment enabling the scoped filesystem plugin.
Package {
    name: "my_app"
    version: "0.1.0"
    caps: [.Fs]
    test_caps: []
    deps: [
        Dep { name: "web_core" }
        Dep { name: "web_fs" }
    ]
}
```

Configure schema-backed plugin settings under `plugins` in `bloody-web.json` (`fs`, `store`, `desktop`, `shell`); see [configuration.md](configuration.md#plugins).

## 1. `web_fs`

- **Caps:** `[.Fs]`
- **Service:** `ScopedFs` (`read`, `read_text`, `write`, `exists`, `list`, `remove`, `mkdir`, `rename`, `copy_file`, `stat`, `append_file`, `read_dir_info`, `remove_recursive`, `watch`, `poll_watch`, `unwatch`)
- **Policy:** `ScopedFsPolicy.single(root, max_read_bytes)`, `ScopedFsPolicy.new(allowed_roots, max_read_bytes)`, `canonicalize_path`, `path_in_root`, `resolve_scoped_path`, `check_read_size`
- **Limits:** `DEFAULT_MAX_READ_BYTES = 1048576`
- **SDK:** `fs.readTextFile`, `fs.readFile`, `fs.writeTextFile`, `fs.writeFile`, `fs.exists`, `fs.mkdir`, `fs.remove`, `fs.rename`, `fs.readDir`, `fs.stat`, `fs.copyFile`

```blood
let policy = web_fs.ScopedFsPolicy.single("/sandbox", web_fs.DEFAULT_MAX_READ_BYTES)
provide { web_fs.ScopedFsStub(policy) } {
    web_fs.ScopedFs.write("/sandbox/note.txt", b"hello")?
    let text = web_fs.ScopedFs.read_text("/sandbox/note.txt")?
}
```

```ts
import { fs } from "@bloody-web/api";

await fs.writeTextFile("note.txt", "hello");
const text = await fs.readTextFile("note.txt");
const exists = await fs.exists("note.txt");
```

## 2. `web_store`

- **Caps:** `[.Fs]`
- **Services:** `KeyValueStore` (`get`, `set`, `delete`, `list_keys`, `clear`) and `JsonStore` (`load`, `save`, `get`, `set`, `has`, `delete`, `reset`, `keys`, `length`, `auto_save`, `auto_save_enabled`)
- **Layers:** `KeyValueStoreLive(root)`, `JsonStoreLive(root)` need `std.sys.Fs`; `KeyValueStoreStub`, `JsonStoreStub`
- **Limits:** `MAX_KEY_BYTES = 256`, `MAX_VALUE_BYTES = 1048576`, `MAX_JSON_DOC_BYTES = 2097152`, `JSON_DOC_FILE_NAME = "store.json"`
- **SDK:** `store.get`, `store.set`, `store.delete`, `store.clear`, `store.keys`, `store.entries`

```blood
provide { web_store.KeyValueStoreStub } {
    web_store.KeyValueStore.set("theme", b"dark")?
    let value = web_store.KeyValueStore.get("theme")?
    let keys = web_store.KeyValueStore.list_keys()?
}
```

```ts
import { store } from "@bloody-web/api";

await store.set("theme", "dark");
const theme = await store.get<string>("theme");
const keys = await store.keys();
```

## 3. `web_desktop`

- **Caps:** `[]` (no host capability required in Blood; platform portal adapter selects macOS native, Windows native, or Linux xdg portal)
- **Service:** `DesktopHost` (`open_file_dialog`, `save_file_dialog`, `notify`, `clipboard_read`, `clipboard_write`, `set_tray_menu`, `backend_kind`)
- **Layers:** `DesktopHostPortal`, `DesktopHostStub`
- **Backends:** `PlatformBackend` = `MacOsNative`, `WindowsNative`, `LinuxXdgPortal`, `HeadlessStub`
- **Limits:** dialog title 256, filters 32 × 64, default dir 4096, notification title 128, body 1024, clipboard 1048576, tray id 64, label 128, shortcut 64, items 64
- **SDK:** `dialog.open/save/message/ask/confirm`, `clipboard.writeText/readText`, `notification.isPermissionGranted/requestPermission/sendNotification`, `tray.setMenu/setTooltip/setIcon/setVisible/destroy`

```blood
provide { web_desktop.DesktopHostStub } {
    let request = web_desktop.NotificationRequest.new("Build", "Finished")?
    web_desktop.DesktopHost.notify(request)?
    let clip = web_desktop.ClipboardText.new("copied")?
    web_desktop.DesktopHost.clipboard_write(clip)?
    let text = web_desktop.DesktopHost.clipboard_read()?
}
```

```ts
import { clipboard, dialog, notification } from "@bloody-web/api";

await clipboard.writeText("copied");
const path = await dialog.open({ title: "Open file", filters: [{ name: "Text", extensions: ["txt"] }] });
await notification.sendNotification({ title: "Build", body: "Finished" });
```

## 4. `web_shell`

- **Caps:** `[.Process, .Net]`
- **Services:** `ShellBridge` (`exec_allowed`, `open_external_url`), `SafeHttp` (`fetch_allowed`), `Sidecar` (`spawn`, `poll`, `write`, `kill`, `wait`)
- **Layers:** `ShellBridgeLive(policy)` needs `std.sys.Process`, `SafeHttpLive(policy)` needs `std.sys.Net` + `std.sys.Dns`, `SidecarLive` needs `std.sys.Process`; stubs `ShellBridgeStub(policy)`, `SafeHttpStub(policy)`, `SidecarStub`
- **Policy:** `ShellPolicy.new(allowed_commands, max_args, max_arg_len)`, `HttpPolicy.new(allowed_origins, max_response_bytes)`, `HttpPolicy.with_os_tls_delegation`
- **TLS:** `TlsMode.RejectUnaudited` is the default; `with_os_tls_delegation` delegates to OS TLS because Blood's own TLS is unaudited
- **SDK:** `shell.open`, `shell.execute`, `http.fetch`

```blood
let allowed: Vec<str> = ["echo", "git"]
let shell_policy = web_shell.ShellPolicy.new(allowed, 0, 0)
provide { web_shell.ShellBridgeStub(shell_policy) } {
    let args: Vec<str> = ["hello"]
    let result = web_shell.ShellBridge.exec_allowed("echo", args)?
}
```

```ts
import { http, shell } from "@bloody-web/api";

await shell.open("https://example.com/docs");
const output = await shell.execute("git", ["status", "--short"], { cwd: "src" });
const response = await http.fetch({ url: "https://api.example.com/health", method: "GET" });
```

## 5. `web_os`

- **Caps:** `[.Env]`
- **Service:** `OsInfo` (`platform`, `arch`, `family`, `os_type`, `version`, `locale`, `hostname`, `eol`, `theme`, `snapshot`)
- **Layers:** `OsInfoLive` needs `std.sys.Env`; `OsInfoStub`
- **Limits:** `MAX_LOCALE_BYTES = 35`, `MAX_HOSTNAME_BYTES = 253`, `MAX_VERSION_BYTES = 64`
- **SDK:** `os.platform`, `os.version`, `os.arch`, `os.hostname`

```blood
provide { web_os.OsInfoStub } {
    let platform = web_os.OsInfo.platform()
    let snapshot = web_os.OsInfo.snapshot()
}
```

```ts
import { os } from "@bloody-web/api";

const platform = await os.platform();
const version = await os.version();
const arch = await os.arch();
const hostname = await os.hostname();
```

## 6. `web_process`

- **Caps:** `[.Fs, .Process]`
- **Services:** `AppProcess` (`exit`, `relaunch`), `AppProcessStubCtrl` (`exit_codes`, `relaunches`, `clear`), `SingleInstance` (`acquire_lock`, `forward_args`, `poll_forwarded`, `release_lock`)
- **Layers:** `AppProcessLive` needs `std.sys.Process`, `SingleInstanceLive` needs `std.sys.Fs`; `AppProcessStub` implements `AppProcess` + `AppProcessStubCtrl`, `SingleInstanceStub`
- **Limits:** app ID 128, forwarded args 64, arg length 4096, cwd 4096, inbox 262144 bytes, queued forwards 256, relaunch args 64
- **SDK:** `process.exit`, `process.relaunch`

```blood
provide { web_process.AppProcessStub } {
    web_process.AppProcess.exit(0)
    let codes = web_process.AppProcessStubCtrl.exit_codes()
    assert codes.len() == 1
}
```

```ts
import { process as appProcess } from "@bloody-web/api";

await appProcess.relaunch();
await appProcess.exit(0);
```

## 7. `web_log`

- **Caps:** `[.Fs]`
- **Service:** `WebLog` (`log_record`, `flush`, `set_min_level`, `records`)
- **Layers:** `WebLogLive(config)` needs `std.sys.Fs`; `WebLogStub`
- **Config:** `RotatingFileLogConfig.new(dir, file_name, max_bytes, max_files)`
- **Types:** `LogLevel` (`Trace`, `Debug`, `Info`, `Warn`, `Error`), `LogTarget` (`Stdout`, `File`, `Webview`)
- **SDK:** `log.trace`, `log.debug`, `log.info`, `log.warn`, `log.error` (command `log.write`)

```blood
provide { web_log.WebLogStub } {
    web_log.WebLog.set_min_level(.Warn)?
    web_log.WebLog.log_record(web_log.LogRecord.new(.Error, .File, "failed"))?
    web_log.WebLog.flush()?
    let records = web_log.WebLog.records()
}
```

```ts
import { log } from "@bloody-web/api";

await log.info("window ready");
await log.warn("cache miss");
await log.error("request failed");
```

## 8. `web_window_state`

- **Caps:** `[.Fs]`
- **Service:** `WindowStateStore` (`save`, `load`)
- **Layers:** `WindowStateStoreLive(root)` needs `std.sys.Fs`; `WindowStateStoreStub`
- **Types:** `SavedWindowState`, `MonitorRect`, `WindowPosition` (15 presets: `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight`, `TopCenter`, `BottomCenter`, `LeftCenter`, `RightCenter`, `Center`, `TrayLeft`, `TrayBottomLeft`, `TrayRight`, `TrayBottomRight`, `TrayCenter`, `TrayBottomCenter`)
- **Helpers:** `clamp_to_monitors`, `compute_position`, `serialize_window_state`, `deserialize_window_state`, `DEFAULT_FILENAME = ".window-state.json"`
- **SDK:** `windowState.save`, `windowState.restore`, `windowState.get`

```blood
provide { web_window_state.WindowStateStoreStub } {
    let state = web_window_state.SavedWindowState.default_for("main")
    web_window_state.WindowStateStore.save(state)?
    let loaded = web_window_state.WindowStateStore.load("main")?
}
```

```ts
import { windowState } from "@bloody-web/api";

await windowState.save("main");
const snapshot = await windowState.get("main");
await windowState.restore("main");
```

## 9. `web_shortcuts`

- **Caps:** `[]`
- **Service:** `GlobalShortcutHost` (`register`, `unregister`, `unregister_all`, `is_registered`)
- **Layers:** `GlobalShortcutStub` — a deterministic pure-Blood registry; no OS global hotkey live layer ships in-tree
- **Helpers:** `parse_shortcut`, `ShortcutRegistry`, `ModifierBits`, `MOD_CTRL/MOD_ALT/MOD_SHIFT/MOD_SUPER/MOD_ALL`, `cmd_or_ctrl_bit`
- **Limits:** `MAX_SHORTCUT_BYTES = 64`
- **SDK:** `shortcuts.register`, `shortcuts.unregister`, `shortcuts.unregisterAll`, `shortcuts.isRegistered`

```blood
provide { web_shortcuts.GlobalShortcutStub } {
    let spec = web_shortcuts.parse_shortcut("CmdOrCtrl+Shift+K")?
    web_shortcuts.GlobalShortcutHost.register(spec)?
    assert web_shortcuts.GlobalShortcutHost.is_registered(spec)
}
```

```ts
import { shortcuts } from "@bloody-web/api";

await shortcuts.register("CmdOrCtrl+Shift+K", "open-command-palette");
const registered = await shortcuts.isRegistered("CmdOrCtrl+Shift+K");
await shortcuts.unregisterAll();
```

## 10. `web_opener`

- **Caps:** `[.Process]`
- **Service:** `Opener` (`open_url`, `open_path`, `reveal_item_in_dir`)
- **Layers:** `OpenerLive(policy)` needs `std.sys.Process`; `OpenerStub(policy)`
- **Policy:** `OpenerPolicy.default()` allows `https` and `mailto` with path scope `/`; `OpenerPolicy.new(allowed_schemes, path_pattern)`, `with_path_scope`, `with_scheme`, `allows_url`, `allows_path`; blocked schemes include `http`, `javascript`, `file`, `data`, `vbscript`
- **Limits:** `DEFAULT_MAX_URL_LEN = 2048`, `DEFAULT_MAX_PATH_LEN = 4096`, `MAX_SCHEME_LEN = 32`
- **SDK:** `opener.openUrl`, `opener.openPath`, `opener.revealItemInDir`

```blood
let policy = web_opener.OpenerPolicy.default()?
provide { web_opener.OpenerStub(policy) } {
    assert web_opener.Opener.open_url("https://example.com/docs")?
}
```

```ts
import { opener } from "@bloody-web/api";

await opener.openUrl("https://example.com/docs");
await opener.openPath("docs/readme.md");
await opener.revealItemInDir("docs/readme.md");
```

## 11. `web_sql`

- **Caps:** `[.Fs]`
- **Service:** `SqlDatabase` (`open`, `execute`, `select`, `apply_migrations`, `close`)
- **Layers:** `SqlDatabaseStub(policy)` — a pure-Blood parameterized in-memory SQL engine; no OS database driver live layer ships in-tree
- **Policy:** `SqlPolicy.new(scope, options)`, `SqlPolicyOptions.default()` (single statement, writable), `read_only_mode()`, `permissive()`; `resolve_url` accepts `sqlite:` URLs only
- **Limits:** URL 4096, query 1048576, parameters 1024, migration description 256
- **SDK:** `sql.execute`, `sql.select`

```blood
let scope = web_core.PathScope.new("/data/**")?
let policy = web_sql.SqlPolicy.new(scope, web_sql.SqlPolicyOptions.default())
provide { web_sql.SqlDatabaseStub(policy) } {
    web_sql.SqlDatabase.open("sqlite:/data/app.db")?
    let empty = Vec.new<web_sql.SqlValue>()
    let result = web_sql.SqlDatabase.execute("CREATE TABLE notes (id INTEGER, body TEXT)", empty)?
}
```

```ts
import { sql } from "@bloody-web/api";

await sql.execute("INSERT INTO notes (body) VALUES (?)", ["hello"]);
const rows = await sql.select<{ id: number; body: string }>("SELECT id, body FROM notes");
```

## 12. `web_deep_link`

- **Caps:** `[]`
- **Service:** `DeepLinkHost` (`register_scheme`, `parse_incoming`, `take_pending`)
- **Layers:** `DeepLinkLive`, `DeepLinkStub`
- **Types:** `DeepLinkUrl { scheme, host, path, query }`, `DeepLinkRegistry`
- **Rules:** `is_valid_scheme` enforces RFC 3986 syntax; reserved schemes `http`, `https`, `file`, `javascript`, `data` are rejected
- **Limits:** `MAX_SCHEME_BYTES = 64`, `MAX_URL_BYTES = 8192`, `MAX_PENDING_LINKS = 256`
- **SDK:** no typed wrapper in `sdk/src/plugins.ts`; expose the service through a command you register and call it with `invoke`

```blood
provide { web_deep_link.DeepLinkStub } {
    web_deep_link.DeepLinkHost.register_scheme("myapp")?
    let url = web_deep_link.DeepLinkHost.parse_incoming("myapp://open/note?id=7")?
    let pending = web_deep_link.DeepLinkHost.take_pending()
}
```

```ts
import { invoke } from "@bloody-web/api";

const parseCommand = "deep_link.parse_incoming";
const url = await invoke<{ scheme: string; host: string; path: string; query: string }>(parseCommand, {
  raw: "myapp://open/note?id=7",
});
```

## 13. `web_autostart`

- **Caps:** `[.Fs]`
- **Service:** `Autostart` (`enable`, `disable`, `is_enabled`)
- **Layers:** `AutostartLive(platform, dir)` needs `std.sys.Fs`; `AutostartStub`
- **Platforms:** `AutostartPlatform` = `MacOsLaunchAgent`, `LinuxXdgAutostart`, `WindowsRunKey`
- **Renderers:** `render_launch_agent_plist`, `render_xdg_desktop`, `render_windows_reg_entry`, `format_windows_run_value`, `launch_agent_path`, `xdg_desktop_path`
- **Limits:** app name 128, app ID 256, exec path 4096, args 32 × 4096
- **SDK:** no typed wrapper in `sdk/src/plugins.ts`; expose the service through a command you register and call it with `invoke`

```blood
let args: Vec<str> = ["--minimized"]
let config = web_autostart.AutostartConfig.new(
    "My App",
    "com.example.myapp",
    "/Applications/My App.app/Contents/MacOS/my-app",
    args,
)?
provide { web_autostart.AutostartStub } {
    web_autostart.Autostart.enable(config)?
    assert web_autostart.Autostart.is_enabled(config)?
}
```

```ts
import { invoke } from "@bloody-web/api";

const enableCommand = "autostart.enable";
const enabled = await invoke<boolean>(enableCommand, {
  appName: "My App",
  appId: "com.example.myapp",
  execPath: "/Applications/My App.app/Contents/MacOS/my-app",
  args: ["--minimized"],
});
```

## 14. `web_secrets`

- **Caps:** `[.Process]`
- **Service:** `SecretStore` (`set_secret`, `get_secret`, `delete_secret`, `has_secret`, `backend_kind`)
- **Layers:** `SecretStoreLive(backend)` needs `std.sys.Process`; `SecretStoreStub`
- **Backends:** `SecretBackend` = `MacOsKeychain`, `LinuxSecretService`, `WindowsCredManager`, `MemoryStub`; `backend_for_os`, `current_backend`
- **Command builders:** `build_set_command`, `build_get_command`, `build_delete_command`, `build_has_command`
- **Limits:** `MAX_NAME_BYTES = 128`, `MAX_SECRET_BYTES = 65536`, `DEFAULT_TIMEOUT_NS = 15000000000`
- **SDK:** `secrets.get`, `secrets.set`, `secrets.delete`, `secrets.has`

```blood
provide { web_secrets.SecretStoreStub } {
    web_secrets.SecretStore.set_secret("com.example.app", "alice", b"top-secret")?
    assert web_secrets.SecretStore.has_secret("com.example.app", "alice")?
    let value = web_secrets.SecretStore.get_secret("com.example.app", "alice")?
}
```

```ts
import { secrets } from "@bloody-web/api";

await secrets.set("api.key", "top-secret");
const value = await secrets.get("api.key");
const present = await secrets.has("api.key");
await secrets.delete("api.key");
```

## Pure-Blood Stub CI Testing Pattern

Every plugin ships `tests.blood` that runs without a GUI, filesystem, process spawn, or network:

1. Test validators and codecs through private helpers marked `@budget(max_heap_allocs: 0)` so zero-alloc hot paths stay zero-alloc.
2. Exercise `Stub` layers by wrapping calls in `provide { LayerName } { ... }` or `provide { LayerName(policy) } { ... }`.
3. Exercise `Live` layers against deterministic stdlib test effects: `std.sys.MemFs`, `std.sys.Env.Empty` / `std.sys.Env.Test`, and `std.sys.Process.Test`.
4. Assert typed failure kinds with typed catch arms, never `catch { _ => ... }`.

```blood
// Headless test file shape for any plugin stub.
namespace web_fs

@budget(max_heap_allocs: 0)
priv fn check_root_boundaries() -> bool {
    web_fs.path_in_root("/sandbox/file", "/sandbox")
        && !web_fs.path_in_root("/etc/passwd", "/sandbox")
}

test "ScopedFsStub writes and reads inside root" {
    let policy = web_fs.ScopedFsPolicy.single("/sandbox", 64)
    provide { web_fs.ScopedFsStub(policy) } {
        web_fs.ScopedFs.write("/sandbox/note.txt", b"hello")?
        assert web_fs.ScopedFs.read_text("/sandbox/note.txt")? == "hello"
    }
}

test "ScopedFsLive works against MemFs" {
    let policy = web_fs.ScopedFsPolicy.single("/sandbox", 64)
    provide { std.sys.MemFs, web_fs.ScopedFsLive(policy) } {
        web_fs.ScopedFs.write("/sandbox/note.txt", b"hello")?
        assert web_fs.ScopedFs.read_text("/sandbox/note.txt")? == "hello"
    }
}
```

Run all workspace tests, including every plugin `tests.blood`, from the repository root:

```sh
export PATH="$HOME/.blood/bin:$PATH"
blood check && blood lint && blood test
```

## Related Documentation

- [configuration.md](configuration.md#plugins) — `plugins` manifest section.
- [ipc-and-capabilities.md](ipc-and-capabilities.md) — capabilities, `Grant`, `needs`, and runtime ACL.
- [getting-started.md](getting-started.md) — adding Blood packages with `blood pkg add`.
- [ARCHITECTURE.md](ARCHITECTURE.md) — plugin boundary rules and stub parity.
