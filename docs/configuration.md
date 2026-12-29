# Configuration Reference

`bloody-web.json` is the application manifest for a `bloody-web` desktop app. The canonical schema is [`schema/bloody-web.schema.json`](../schema/bloody-web.schema.json), compatible with JSON Schema Draft 2020-12 and Draft-07 tooling. Every object in the schema sets `"additionalProperties": false`, so unknown keys fail validation instead of being silently ignored.

## Minimal Example

```json
{
  "$schema": "./schema/bloody-web.schema.json",
  "productName": "My App",
  "version": "0.1.0",
  "identifier": "com.example.my-app",
  "build": {
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build",
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "entry": "app.main"
  },
  "app": {
    "windows": [
      {
        "label": "main",
        "title": "My App",
        "width": 1024,
        "height": 768,
        "minWidth": 640,
        "minHeight": 480,
        "resizable": true,
        "fullscreen": false
      }
    ],
    "security": {
      "csp": "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self' ipc: http://ipc.localhost",
      "allowedOrigins": [
        "bloody://localhost",
        "https://bloody.localhost",
        "http://localhost:5173"
      ]
    },
    "macOSPrivateApi": false
  },
  "bundle": {
    "active": true,
    "targets": "all"
  },
  "plugins": {}
}
```

## Top-Level Fields

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `$schema` | URI reference | — | Schema URI for validation and autocomplete. |
| `productName` | string, 1–128 chars | `"bloody-web-app"` | Human-readable application name in titles, bundles, and installers. |
| `version` | SemVer 2.0.0 string | `"0.1.0"` | Application semantic version. |
| `identifier` | reverse-domain string, max 155 chars | `"com.example.app"` | Bundle IDs, desktop entries, installer identity, and IPC origin checks. Must match `^[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)+$`. |
| `build` | `BuildConfig` | — | Frontend build and dev-server integration. |
| `app` | `AppConfig` | — | Windows, security, tray icon, and macOS private API settings. |
| `bundle` | `BundleConfig` | — | Packaging, signing, and installer configuration. |
| `plugins` | `PluginsConfig` | — | Per-plugin configuration keyed by plugin name. |
| `name` | string, 1–64 chars | — | **Deprecated.** Legacy CLI name emitted by `bloody-web init`. Prefer `productName` and `identifier`. |
| `entry` | non-empty string | — | **Deprecated.** Legacy Blood entry symbol. Prefer `build.entry`. |
| `dev` | `DevConfig` | — | **Deprecated.** Legacy dev proxy config. Prefer `build.devUrl` and `app.security.allowedOrigins`. |

## `build`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `beforeDevCommand` | `CommandConfig` | — | Command started before launching the development WebView. |
| `beforeBuildCommand` | `CommandConfig` | — | Command run before bundling, for example `npm run build`. |
| `beforeBundleCommand` | `CommandConfig` | — | Command run after building and before platform bundle creation. |
| `devUrl` | `http`/`https` URI | `"http://localhost:5173"` | Dev server URL loaded by `bloody-web dev`. Keep on localhost unless explicitly allowed. |
| `frontendDist` | non-empty string | `"dist"` | Directory of built frontend assets embedded into the binary. |
| `entry` | non-empty string | `"app.main"` | Blood entry symbol built by `bloody-web build`. |
| `features` | unique string array | `[]` | Compile-time Blood feature flags enabled for the app. |
| `withGlobalTauri` | boolean | `false` | Expose the runtime bridge as a global object in the WebView in addition to the module SDK. |
| `runner` | object | — | Custom runner wrapped around the compiled app. |

`CommandConfig` is either a non-empty command string or an object:

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `script` | non-empty string (required) | — | Command line to run. |
| `cwd` | non-empty string | — | Working directory relative to the project root. |
| `wait` | boolean | `true` | Wait for the command to finish before continuing. |

`runner` requires `executable` (non-empty string) and accepts `args` (string array, default `[]`).

## `app`

### `app.windows[]`

`windows` is an array of `WindowConfig`; when omitted it defaults to one window with label `main`, title `bloody-web`, `800×600`, `resizable: true`, `fullscreen: false`.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `label` | string matching `^[A-Za-z0-9\-/_\.]+$` | `"main"` | Unique window label used by IPC and ACL rules. |
| `title` | string | `"bloody-web"` | Initial native window title. |
| `url` | non-empty string | `"index.html"` | Initial path or URL loaded in the window. |
| `width` | integer 1–16384 | `800` | Initial width in logical pixels. |
| `height` | integer 1–16384 | `600` | Initial height in logical pixels. |
| `minWidth` | integer 1–16384 | — | Minimum width in logical pixels. |
| `minHeight` | integer 1–16384 | — | Minimum height in logical pixels. |
| `maxWidth` | integer 1–16384 | — | Maximum width in logical pixels. |
| `maxHeight` | integer 1–16384 | — | Maximum height in logical pixels. |
| `resizable` | boolean | `true` | Allow user resizing. |
| `fullscreen` | boolean | `false` | Start fullscreen. |
| `focus` | boolean | `true` | Focus when created. |
| `transparent` | boolean | `false` | Transparent background; requires `macOSPrivateApi` on macOS. |
| `decorations` | boolean | `true` | Show native title bar and borders. |
| `alwaysOnTop` | boolean | `false` | Keep above normal windows. |
| `visible` | boolean | `true` | Show immediately after creation. |
| `maximized` | boolean | `false` | Start maximized. |
| `minimizable` | boolean | `true` | Allow minimizing. |
| `maximizable` | boolean | `true` | Allow maximizing. |
| `closable` | boolean | `true` | Allow closing from the native title bar. |
| `center` | boolean | `false` | Center on the monitor when created. |
| `skipTaskbar` | boolean | `false` | Hide from taskbar or dock. |
| `shadow` | boolean | `true` | Draw native window shadow. |
| `backgroundColor` | hex or `rgb()`/`rgba()` string | — | Window background color. |
| `devtools` | boolean | `false` | Enable WebView developer tools in release builds. |

### `app.security`

Defaults are deny-by-default.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `csp` | policy string or directive map | `"default-src 'self'; script-src 'self'"` | Content Security Policy injected into custom protocol responses. A directive map maps directive names to a string or string array. |
| `devCsp` | policy string or directive map | — | CSP used in development mode, overriding `csp` when set. |
| `freezePrototype` | boolean | `false` | Freeze `Object.prototype` and other built-in prototypes in the WebView. |
| `mainFrameOnly` | boolean | `true` | Restrict IPC dispatch to the top-level document frame. |
| `allowRemoteNavigation` | boolean | `false` | Allow navigation to remote `http`/`https` origins outside the allowlist. |
| `allowedOrigins` | unique string array | `["bloody://localhost", "https://bloody.localhost"]` | Exact origins permitted to invoke IPC commands. Use exact origins with ports; never wildcards. |
| `assetProtocol` | object | — | Local asset protocol exposure. |
| `assetProtocol.enable` | boolean | `false` | Serve local assets through the asset protocol. |
| `assetProtocol.scope` | unique string array | `[]` | Filesystem paths or glob patterns the asset protocol may read. |
| `capabilities` | unique string array | `[]` | Additional runtime capability grants exposed to the WebView. |

### `app.trayIcon`

`trayIcon` requires `iconPath`.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | non-empty string | `"main"` | Tray icon identifier. |
| `iconPath` | non-empty string (required) | — | Icon image path relative to project root or bundle resource directory. |
| `iconAsTemplate` | boolean | `false` | Render as a macOS template image that adapts to menu bar appearance. |
| `menuOnLeftClick` | boolean | `true` | Open the tray menu on left click. |
| `tooltip` | string | — | Hover tooltip text. |

### `app.macOSPrivateApi`

Boolean, default `false`. Enables macOS private API integration (transparent WebView backgrounds and related window effects). Not accepted by the App Store.

## `bundle`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `active` | boolean | `true` | Enable bundle generation. |
| `targets` | `BundleTarget` or non-empty unique array | `"all"` | Targets: `all`, `app`, `dmg`, `deb`, `rpm`, `appimage`, `msi`, `nsis`. |
| `icon` | string array | `[]` | Icon paths for bundles, installers, and taskbar icons. |
| `resources` | string array or string map | `[]` | Extra files to bundle as a list of paths or source-to-destination map. |
| `externalBin` | string array | `[]` | External binaries embedded alongside the app, optionally suffixed with a target triple. |
| `copyright` | string | — | Copyright notice embedded in bundles. |
| `category` | string | — | Application category for macOS and Linux desktop entries, for example `Utility`, `DeveloperTool`, `Productivity`, `GraphicsAndDesign`, `Entertainment`, `Game`. |
| `shortDescription` | string, max 256 chars | — | Short package description. |
| `longDescription` | string | — | Long package description. |
| `publisher` | string | — | Publisher or author organization. |
| `homepage` | URI | — | Project homepage. |
| `licenseFile` | non-empty string | — | License file included in bundles. |
| `createUpdaterArtifacts` | boolean | `false` | Generate signed updater artifacts during bundling. |
| `macOS` | `MacConfig` | — | macOS bundle and signing settings. |
| `linux` | `LinuxConfig` | — | Debian, RPM, and AppImage settings. |
| `windows` | `WindowsConfig` | — | Windows signing, MSI, NSIS, and WebView2 settings. |

### `bundle.macOS`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `minimumSystemVersion` | version string | `"10.13"` | Minimum macOS version in `Info.plist`. |
| `bundleVersion` | version string | — | `CFBundleVersion`; defaults to app `version`. |
| `hardenedRuntime` | boolean | `true` | Enable hardened runtime when signing. |
| `entitlements` | non-empty string | — | Entitlements plist passed to `codesign`. |
| `exceptionDomain` | string | — | App Transport Security exception domain. |
| `frameworks` | string array | `[]` | Extra frameworks embedded in the `.app`. |
| `signingIdentity` | string | — | Code signing identity; `-` for ad-hoc signing, empty for automatic discovery. |
| `providerShortName` | string | — | Apple Developer Team provider short name for notarization. |
| `dmg` | object | — | DMG presentation settings. |
| `dmg.background` | non-empty string | — | DMG background image path. |
| `dmg.windowSize` | `{ width, height }` integers ≥ 1 (both required) | — | DMG window size. |
| `dmg.appPosition` | `{ x, y }` integers | — | App icon position. |
| `dmg.applicationFolderPosition` | `{ x, y }` integers | — | Applications folder position. |

### `bundle.linux`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `deb.depends` | string array | `[]` | Extra Debian dependencies. |
| `deb.files` | string map | — | Extra files keyed by destination path. |
| `deb.desktopTemplate` | non-empty string | — | Custom `.desktop` template path. |
| `deb.section` | string | `"web"` | Debian section. |
| `deb.priority` | `required`, `important`, `standard`, `optional` | `"optional"` | Debian priority. |
| `appimage.bundleMediaFramework` | boolean | `false` | Bundle GStreamer for WebKitGTK playback. |
| `appimage.files` | string map | — | Extra files keyed by destination path in AppDir. |
| `rpm.depends` | string array | `[]` | Extra RPM dependencies. |
| `rpm.files` | string map | — | Extra files keyed by destination path. |
| `rpm.epoch` | integer ≥ 0 | `0` | RPM epoch. |
| `rpm.release` | non-empty string | — | RPM release string. |
| `rpm.desktopTemplate` | non-empty string | — | Custom `.desktop` template path. |

### `bundle.windows`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `digestAlgorithm` | `sha256`, `sha384`, `sha512` | `"sha256"` | Digest algorithm for Authenticode timestamping. |
| `certificateThumbprint` | 40 hex characters | — | SHA-1 thumbprint of the signing certificate. |
| `timestampUrl` | URI | — | RFC 3161 timestamp server URL. |
| `allowDowngrades` | boolean | `false` | Allow installing an older version over a newer one. |
| `wix.language` | string or non-empty string array | `"en-US"` | WiX installer language(s). |
| `wix.template` | non-empty string | — | Custom WiX template path. |
| `wix.fragmentPaths` | string array | `[]` | Extra WiX fragment files. |
| `wix.componentGroupRefs` | string array | `[]` | WiX component group IDs to reference. |
| `wix.featureGroupRefs` | string array | `[]` | WiX feature group IDs to reference. |
| `nsis.languages` | string or non-empty string array | — | NSIS installer language(s). |
| `nsis.template` | non-empty string | — | Custom NSIS template path. |
| `nsis.installerIcon` | non-empty string | — | Installer `.ico` path. |
| `nsis.installMode` | `currentUser`, `perMachine`, `both` | `"currentUser"` | Default install scope. |
| `nsis.displayLanguageSelector` | boolean | `false` | Show a language picker during installation. |
| `webviewInstallMode.type` | `downloadBootstrapper`, `embedBootstrapper`, `offlineInstaller`, `fixedRuntime`, `skip` (required) | — | WebView2 installation strategy. |
| `webviewInstallMode.silent` | boolean | `true` | Run the WebView2 installer silently. |
| `webviewInstallMode.path` | non-empty string | — | Fixed WebView2 runtime directory when `type` is `fixedRuntime`. |

## `plugins`

`plugins` maps plugin names to object or boolean configuration. The schema types four built-in keys; unknown plugin names may supply their own object configuration.

```json
{
  "plugins": {
    "fs": { "readOnly": false, "scope": ["/sandbox", { "path": "/data", "readOnly": true, "recursive": true }] },
    "store": { "path": "store.json", "autoSave": true, "debounceMs": 100 },
    "desktop": { "tray": false, "menu": false, "notifications": false, "clipboard": false, "globalShortcut": false },
    "shell": { "open": true, "execute": false, "allow": [], "deny": [] }
  }
}
```

### `plugins.fs`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `readOnly` | boolean | `false` | Deny all write operations. |
| `scope` | array of string or scope object | `[]` | Allowed scopes as path strings or `{ path, readOnly, recursive }` objects. |

Scope object fields: `path` (non-empty string, required), `readOnly` (boolean, default `false`), `recursive` (boolean, default `true`).

### `plugins.store`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `path` | non-empty string | `"store.json"` | JSON store file relative to the application data directory. |
| `autoSave` | boolean | `true` | Persist changes automatically. |
| `debounceMs` | integer ≥ 0 | `100` | Delay before writing changes to disk. |

### `plugins.desktop`

Boolean flags, all default `false`: `tray`, `menu`, `notifications`, `clipboard`, `globalShortcut`.

### `plugins.shell`

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `open` | boolean | `true` | Allow opening URLs and paths with the default handler. |
| `execute` | boolean | `false` | Allow spawning external processes. |
| `allow` | string array | `[]` | Command or URL allowlist patterns. |
| `deny` | string array | `[]` | Command or URL denylist patterns. |

## Deprecated `dev`

Emitted by older `bloody-web init` output; prefer `build` plus `app.security`.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `url` | `http`/`https` URI | `"http://localhost:5173"` | Development server URL proxied by the dev host. |
| `port` | integer 1–65535 | `1420` | Local development proxy port. |
| `allowed_origins` | unique string array | `["bloody://localhost", "https://bloody.localhost", "http://localhost:5173"]` | Origins permitted to call IPC while developing. |
| `allow_remote` | boolean | `false` | Allow a non-localhost dev server URL. Keep disabled unless required. |

## IDE Autocomplete

The schema ships at [`schema/bloody-web.schema.json`](../schema/bloody-web.schema.json) and in the CLI package at `node_modules/@bloody-web/cli/schema/bloody-web.schema.json`. Generated manifests also set `$schema` to `https://raw.githubusercontent.com/poise52/bloody-web/main/schema/bloody-web.schema.json`.

### VS Code

With a `$schema` key in `bloody-web.json`, the built-in JSON language service validates and autocompletes automatically. To apply the schema to every `bloody-web.json` without editing each file, add `.vscode/settings.json`:

```json
{
  "json.schemas": [
    {
      "fileMatch": ["bloody-web.json"],
      "url": "./schema/bloody-web.schema.json"
    }
  ]
}
```

### WebStorm

`bloody-web.json` with a `$schema` key is recognized automatically. To map it globally:

1. Open **Settings → Languages & Frameworks → Schemas and DTDs → JSON Schema Mappings**.
2. Add a mapping with schema file `schema/bloody-web.schema.json` (or the remote raw URL), schema version **JSON Schema Draft 2020-12**, and file name pattern `bloody-web.json`.
3. Apply the mapping; completion for `build`, `app.windows[]`, `app.security`, `bundle`, and `plugins` appears immediately.

## Related Documentation

- [getting-started.md](getting-started.md) — scaffold, dev, build, and stripped size verification.
- [ipc-and-capabilities.md](ipc-and-capabilities.md) — how `app.security` and manifest `caps` are enforced at runtime.
- [plugins.md](plugins.md) — plugin manifests and command surfaces.
- [packaging-and-distribution.md](packaging-and-distribution.md) — how `bundle` settings feed platform packaging.
