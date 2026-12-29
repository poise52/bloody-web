import { mount } from "svelte";
import App from "./App.svelte";
import "./style.css";

const rootElement = document.getElementById("app");
if (!(rootElement instanceof HTMLElement)) {
  throw new Error("Missing required element #app.");
}

mount(App, { target: rootElement });
