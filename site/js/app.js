// Page wiring for install.html. Checks browser support first, then loads the flow
// (and esptool-js with it) only for supported browsers.
import { checkSupport } from "./support.js";
import { USB_FILTERS } from "./constants.js";
import { createPortBridge, createView, el, manualLink, wireLog } from "./ui.js";

const $ = (id) => document.getElementById(id);
const bridge = createPortBridge(navigator.serial, USB_FILTERS);
const view = createView({ bridge, onRetry: () => run() });
let flow = null;
wireLog($("log"), $("copy"));

function run() { return flow.runInstall({ ui: view, deps: flow.defaultDeps({ requestPort: bridge.requestPort }) }); }

async function main() {
  view.log(navigator.userAgent);
  const support = checkSupport();
  const manual = () => el("p", {}, "You can also ", manualLink(), ".");
  if (!support.ok) {
    view.log(`unsupported: ${support.reason}`);
    view.showMessage("This browser can't install OpenSlate", [el("p", {}, support.message), manual()]);
    return;
  }
  try {
    flow = await import("./flow.js");
  } catch (e) {
    view.showMessage("The installer didn't load", [el("p", {}, `Please reload the page. (${e.message})`), manual()]);
    return;
  }
  $("intro").hidden = false;
  $("steps").hidden = false;
  $("start").addEventListener("click", run);
}
main();
