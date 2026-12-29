# IPC and Capabilities

`bloody-web` enforces a two-layer capability model: compile-time Blood capabilities and runtime WebView ACL. Both layers must pass before a command reaches native code.

## 1. Layer 1: Compile-Time Capabilities (`caps` / `Grant` / `needs`)

Every Blood package declares explicit `caps` and `test_caps` in `package.blood`. In Blood `0.0.26`, **omitting `caps` allows ALL capabilities**; leaving the arrays explicit is mandatory.

```blood
// Manifest for my_app with explicit capabilities and direct dependencies.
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

- `web_core` uses `caps: []`, `test_caps: []` and zero FFI.
- `allow_ffi: true` belongs only on direct dependencies that cross native FFI (`web_host`, `web_hybrid`).
- Handlers declare their exact effects with `needs { ... }`, for example a live filesystem layer uses `needs { std.sys.Fs }` and a live shell layer uses `needs { std.sys.Process }`.
- If a workspace pulls plugins transitively, merge capability grants in a single workspace-root `Grant` instead of placing grants on a direct dependency:

```blood
Grant {
    via: ["direct", "transitive"]
    caps: [.Fs, .Process]
    allow_ffi: true
}
```

A `service` contract plus `Live` layer runs in production; its pure-Blood `Stub` layer has no `needs` and is what headless tests execute. See [plugins.md](plugins.md) for the stub pattern.

## 2. Layer 2: Runtime WebView ACL

`web_core/security.blood` validates every IPC call before dispatch. Untrusted web frames cannot invoke arbitrary handlers.

### `OriginPolicy`

Exact origin allowlist. Built-in origins:

- `bloody://localhost` (macOS/Linux custom protocol)
- `https://bloody.localhost` (Windows virtual host)

Dev origins are enabled only by setting a non-zero dev port:

```blood
let policy = web_core.OriginPolicy.default()
policy = web_core.OriginPolicy.with_dev_port(policy, 5173)
assert policy.allows("bloody://localhost")
assert policy.allows("http://localhost:5173")
assert !policy.allows("https://evil.example")
```

`with_dev_port` accepts only `http://localhost:<port>` and `http://127.0.0.1:<port>` with canonical decimal digits and rejects leading zeros or out-of-range ports. `OriginPolicy.default()` accepts no HTTP origin.

### `CommandAcl`

Per-window command allowlist:

```blood
let acl = web_core.CommandAcl.new(window_id)
acl.set_main_frame_only(true)
assert acl.allow("ping")
assert acl.allows(window_id, "ping", true)
assert !acl.allows(window_id, "ping", false)
assert !acl.allows(window_id + 1, "ping", true)
```

- `CommandAcl.new(window_id)` starts with `main_frame_only: true` and an empty command list.
- `allow` returns `false` for invalid names or duplicates. `is_valid_command_name` accepts ASCII letters, digits, and `.`, `_`, `-`, `:`, `/`; command names have no length-0 allowance.
- `allows(a, window_id, command, is_main_frame)` requires a non-zero window ID matching the ACL, main-frame trust when enabled, and an allowlisted command.
- `authorize(a, policy, window_id, origin, command, is_main_frame)` combines origin and ACL checks.

### `PathScope`

Scoped path guard used by filesystem and `asset://` features:

```blood
let scope = web_core.PathScope.new("/data/**")?
assert scope.allows("/data/notes/today.md")
assert !scope.allows("/data/../secrets.txt")
assert web_core.path_matches_scope("/data/*.json", "/data/config.json")
```

`is_safe_scope_path` rejects relative paths, empty or `.`/`..` segments, NUL, backslash, and control bytes. `is_valid_scope_glob` permits `*` inside a segment and `**` as a whole segment, but rejects other `**` placements and traversal segments.

### Command Registration and Permissions

`CommandRegistry` separates public commands from permission-gated commands:

```blood
// Registers a public command requiring no grant string.
let registry = web_core.CommandRegistry.new()
let _ = registry.register_public("ping", .None, ping_handler)

// Registers a command gated by a named grant such as "fs.read".
let _ = registry.register("read_note", "fs.read", .Object, read_handler)
```

`CommandRegistry.dispatch(r, payload, grants)`:

1. Parses the JSON-RPC envelope.
2. Finds the command or returns `-32601` (`ERR_CODE_METHOD_NOT_FOUND`).
3. Requires the entry's permission string in `grants` or returns `-32001` (`ERR_CODE_PERMISSION_DENIED`).
4. Validates parameter shape against `ParamKind`: `None`, `Any`, `Object`, `Array`, `Text`, `Number`, `Boolean`, returning `-32602` (`ERR_CODE_INVALID_PARAMS`) on mismatch.
5. Converts handler results: `HandlerOutcome.Ok { body }`, `.InvalidParams { message }`, `.PermissionDenied { message }`.

## 3. JSON-RPC Control Lane (`std.json.Cursor`)

The control lane uses the `{ id, cmd, params }` envelope (`cmd`, not `method`) and emits JSON-RPC 2.0 responses. Payloads above `MAX_JSONRPC_PAYLOAD = 1_048_576` bytes, invalid JSON, missing `id`/`cmd`, or trailing documents fail with `-32600` (`ERR_CODE_INVALID_REQUEST`).

`parse_jsonrpc_request(payload: [u8])` streams the envelope with `std.json.Cursor`:

- `std.json.Cursor.new(payload)`
- `stream.next_doc()?`
- `root.get_field("id")?`, `.as_u64()?`
- `root.get_field("cmd")?`, `.as_str()?`
- `root.get_field("params")?`, `.kind()?`, `.raw()?`

It never builds an intermediate JSON DOM or uses cloning `std.json.Value.get`. Handle responses with `jsonrpc_success_body(id, result)` and `jsonrpc_error_body(id, code, message)`; `json_escape` escapes control bytes and quotes.

A minimal Blood handler:

```blood
priv fn ping_handler(call: web_core.IpcCall) -> web_core.HandlerOutcome {
    let _ = call
    web_core.HandlerOutcome.Ok { body: "\"pong\"" }
}
```

Frontend TypeScript:

```ts
import { invoke, invokeWithId, cancelCommand, isBloodyRpcError } from "@bloody-web/api";

const pong = await invoke<string>("ping", {});
const handle = invokeWithId<string>("ping", {}, { timeoutMs: 5_000 });
cancelCommand(handle.callId);
```

`bloody-web codegen <source.blood>` turns declarations such as `command ping(name: str, count: u32) -> str` into typed `invoke_ping` wrappers plus `.d.ts` interfaces. It recognizes `Channel<T>` (emitted as `Channel<T>` from `@bloody-web/api/core`) and `State<T>` (omitted from frontend arguments).

### Zero-Alloc Rule

Hot-path validation must carry `@budget(max_heap_allocs: 0)` on private test helpers:

```blood
@budget(max_heap_allocs: 0)
priv fn parse_header_zero_alloc() -> bool {
    let header = web_core.BinaryFrameHeader.new(0, 7, 4)
    header.is_valid()
}
```

## 4. Binary IPC Fast Path (16-Byte Header)

The binary lane sends raw bytes over `POST bloody://localhost/__bw_bin/<cmd>` (or the active origin) with `Content-Type: application/octet-stream`, avoiding JSON escaping and Base64.

Header layout (`@repr(C)`, little-endian, exactly 16 bytes):

| Offset | Size | Field | Notes |
| ---: | ---: | --- | --- |
| 0 | 4 | `magic: u32` | `BINARY_FRAME_MAGIC = 1178752834` (`0x42574249`) |
| 4 | 2 | `version: u16` | `BINARY_FRAME_VERSION = 1` |
| 6 | 2 | `flags: u16` | Caller-defined flags |
| 8 | 4 | `req_id: u32` | Request correlation ID |
| 12 | 4 | `payload_len: u32` | Max `BINARY_FRAME_MAX_PAYLOAD = 16777216` |

Blood API in `web_core/binary_ipc.blood`:

- `BinaryFrameHeader.new(flags, req_id, payload_len)`
- `BinaryFrameHeader.is_valid(h)`
- `BinaryFrameHeader.parse_header(bytes)` — validates only the header prefix
- `BinaryFrameHeader.decode(bytes)` — validates header and exact payload length
- `BinaryFrameHeader.validate(bytes)` — boolean wrapper
- `BinaryFrameHeader.to_fixed(h) -> [u8; 16]`, `write_to(h, out)`, `to_vec(h)`, `push_to(h, out)`
- `encode_binary_frame(flags, req_id, payload)`
- `BinaryFrameError` variants: `TruncatedHeader`, `BadMagic`, `UnsupportedVersion`, `PayloadTooLarge`, `PayloadMismatch`, `BufferTooSmall`

`parse_header` and the validators perform zero heap allocations; the measured header decode is `1.699 ns/op` with `0 allocs/op`.

Frontend TypeScript:

```ts
import { invokeBinary, encodeBinaryFrame, decodeBinaryFrame } from "@bloody-web/api";

const reply = await invokeBinary("blob.echo", new Uint8Array([1, 2, 3]), {
  signal: controller.signal,
  timeoutMs: 10_000,
});
```

## 5. Typed State (`State<T>`)

`web_core/state.blood` provides `StateRegistry`, `StateEntry`, `StateEdit`, and `WindowRegistry`:

- `StateRegistry.register(type_name, slot, initial)` keys state by type and slot. Names use `[A-Za-z0-9._:\-/]`, max 128 bytes; values max `MAX_STATE_VALUE_LEN = 65_536`.
- `borrow(type_name, slot)` clones the current value; `borrow_entry` returns a snapshot.
- `borrow_mut(type_name, slot)` returns a `StateEdit` carrying `version`; `commit(edit)` succeeds only when the stored version still matches, giving optimistic concurrency instead of lost updates. `update` overwrites and increments the version; `remove` deletes an entry.
- `WindowRegistry` maps window labels to non-zero window IDs and back (`register`, `get_by_label`, `label_for`, `all_labels`, `all_window_ids`, `unregister`, `unregister_label`).

In command declarations, `State<T>` is injected by the backend and omitted from the generated TypeScript arguments:

```blood
// Command declaration: AppState is server-injected, only "name" crosses IPC.
command whoami(state: State<AppState>, name: str) -> str
```

Generated TypeScript:

```ts
export interface whoamiArgs {
  name: string;
}
export declare function invoke_whoami(args: whoamiArgs): Promise<string>;
```

## 6. Stream Channels (`Channel<T>`)

`web_core/ipc_async.blood` defines ordered stream channels for multi-message commands. Backend type `StreamChannel` vs. frontend type `Channel<T>`.

- `StreamChannel.new(channel_id, max_pending)` requires non-zero channel ID and `1..=STREAM_MAX_PENDING_CAP` (`1024`) pending slots.
- `push_json_frame(text)` requires valid JSON within `MAX_JSONRPC_PAYLOAD` and pending capacity; `push_binary_frame(data)` requires non-empty bytes within `BINARY_FRAME_MAX_PAYLOAD`.
- `ChannelFrame` carries monotonic `seq`, `kind` (`Json` or `Binary`), `text`, and `data`.
- `close()` moves status `Open` to `Closed`; `fail_channel(reason)` moves to `Failed` with a reason up to `MAX_CHANNEL_FAILURE_LEN = 1024` bytes.
- `drain_frames()` removes and returns pending frames. `channel_frame_script` and `dispatch_script` render `window.__BLOODY_STREAM__` calls.

Frontend TypeScript:

```ts
import { Channel } from "@bloody-web/api/core";
import { invoke } from "@bloody-web/api";

const stream = new Channel<string>(1);
stream.onMessage((message) => console.log(message));
await invoke<boolean>("feed.start", { channel: stream });
stream.close();
```

When codegen sees `command feed(events: Channel<str>, count: u32) -> bool`, it emits `import { Channel } from "@bloody-web/api/core"` and maps `Channel<str>` to `Channel<string>`.

## 7. Cancellation (`AbortSignal`)

Backend `CancelRegistry` tracks per-call `CancelToken { call_id, state }` with states `Active`, `Cancelled`, and `Completed`:

```blood
let registry = web_core.CancelRegistry.new()
let _ = registry.register(call_id)
registry.cancel(call_id)
assert registry.is_cancelled(call_id)
registry.complete(call_id)
```

Frontend requests accept a standard `AbortSignal` and timeout:

```ts
const controller = new AbortController();
const promise = invoke<string>("slow.work", { input: "x" }, {
  signal: controller.signal,
  timeoutMs: 15_000,
});
controller.abort();
```

Abort surfaces `BloodyRpcErrorCode.RequestAborted` (`-32012`); timeout surfaces `RequestTimeout` (`-32011`); missing transport surfaces `TransportUnavailable` (`-32010`). Binary `invokeBinary` enforces the same signal and timeout behavior. `invokeWithId` returns `{ callId, promise }` for `cancelCommand(callId)`.

## 8. Isolation Pattern

`web_core/isolation.blood` implements an authenticated iframe envelope and hardened CSP:

```blood
let cfg = web_core.IsolationConfig.new(true, "0123456789abcdef", "isolation://localhost")
assert web_core.IsolationConfig.is_valid(cfg)
let wrapped = web_core.wrap_isolation_envelope(cfg, payload)?
let unwrapped = web_core.unwrap_isolation_envelope(cfg, wrapped)?
```

- Nonce must be 16–64 hex characters (`ISOLATION_NONCE_MIN_HEX`, `ISOLATION_NONCE_MAX_HEX`).
- `iframe_origin` must use `https://`, `http://`, `bloody://`, or `isolation://` with a non-empty host.
- Envelopes use the prefix `__BLOODY_ISOLATION__:<nonce>:<payload>`, compare nonces in constant time, and reject payloads above `ISOLATION_MAX_PAYLOAD = 1_048_576`.
- `build_isolation_csp(base_csp, iframe_origin)` removes any existing `frame-src` directive and appends `frame-src 'self' <iframe_origin>`.

## 9. `asset://` HTTP Range Protocol

`web_core/asset_protocol.blood` serves scoped local files with byte-range and ETag support. Use `AssetProtocolPolicy` backed by a `PathScope` glob:

```blood
let policy = web_core.AssetProtocolPolicy.new("/media/**")?
let response = web_core.serve_asset_bytes(policy, "asset://localhost/media/clip.mp4", "bytes=0-1023", "", file_bytes)
```

Behavior:

- `parse_byte_range` supports `bytes=N-M`, `bytes=N-`, and suffix `bytes=-N`; returns `Full`, `Invalid`, `Unsatisfiable`, or `Partial { start, end }`.
- Responses: `200` full body, `206` partial with `Content-Range`, `304` when `If-None-Match` matches the ETag, `400` invalid range/path, `403` out-of-scope path, `404` empty asset, `416` unsatisfiable range.
- Every response carries `Accept-Ranges: bytes`, `ETag`, content type from `mime_for_path`, and `DEFAULT_CSP`.
- URL decoding runs before scope checks; encoded traversal cannot escape the scope. Parsing is zero-allocation.
- Enable the protocol in `bloody-web.json` with `app.security.assetProtocol.enable = true` and `app.security.assetProtocol.scope`.

## Related Documentation

- [SECURITY.md](../SECURITY.md) — official security boundaries and vulnerability reporting.
- [configuration.md](configuration.md) — `app.security`, `allowedOrigins`, `assetProtocol`, and CSP fields.
- [ARCHITECTURE.md](ARCHITECTURE.md) — dual-lane IPC and defense-in-depth overview.
- [plugins.md](plugins.md) — services whose layers declare `needs` capabilities.
- [getting-started.md](getting-started.md) — scaffold and build commands.
