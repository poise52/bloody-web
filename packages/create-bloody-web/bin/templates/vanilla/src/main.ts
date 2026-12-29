import { pingBackend } from "./bloody";
import "./style.css";

function requireElement<T extends Element>(id: string, type: new () => T): T {
  const element = document.getElementById(id);
  if (!(element instanceof type)) {
    throw new Error(`Missing required element #${id}.`);
  }
  return element;
}

const form = requireElement("ping-form", HTMLFormElement);
const messageInput = requireElement("ping-message", HTMLInputElement);
const submitButton = requireElement("ping-button", HTMLButtonElement);
const statusRegion = requireElement("ping-status", HTMLElement);
const replyRegion = requireElement("ping-reply", HTMLElement);

async function runPing(): Promise<void> {
  if (submitButton.disabled) {
    return;
  }

  const message = messageInput.value.trim();
  submitButton.disabled = true;
  form.setAttribute("aria-busy", "true");
  statusRegion.textContent = "Pinging backend…";
  replyRegion.textContent = "Waiting for the ping command…";
  replyRegion.dataset.source = "pending";

  try {
    const reply = await pingBackend(message);
    statusRegion.textContent =
      reply.source === "native"
        ? "Reply received from the Blood backend."
        : "Preview reply generated in the browser.";
    replyRegion.textContent = reply.summary;
    replyRegion.dataset.source = reply.source;
  } catch (error) {
    const detail = error instanceof Error ? error.message : "Unknown IPC error.";
    statusRegion.textContent = "Ping failed.";
    replyRegion.textContent = detail;
    replyRegion.dataset.source = "error";
  } finally {
    submitButton.disabled = false;
    form.removeAttribute("aria-busy");
  }
}

form.addEventListener("submit", (event) => {
  event.preventDefault();
  void runPing();
});
