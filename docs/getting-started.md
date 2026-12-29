# Getting Started

`bloody-web` builds desktop applications from a compiled Blood `0.0.26` backend and any standard web frontend rendered by the OS system WebView (`WKWebView`, `WebKit2GTK 4.1`, or `WebView2`).

## Prerequisites

- Blood `0.0.26` on `PATH` (standard install location `~/.blood/bin`)

  ```sh
  export PATH="$HOME/.blood/bin:$PATH"
  blood --version
  ```

- Node.js `>=22.18.0` for the npm-family scaffolder, CLI launcher, and `@bloody-web/api`.
- A C23 and Objective-C compiler plus platform WebView development libraries for native builds: Cocoa/WebKit on macOS, GTK3 + WebKit2GTK 4.1 on Linux, and WebView2 on Windows.

## 60-Second Quickstart

### 1. Scaffold a project

`create-bloody-web` supports `vanilla`, `react`, `vue`, `svelte`, and `solid` templates and `npm`, `bun`, `pnpm`, and `yarn` package managers.

```sh
# npm
npm create bloody-web@latest -- my-app --template react --pm npm

# bun
bun create bloody-web my-app --template react --pm bun

# pnpm
pnpm create bloody-web my-app --template react --pm pnpm

# yarn
yarn create bloody-web my-app --template react --pm yarn
```

Useful flags: `-t, --template <name>`, `--pm <name>`, `--name <name>`, `--identifier <id>`, `-y, --yes`, `-h, --help`, `-v, --version`. The generated `bloody-web.json` includes a `$schema` pointer to `schema/bloody-web.schema.json` so editors validate it immediately.

### 2. Inspect the generated scripts

The scaffolder writes a `package.json` with these scripts:

```json
{
  "scripts": {
    "dev": "vite",
    "build": "tsc --noEmit && vite build",
    "preview": "vite preview",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web",
    "bloody:dev": "bloody-web dev",
    "bloody:build": "bloody-web build"
  }
}
```

- `bloody` maps directly to the `bloody-web` CLI binary from `@bloody-web/cli`.
- `bloody:dev` starts the native development shell through `bloody-web dev`.
- `bloody:build` builds the Blood application through `bloody-web build`.

### 3. Install dependencies

```sh
npm install
```

Then add the Blood native packages your backend needs. Pin a tagged release and fetch only the paths you use:

```sh
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_core
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_host
blood pkg add github:poise52/bloody-web@v1.0.0 --path web_plugins/web_fs
blood pkg lock
blood pkg fetch
```

Declare only capabilities your app actually uses in `src-blood/package.blood`:

```blood
// Manifest for my_app with explicit capabilities and direct dependencies.
Package {
    name: "my_app"
    version: "0.1.0"
    caps: [.Fs]
    test_caps: []
    deps: [
        Dep { name: "web_core" }
        Dep { name: "web_host", allow_ffi: true }
        Dep { name: "web_fs" }
    ]
}
```

`allow_ffi: true` is only needed on direct dependencies that cross native FFI (`web_host`, `web_hybrid`). Omitting `caps` grants all capabilities in Blood `0.0.26`, so always keep the array explicit.

### 4. Run development

Run the frontend dev server and the native shell together:

```sh
# Frontend dev server (Vite, http://localhost:5173)
npm run dev

# Native development shell in a second terminal
npm run bloody:dev
# or directly: bloody-web dev http://localhost:5173 --port 1420
```

`bloody-web dev` accepts `[url]`, `--url URL`, `--port PORT`, and `--allow-remote`. The `build.beforeDevCommand` and `build.devUrl` entries in `bloody-web.json` drive the same flow. Keep `devUrl` on localhost unless you explicitly pass `--allow-remote`. See [configuration.md](configuration.md) for every field.

### 5. Build

Build the frontend and then the Blood binary:

```sh
npm run build
npm run bloody:build
# or directly:
bloody-web build app.main --assets dist --out build/app --opt z --lto thin
```

`bloody-web build` defaults to entry `app.main`, output `build/app`, assets directory `dist`, optimization `--opt z`, and `--lto thin`. You can also call the Blood compiler directly:

```sh
blood build app.main --opt z --lto thin -o build/app
```

For the repository example:

```sh
blood build example_hello_mac.main --opt z --lto thin -o build/hello_mac
```

### 6. Verify stripped binary size

Copy the built binary, strip the copy, and compare byte counts:

```sh
cp build/hello_mac build/hello_mac.stripped
strip build/hello_mac.stripped
wc -c build/hello_mac build/hello_mac.stripped
```

On Linux use `strip --strip-all build/hello_mac.stripped`. The measured quick benchmark on Apple M4 reports the macOS embedded-assets example at `206,296` bytes (`201.46 KiB`) stripped; rerun the harness for your own host and payload:

```sh
python3 bench/run.py --quick --markdown
```

See [benchmarks.md](benchmarks.md) for methodology and honest comparison caveats.

## Verification Gate

Run the same checks required before contributing or cutting a release:

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```

## Next Steps

- [configuration.md](configuration.md) — full `bloody-web.json` reference and IDE schema setup.
- [ipc-and-capabilities.md](ipc-and-capabilities.md) — capabilities, ACL, JSON-RPC, binary IPC, channels, isolation, and `asset://` ranges.
- [plugins.md](plugins.md) — all 14 workspace plugins, manifests, and stub testing.
- [ARCHITECTURE.md](ARCHITECTURE.md) — package boundaries and native host design.
- [packaging-and-distribution.md](packaging-and-distribution.md) — npm, Blood, Linux, macOS, and Windows distribution.
