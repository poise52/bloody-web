# Packaging and Distribution

`bloody-web` applications ship as small native binaries with embedded static assets. This guide covers every distribution channel supported by the repository and its release tooling: npm-family packages, Blood native packages, NixOS, Homebrew, Arch AUR, Flatpak, Snap, macOS `.app`/`.dmg` with notarization, Windows WiX/NSIS plus WinGet/Scoop/Chocolatey, Docker/Dev Containers, and the GitHub Action.

## Channel Matrix

| Channel | Primary artifact | Consumers | Signing / trust |
| --- | --- | --- | --- |
| npm / Bun / pnpm / Yarn | `@bloody-web/api`, `@bloody-web/cli` + platform binaries, `create-bloody-web` | JS/TS frontend authors | npm OIDC Trusted Publishing + provenance |
| Blood native packages | Git package manifests (`web_core`, `web_host`, plugins) | Blood applications | Pinned Git tag + package lockfile |
| NixOS | `flake.nix` packages and dev shell | NixOS / Nix users | `flake.lock` + binary cache |
| Homebrew | Formula for CLI, cask for `.app`/`.dmg` | macOS / Linux users | Formula/cask SHA-256 |
| Arch AUR | `PKGBUILD` (`-bin` package) | Arch Linux users | `sha256sums` + `namcap` |
| Flatpak | Flatpak bundle / Flathub manifest | Linux desktop users | GPG-signed OSTree/appstream |
| Snap | `.snap` (strict confinement) | Ubuntu / Snap Store users | Store review + assertions |
| macOS | `.app`, `.dmg` | macOS users | Developer ID, hardened runtime, notarization |
| Windows | `.msi`, NSIS setup `.exe` | Windows users | Authenticode signing |
| WinGet / Scoop / Chocolatey | Manifests | Windows package managers | Release SHA-256 |
| Docker / Dev Container | Runtime image and dev environment | CI, servers, contributors | Image digest + pinned base images |
| GitHub Action | `poise52/bloody-web@v1` | Repository workflows | Pinned major tag + release attestations |

---

## 1. npm, Bun, pnpm, and Yarn

### Package graph

| Package | Role | Publish contents |
| --- | --- | --- |
| `@bloody-web/api` | Strict ESM frontend SDK (`invoke`, `invokeBinary`, `listen`, window controls) | `dist/src`, `package.json` |
| `@bloody-web/cli` | Small Node launcher exposing the `bloody-web` binary | `bin/bloody-web.js` |
| `@bloody-web/cli-<platform>` | Native CLI binary per OS/CPU/libc | `bin/bloody-web`, executable |
| `create-bloody-web` | Scaffolder (`bloody-web init` wrapper) | `bin/create-bloody-web.js`, CLI dependency |

Keep all package versions in lockstep for a release. `@bloody-web/cli` delegates to exactly one platform package through `optionalDependencies`; package managers skip incompatible platform packages automatically.

```json
{
  "name": "@bloody-web/cli",
  "version": "1.0.0",
  "type": "module",
  "bin": { "bloody-web": "./bin/bloody-web.js" },
  "files": ["bin"],
  "engines": { "node": ">=22.18.0" },
  "publishConfig": { "access": "public", "provenance": true },
  "optionalDependencies": {
    "@bloody-web/cli-darwin-arm64": "1.0.0",
    "@bloody-web/cli-darwin-x64": "1.0.0",
    "@bloody-web/cli-linux-arm64-gnu": "1.0.0",
    "@bloody-web/cli-linux-arm64-musl": "1.0.0",
    "@bloody-web/cli-linux-x64-gnu": "1.0.0",
    "@bloody-web/cli-linux-x64-musl": "1.0.0",
    "@bloody-web/cli-win32-x64": "1.0.0"
  }
}
```

A platform package declares its narrower platform and ships only the executable:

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

The `@bloody-web/api` manifest stays zero-dependency and ESM-only:

```json
{
  "name": "@bloody-web/api",
  "version": "1.0.0",
  "type": "module",
  "sideEffects": false,
  "main": "./dist/src/index.js",
  "module": "./dist/src/index.js",
  "types": "./dist/src/index.d.ts",
  "exports": {
    ".": {
      "types": "./dist/src/index.d.ts",
      "import": "./dist/src/index.js"
    }
  },
  "files": ["dist/src"],
  "dependencies": {},
  "engines": { "node": ">=22.18.0" },
  "publishConfig": { "access": "public", "provenance": true }
}
```

The scaffolder depends on the CLI and forwards to `bloody-web init`:

```json
{
  "name": "create-bloody-web",
  "version": "1.0.0",
  "type": "module",
  "bin": { "create-bloody-web": "./bin/create-bloody-web.js" },
  "files": ["bin"],
  "dependencies": { "@bloody-web/cli": "1.0.0" },
  "engines": { "node": ">=22.18.0" },
  "publishConfig": { "access": "public", "provenance": true }
}
```

### Install with each package manager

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

For Yarn Berry, add `"preferUnplugged": true` support via the platform packages' manifest; Yarn respects `preferUnplugged` so the native binary runs without unplugging the whole tree. pnpm and npm resolve optional OS/CPU packages from the lockfile; use `npm ci` in CI for reproducible installs.

### OIDC Trusted Publishing to npm

Configure a **Trusted Publisher** for every package on npmjs.com (package Settings → Trusted publishing → GitHub Actions):

- Organization/user: `poise52`
- Repository: `bloody-web`
- Workflow filename: `release.yml`
- Environment: `npm`

For a brand-new package name, bootstrap the first publish once with a short-lived granular token or manual publish, then delete the token and rely on OIDC. Do not store `NPM_TOKEN` in repository secrets.

```yaml
name: Publish npm packages

on:
  release:
    types: [published]
  workflow_dispatch:

permissions:
  contents: read

concurrency:
  group: npm-release-${{ github.ref }}
  cancel-in-progress: false

jobs:
  publish:
    runs-on: ubuntu-24.04
    timeout-minutes: 20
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
          node-version: "24"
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

Publish in dependency order: platform binaries first, then `@bloody-web/cli`, then `@bloody-web/api` and `create-bloody-web`. Use `npm publish --dry-run` locally before tagging.

---

## 2. Blood Native Packages

Blood consumers pin a tagged release and add only the package paths they need:

```sh
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_core
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_host
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_plugins/web_fs
blood pkg lock
blood pkg fetch
blood check && blood lint && blood test
```

| Path | Package | Capabilities / notes |
| --- | --- | --- |
| `web_core` | `web_core` | Pure Blood, `caps: []`, zero FFI |
| `web_host` | `web_host` | Native C23/Obj-C shims, `allow_ffi: true` |
| `web_hybrid` | `web_hybrid` | Hybrid `blood-ui`/`bloody-metal` overlays, `allow_ffi: true` |
| `web_plugins/web_fs` | `web_fs` | `caps: [.Fs]` |
| `web_plugins/web_store` | `web_store` | `caps: [.Fs]` |
| `web_plugins/web_desktop` | `web_desktop` | `caps: []`, dialogs/clipboard/notifications/tray |
| `web_plugins/web_shell` | `web_shell` | `caps: [.Process, .Net]` |

Declare only the capabilities your application actually needs in `package.blood`:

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

Rules for reproducible consumption:

- Pin the Git tag (`@v1.0.0`), never a floating branch.
- Keep explicit `caps` and `test_caps` arrays in every manifest; omitting `caps` grants all capabilities in Blood `0.0.26`.
- Use `allow_ffi: true` only on direct dependencies that cross native FFI (`web_host`, `web_hybrid`).
- Commit the workspace lockfile produced by `blood pkg lock` and run `blood pkg fetch` in CI.
- If a workspace pulls plugins transitively, merge capability grants in the workspace-root `Grant` rather than granting capabilities on direct dependencies.

---

## 3. NixOS `flake.nix`

Package a prebuilt `build/app` with GTK3 + WebKit2GTK 4.1 runtime libraries and provide a development shell. Build the frontend and Blood binary before `nix build`, or make the derivation call your Blood toolchain in `buildPhase` if your pinned Nix setup provides it.

```nix
{
  description = "bloody-web desktop application";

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
          buildInputs = [ pkgs.gtk3 pkgs.webkitgtk_4_1 ];

          installPhase = ''
            install -Dm755 build/app $out/bin/my-app
            install -Dm644 packaging/my-app.desktop $out/share/applications/my-app.desktop
            install -Dm644 packaging/my-app.png $out/share/icons/hicolor/256x256/apps/my-app.png
          '';

          meta = {
            description = "Desktop app built with bloody-web";
            homepage = "https://github.com/poise52/my-app";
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

```sh
nix develop
npm ci && npm run build
nix build .#default
nix run .#default
```

In a NixOS configuration, add the flake input and install the package:

```nix
environment.systemPackages = [
  inputs.my-app.packages.x86_64-linux.default
];
```

Commit `flake.lock`. If you distribute through Cachix or another binary cache, push closure outputs (`nix copy --to ...`) so users do not rebuild locally. NixOS runs with the packaged GTK/WebKit libraries; do not rely on host `LD_LIBRARY_PATH` overrides.

---

## 4. Homebrew

Host formula and cask files in a tap repository named `homebrew-tap`:

- `Formula/bloody-web.rb` — CLI installed from signed release binaries.
- `Casks/my-app.rb` — macOS application installed from a notarized `.dmg`.

Example cask:

```ruby
cask "my-app" do
  version "1.0.0"
  sha256 "REPLACE_WITH_SHA256"

  url "https://github.com/poise52/my-app/releases/download/v#{version}/MyApp-#{version}.dmg"
  name "My App"
  desc "Desktop app built with bloody-web"
  homepage "https://github.com/poise52/my-app"

  depends_on macos: ">= :big_sur"

  app "MyApp.app"
end
```

Example formula for the CLI:

```ruby
class BloodyWeb < Formula
  desc "CLI for bloody-web desktop applications"
  homepage "https://github.com/poise52/bloody-web"
  version "1.0.0"
  license "MIT"

  on_macos do
    if Hardware::CPU.arm?
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-macos-arm64"
      sha256 "REPLACE_WITH_SHA256"
    else
      url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-macos-x64"
      sha256 "REPLACE_WITH_SHA256"
    end
  end

  on_linux do
    url "https://github.com/poise52/bloody-web/releases/download/v#{version}/bloody-web-linux-x86_64"
    sha256 "REPLACE_WITH_SHA256"
  end

  def install
    binary = Dir["bloody-web-*"].first || "bloody-web"
    bin.install binary => "bloody-web"
  end

  test do
    system "#{bin}/bloody-web", "--version"
  end
end
```

```sh
brew tap poise52/tap
brew install --cask my-app
brew install poise52/tap/bloody-web
brew audit --cask poise52/tap/my-app
brew livecheck --cask poise52/tap/my-app
```

Update casks with `brew bump-cask-pr` or `brew livecheck --autobump`; keep the cask `sha256` locked to the exact notarized DMG. The formula must download executable release assets with HTTPS and verify SHAs.

---

## 5. Arch AUR

Use a `-bin` package name for prebuilt release binaries and follow Arch naming conventions. Keep the source desktop/icon files in the AUR git repository beside `PKGBUILD`.

```bash
pkgname=my-app-bin
pkgver=1.0.0
pkgrel=1
pkgdesc="Desktop app built with bloody-web"
arch=('x86_64' 'aarch64')
url="https://github.com/poise52/my-app"
license=('MIT')
depends=('gtk3' 'webkit2gtk-4.1')
provides=('my-app')
conflicts=('my-app')
options=('!strip')
pkgurl="https://github.com/poise52/my-app/releases"

source=('my-app.desktop' 'my-app.png')
source_x86_64=("${pkgurl}/download/v${pkgver}/my-app-linux-x86_64")
source_aarch64=("${pkgurl}/download/v${pkgver}/my-app-linux-aarch64")
sha256sums=('SKIP' 'SKIP')
sha256sums_x86_64=('REPLACE_WITH_SHA256')
sha256sums_aarch64=('REPLACE_WITH_SHA256')

package() {
  if [[ "$CARCH" == "x86_64" ]]; then
    install -Dm755 "${srcdir}/my-app-linux-x86_64" "${pkgdir}/usr/bin/my-app"
  else
    install -Dm755 "${srcdir}/my-app-linux-aarch64" "${pkgdir}/usr/bin/my-app"
  fi
  install -Dm644 "${srcdir}/my-app.desktop" "${pkgdir}/usr/share/applications/my-app.desktop"
  install -Dm644 "${srcdir}/my-app.png" "${pkgdir}/usr/share/icons/hicolor/256x256/apps/my-app.png"
}
```

```sh
updpkgsums
makepkg --printsrcinfo > .SRCINFO
makepkg -si
namcap PKGBUILD my-app-bin-1.0.0-1-x86_64.pkg.tar.zst
```

Commit `PKGBUILD` and `.SRCINFO` together to the AUR repository for `my-app-bin`. The package must depend on `webkit2gtk-4.1` (matching the Linux shim's GTK3/WebKit2GTK 4.1 target), not the legacy 4.0 or 6.0 ABI.

---

## 6. Flatpak

Use the GNOME runtime for GTK3 + WebKit2GTK availability and include a valid AppStream `metainfo.xml`, desktop entry, and icon matching the reverse-DNS application ID.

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
        url: https://github.com/poise52/my-app/releases/download/v1.0.0/my-app-linux-x86_64
        sha256: REPLACE_WITH_SHA256
      - type: file
        path: com.example.MyApp.desktop
      - type: file
        path: com.example.MyApp.metainfo.xml
      - type: file
        path: com.example.MyApp.png
```

Add `--share=network` only if the application requires network access; prefer `web_shell`'s scoped HTTP capability and portal-friendly file access over broad filesystem permissions. The desktop entry should use `Exec=my-app` and `Icon=com.example.MyApp`.

```sh
flatpak-builder --force-clean --repo=repo build-dir com.example.MyApp.yml
flatpak build-bundle repo my-app.flatpak com.example.MyApp
flatpak install --user my-app.flatpak
flatpak run com.example.MyApp
```

For Flathub, open a pull request against `flathub/flathub` with the manifest, run `flatpak-builder-lint`, and validate AppStream metadata (`appstreamcli validate --no-net com.example.MyApp.metainfo.xml`). Add aarch64 support by publishing a matching `my-app-linux-aarch64` source and architecture-specific manifest or wrapper.

---

## 7. Snap

Build a strictly confined Snap with the `gnome` extension; stage WebKit2GTK 4.1 explicitly for `core24`.

```yaml
name: my-app
title: My App
summary: Desktop app built with bloody-web
description: A small desktop application rendered with the system WebView.
base: core24
grade: stable
confinement: strict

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

parts:
  my-app:
    plugin: nil
    source: .
    stage-packages:
      - libwebkit2gtk-4.1-0
    override-build: |
      install -Dm755 build/app "$CRAFT_PART_INSTALL/bin/my-app"
      install -Dm644 packaging/my-app.desktop "$CRAFT_PART_INSTALL/usr/share/applications/my-app.desktop"
      install -Dm644 packaging/my-app.png "$CRAFT_PART_INSTALL/usr/share/icons/hicolor/256x256/apps/my-app.png"
```

```sh
snapcraft pack
snapcraft login
snapcraft upload --release=stable my-app_1.0.0_amd64.snap
snapcraft remote-build
```

Add a `.snapcraftignore` excluding `node_modules`, build caches, and test output. Remove the `network` plug if the app is fully offline. Strict mode requires desktop portals for file dialogs, notifications, and clipboard access; ensure the app uses the portal-backed `web_desktop` layer or disables unsupported integrations. The `gnome` extension handles GTK/WebKit runtime wiring; keep the staged WebKit package aligned with the `core24` base.

---

## 8. macOS `.app`, `.dmg`, and Notarization

Build the frontend and native binary, then stage a bundle with `Contents/MacOS/<binary>`, `Contents/Info.plist`, `PkgInfo`, and `Contents/Resources/AppIcon.icns`. The `bundle_macos` packaging planner validates the app name, bundle ID, semver, and paths, writes `Info.plist`, and emits `codesign`/`hdiutil` plans. Release builds must replace the planner's ad-hoc `-` identity with a Developer ID Application certificate and enable hardened runtime.

Required `Info.plist` values include a reverse-DNS `CFBundleIdentifier`, `CFBundleShortVersionString`, `CFBundleVersion`, `CFBundleExecutable`, `CFBundleIconFile`, `NSHighResolutionCapable`, and `LSMinimumSystemVersion` of `11.0` or newer (the macOS shim uses `WKScriptMessageHandlerWithReply`).

```sh
npm run build
bloody-web build app.main --assets dist --out build/MyApp --opt z --lto thin

codesign --force --options runtime --timestamp \
  --sign "Developer ID Application: Example Corp (TEAMID)" \
  build/MyApp.app

ditto -c -k --keepParent build/MyApp.app build/MyApp.zip
xcrun notarytool submit build/MyApp.zip --keychain-profile "AC_NOTARY" --wait
xcrun stapler staple build/MyApp.app

hdiutil create -volname "My App" -srcfolder build/MyApp.app \
  -ov -format UDZO build/MyApp.dmg
codesign --force --timestamp \
  --sign "Developer ID Application: Example Corp (TEAMID)" \
  build/MyApp.dmg
xcrun notarytool submit build/MyApp.dmg --keychain-profile "AC_NOTARY" --wait
xcrun stapler staple build/MyApp.dmg
xcrun stapler validate build/MyApp.dmg
spctl --assess --type open --context context:primary-signature --verbose build/MyApp.dmg
```

Store notarization credentials once per CI runner or developer keychain; never pass app-specific passwords as plain command history values:

```sh
xcrun notarytool store-credentials "AC_NOTARY" \
  --apple-id "$APPLE_ID" \
  --team-id "$TEAM_ID" \
  --password "$APP_SPECIFIC_PASSWORD"
```

If notarization fails, inspect the submission log with `xcrun notarytool log <submission-id> --keychain-profile "AC_NOTARY"`. Hardened runtime apps that execute JIT WebView content may need `com.apple.security.cs.allow-jit` and `com.apple.security.cs.allow-unsigned-executable-memory` entitlements; if you enable App Sandbox, add `com.apple.security.network.client` and only the file entitlements required by your features. Sign each architecture separately or produce a universal binary before signing and notarization.

---

## 9. Windows: WiX, NSIS, WinGet, Scoop, and Chocolatey

Build the binary with the Windows PE metadata from `package.blood`:

```powershell
npm run build
bloody-web build app.main --assets dist --out build\MyApp.exe --opt z --lto thin
```

The `bundle_windows` packaging planner validates product name, manufacturer, version, GUID, install directory, and binary name, then emits `build\windows\installer.wxs` (WiX v3 schema), `build\windows\installer.nsi`, and `build\windows\payload\MyApp.exe`. Keep the MSI `UpgradeCode` stable across releases. Windows 10/11 must have the WebView2 Evergreen Runtime; chain the Microsoft bootstrapper or document the prerequisite in every installer.

### WiX MSI

```powershell
candle.exe build\windows\installer.wxs -out build\windows\installer.wixobj
light.exe build\windows\installer.wixobj -out dist\MyApp-1.0.0-x64.msi
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /sha1 $env:CERT_THUMBPRINT dist\MyApp-1.0.0-x64.msi
```

WiX Toolset v4/v5 can consume the same payload after updating the `Wix` namespace to the v4 schema and running `wix build build\windows\installer.wxs -o dist\MyApp-1.0.0-x64.msi`. Always sign after building and verify with `signtool verify /pa /v dist\MyApp-1.0.0-x64.msi`.

### NSIS Setup

```powershell
makensis.exe build\windows\installer.nsi
Move-Item build\windows\installer.exe dist\MyApp-1.0.0-x64-setup.exe -Force
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /sha1 $env:CERT_THUMBPRINT dist\MyApp-1.0.0-x64-setup.exe
```

The generated installer uses `Unicode true`, `RequestExecutionLevel admin`, per-machine `Program Files` installation, desktop/Start Menu shortcuts, and an uninstaller. It supports `/S` for unattended installs used by package managers.

### WinGet

Create `manifests/p/Poise52/MyApp/1.0.0/` with version, installer, and default-locale manifests.

`Poise52.MyApp.yaml`:

```yaml
PackageIdentifier: Poise52.MyApp
PackageVersion: 1.0.0
DefaultLocale: en-US
ManifestType: version
ManifestVersion: 1.10.0
```

`Poise52.MyApp.installer.yaml`:

```yaml
PackageIdentifier: Poise52.MyApp
PackageVersion: 1.0.0
InstallerType: nullsoft
Installers:
  - Architecture: x64
    InstallerUrl: https://github.com/poise52/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64-setup.exe
    InstallerSha256: REPLACE_WITH_SHA256
ManifestType: installer
ManifestVersion: 1.10.0
```

`Poise52.MyApp.locale.en-US.yaml`:

```yaml
PackageIdentifier: Poise52.MyApp
PackageVersion: 1.0.0
PackageLocale: en-US
Publisher: Poise52
PackageName: My App
License: MIT
ShortDescription: Desktop app built with bloody-web
ManifestType: defaultLocale
ManifestVersion: 1.10.0
```

```powershell
winget validate --manifest manifests\p\Poise52\MyApp\1.0.0
winget install --manifest manifests\p\Poise52\MyApp\1.0.0
```

Open a pull request against `microsoft/winget-pkgs` with the validated manifest; use `InstallerType: wix` for MSI releases and update `InstallerSha256` after every release.

### Scoop

Publish a `scoop-bucket` repository with `bucket/MyApp.json`:

```json
{
  "version": "1.0.0",
  "description": "Desktop app built with bloody-web",
  "homepage": "https://github.com/poise52/my-app",
  "license": "MIT",
  "architecture": {
    "64bit": {
      "url": "https://github.com/poise52/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64.zip",
      "hash": "REPLACE_WITH_SHA256",
      "bin": "MyApp.exe"
    }
  },
  "checkver": {
    "github": "https://github.com/poise52/my-app"
  },
  "autoupdate": {
    "architecture": {
      "64bit": {
        "url": "https://github.com/poise52/my-app/releases/download/v$version/MyApp-$version-x64.zip"
      }
    }
  }
}
```

```powershell
scoop bucket add poise52 https://github.com/poise52/scoop-bucket
scoop install MyApp
scoop update MyApp
```

Keep the portable ZIP output separate from the installer artifacts. Scoop users can refresh manifests with `scoop checkver` in CI.

### Chocolatey

`myapp.nuspec`:

```xml
<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://schemas.microsoft.com/packaging/2015/06/nuspec.xsd">
  <metadata>
    <id>myapp</id>
    <version>1.0.0</version>
    <title>My App</title>
    <authors>Poise52</authors>
    <projectUrl>https://github.com/poise52/my-app</projectUrl>
    <licenseUrl>https://github.com/poise52/my-app/blob/main/LICENSE</licenseUrl>
    <requireLicenseAcceptance>false</requireLicenseAcceptance>
    <description>Desktop app built with bloody-web</description>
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
$url64 = 'https://github.com/poise52/my-app/releases/download/v1.0.0/MyApp-1.0.0-x64-setup.exe'
$checksum64 = 'REPLACE_WITH_SHA256'
Install-ChocolateyPackage -PackageName 'myapp' -FileType 'exe' -SilentArgs '/S' `
  -Url64bit $url64 -Checksum64 $checksum64 -ChecksumType64 'sha256'
```

```powershell
choco pack myapp.nuspec
choco push myapp.1.0.0.nupkg --source https://push.chocolatey.org/ --api-key $env:CHOCO_API_KEY
```

Pin the SHA-256 checksum, use HTTPS download URLs, and keep installer silent arguments synchronized with NSIS (`/S`) or MSI (`/qn`). Chocolatey automatic updates can use `chocolateyupdate.ps1` reading the GitHub Releases API.

---

## 10. Docker and Dev Containers

### Runtime image

Use a slim Linux image with the GTK3/WebKit2GTK 4.1 runtime libraries. GUI containers need an X11 or Wayland socket from the host; headless CI should use the pure-Blood stub layers instead of a real WebView.

```dockerfile
FROM ubuntu:24.04

RUN apt-get update \
  && apt-get install -y --no-install-recommends \
    ca-certificates \
    libgtk-3-0t64 \
    libwebkit2gtk-4.1-0 \
    fonts-dejavu-core \
  && rm -rf /var/lib/apt/lists/*

COPY build/app /usr/local/bin/my-app
ENTRYPOINT ["/usr/local/bin/my-app"]
```

```sh
docker build -t my-app:1.0.0 .
docker run --rm \
  -e DISPLAY="$DISPLAY" \
  -v /tmp/.X11-unix:/tmp/.X11-unix:ro \
  --device /dev/dri \
  my-app:1.0.0
```

For Wayland, mount the host runtime directory (`-v "$XDG_RUNTIME_DIR:$XDG_RUNTIME_DIR" -e WAYLAND_DISPLAY`) and pass `XDG_RUNTIME_DIR`; for headless tests, run the pure-Blood `WebViewStub` suite instead of starting a WebView. Pin base images by digest in production and publish multi-arch images (`linux/amd64`, `linux/arm64`) only when the binary is built for those architectures.

### Dev Container

`.devcontainer/Dockerfile`:

```dockerfile
FROM mcr.microsoft.com/devcontainers/base:ubuntu-24.04

RUN apt-get update \
  && apt-get install -y --no-install-recommends \
    clang \
    pkg-config \
    libgtk-3-dev \
    libwebkit2gtk-4.1-dev \
    curl \
    ca-certificates \
  && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL https://raw.githubusercontent.com/anomalyco/blood/v0.0.26/tools/install/install.sh -o /tmp/install-blood.sh \
  && sh /tmp/install-blood.sh --version 0.0.26 \
  && ln -sf "${HOME}/.blood/bin/blood" /usr/local/bin/blood \
  && rm /tmp/install-blood.sh
```

`.devcontainer/devcontainer.json`:

```json
{
  "name": "bloody-web",
  "build": { "dockerfile": "Dockerfile" },
  "features": {
    "ghcr.io/devcontainers/features/node:1": { "version": "22" }
  },
  "remoteUser": "vscode",
  "postCreateCommand": "npm ci"
}
```

The container exposes `blood` on `PATH`; `npm ci` installs `@bloody-web/api` and `@bloody-web/cli`, including the matching Linux platform binary. Use `npm run dev` plus `npm run dev:app` inside the container for a browser-only frontend loop, or forward the display socket for native WebView testing.

---

## 11. GitHub Action `poise52/bloody-web@v1`

Use the official action to provision Blood `0.0.26`, Node, and the `bloody-web` CLI on a runner, then run the project's normal build.

```yaml
name: Build and Release Desktop App

on:
  push:
    tags:
      - "v*"
  workflow_dispatch:

permissions:
  contents: read

concurrency:
  group: desktop-release-${{ github.ref }}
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
      - uses: actions/setup-node@8fccf151e3ba8038c300f83b40c8fd1e94f9c5ce # v7.2.0
        with:
          node-version: "22.18.0"
      - if: runner.os == 'Linux'
        run: |
          sudo apt-get update
          sudo apt-get install -y --no-install-recommends clang libgtk-3-dev libwebkit2gtk-4.1-dev pkg-config
      - run: npm ci
      - run: npm run build
      - uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: build/app
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          name: my-app-linux-x86_64
          path: build/app
          if-no-files-found: error
```

For multi-platform releases, run the same job on a matrix (`macos-15`, `ubuntu-24.04`, `windows-latest`), substitute each OS's output path, sign macOS/Windows artifacts on the matching runner, and upload one artifact per platform. The action is pinned by major tag (`@v1`); pin the repository's own release workflow by commit SHA if your policy requires immutable actions. For the action's own npm packages, pair it with the OIDC workflow in section 1; for native releases, upload checksums and attestations:

```sh
sha256sum dist/* > SHA256SUMS
sha256sum -c SHA256SUMS
```

Generate the Ed25519-signed update manifest alongside `SHA256SUMS`, upload all release assets to the GitHub Release, and never place signing keys, Apple app-specific passwords, or Windows certificate thumbprints in repository files; use environment-scoped secrets backed by protected release environments.

---

## Release Checklist

1. Bump versions in lockstep across Blood manifests, npm packages, and platform artifacts.
2. Run the full verification gate (`./scripts/check-comments.sh`, C23/Objective-C syntax checks, `blood check && blood lint && blood test`, SDK typecheck/tests).
3. Build signed release binaries for every target OS/architecture and generate SHA-256 checksums.
4. Sign macOS apps/DMGs with hardened runtime and staple notarization tickets; sign Windows MSIs/installers with Authenticode.
5. Publish npm packages with OIDC Trusted Publishing and provenance; publish platform binary packages before the CLI launcher.
6. Update Homebrew cask/formula, AUR `PKGBUILD`, Flatpak/Snap manifests, and WinGet/Scoop/Chocolatey manifests with new URLs and checksums.
7. Attest build provenance, upload GitHub Release assets, and verify the signed updater manifest against the previous release.
8. Run smoke installs from each channel on a clean runner before announcing the release.
