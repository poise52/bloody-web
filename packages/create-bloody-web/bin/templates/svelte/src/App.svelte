<script lang="ts">
  import { pingBackend, type PingReply } from "./bloody";

  let message = $state("hello");
  let pending = $state(false);
  let status = $state("Ready.");
  let reply = $state("No reply yet.");
  let replySource = $state("idle");

  async function handleSubmit(event: SubmitEvent): Promise<void> {
    event.preventDefault();
    if (pending) {
      return;
    }

    pending = true;
    status = "Pinging backend…";
    reply = "Waiting for the ping command…";
    replySource = "pending";

    try {
      const result: PingReply = await pingBackend(message.trim());
      status =
        result.source === "native"
          ? "Reply received from the Blood backend."
          : "Preview reply generated in the browser.";
      reply = result.summary;
      replySource = result.source;
    } catch (error) {
      status = "Ping failed.";
      reply = error instanceof Error ? error.message : "Unknown IPC error.";
      replySource = "error";
    } finally {
      pending = false;
    }
  }
</script>

<a class="skip-link" href="#main">Skip to content</a>
<header class="app-header">
  <h1>{{PRODUCT_NAME}}</h1>
  <p>Svelte + TypeScript + Vite talking to a Blood backend over IPC.</p>
</header>
<main id="main" class="app-main" tabindex="-1">
  <form class="ping-form" aria-busy={pending ? "true" : "false"} onsubmit={handleSubmit}>
    <div class="field">
      <label for="ping-message">Message</label>
      <input
        id="ping-message"
        name="message"
        type="text"
        bind:value={message}
        maxlength="200"
        autocomplete="off"
        aria-describedby="ping-hint"
      />
      <p id="ping-hint" class="hint">
        Sent as the <code>message</code> argument of the <code>ping</code> command.
      </p>
    </div>
    <button type="submit" disabled={pending}>
      {pending ? "Pinging…" : "Ping backend"}
    </button>
  </form>
  <p class="status" role="status" aria-live="polite" aria-atomic="true">{status}</p>
  <section aria-labelledby="reply-heading">
    <h2 id="reply-heading">Latest reply</h2>
    <p class="reply" data-source={replySource}>{reply}</p>
  </section>
</main>
<footer class="app-footer">
  <p>
    Runs natively inside <code>bloody-web</code>; falls back to browser preview when
    <code>__BLOODY_POST__</code> is unavailable.
  </p>
</footer>
