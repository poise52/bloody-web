# bloody-web Playwright E2E Smoke Suite

Playwright smoke coverage for all five Vite starter templates: Vanilla
TypeScript, React, Vue 3, Svelte 5, and SolidJS. The suite checks
strict-CSP-friendly HTML, semantic landmarks and accessible controls, the mocked
`window.__BLOODY_POST__` JSON-RPC ping round-trip, browser preview fallback when
native IPC is unavailable, and the `@bloody-web/api` v2 `Channel<T>` and
`WebviewWindow` event contracts.

## Prerequisites

Run from the repository root and build the SDK once so templates resolve
`@bloody-web/api` from `sdk/dist`:

```sh
npm --prefix sdk install
npm --prefix sdk run build
for template in vanilla react vue svelte solid; do
  npm --prefix "templates/${template}" install
done
```

## Run

```sh
cd e2e
npm install
npx playwright install chromium
npm test
```

## Coverage

- `index.html` in each of the five templates is inspected directly for external
  module scripts, no inline script bodies, no inline styles or `<style>` blocks,
  no inline event handlers, and no `javascript:` URLs.
- Stable role and label locators verify `banner`, `main`, `contentinfo`,
  `heading`, `link`, `textbox`, `button`, `status` live region
  (`aria-live="polite"`, `aria-atomic="true"`), the labelled `Latest reply`
  region, and `aria-busy` on the ping form while a request is pending.
- A mocked `window.__BLOODY_POST__` bridge records the JSON-RPC envelope
  (`{ id, cmd: "ping", params: { message } }`), holds the request pending,
  checks the disabled button, pending status, and busy form, then resolves the
  reply and verifies the native status and rendered payload.
- A fallback test removes `window.__BLOODY_POST__` and verifies the browser
  preview status and reply text.
- Browser contract tests load the SDK module through Vite and assert
  `Channel<T>` queueing, async handler serialization, close semantics, and ID
  validation, plus label-filtered `WebviewWindow` `onCloseRequested` and
  `onFileDrop` events, unsubscribe behavior, and label-scoped window JSON-RPC
  commands.

Playwright starts one Vite dev server per template on `127.0.0.1` ports
`4310` (vanilla), `4311` (react), `4312` (vue), `4313` (svelte), and `4314`
(solid) so all five projects run in parallel without conflicting with the
templates' default port `5173`. Reports and traces are written to
`playwright-report/` and `test-results/`.
