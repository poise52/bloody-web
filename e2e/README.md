# bloody-web Playwright E2E Smoke Suite

Playwright smoke coverage for the Vanilla TypeScript, React, and Vue 3 Vite
starter templates. The suite checks strict-CSP-friendly HTML, semantic
landmarks and accessible controls, the mocked `window.__BLOODY_POST__`
JSON-RPC ping round-trip, and browser preview fallback when native IPC is
unavailable.

## Prerequisites

Run from the repository root and build the SDK once so templates resolve
`@bloody-web/api` from `sdk/dist`:

```sh
npm --prefix sdk install
npm --prefix sdk run build
npm --prefix templates/vanilla install
npm --prefix templates/react install
npm --prefix templates/vue install
```

## Run

```sh
cd e2e
npm install
npx playwright install chromium
npm test
```

## Coverage

- `index.html` in each template is inspected directly for external module
  scripts, no inline script bodies, no inline styles or `<style>` blocks, no
  inline event handlers, and no `javascript:` URLs.
- Stable role and label locators verify `banner`, `main`, `contentinfo`,
  `heading`, `link`, `textbox`, `button`, `status` live region
  (`aria-live="polite"`, `aria-atomic="true"`), and the labelled `Latest reply`
  region.
- A mocked `window.__BLOODY_POST__` bridge records the JSON-RPC envelope
  (`{ id, cmd: "ping", params: { message } }`), holds the request pending,
  checks the disabled button and pending status, then resolves the reply and
  verifies the native status and rendered payload.
- A fallback test removes `window.__BLOODY_POST__` and verifies the browser
  preview status and reply text.

Playwright starts one Vite dev server per template on `127.0.0.1` ports
`4310` (vanilla), `4311` (react), and `4312` (vue) so all three projects run in
parallel without conflicting with the templates' default port `5173`. Reports
and traces are written to `playwright-report/` and `test-results/`.
