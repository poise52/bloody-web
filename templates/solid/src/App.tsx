import { createMemo, createSignal, type Component } from "solid-js";
import { pingBackend, type PingReply } from "./bloody";

type PingState =
  | { readonly phase: "idle" }
  | { readonly phase: "pending" }
  | { readonly phase: "success"; readonly reply: PingReply }
  | { readonly phase: "error"; readonly message: string };

function statusText(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "Ready.";
    case "pending":
      return "Pinging backend…";
    case "success":
      return state.reply.source === "native"
        ? "Reply received from the Blood backend."
        : "Preview reply generated in the browser.";
    case "error":
      return "Ping failed.";
  }
}

function replyText(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "No reply yet.";
    case "pending":
      return "Waiting for the ping command…";
    case "success":
      return state.reply.summary;
    case "error":
      return state.message;
  }
}

function replySource(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "idle";
    case "pending":
      return "pending";
    case "success":
      return state.reply.source;
    case "error":
      return "error";
  }
}

const App: Component = () => {
  const [message, setMessage] = createSignal("hello");
  const [state, setState] = createSignal<PingState>({ phase: "idle" });
  const pending = createMemo(() => state().phase === "pending");
  const statusLabel = createMemo(() => statusText(state()));
  const replyLabel = createMemo(() => replyText(state()));
  const replySourceLabel = createMemo(() => replySource(state()));

  async function handleSubmit(): Promise<void> {
    if (pending()) {
      return;
    }

    const trimmed = message().trim();
    setState({ phase: "pending" });
    try {
      const reply = await pingBackend(trimmed);
      setState({ phase: "success", reply });
    } catch (error) {
      const detail = error instanceof Error ? error.message : "Unknown IPC error.";
      setState({ phase: "error", message: detail });
    }
  }

  return (
    <>
      <a class="skip-link" href="#main">
        Skip to content
      </a>
      <header class="app-header">
        <h1>bloody-web starter</h1>
        <p>Solid + TypeScript + Vite talking to a Blood backend over IPC.</p>
      </header>
      <main id="main" class="app-main" tabindex="-1">
        <form
          class="ping-form"
          aria-busy={pending() ? "true" : "false"}
          onSubmit={(event) => {
            event.preventDefault();
            void handleSubmit();
          }}
        >
          <div class="field">
            <label for="ping-message">Message</label>
            <input
              id="ping-message"
              name="message"
              type="text"
              value={message()}
              maxlength={200}
              autocomplete="off"
              aria-describedby="ping-hint"
              onInput={(event) => setMessage(event.currentTarget.value)}
            />
            <p id="ping-hint" class="hint">
              Sent as the <code>message</code> argument of the <code>ping</code> command.
            </p>
          </div>
          <button type="submit" disabled={pending()}>
            {pending() ? "Pinging…" : "Ping backend"}
          </button>
        </form>
        <p class="status" role="status" aria-live="polite" aria-atomic="true">
          {statusLabel()}
        </p>
        <section aria-labelledby="reply-heading">
          <h2 id="reply-heading">Latest reply</h2>
          <p class="reply" data-source={replySourceLabel()}>
            {replyLabel()}
          </p>
        </section>
      </main>
      <footer class="app-footer">
        <p>
          Runs natively inside <code>bloody-web</code>; falls back to browser preview when{" "}
          <code>__BLOODY_POST__</code> is unavailable.
        </p>
      </footer>
    </>
  );
};

export default App;
