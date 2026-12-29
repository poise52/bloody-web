import { createApp } from "vue";
import App from "./App.vue";
import "./style.css";

const rootElement = document.getElementById("app");
if (!(rootElement instanceof HTMLElement)) {
  throw new Error("Missing required element #app.");
}

createApp(App).mount(rootElement);
