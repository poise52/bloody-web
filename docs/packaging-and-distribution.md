# Packaging and Distribution Guide

This is the end-to-end shipping guide for `bloody-web` desktop applications and the runtime itself. It covers every artifact the repository knows how to build or validate: macOS `.app` / `.dmg`, Linux `.deb` / AppImage / Flatpak / Snap / NixOS / AUR, Windows MSI / NSIS / WinGet / Scoop / Chocolatey, Homebrew, Docker and Dev Containers, the composite GitHub Action, npm-family OIDC Trusted Publishing, and Blood package / shared-object distribution.

Examples assume an application called `MyApp` with bundle identifier `com.example.MyApp` and version `1.0.0`. Replace names, URLs, certificate values, and SHA-256 digests before publishing. Never commit signing keys, notarization passwords, npm tokens, or private keys.

Repository files that implement these channels:

| Path | Purpose |
| --- | --- |
| `cli/bundle_macos.blood` | macOS `.app` / `.dmg` planner, `Info.plist`, `codesign` / `hdiutil` plans |
| `cli/bundle_linux.blood` | Linux `.deb` and AppImage manifest/layout planners |
| `cli/bundle_windows.blood` | Windows WiX v3 and NSIS installer planners |
| `cli/updater.blood` | Ed25519 signed update manifest verification |
| `packaging/nix/bloody-web.nix`, `flake.nix` | Nix package, overlay, and development shell |
| `packaging/aur/PKGBUILD` | Arch AUR `-bin` package |
| `packaging/flatpak/com.example.BloodyWebApp.yml` | Flatpak manifest |
| `packaging/snap/snapcraft.yaml` | Snap package |
| `packaging/homebrew/bloody-web.rb` | Homebrew formula for the CLI |
| `packaging/docker/Dockerfile`, `.devcontainer/devcontainer.json` | Container and Dev Container |
| `packaging/scoop/bloody-web.json` | Scoop manifest |
| `packaging/winget/manifests/...` | WinGet version/installer/locale manifests |
| `packaging/chocolatey/` | Chocolatey `.nuspec` and install script |
| `action.yml` | Composite GitHub Action installing Blood and `@bloody-web/cli` |
| `.github/workflows/release.yml` | Multi-platform build, attestation, GitHub Release, npm OIDC publish |

## 0. Build the release artifacts first

All platform channels consume a release binary with embedded frontend assets:

```sh
export PATH="$HOME/.blood/bin:$PATH"

npm ci
npm run build

blood build app.main --assets dist --out build/app --opt z --lto thin
```

The CLI planner equivalent validates the same inputs and emits a deterministic build plan plus asset manifest:

```sh
bloody-web build app.main --assets dist --out build/app --opt z --lto thin
```

Validate `bloody-web.json` before bundling. The config parser checks reverse-DNS `identifier`, SemVer `version`, window labels, localhost-only `devUrl`, asset protocol scopes, and capability names, and cross-checks `app.security.capabilities` against the `caps` declared in `package.blood`. Example `bloody-web.json`:

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "My App",
  "version": "1.0.0",
  "identifier": "com.example.MyApp",
  "mainBinaryName": "my-app",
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
    "icon": ["packaging/icons/icon.icns", "packaging/icons/icon.ico", "packaging/icons/icon.png"],
    "category": "Productivity",
    "shortDescription": "Desktop application built with bloody-web",
    "publisher": "Example Corp",
    "homepage": "https://github.com/example/my-app",
    "licenseFile": "LICENSE",
    "createUpdaterArtifacts": true,
    "macOS": {
      "minimumSystemVersion": "11.0",
      "hardenedRuntime": true,
      "signingIdentity": "Developer ID Application: Example Corp (TEAMID)"
    },
    "linux": {
      "deb": { "section": "web", "priority": "optional" },
      "appimage": { "bundleMediaFramework": false }
    },
    "windows": {
      "digestAlgorithm": "sha256",
      "timestampUrl": "http://timestamp.digicert.com",
      "webviewInstallMode": { "type": "downloadBootstrapper", "silent": true },
      "wix": { "language": "en-US" },
      "nsis": { "installMode": "currentUser" }
    }
  }
}
```

### Per-architecture outputs

Ship one binary per target triple and never cross-compile native WebView shims blindly. The macOS shim links Cocoa/WebKit, Linux links or `dlopen`s GTK3 + WebKit2GTK 4.1, and Windows links Win32 COM (`COBJMACROS`) with `/DELAYLOAD:WebView2Loader.dll`. Build on the matching runner or machine:

| Target | Runner | Output |
| --- | --- | --- |
| macOS arm64 | `macos-15` | `build/my-app-darwin-arm64` |
| macOS x64 | `macos-15-intel` | `build/my-app-darwin-x64` |
| Linux x64 glibc | `ubuntu-24.04` | `build/my-app-linux-x64-gnu` |
| Linux arm64 glibc | `ubuntu-24.04-arm` | `build/my-app-linux-arm64-gnu` |
| Windows x64 | `windows-latest` | `build\my-app-win32-x64.exe` |

---

## 1. macOS: `.app`, `.dmg`, codesign, notarization

`cli/bundle_macos.blood` validates the app name, bundle ID, SemVer version, output directory, binary path, and optional icon; writes `Contents/Info.plist`, `Contents/PkgInfo`, and `Contents/Resources/AppIcon.icns`; and emits `codesign` and `hdiutil` command plans. Ad-hoc signing (`-`) is fine for local smoke tests; every distributed build uses a Developer ID Application certificate with hardened runtime.

Required bundle layout:

```text
MyApp.app/
  Contents/
    Info.plist
    PkgInfo
    MacOS/my-app
    Resources/AppIcon.icns
```

Required `Info.plist` keys written by the planner:

- `CFBundleIdentifier` — reverse-DNS bundle ID (`com.example.MyApp`)
- `CFBundleShortVersionString` — SemVer (`1.0.0`)
- `CFBundleVersion` — numeric build version
- `CFBundleExecutable` — binary name inside `Contents/MacOS`
- `CFBundleIconFile` — `AppIcon.icns`
- `NSHighResolutionCapable` — `true`
- `LSMinimumSystemVersion` — `11.0` or newer (`WKScriptMessageHandlerWithReply` requires macOS 11+)

### Sign, notarize, staple, package

Store notarization credentials once in the keychain profile (for example on a CI runner or release machine), using environment secrets rather than shell history:

```sh
xcrun notarytool store-credentials "AC_NOTARY" \
  --apple-id "$APPLE_ID" \
  --team-id "$TEAM_ID" \
  --password "$APP_SPECIFIC_PASSWORD"
```

Build, sign with hardened runtime, notarize the app, then build and notarize the DMG:

```sh
npm run build
bloody-web build app.main --assets dist --out build/MyApp --opt z --lto thin

codesign --force --options runtime --timestamp \
  --entitlements packaging/macos/entitlements.plist \
  --sign "Developer ID Application: Example Corp (TEAMID)" \
  build/MyApp.app

codesign --verify --deep --strict --verbose=2 build/MyApp.app

ditto -c -k --keepParent build/MyApp.app build/MyApp.zip
xcrun notarytool submit build/MyApp.zip --keychain-profile "AC_NOTARY" --wait
xcrun stapler staple build/MyApp.app
xcrun stapler validate build/MyApp.app

hdiutil create -volname "My App" -srcfolder build/MyApp.app \
  -ov -format UDZO build/MyApp-1.0.0.dmg

codesign --force --timestamp \
  --sign "Developer ID Application: Example Corp (TEAMID)" \
  build/MyApp-1.0.0.dmg

xcrun notarytool submit build/MyApp-1.0.0.dmg --keychain-profile "AC_NOTARY" --wait
xcrun stapler staple build/MyApp-1.0.0.dmg
xcrun stapler validate build/MyApp-1.0.0.dmg

spctl --assess --type open --context context:primary-signature --verbose build/MyApp-1.0.0.dmg
```

Entitlements: hardened runtime apps hosting WebView content may need `com.apple.security.cs.allow-jit` and `com.apple.security.cs.allow-unsigned-executable-memory`. If you enable App Sandbox, add `com.apple.security.network.client` only when needed and grant the smallest file entitlement set your features require. Universal binaries must be lipo-merged before signing and notarization; never sign individual slices after merging.

Notarization troubleshooting:

```sh
xcrun notarytool log <submission-id> --keychain-profile "AC_NOTARY"
xcrun notarytool history --keychain-profile "AC_NOTARY"
```

Generate a SHA-256 checksum for the DMG and the signed update manifest:

```sh
shasum -a 256 build/MyApp-1.0.0.dmg > build/MyApp-1.0.0.dmg.sha256
```

---

## 2. Linux: `.deb` and AppImage

`cli/bundle_linux.blood` validates package name, version, architecture, maintainer, description, and binary path; then builds Debian control/layout metadata and AppDir layout plans (`.desktop` entry, icon, `AppRun`).

Runtime dependencies for the GTK3 + WebKit2GTK 4.1 shim:

- Debian/Ubuntu: `libgtk-3-0t64`, `libwebkit2gtk-4.1-0`, `libsoup-3.0-0`
- Fedora/openSUSE: `gtk3`, `webkit2gtk4.1`, `libsoup3`

### Debian `.deb`

```sh
bloody-web build app.main --assets dist --out build/my-app --opt z --lto thin
mkdir -p packaging/linux/deb
```

The generated package layout:

```text
my-app_1.0.0_amd64/
  DEBIAN/control
  usr/bin/my-app
  usr/share/applications/com.example.MyApp.desktop
  usr/share/icons/hicolor/256x256/apps/com.example.MyApp.png
```

`DEBIAN/control` fields emitted by the planner:

```text
Package: my-app
Version: 1.0.0
Architecture: amd64
Maintainer: Example Corp <support@example.com>
Section: web
Priority: optional
Depends: libgtk-3-0t64, libwebkit2gtk-4.1-0, libsoup-3.0-0
Description: Desktop application built with bloody-web
```

`usr/share/applications/com.example.MyApp.desktop`:

```ini
[Desktop Entry]
Type=Application
Name=My App
Comment=Desktop application built with bloody-web
Exec=/usr/bin/my-app
Icon=com.example.MyApp
Terminal=false
Categories=Utility;
StartupWMClass=my-app
```

Build and inspect the package:

```sh
dpkg-deb --build my-app_1.0.0_amd64
dpkg-deb --info my-app_1.0.0_amd64.deb
dpkg-deb --contents my-app_1.0.0_amd64.deb
lintian my-app_1.0.0_amd64.deb
sudo apt install ./my-app_1.0.0_amd64.deb
```

Use `dpkg-buildpackage` only if you maintain a full Debian source package; for prebuilt release binaries `dpkg-deb --build` is sufficient and reproducible. Ensure the binary name matches `bundle.macOS`/`mainBinaryName` and the desktop file `Exec=` path.

### AppImage

```sh
mkdir -p build/MyApp.AppDir/usr/bin
cp build/my-app build/MyApp.AppDir/usr/bin/my-app
cp packaging/icons/icon.png build/MyApp.AppDir/com.example.MyApp.png
cp packaging/linux/com.example.MyApp.desktop build/MyApp.AppDir/com.example.MyApp.desktop
cat > build/MyApp.AppDir/AppRun <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "${0}")")"
exec "${HERE}/usr/bin/my-app" "$@"
EOF
chmod +x build/MyApp.AppDir/AppRun

appimagetool --arch x86_64 build/MyApp.AppDir build/MyApp-1.0.0-x86_64.AppImage
chmod +x build/MyApp-1.0.0-x86_64.AppImage
./build/MyApp-1.0.0-x86_64.AppImage --appimage-extract-and-run
```

For arm64, rebuild on arm64 and use `--arch aarch64`. AppImages should embed or depend on matching GTK/WebKitGTK libraries; `bundle.linux.appimage.bundleMediaFramework` controls GStreamer bundling when WebKitGTK media playback is required. Sign AppImages with a detached GPG signature (`.AppImage.sig`) if your channel verifies them.

---

## 3. Flatpak

Flatpak needs a reverse-DNS app ID, AppStream metadata, desktop file, icon, and a runtime that provides GTK3 + WebKit2GTK 4.1. The repository manifest lives at `packaging/flatpak/com.example.BloodyWebApp.yml`.

```yaml
app-id: com.example.MyApp
runtime: org.gnome.Platform
runtime-version: "48"
sdk: org.gnome.Sdk
command: my-app

finish-args:
  - --share=ipc
  - --socket=fallback-x11
  - --socket=wayland
  - --device=dri

modules:
  - name: my-app
    buildsystem: simple
    build-commands:
      - install -Dm755 my-app-linux-x86_64 /app/bin/my-app
      - install -Dm644 com.example.MyApp.desktop /app/share/applications/com.example.MyApp.desktop
      - install -Dm644 com.example.MyApp.metainfo.xml /app/share/metainfo/com.example.MyApp.metainfo.xml
      - install -Dm644 com.example.MyApp.png /app/share/icons/hicolor/256x256/apps/com.example.MyApp.png
    sources:
      - type: file
        url: https://github.com/example/my-app/releases/download/v1.0.0/my-app-linux-x86_64
        sha256: REPLACE_WITH_SHA256
      - type: file
        path: com.example.MyApp.desktop
      - type: file
        path: com.example.MyApp.metainfo.xml
      - type: file
        path: com.example.MyApp.png
```

Minimal AppStream `com.example.MyApp.metainfo.xml`:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<component type="desktop-application">
  <id>com.example.MyApp</id>
  <name>My App</name>
  <summary>Desktop application built with bloody-web</summary>
  <metadata_license>MIT</metadata_license>
  <project_license>MIT</project_license>
  <launchable type="desktop-id">com.example.MyApp.desktop</launchable>
  <url type="homepage">https://github.com/example/my-app</url>
  <releases>
    <release version="1.0.0" date="2026-12-29"/>
  </releases>
</component>
```

Build and verify:

```sh
flatpak-builder --force-clean --repo=repo build-dir com.example.MyApp.yml
flatpak build-bundle repo my-app-1.0.0.flatpak com.example.MyApp
flatpak install --user my-app-1.0.0.flatpak
flatpak run com.example.MyApp

flatpak-builder-lint com.example.MyApp.yml
appstreamcli validate --no-net com.example.MyApp.metainfo.xml
```

Add `--share=network` only if the app genuinely needs direct network access; prefer the capability-gated `web_shell` `SafeHttp` contract and local-first data. For Flathub, open a PR against `flathub/flathub` with the manifest and validate with `flatpak-builder-lint`. Publish architecture-specific manifests or sources for aarch64.

---

## 4. Snap

Snap uses strict confinement, the `gnome` extension, and staged WebKitGTK 4.1 packages. The repository reference is `packaging/snap/snapcraft.yaml`.

```yaml
name: my-app
title: My App
summary: Desktop application built with bloody-web
description: A small desktop application rendered with the system WebView.
base: core24
version: "1.0.0"
grade: stable
confinement: strict

platforms:
  amd64:
  arm64:

apps:
  my-app:
    command: bin/my-app
    extensions: [gnome]
    plugs:
      - desktop
      - desktop-legacy
      - wayland
      - x11
      - opengl
      - network

layout:
  /usr/lib/x86_64-linux-gnu/webkit2gtk-4.1:
    bind: $SNAP/usr/lib/x86_64-linux-gnu/webkit2gtk-4.1
  /usr/lib/aarch64-linux-gnu/webkit2gtk-4.1:
    bind: $SNAP/usr/lib/aarch64-linux-gnu/webkit2gtk-4.1

parts:
  my-app:
    plugin: nil
    source: .
    stage-packages:
      - libgtk-3-0t64
      - libwebkit2gtk-4.1-0
      - libsoup-3.0-0
      - libglib2.0-0t64
      - libgl1
    override-build: |
      install -Dm755 build/app "$CRAFT_PART_INSTALL/bin/my-app"
```

```sh
snapcraft pack
snapcraft login
snapcraft upload --release=stable my-app_1.0.0_amd64.snap
snapcraft remote-build
```

Add a `.snapcraftignore` that excludes `node_modules`, `build/`, test output, and VCS files. Remove the `network` plug for offline apps. Strict confinement requires desktop portals for file dialogs, notifications, and clipboard access; route those features through the portal-backed `web_desktop` layer or disable them. Keep staged WebKit packages aligned with the `core24` base.

---

## 5. NixOS and the `flake.nix`

The repository root ships `flake.nix` and `packaging/nix/bloody-web.nix`. The flake exposes `packages.<system>.default`, `packages.<system>.bloody-web`, and `devShells.<system>.default` for Linux systems. The package derivation builds `web_host/native/bw_linux.c` into `libbw_linux.so`, installs it under `$out/lib`, copies the workspace sources under `$out/share/bloody-web`, and provides GTK3, WebKitGTK 4.1, libsoup 3, glib-networking, GSettings schemas, and OpenSSL as build/runtime inputs.

```sh
nix develop
bloody-web --version
npm ci && npm run build
nix build .#default
nix run .#default
```

Application-level `flake.nix` packaging a prebuilt binary:

```nix
{
  description = "My App desktop application";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAll = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in {
      packages = forAll (pkgs: {
        default = pkgs.stdenv.mkDerivation {
          pname = "my-app";
          version = "1.0.0";
          src = ./.;

          nativeBuildInputs = [ pkgs.autoPatchelfHook ];
          buildInputs = [ pkgs.gtk3 pkgs.webkitgtk_4_1 pkgs.libsoup_3 ];

          installPhase = ''
            install -Dm755 build/my-app $out/bin/my-app
            install -Dm644 com.example.MyApp.desktop $out/share/applications/com.example.MyApp.desktop
            install -Dm644 com.example.MyApp.png $out/share/icons/hicolor/256x256/apps/com.example.MyApp.png
          '';

          meta = {
            description = "Desktop application built with bloody-web";
            homepage = "https://github.com/example/my-app";
            license = pkgs.lib.licenses.mit;
            mainProgram = "my-app";
            platforms = pkgs.lib.platforms.linux;
          };
        };
      });

      devShells = forAll (pkgs: {
        default = pkgs.mkShell {
          packages = with pkgs; [
            clang
            gtk3
            webkitgtk_4_1
            pkg-config
            nodejs_22
          ];
        };
      });
    };
}
```

Install in a NixOS configuration:

```nix
environment.systemPackages = [
  inputs.my-app.packages.x86_64-linux.default
];
```

Commit `flake.lock`. Push closures to a binary cache (for example Cachix) so users do not rebuild locally. Never depend on host `LD_LIBRARY_PATH` overrides in NixOS; wrap with `wrapGAppsHook3` or set `XDG_DATA_DIRS` and `GSETTINGS_SCHEMA_DIR` in the derivation.

---

## 6. Arch AUR

Use a `-bin` package for prebuilt release binaries. The reference file is `packaging/aur/PKGBUILD`.

```bash
# Maintainer: Example Corp <support@example.com>
pkgname=my-app-bin
pkgver=1.0.0
pkgrel=1
pkgdesc="Desktop application built with bloody-web"
arch=('x86_64' 'aarch64')
url="https://github.com/example/my-app"
license=('MIT')
depends=('gtk3' 'webkit2gtk-4.1' 'libsoup3')
provides=('my-app')
conflicts=('my-app')
options=('!strip')

source_x86_64=("my-app-linux-x86_64::https://github.com/example/my-app/releases/download/v${pkgver}/my-app-linux-x86_64")
sha256sums_x86_64=('REPLACE_WITH_SHA256')
source_aarch64=("my-app-linux-aarch64::https://github.com/example/my-app/releases/download/v${pkgver}/my-app-linux-aarch64")
sha256sums_aarch64=('REPLACE_WITH_SHA256')

package() {
  local _binary
  if [[ "${CARCH}" == "aarch64" ]]; then
    _binary="my-app-linux-aarch64"
  else
    _binary="my-app-linux-x86_64"
  fi
  install -Dm755 "${srcdir}/${_binary}" "${pkgdir}/usr/bin/my-app"
  install -Dm644 "${srcdir}/com.example.MyApp.desktop" "${pkgdir}/usr/share/applications/com.example.MyApp.desktop"
  install -Dm644 "${srcdir}/com.example.MyApp.png" "${pkgdir}/usr/share/icons/hicolor/256x256/apps/com.example.MyApp.png"
}
```

```sh
updpkgsums
makepkg --printsrcinfo > .SRCINFO
makepkg -si
namcap PKGBUILD my-app-bin-1.0.0-1-x86_64.pkg.tar.zst
```

Commit `PKGBUILD` and `.SRCINFO` together. Depend on `webkit2gtk-4.1` (not legacy 4.0 or 6.0). `options=('!strip')` preserves the prebuilt binary; `namcap` must not report missing GTK/WebKit dependencies.

---

## 7. Windows: WiX `.msi`, NSIS, WinGet, Scoop, Chocolatey

`cli/bundle_windows.blood` validates product name, manufacturer, version, GUID, description, install directory, and binary name, then emits:

- `build\windows\payload\my-app.exe`
- `build\windows\installer.wxs` (WiX v3 schema)
- `build\windows\installer.nsi` (NSIS script)

Windows 10/11 target machines need the WebView2 Evergreen Runtime. Configure `bundle.windows.webviewInstallMode` to install it: `downloadBootstrapper` (recommended), `embedBootstrapper`, `offlineInstaller`, `fixedRuntime`, or `skip` when the runtime is managed externally. Keep the installer MSI `UpgradeCode` stable across releases so upgrades replace instead of stacking.

### WiX MSI

```powershell
npm run build
bloody-web build app.main --assets dist --out build\my-app.exe --opt z --lto thin

candle.exe build\windows\installer.wxs -out build\windows\installer.wixobj
light.exe build\windows\installer.wixobj -out dist\MyApp-1.0.0-x64.msi

signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /sha1 $env:CERT_THUMBPRINT dist\MyApp-1.0.0-x64.msi
signtool verify /pa /v dist\MyApp-1.0.0-x64.msi
```

WiX Toolset v4/v5 can consume the same payload after updating the root `Wix` namespace to the v4 schema:

```powershell
wix build build\windows\installer.wxs -o dist\MyApp-1.0.0-x64.msi
```

### NSIS Setup

```powershell
makensis.exe build\windows\installer.nsi
Move-Item build\windows\installer.exe dist\MyApp-1.0.0-x64-setup.exe -Force

signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /sha1 $env:CERT_THUMBPRINT dist\MyApp-1.0.0-x64-setup.exe
signtool verify /pa /v dist\MyApp-1.0.0-x64-setup.exe
```

The generated script uses `Unicode true`, `RequestExecutionLevel`, `Program Files` or per-user install depending on `bundle.windows.nsis.installMode`, Start Menu/desktop shortcuts, and an uninstaller. It accepts `/S` for silent installs used by WinGet, Chocolatey, and enterprise deployment. MSI silent flag is `/qn`.

### WinGet

Create a manifest set under `manifests/e/ExampleCorp/MyApp/1.0.0/` (three YAML files):

`ExampleCorp.MyApp.yaml`:

```yaml
PackageIdentifier: ExampleCorp.MyApp
PackageVersion: 1.0.0
DefaultLocale: en-US
ManifestType: version
ManifestVersion: 1.10.0
```

`ExampleCorp.MyApp.installer.yaml`:

```yaml
PackageIdentifier: ExampleCorp.MyApp
PackageVersion: 1.0.0
InstallerType: nullsoft
Installers:
  - Architecture: x64
    InstallerUrl: https://github.com/example/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64-setup.exe
    InstallerSha256: REPLACE_WITH_SHA256
ManifestType: installer
ManifestVersion: 1.10.0
```

`ExampleCorp.MyApp.locale.en-US.yaml`:

```yaml
PackageIdentifier: ExampleCorp.MyApp
PackageVersion: 1.0.0
PackageLocale: en-US
Publisher: Example Corp
PackageName: My App
License: MIT
ShortDescription: Desktop application built with bloody-web
ManifestType: defaultLocale
ManifestVersion: 1.10.0
```

```powershell
winget validate --manifest manifests\e\ExampleCorp\MyApp\1.0.0
winget install --manifest manifests\e\ExampleCorp\MyApp\1.0.0
```

Use `InstallerType: wix` for an MSI-based release. Open a PR against `microsoft/winget-pkgs` and update `InstallerSha256` on every release. Do not store personal paths or tokens in manifests.

### Scoop

Publish a `scoop-bucket` repository containing `bucket/my-app.json` (portable ZIP or single executable):

```json
{
  "version": "1.0.0",
  "description": "Desktop application built with bloody-web.",
  "homepage": "https://github.com/example/my-app",
  "license": "MIT",
  "architecture": {
    "64bit": {
      "url": "https://github.com/example/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64.zip",
      "hash": "REPLACE_WITH_SHA256",
      "bin": [["MyApp.exe", "my-app"]]
    }
  },
  "checkver": {
    "github": "https://github.com/example/my-app"
  },
  "autoupdate": {
    "architecture": {
      "64bit": {
        "url": "https://github.com/example/my-app/releases/download/v$version/MyApp-$version-x64.zip",
        "hash": {
          "url": "https://github.com/example/my-app/releases/download/v$version/SHA256SUMS",
          "regex": "$sha256\\s+MyApp-$version-x64\\.zip"
        }
      }
    }
  }
}
```

```powershell
scoop bucket add example https://github.com/example/scoop-bucket
scoop install my-app
scoop update my-app
```

Ship the portable ZIP separately from MSI/NSIS installers. Validate with `scoop checkver` and `scoop checkurl` in CI.

### Chocolatey

`my-app.nuspec`:

```xml
<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://schemas.microsoft.com/packaging/2015/06/nuspec.xsd">
  <metadata>
    <id>my-app</id>
    <version>1.0.0</version>
    <title>My App</title>
    <authors>Example Corp</authors>
    <owners>Example Corp</owners>
    <projectUrl>https://github.com/example/my-app</projectUrl>
    <licenseUrl>https://github.com/example/my-app/blob/main/LICENSE</licenseUrl>
    <requireLicenseAcceptance>false</requireLicenseAcceptance>
    <description>Desktop application built with bloody-web</description>
    <tags>bloody-web desktop webview</tags>
  </metadata>
  <files>
    <file src="tools\**" target="tools" />
  </files>
</package>
```

`tools/chocolateyinstall.ps1`:

```powershell
$ErrorActionPreference = 'Stop'
$url64 = 'https://github.com/example/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64-setup.exe'
$checksum64 = 'REPLACE_WITH_SHA256'
Install-ChocolateyPackage -PackageName 'my-app' -FileType 'exe' -SilentArgs '/S' `
  -Url64bit $url64 -Checksum64 $checksum64 -ChecksumType64 'sha256'
```

```powershell
choco pack my-app.nuspec
choco push my-app.1.0.0.nupkg --source https://push.chocolatey.org/ --api-key $env:CHOCO_API_KEY
```

Pin SHA-256 checksums and HTTPS URLs. Keep silent switches aligned with NSIS (`/S`) or MSI (`/qn`). Never embed API keys in the package.

---

## 8. Homebrew

Host formulas and casks in a `homebrew-tap` repository:

- `Formula/bloody-web.rb` — CLI built from signed release binaries (reference: `packaging/homebrew/bloody-web.rb`)
- `Casks/my-app.rb` — macOS `.app` distributed as a notarized `.dmg`

Formula:

```ruby
class BloodyWeb < Formula
  desc "CLI for bloody-web desktop applications"
  homepage "https://github.com/poise52/bloody-web"
  version "1.0.0"
  license "MIT"

  on_macos do
    if Hardware::CPU.arm?
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-darwin-arm64"
      sha256 "REPLACE_WITH_SHA256"
    else
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-darwin-x64"
      sha256 "REPLACE_WITH_SHA256"
    end
  end

  on_linux do
    depends_on "gtk+3"
    depends_on "webkitgtk"
    if Hardware::CPU.arm?
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-linux-arm64-gnu"
      sha256 "REPLACE_WITH_SHA256"
    else
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-linux-x64-gnu"
      sha256 "REPLACE_WITH_SHA256"
    end
  end

  livecheck do
    url :stable
    strategy :github_latest
  end

  def install
    asset = Dir["bloody-web-*"].first
    odie "bloody-web release binary not found" if asset.nil?
    bin.install asset => "bloody-web"
  end

  test do
    assert_predicate bin/"bloody-web", :executable?
  end
end
```

Cask for the app:

```ruby
cask "my-app" do
  version "1.0.0"
  sha256 "REPLACE_WITH_SHA256"

  url "https://github.com/example/my-app/releases/download/v#{version}/MyApp-#{version}.dmg"
  name "My App"
  desc "Desktop application built with bloody-web"
  homepage "https://github.com/example/my-app"

  depends_on macos: ">= :big_sur"

  app "MyApp.app"
end
```

```sh
brew tap poise52/tap
brew install poise52/tap/bloody-web
brew install --cask my-app
brew audit --strict --cask poise52/tap/my-app
brew livecheck --cask poise52/tap/my-app
```

Update casks with `brew bump-cask-pr` or your release automation. Casks must point at the notarized DMG whose SHA-256 is pinned; formulas must use HTTPS and pinned digests. The CLI formula name on Linux must match actual release asset names (`-gnu` suffix when the workflow emits it).

---

## 9. Docker and Dev Containers

### Development container

The repository ships `packaging/docker/Dockerfile` and `.devcontainer/devcontainer.json`. The image installs clang, GTK3/WebKit2GTK 4.1 dev headers, libsoup 3, pkg-config, Node 22, bun, pnpm, and Blood `0.0.26`.

```dockerfile
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ARG BLOOD_VERSION=0.0.26
ENV BLOOD_VERSION=${BLOOD_VERSION}

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        clang \
        curl \
        git \
        libgtk-3-dev \
        libsoup-3.0-dev \
        libwebkit2gtk-4.1-dev \
        pkg-config \
        xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL https://deb.nodesource.com/setup_22.x -o /tmp/nodesource_setup.sh \
    && bash /tmp/nodesource_setup.sh \
    && apt-get install -y --no-install-recommends nodejs \
    && rm -rf /var/lib/apt/lists/* /tmp/nodesource_setup.sh

RUN curl -fsSL "https://raw.githubusercontent.com/anomalyco/blood/v${BLOOD_VERSION}/tools/install/install.sh" \
    | sh -s -- --version "${BLOOD_VERSION}" \
    && ln -sf "${HOME}/.blood/bin/blood" /usr/local/bin/blood

ENV PATH="${HOME}/.blood/bin:/usr/local/bin:${PATH}"
WORKDIR /workspace
CMD ["bash"]
```

`devcontainer.json`:

```json
{
  "name": "bloody-web",
  "build": {
    "dockerfile": "../packaging/docker/Dockerfile",
    "context": ".."
  },
  "remoteUser": "root",
  "workspaceFolder": "/workspace",
  "workspaceMount": "source=${localWorkspaceFolder},target=/workspace,type=bind",
  "forwardPorts": [5173],
  "postCreateCommand": "blood --version && node --version && bun --version"
}
```

Inside the container:

```sh
blood check && blood lint && blood test
npm --prefix sdk ci && npm --prefix sdk run typecheck && npm --prefix sdk test
```

The frontend loop runs with `npm run dev` and `npm run dev:app`; headless CI uses `WebViewStub` and plugin stubs rather than launching a GUI.

### Runtime image (Linux GUI app)

```dockerfile
FROM ubuntu:24.04

RUN apt-get update \
  && apt-get install -y --no-install-recommends \
    ca-certificates \
    libgtk-3-0t64 \
    libwebkit2gtk-4.1-0 \
    libsoup-3.0-0 \
    fonts-dejavu-core \
  && rm -rf /var/lib/apt/lists/*

COPY build/my-app /usr/local/bin/my-app
ENTRYPOINT ["/usr/local/bin/my-app"]
```

```sh
docker build -t my-app:1.0.0 .
docker run --rm -e DISPLAY="$DISPLAY" -v /tmp/.X11-unix:/tmp/.X11-unix:ro --device /dev/dri my-app:1.0.0
```

For Wayland mount the runtime directory and pass `WAYLAND_DISPLAY` and `XDG_RUNTIME_DIR`. Pin base images by digest and publish multi-arch images only for architectures you actually built. Prefer runtime images without full build toolchains.

---

## 10. GitHub Action (`action.yml`)

The composite action in `action.yml` prepares a runner:

- installs Linux WebKitGTK development headers (`clang`, `pkg-config`, `libgtk-3-dev`, `libwebkit2gtk-4.1-dev`, `libsoup-3.0-dev`) when `runner.os == 'Linux'`
- installs Blood (`inputs.blood-version`, default `0.0.26`) with the official installer and adds it to `GITHUB_PATH`
- optionally sets up Node `22.18.0` and installs `@bloody-web/cli` globally (`inputs.install-cli`, default `true`)

Example workflow:

```yaml
name: Build Desktop App

on:
  push:
    tags:
      - "v*"
  workflow_dispatch:

permissions:
  contents: read

concurrency:
  group: app-release-${{ github.ref }}
  cancel-in-progress: false

jobs:
  build:
    runs-on: ubuntu-24.04
    timeout-minutes: 30
    permissions:
      contents: read
      id-token: write
      attestations: write
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
        with:
          persist-credentials: false
      - uses: poise52/bloody-web@v1
        with:
          blood-version: "0.0.26"
          install-cli: "true"
      - uses: actions/setup-node@8fccf151e3ba8038c300f83b40c8fd1e94f9c5ce # v7.2.0
        with:
          node-version: "22.18.0"
      - run: npm ci
      - run: npm run build
      - run: bloody-web build app.main --assets dist --out build/app --opt z --lto thin
      - uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: build/app
      - uses: actions/upload-artifact@b7c566a772e6b6bfb58ed0dc250532a479d7789f # v6.0.0
        with:
          name: my-app-linux-x64
          path: build/app
          if-no-files-found: error
```

For multi-platform releases use a matrix (`macos-15`, `ubuntu-24.04`, `windows-latest`), sign macOS and Windows artifacts on their matching runners, and upload one artifact per platform. Pin third-party actions by full commit SHA in high-assurance workflows. Verify release checksums:

```sh
sha256sum dist/* > SHA256SUMS
sha256sum -c SHA256SUMS
```

Upload `SHA256SUMS`, the Ed25519-signed update manifest, and installers to the GitHub Release. Keep signing credentials in protected environment secrets, never in repository files or plain command history.

---

## 11. npm, Bun, pnpm, Yarn and OIDC Trusted Publishing

### Package graph

| Package | Role | Key contents |
| --- | --- | --- |
| `@bloody-web/api` | Strict ESM frontend SDK (`invoke`, `invokeBinary`, `listen`, window controls, plugin helpers) | `dist/src`, zero dependencies |
| `@bloody-web/cli` | Launcher that delegates to a platform package | `bin/bloody-web.mjs`, `schema/` |
| `@bloody-web/cli-<target>` | Native CLI executable per OS/CPU/libc (`darwin-arm64`, `darwin-x64`, `linux-x64-gnu`, `linux-arm64-gnu`, `win32-x64-msvc`) | `bin/bloody-web[.exe]` |
| `create-bloody-web` | Project scaffolder wrapping `bloody-web init` | `bin/create-bloody-web.mjs` |

Keep versions in lockstep across every package for a release. The launcher selects exactly one compatible platform package through `optionalDependencies`. Example platform manifest:

```json
{
  "name": "@bloody-web/cli-linux-x64-gnu",
  "version": "1.0.0",
  "os": ["linux"],
  "cpu": ["x64"],
  "libc": ["glibc"],
  "files": ["bin/bloody-web"],
  "preferUnplugged": true,
  "publishConfig": { "access": "public", "provenance": true }
}
```

### Install per package manager

```sh
# npm
npm install @bloody-web/api
npm install -D @bloody-web/cli
npm create bloody-web@latest my-app -- --name my_app

# Bun
bun add @bloody-web/api
bun add -d @bloody-web/cli
bun create bloody-web my-app --name my_app

# pnpm
pnpm add @bloody-web/api
pnpm add -D @bloody-web/cli
pnpm create bloody-web my-app --name my_app

# Yarn
yarn add @bloody-web/api
yarn add -D @bloody-web/cli
yarn create bloody-web my-app --name my_app
```

Use `npm ci` in CI for reproducible optional-dependency resolution. Yarn Berry respects `preferUnplugged: true` on platform packages.

### OIDC Trusted Publishing

Configure a Trusted Publisher on npmjs.com for each package (package Settings → Trusted publishing → GitHub Actions):

- Organization/user: `poise52`
- Repository: `bloody-web`
- Workflow filename: `release.yml`
- Environment: `npm`

For a brand-new package name, bootstrap the first publish once with a short-lived granular token, then delete it. Prefer OIDC with Node `>=22.14` and npm `>=11.5` (the repository release workflow installs `npm@11.5.1`). Do not store `NPM_TOKEN` in repository secrets.

Workflow excerpt (from `.github/workflows/release.yml`):

```yaml
name: Publish npm packages

on:
  release:
    types: [published]
  workflow_dispatch:

permissions:
  contents: read

jobs:
  publish:
    runs-on: ubuntu-24.04
    timeout-minutes: 15
    environment: npm
    permissions:
      contents: read
      id-token: write
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
        with:
          persist-credentials: false
      - uses: actions/setup-node@8fccf151e3ba8038c300f83b40c8fd1e94f9c5ce # v7.2.0
        with:
          node-version: "22.18.0"
      - run: npm install --global npm@11.5.1
      - run: npm ci
      - run: npm --prefix sdk run build
      - run: npm --prefix sdk test
      - name: Publish platform CLI packages
        run: |
          for dir in packages/cli-*; do
            npm publish "$dir" --provenance --access public
          done
      - name: Publish launcher, API, and scaffolder
        run: |
          npm publish packages/cli --provenance --access public
          npm publish sdk --provenance --access public
          npm publish packages/create-bloody-web --provenance --access public
```

Publish order matters: platform binaries first, then `@bloody-web/cli`, then `@bloody-web/api` and `create-bloody-web`. Dry-run locally with `npm publish --dry-run --access public` and `npm pack --dry-run <dir>`. Provenance requires `id-token: write` and a public GitHub repository; never combine OIDC with long-lived tokens.

---

## 12. `blood pkg` and `blood.so` (shared-object distribution)

Besides npm, blood itself consumes `bloody-web` as pinned Blood packages and as a native shared object.

### Blood packages (`blood pkg`)

Add only the packages your application uses, pinned to a release tag:

```sh
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_core
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_host
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_plugins/web_fs
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_plugins/web_store
blood pkg lock
blood pkg fetch
blood check && blood lint && blood test
```

| Package path | `caps` | Notes |
| --- | --- | --- |
| `web_core` | `[]` | Pure Blood, zero FFI |
| `web_host` | `[]` (FFI linked by app) | Native C23/Obj-C shims; app adds `allow_ffi: true` |
| `web_hybrid` | `[]` | Hybrid `blood-ui` / `bloody-metal` overlays |
| `web_plugins/web_fs` | `[.Fs]` | Scoped filesystem |
| `web_plugins/web_store` | `[.Fs]` | Persistent key-value store |
| `web_plugins/web_desktop` | `[]` | Dialog, clipboard, notification, tray contracts |
| `web_plugins/web_shell` | `[.Process, .Net]` | Scoped shell + safe HTTP |
| `web_plugins/web_sql` | `[.Fs]` | SQL database plugin |
| `web_plugins/web_os` | `[.Env]` | OS info |
| `web_plugins/web_process` | `[.Fs, .Process]` | Process control and single instance |
| `web_plugins/web_secrets` | `[.Process]` | Keychain-backed secret storage |

Application manifest with explicit capabilities:

```blood
Package {
    name: "my_app"
    version: "1.0.0"
    caps: [.Fs]
    test_caps: []
    deps: [
        Dep { name: "web_core" }
        Dep { name: "web_host", allow_ffi: true }
        Dep { name: "web_fs" }
    ]
}
```

Rules for reproducible package consumption:

- Pin a tag, never a floating branch.
- Always set explicit `caps` and `test_caps`; omitting `caps` allows all capabilities in Blood `0.0.26`.
- Put `Grant { via: ["direct", "transitive"], caps: [...], allow_ffi: true }` in the workspace root only for transitive dependency capabilities, never on a direct dependency.
- Commit the workspace lockfile and run `blood pkg fetch` in CI.
- Run `blood pkg update` only during intentional upgrades; verify with `blood check && blood lint && blood test`.

### Shared object (`blood.so`)

For embedders and language bindings that link the runtime dynamically, ship a versioned shared object alongside a matching C23 header and checksum. The repository's Nix derivation builds the Linux host shim as a shared library:

```sh
clang -std=c23 -O3 -fPIC -shared \
  $(pkg-config --cflags gtk+-3.0 webkit2gtk-4.1) \
  web_host/native/bw_linux.c \
  $(pkg-config --libs gtk+-3.0 webkit2gtk-4.1) \
  -o build/libbw_linux.so
```

The same pattern packages a prebuilt Blood static object into a versioned shared object (`blood.so` / `libbloody_web.so`) with a `SONAME`:

```sh
clang -std=c23 -O3 -fPIC -shared \
  -Wl,-soname,libbloody_web.so.1 \
  <your-prebuilt-blood-object>.o \
  -o build/libbloody_web.so.1.0.0
ln -sf libbloody_web.so.1.0.0 build/libbloody_web.so.1
ln -sf libbloody_web.so.1 build/libbloody_web.so
sha256sum build/libbloody_web.so.1.0.0 > build/libbloody_web.so.1.0.0.sha256
```

Distribution rules for shared objects:

- Export only the flat `bw_*` ABI surface (or your documented `blood_*` symbols); hide internal symbols with `-fvisibility=hidden` and explicit visibility attributes where your build supports it.
- Version with `SONAME` and ship the exact matching header (`web_host/native/bw_abi.h`); bump the ABI version on breaking changes.
- Blood refuses `$ORIGIN` in `ld_flags`; install libraries into a loader path (`/usr/local/lib`, `/usr/lib`, or a Nix profile) and configure `LD_LIBRARY_PATH`/loader cache at the deployment layer instead of embedding relative rpaths.
- On Linux the host shim deliberately `dlopen`s system GTK3/WebKit2GTK 4.1 instead of linking them, so the shared object remains portable across distro library versions; do not bundle private WebKit copies.
- Sign or checksum every shared object you publish, and never load plugins from world-writable paths.

---

## Release checklist

1. Bump versions in lockstep across `bloody-web.json`, Blood manifests, npm packages, and platform artifacts.
2. Run the verification gate: `./scripts/check-comments.sh`, C23/Objective-C syntax checks, `blood check && blood lint && blood test`, and SDK `npm run typecheck && npm test`.
3. Build release binaries for every supported OS/architecture with `--opt z --lto thin` and generate `SHA256SUMS`.
4. Sign and notarize macOS `.app`/`.dmg`; sign Windows MSI/NSIS installers with Authenticode.
5. Publish npm platform packages first, then `@bloody-web/cli`, `@bloody-web/api`, and `create-bloody-web` through OIDC Trusted Publishing with provenance.
6. Update Homebrew formula/cask, AUR `PKGBUILD` + `.SRCINFO`, Flatpak/Snap manifests, Nix flake lock, and WinGet/Scoop/Chocolatey manifests with new URLs and checksums.
7. Attest build provenance, upload release assets and the Ed25519-signed update manifest, and verify signatures against the previous release.
8. Smoke install from each channel on a clean runner before announcing the release.
