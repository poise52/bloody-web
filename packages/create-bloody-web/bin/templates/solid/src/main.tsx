import { render } from "solid-js/web";
import App from "./App";
import "./style.css";

const rootElement = document.getElementById("app");
if (!(rootElement instanceof HTMLElement)) {
  throw new Error("Missing required element #app.");
}

render(() => <App />, rootElement);
