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
```

## Notes

- `@bloody-web/api` is linked from the repository SDK via `file:../../sdk`.
- TypeScript is pinned to the 5.9 line because `vue-tsc` 3.x does not yet load
  the TypeScript 7 compiler package.
- When `window.__BLOODY_POST__` is absent, the UI returns a local preview reply
  instead of calling IPC.
- HTML uses external module scripts and stylesheet imports only, with no inline
  scripts, inline styles, or inline event handlers, so it is strict-CSP friendly.
