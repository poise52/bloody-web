# Frontend Framework Recipes

Every recipe connects two packages:

- **`@bloody-web/api`** — strict TypeScript SDK for JSON-RPC `invoke`, binary frames, events, and window controls.
- **`@bloody-web/cli`** — the `bloody-web` CLI (`init`, `dev`, `build`, `codegen`) installed as a dev dependency.

Each `bloody-web.json` uses the fields created by `bloody-web init`: `name`, `entry`, and the `dev` origin allowlist. `npm run dev` starts the framework dev server on `127.0.0.1`; run `npm run dev:app` in a second terminal to start the native shell against it. `npm run build` builds the static frontend and then embeds that output into the Blood binary.

## Shared Conventions

- `entry` is `app.main`; replace it with your Blood entry symbol.
- `allowed_origins` must list exact origins, including ports. Never use wildcards.
- `@bloody-web/api` belongs in `dependencies`; `@bloody-web/cli` belongs in `devDependencies`.
- Keep HTML strict-CSP friendly: external module scripts and stylesheets only, with no inline scripts, inline styles, or inline event handlers.
- The `bloody://localhost` (macOS/Linux) and `https://bloody.localhost` (Windows) origins are always included.
- Versions below are compatible starting points; pin exact versions in your lockfile.

## Vite

Use for any Vite-powered SPA without a framework-specific adapter.

```json
{
  "name": "vite_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "vite-app",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6"
  }
}
```

## Vanilla TypeScript

Minimal zero-framework starter using the repository's vanilla template layout.

```json
{
  "name": "vanilla_ts_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-vanilla",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6"
  }
}
```

## React

Vite + React 19 with the React plugin.

```json
{
  "name": "react_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-react",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "react": "^19.3.1",
    "react-dom": "^19.3.1"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "@types/react": "^19.3.4",
    "@types/react-dom": "^19.3.0",
    "@vitejs/plugin-react": "^6.4.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6"
  }
}
```

## Vue 3

Vite + Vue 3 with `<script setup lang="ts">` and `vue-tsc`.

```json
{
  "name": "vue_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-vue",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vue-tsc --noEmit && vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "vue": "^3.5.48"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "@vitejs/plugin-vue": "^6.1.2",
    "typescript": "^5.9.3",
    "vite": "^8.4.6",
    "vue-tsc": "^3.4.5"
  }
}
```

## Nuxt 4 (`ssr: false`)

Set `ssr: false` in `nuxt.config.ts` and generate a static client bundle into `.output/public`.

```json
{
  "name": "nuxt_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:3000",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:3000",
      "http://localhost:3000"
    ]
  }
}
```

```json
{
  "name": "bloody-web-nuxt",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "nuxt dev --host 127.0.0.1 --port 3000",
    "dev:app": "bloody-web dev http://localhost:3000",
    "build": "nuxt generate && bloody-web build app.main --assets .output/public --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "nuxt": "^4.0.0",
    "vue": "^3.5.48"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^5.9.3"
  }
}
```

```ts
export default defineNuxtConfig({
  ssr: false,
  app: { baseURL: "/" },
});
```

## Svelte 5

Vite + Svelte 5 runes.

```json
{
  "name": "svelte_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-svelte",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "svelte": "^5.35.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "@sveltejs/vite-plugin-svelte": "^6.0.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6"
  }
}
```

## SvelteKit (`adapter-static`)

Use `@sveltejs/adapter-static` with `fallback: "index.html"` and point `pages`/`assets` at `dist`.

```json
{
  "name": "sveltekit_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-sveltekit",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite dev --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "svelte": "^5.35.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "@sveltejs/adapter-static": "^3.0.9",
    "@sveltejs/kit": "^2.36.0",
    "@sveltejs/vite-plugin-svelte": "^6.0.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6"
  }
}
```

```js
import adapter from "@sveltejs/adapter-static";

export default {
  kit: {
    adapter: adapter({ pages: "dist", assets: "dist", fallback: "index.html" }),
  },
};
```

## Next.js (`output: export`)

Set `output: "export"` and `images: { unoptimized: true }` in `next.config.mjs`; `next build` emits `out/`.

```json
{
  "name": "next_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:3000",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:3000",
      "http://localhost:3000"
    ]
  }
}
```

```json
{
  "name": "bloody-web-next",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "next dev -H 127.0.0.1 -p 3000",
    "dev:app": "bloody-web dev http://localhost:3000",
    "build": "next build && bloody-web build app.main --assets out --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "next": "^16.0.0",
    "react": "^19.3.1",
    "react-dom": "^19.3.1"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "@types/node": "^22.0.0",
    "@types/react": "^19.3.4",
    "@types/react-dom": "^19.3.0",
    "typescript": "^7.1.2"
  }
}
```

```js
const nextConfig = {
  output: "export",
  images: { unoptimized: true },
};

export default nextConfig;
```

## SolidJS

Keep `solid-js` pinned to `^1.9.21` for this connector.

```json
{
  "name": "solid_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-solid",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "solid-js": "^1.9.21"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^7.1.2",
    "vite": "^8.4.6",
    "vite-plugin-solid": "^2.11.8"
  }
}
```

## Astro (`output: static`)

Keep `output: "static"` in `astro.config.mjs`; `astro build` writes `dist/`.

```json
{
  "name": "astro_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:4321",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:4321",
      "http://localhost:4321"
    ]
  }
}
```

```json
{
  "name": "bloody-web-astro",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "astro dev --host 127.0.0.1 --port 4321",
    "dev:app": "bloody-web dev http://localhost:4321",
    "build": "astro build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "astro": "^5.14.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^5.9.3"
  }
}
```

```js
import { defineConfig } from "astro/config";

export default defineConfig({
  output: "static",
});
```

## Angular

Configure `"outputPath": { "base": "dist", "browser": "" }` in `angular.json` so the browser assets land directly in `dist/`.

```json
{
  "name": "angular_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:4200",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:4200",
      "http://localhost:4200"
    ]
  }
}
```

```json
{
  "name": "bloody-web-angular",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "ng serve --host 127.0.0.1 --port 4200",
    "dev:app": "bloody-web dev http://localhost:4200",
    "build": "ng build --configuration production && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@angular/common": "^20.0.0",
    "@angular/core": "^20.0.0",
    "@angular/forms": "^20.0.0",
    "@angular/platform-browser": "^20.0.0",
    "@angular/router": "^20.0.0",
    "@bloody-web/api": "^1.0.0",
    "rxjs": "^7.8.2",
    "tslib": "^2.8.1",
    "zone.js": "^0.15.0"
  },
  "devDependencies": {
    "@angular/build": "^20.0.0",
    "@angular/cli": "^20.0.0",
    "@angular/compiler-cli": "^20.0.0",
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^5.9.3"
  }
}
```

## Qwik

Enable the Qwik City static adapter so `vite build` emits `dist/`.

```json
{
  "name": "qwik_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-qwik",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --mode ssr --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "@builder.io/qwik": "^1.14.0",
    "@builder.io/qwik-city": "^1.14.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "typescript": "^5.9.3",
    "vite": "^7.1.0"
  }
}
```

```ts
import { defineConfig } from "vite";
import { qwikVite } from "@builder.io/qwik/optimizer";
import { qwikCity } from "@builder.io/qwik-city/vite";
import { staticAdapter } from "@builder.io/qwik-city/adapters/static/vite";

export default defineConfig({
  plugins: [
    qwikCity(),
    qwikVite(),
    staticAdapter({ origin: "https://bloody.localhost" }),
  ],
});
```

## HTMX

Bundle `htmx.org` and the SDK through Vite; return HTML fragments from Blood commands or static partials.

```json
{
  "name": "htmx_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:5173",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:5173",
      "http://localhost:5173"
    ]
  }
}
```

```json
{
  "name": "bloody-web-htmx",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vite build && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0",
    "htmx.org": "^2.0.7"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0",
    "vite": "^8.4.6"
  }
}
```

```ts
import htmx from "htmx.org";

htmx.config.includeIndicatorStyles = false;
```

## WASM / Trunk

Trunk serves and builds the Rust/C WASM frontend into `dist/`; Trunk's dev server on port `8080` is the allowed origin.

```json
{
  "name": "wasm_trunk_app",
  "entry": "app.main",
  "dev": {
    "url": "http://localhost:8080",
    "allowed_origins": [
      "bloody://localhost",
      "https://bloody.localhost",
      "http://127.0.0.1:8080",
      "http://localhost:8080"
    ]
  }
}
```

```json
{
  "name": "bloody-web-trunk",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "scripts": {
    "dev": "trunk serve --address 127.0.0.1 --port 8080 --dist dist",
    "dev:app": "bloody-web dev http://localhost:8080",
    "build": "trunk build --release --dist dist && bloody-web build app.main --assets dist --out build/app --opt z --lto thin"
  },
  "dependencies": {
    "@bloody-web/api": "^1.0.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^1.0.0"
  }
}
```

Use a Trunk `copy-dir` hook or your JS bundler to place `@bloody-web/api` alongside the generated WASM glue in `dist/`, so the page imports the SDK through an external module script.
