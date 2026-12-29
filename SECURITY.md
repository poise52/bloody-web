# Security Policy

## Supported Versions

| Version | Blood Toolchain | Supported |
| --- | --- | --- |
| `0.1.x` (in development) | `0.0.26` | Yes |

## Reporting a Vulnerability

Please do **not** open a public issue for security vulnerabilities.

Report vulnerabilities privately via GitHub Security Advisories once the remote repository is published, or directly to the repository maintainers.

Include:

- Affected package (`web_core`, `web_host`, `web_plugins/*`, `cli`, or `sdk`) and commit hash
- OS, architecture, system WebView version (WebKit / WebKit2GTK / WebView2), and Blood toolchain version
- Minimal reproduction steps or crash/sanitizer log
- Impact assessment if known

## Security Boundaries & Scope

`bloody-web` enforces defense-in-depth between untrusted web content and native OS privileges:

- **Compile-time capabilities:** Blood handlers declare exact effects (`needs { ... }`) backed by package manifest `caps` and `Grant` entries.
- **IPC origin & capability checks:** Every webview command invocation validates origin, frame trust, and scoped ACL rules before executing native code.
- **Custom protocol isolation:** Bundled assets are served from a dedicated secure origin (`bloody://localhost` / `https://bloody.localhost`) with path traversal rejection and CSP headers.
- **FFI shim safety:** Native C23 / Objective-C ARC shims (`web_host/native/`) must validate pointer bounds, handle lifetimes, and UTF-8 / integer overflows before crossing into Blood.
- **TLS caveat:** Blood's built-in TLS stack is currently marked un-audited; production HTTPS flows in plugins should rely on OS TLS or audited native libraries until Blood TLS completes audit.
