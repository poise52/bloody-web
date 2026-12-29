import { render } from "solid-js/web";
import App from "./App";
import "./style.css";

const rootElement = document.getElementById("root");
if (!(rootElement instanceof HTMLElement)) {
  throw new Error("Missing required element #root.");
}

render(() => <App />, rootElement);
