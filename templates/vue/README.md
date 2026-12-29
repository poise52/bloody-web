# bloody-web Vue Template

Minimal Vite + Vue 3 + TypeScript starter wired to `@bloody-web/api`. It invokes
the `ping` command with `{ message }` and shows both native replies and browser
preview fallback status.

## Commands

```sh
npm install
npm run dev
npm run build
npm run preview
npm run typecheck
npm run bloody
```

## Notes

- `@bloody-web/api` and `@bloody-web/cli` are pinned to `^0.1.0`. When working
  inside this repository before publish, link the local SDK with
  `npm install ../../sdk` (or `npm pkg set dependencies.@bloody-web/api=file:../../sdk`).
- TypeScript is pinned to the 5.9 line because `vue-tsc` 3.x does not yet load
  the TypeScript 7 compiler package; the same 5.9 line works for Svelte and
  Solid templates.
- `bloody-web.json` describes the native window, `npm run dev` frontend server,
  and `dist` bundle for the `bloody-web` CLI.
- `npm run dev` serves the frontend with HMR on `127.0.0.1:5173`.
- When `window.__BLOODY_POST__` is absent, the UI returns a local preview reply
  instead of calling IPC.
- HTML uses external module scripts and stylesheet imports only, with no inline
  scripts, inline styles, or inline event handlers, so it is strict-CSP friendly.
