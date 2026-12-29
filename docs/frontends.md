# Frontend Connectors

`bloody-web` does not care which frontend framework renders the UI: the WebView loads static assets over the bundled `bloody://localhost` origin (macOS/Linux) or `https://bloody.localhost` origin (Windows), and every framework talks to compiled Blood handlers through `@bloody-web/api`.

This guide is the practical connector reference for every supported frontend:

[Vanilla TypeScript](#vanilla-typescript) · [React 19](#react-19) · [Vue 3](#vue-3) · [Svelte 5](#svelte-5) · [SolidJS](#solidjs) · [Nuxt 4](#nuxt-4) · [SvelteKit](#sveltekit) · [Next.js static export](#nextjs-static-export) · [Astro](#astro) · [Angular](#angular) · [Qwik](#qwik) · [HTMX](#htmx) · [WASM / Trunk](#wasm--trunk)

The repository also ships ready-made starter directories under `templates/` (`react/`, `vue/`, `svelte/`, `solid/`, `vanilla/`), and `docs/FRAMEWORKS.md` keeps the older flat `bloody-web.json` recipes for legacy projects.

## Shared conventions

Every connector follows the same contract:

- **`@bloody-web/api`** belongs in `dependencies`; **`@bloody-web/cli`** belongs in `devDependencies`. Both packages are versioned in lockstep with the repository (`^0.1.0` for the current v0.1 development line; bump together for v1.0).
- **`bloody-web.json`** uses the supported schema fields: `$schema`, `productName`, `version`, `identifier`, `build` (`devUrl`, `frontendDist`, `beforeDevCommand`, `beforeBuildCommand`), and `app.windows`. See `schema/bloody-web.schema.json` for the full field reference.
- **`build.devUrl`** must be a localhost URL (`http://127.0.0.1:<port>` or `http://localhost:<port>`). Remote dev hosts are rejected unless explicitly granted.
- **`build.frontendDist`** points at the static output directory that `bloody-web build` embeds into the Blood binary.
- **`bloody-web dev`** accepts only localhost targets and emits an origin allowlist containing `bloody://localhost`, `https://bloody.localhost`, and the exact dev origin.
- **Strict CSP:** emit HTML with external `<script type="module">` and `<link rel="stylesheet">` assets only. No inline scripts, inline styles, inline event handlers, or `eval`-style patterns.
- **Native detection:** the SDK uses `window.__BLOODY_POST__` (or `webkit.messageHandlers.bloody.postMessage`) when inside the native shell and falls back to mock/preview behavior in a plain browser.
- **Icons and CSP headers** are configured in `bloody-web.json` (`bundle.icon`, `app.security.csp`), never inside framework HTML templates.
- **Version pins** below are compatible starting points. Pin exact versions in your lockfile; SolidJS specifically stays on `solid-js` `^1.9.21` for this connector.

### Development loop

1. Terminal A: `npm run dev` starts the framework dev server bound to `127.0.0.1`.
2. Terminal B: `npm run dev:app` (wraps `bloody-web dev http://localhost:<port>`) starts the native shell against that URL.
3. Release: `npm run build` then `npm run build:app` (wraps `bloody-web build app.main --assets <dist> --out build/app --opt z --lto thin`).

The `bloody-web.json` snippets below also set `beforeDevCommand` and `beforeBuildCommand` so `bloody-web dev` / `bloody-web build` driven workflows match the starter templates.

---

## Vanilla TypeScript

Zero-framework Vite + strict TypeScript starter, matching `templates/vanilla/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Vanilla Starter",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.vanilla",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Vanilla Starter",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ]
  }
}
```

```json
{
  "name": "bloody-web-template-vanilla",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3",
    "vite": "^8.4.6"
  }
}
```

Minimal `src/bloody.ts` bridge:

```ts
import { invoke } from "@bloody-web/api";

export async function ping(message: string): Promise<unknown> {
  return invoke("ping", { message });
}
```

---

## React 19

Vite + React 19 with `@vitejs/plugin-react` and `tsc --noEmit`, matching `templates/react/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web React Starter",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.react",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web React Starter",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ]
  }
}
```

```json
{
  "name": "bloody-web-template-react",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "react": "^19.3.1",
    "react-dom": "^19.3.1"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "@types/react": "^19.3.4",
    "@types/react-dom": "^19.3.0",
    "@vitejs/plugin-react": "^6.4.0",
    "typescript": "^5.9.3",
    "vite": "^8.4.6"
  }
}
```

```tsx
import { useEffect, useState } from "react";
import { invoke } from "@bloody-web/api";

export function App() {
  const [reply, setReply] = useState("");

  useEffect(() => {
    let active = true;
    invoke<string>("ping", { message: "hello" }).then(
      (value) => {
        if (active) setReply(value);
      },
      (error: unknown) => {
        if (active) setReply(String(error));
      },
    );
    return () => {
      active = false;
    };
  }, []);

  return <main><h1>bloody-web</h1><p>{reply}</p></main>;
}
```

---

## Vue 3

Vite + Vue 3 with `<script setup lang="ts">` and `vue-tsc`, matching `templates/vue/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Vue Starter",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.vue",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Vue Starter",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ]
  }
}
```

```json
{
  "name": "bloody-web-template-vue",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "vue-tsc --noEmit && vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "vue-tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "vue": "^3.5.48"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "@vitejs/plugin-vue": "^6.1.2",
    "typescript": "^5.9.3",
    "vite": "^8.4.6",
    "vue-tsc": "^3.4.5"
  }
}
```

---

## Svelte 5

Vite + Svelte 5 runes with `svelte-check`, matching `templates/svelte/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Svelte Starter",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.svelte",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Svelte Starter",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ]
  }
}
```

```json
{
  "name": "bloody-web-template-svelte",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "svelte-check --tsconfig ./tsconfig.json && vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "svelte-check --tsconfig ./tsconfig.json",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "svelte": "^5.63.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "@sveltejs/vite-plugin-svelte": "^7.4.0",
    "svelte-check": "^4.8.2",
    "typescript": "^5.9.3",
    "vite": "^8.4.6"
  }
}
```

---

## SolidJS

Vite + Solid, matching `templates/solid/`. Pin `solid-js` to `^1.9.21` for this connector.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Solid Starter",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.solid",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Solid Starter",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
    ]
  }
}
```

```json
{
  "name": "bloody-web-template-solid",
  "private": true,
  "version": "0.1.0",
  "type": "module",
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "vite --host 127.0.0.1 --port 5173",
    "dev:app": "bloody-web dev http://localhost:5173",
    "build": "tsc --noEmit && vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "solid-js": "^1.9.21"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3",
    "vite": "^8.4.6",
    "vite-plugin-solid": "^2.11.17"
  }
}
```

---

## Nuxt 4

Nuxt 4 with `ssr: false` and `nuxt generate`; static output lands in `.output/public`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Nuxt App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.nuxt",
  "build": {
    "devUrl": "http://localhost:3000",
    "frontendDist": ".output/public",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Nuxt App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "nuxt generate",
    "build:app": "bloody-web build app.main --assets .output/public --out build/app --opt z --lto thin",
    "preview": "nuxt preview",
    "typecheck": "nuxt typecheck",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "nuxt": "^4.0.0",
    "vue": "^3.5.48"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3"
  }
}
```

`nuxt.config.ts`:

```ts
export default defineNuxtConfig({
  ssr: false,
  app: { baseURL: "/" },
});
```

---

## SvelteKit

SvelteKit with `@sveltejs/adapter-static` and `fallback: "index.html"`; output goes to `dist/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web SvelteKit App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.sveltekit",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web SvelteKit App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "svelte-kit sync && svelte-check --tsconfig ./tsconfig.json",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "svelte": "^5.63.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "@sveltejs/adapter-static": "^3.0.9",
    "@sveltejs/kit": "^2.36.0",
    "@sveltejs/vite-plugin-svelte": "^7.4.0",
    "svelte-check": "^4.8.2",
    "typescript": "^5.9.3",
    "vite": "^8.4.6"
  }
}
```

`svelte.config.js`:

```js
import adapter from "@sveltejs/adapter-static";

export default {
  kit: {
    adapter: adapter({ pages: "dist", assets: "dist", fallback: "index.html" }),
  },
};
```

---

## Next.js static export

Next.js App Router with `output: "export"` and `images: { unoptimized: true }`; `next build` emits `out/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Next App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.next",
  "build": {
    "devUrl": "http://localhost:3000",
    "frontendDist": "out",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Next App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "next build",
    "build:app": "bloody-web build app.main --assets out --out build/app --opt z --lto thin",
    "start": "next start",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "next": "^16.0.0",
    "react": "^19.3.1",
    "react-dom": "^19.3.1"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "@types/node": "^22.0.0",
    "@types/react": "^19.3.4",
    "@types/react-dom": "^19.3.0",
    "typescript": "^5.9.3"
  }
}
```

`next.config.mjs`:

```js
const nextConfig = {
  output: "export",
  images: { unoptimized: true },
};

export default nextConfig;
```

---

## Astro

Astro with `output: "static"`; `astro build` writes `dist/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Astro App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.astro",
  "build": {
    "devUrl": "http://localhost:4321",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Astro App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "astro build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "astro preview",
    "typecheck": "astro check",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "astro": "^5.14.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3"
  }
}
```

`astro.config.mjs`:

```js
import { defineConfig } from "astro/config";

export default defineConfig({
  output: "static",
});
```

---

## Angular

Angular 20 with the application builder. Set `outputPath` to emit browser assets directly into `dist/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Angular App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.angular",
  "build": {
    "devUrl": "http://localhost:4200",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Angular App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "ng build --configuration production",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "typecheck": "ng build --configuration production",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@angular/common": "^20.0.0",
    "@angular/core": "^20.0.0",
    "@angular/forms": "^20.0.0",
    "@angular/platform-browser": "^20.0.0",
    "@angular/router": "^20.0.0",
    "@bloody-web/api": "^0.1.0",
    "rxjs": "^7.8.2",
    "tslib": "^2.8.1",
    "zone.js": "^0.15.0"
  },
  "devDependencies": {
    "@angular/build": "^20.0.0",
    "@angular/cli": "^20.0.0",
    "@angular/compiler-cli": "^20.0.0",
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3"
  }
}
```

`angular.json` browser output override:

```json
{
  "projects": {
    "app": {
      "architect": {
        "build": {
          "options": {
            "outputPath": { "base": "dist", "browser": "" }
          }
        }
      }
    }
  }
}
```

---

## Qwik

Qwik City with the static adapter; `vite build` emits `dist/`.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web Qwik App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.qwik",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web Qwik App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "typecheck": "tsc --noEmit",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "@builder.io/qwik": "^1.14.0",
    "@builder.io/qwik-city": "^1.14.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "typescript": "^5.9.3",
    "vite": "^7.1.0"
  }
}
```

`vite.config.ts`:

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

---

## HTMX

Bundle `htmx.org` and the SDK through Vite; Blood commands return HTML fragments or JSON, and htmx handles DOM swaps.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web HTMX App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.htmx",
  "build": {
    "devUrl": "http://localhost:5173",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web HTMX App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
    "build": "vite build",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "preview": "vite preview",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0",
    "htmx.org": "^2.0.7"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0",
    "vite": "^8.4.6"
  }
}
```

`src/htmx-bridge.ts`:

```ts
import htmx from "htmx.org";
import { invoke } from "@bloody-web/api";

htmx.config.includeIndicatorStyles = false;

export async function htmxCommand<T = unknown>(
  command: string,
  params: Record<string, unknown> = {},
): Promise<T> {
  return invoke<T>(command, params);
}
```

Keep htmx markup free of inline handlers and `hx-on` inline code so strict CSP stays intact; trigger commands from external module listeners and swap returned HTML fragments.

---

## WASM / Trunk

Trunk builds and serves the WASM frontend into `dist/`; the Trunk dev server on port `8080` is the only dev origin.

```json
{
  "$schema": "https://bloodyweb.dev/schema/bloody-web.json",
  "productName": "bloody-web WASM App",
  "version": "0.1.0",
  "identifier": "com.bloodyweb.template.trunk",
  "build": {
    "devUrl": "http://localhost:8080",
    "frontendDist": "dist",
    "beforeDevCommand": "npm run dev",
    "beforeBuildCommand": "npm run build"
  },
  "app": {
    "windows": [
      {
        "title": "bloody-web WASM App",
        "width": 1024,
        "height": 720,
        "minWidth": 480,
        "minHeight": 360,
        "resizable": true
      }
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
  "engines": { "node": ">=22.18.0" },
  "scripts": {
    "dev": "trunk serve --address 127.0.0.1 --port 8080 --dist dist",
    "dev:app": "bloody-web dev http://localhost:8080",
    "build": "trunk build --release --dist dist",
    "build:app": "bloody-web build app.main --assets dist --out build/app --opt z --lto thin",
    "bloody": "bloody-web"
  },
  "dependencies": {
    "@bloody-web/api": "^0.1.0"
  },
  "devDependencies": {
    "@bloody-web/cli": "^0.1.0"
  }
}
```

Use a Trunk `[[hooks]]` `copy-dir` stage or your JS bundler to place the built `@bloody-web/api` ES module beside the generated WASM glue in `dist/`, and import it from an external module script. Do not inline scripts into `index.html`; strict CSP only allows external module scripts and stylesheets.

```html
<script type="module" src="/bloody-api.js"></script>
<script type="module" src="/app.js"></script>
```

---

## Connector checklist

- `npm run typecheck` passes with strict TypeScript (`strict`, no implicit `any`).
- `npm run build` produces static files in the directory named by `build.frontendDist`.
- `npm run dev:app` starts the native shell against `build.devUrl` with a localhost-only origin.
- `npm run build:app` embeds the frontend into `build/app` with `--opt z --lto thin`.
- `bloody-web.json` validates against `schema/bloody-web.schema.json`.
- HTML has no inline script, inline style, or inline event handler.
- `invoke` calls use typed wrappers and handle `BloodyRpcError` codes (`PermissionDenied`, `InvalidParams`, `TransportUnavailable`).
- Browser preview still renders without native transport by checking `isNativeAvailable()` or handling the `TransportUnavailable` error.

For IPC envelope details and capability rules, see `docs/ARCHITECTURE.md`; for packaging the resulting binary, see `docs/PACKAGING.md` and the distribution guide.
