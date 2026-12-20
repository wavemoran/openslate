// Screens of the install page: DOM only, no protocol logic. createView() builds the `ui`
// object the flow calls; createPortBridge() connects the Connect button's click to the
// promise the flow awaits.

const REPO = "https://github.com/wavemoran/openslate";

/** Create an element. Props: class, on<event> handlers, true/false attributes. Kids: nodes or text. */
export function el(tag, props = {}, ...kids) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (key === "class") node.className = value;
    else if (key.startsWith("on")) node.addEventListener(key.slice(2), value);
    else if (value === true) node.setAttribute(key, "");
    else if (value !== false && value != null) node.setAttribute(key, value);
  }
  node.append(...kids.flat().filter((k) => k != null));
  return node;
}
const para = (...kids) => el("p", {}, ...kids);
const strong = (text) => el("strong", {}, text);
const button = (text, onclick, cls = "btn primary big") => el("button", { type: "button", class: cls, onclick }, text);
const actions = (...kids) => el("div", { class: "actions" }, ...kids);

export const helpLink = () => el("a", { href: `${REPO}/issues`, target: "_blank", rel: "noopener" }, "ask for help on GitHub");
export const manualLink = () => el("a", { href: `${REPO}#build-and-flash` }, "build and install it yourself");

function canceled() {
  const e = new Error("Canceled");
  e.name = "AbortError";
  return e;
}

/** A promise that a click settles, or cancel() rejects. */
function createGate() {
  let waiting = null;
  return {
    wait: () => new Promise((resolve, reject) => { waiting = { resolve, reject }; }),
    settle(how, value) { const w = waiting; waiting = null; w?.[how](value); },
    get open() { return !!waiting; },
  };
}

/**
 * Bridge between the Connect button and the flow's `requestPort` dependency. The browser
 * opens its picker only synchronously inside a click.
 */
export function createPortBridge(serial, filters) {
  const gate = createGate();
  let picking = false;
  return {
    requestPort: gate.wait,
    /** Call from the click handler. Resolves false if the picker was closed without a choice. */
    async pick() {
      if (!gate.open || picking) return true;
      picking = true;
      try {
        gate.settle("resolve", await serial.requestPort({ filters }));
      } catch (e) {
        if (e?.name === "NotFoundError") return false;
        gate.settle("reject", e);
      } finally { picking = false; }
      return true;
    },
    cancel() { gate.settle("reject", canceled()); },
  };
}

const STAGE = { firmware: 0, connect: 0, connecting: 0, replace: 1, writing: 1, finishing: 1, done: 2 };

/**
 * Build the view and the flow's `ui` object.
 * @param {{bridge: ReturnType<typeof createPortBridge>, onRetry: () => void}} options
 */
export function createView({ bridge, onRetry }) {
  const $ = (id) => document.getElementById(id);
  const replace = createGate();
  let bar = null;
  let lastTenth = -1;

  function log(line) { $("log").textContent += `${new Date().toTimeString().slice(0, 8)}  ${line}\n`; }

  function render(title, nodes, step) {
    $("intro").hidden = true;
    $("screen").hidden = false;
    $("steps").hidden = step === "message";
    const stage = STAGE[step];
    if (stage !== undefined) { // an error keeps the step it happened in
      $("steps").querySelectorAll("li").forEach((li, i) => {
        li.classList.toggle("done", i < stage);
        if (i === stage) li.setAttribute("aria-current", "step"); else li.removeAttribute("aria-current");
      });
    }
    const heading = el("h2", { tabindex: "-1" }, title);
    $("screen").replaceChildren(heading, ...nodes);
    $("status").textContent = title;
    heading.focus();
    window.scrollTo(0, 0);
  }

  function connect({ version }) {
    const msg = el("p", { class: "note", role: "status" });
    const go = button("Connect", async () => {
      go.disabled = true;
      const chosen = await bridge.pick();
      go.disabled = false;
      msg.textContent = chosen ? "" : "Nothing was chosen. Click Connect and pick the board from the list.";
    });
    render("Connect your board", [
      para("Plug the board into this computer with a USB-C cable. It turns on by itself."),
      para("Then click Connect and choose ", strong("USB JTAG/serial debug unit"), " from the list."),
      el("p", { class: "note" }, "Not in the list? Try another USB-C cable. Some cables only charge."),
      el("p", { class: "note" }, `OpenSlate ${version} is ready to install.`),
      actions(go, button("Cancel", bridge.cancel, "quiet")), msg,
    ], "connect");
  }

  function writing({ updated }) {
    const fill = el("div", { class: "fill" });
    const label = el("span", {});
    const pct = el("span", { class: "pct" }, "0%");
    const track = el("div", { class: "track", role: "progressbar", "aria-label": "Progress",
      "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": "0" }, fill);
    bar = { fill, label, pct, track };
    lastTenth = -1;
    render(updated ? "Updating OpenSlate" : "Installing OpenSlate", [
      el("p", { class: "alert" }, "Don't unplug the board."),
      para("This usually takes less than a minute. The board's screen may be dark or frozen meanwhile."),
      el("div", { class: "progress" }, track, el("p", { class: "progress-row" }, label, pct)),
    ], "writing");
  }

  function error({ message, aborted, writeStarted, connecting }) {
    const again = actions(button(aborted ? "Start again" : "Try again", onRetry));
    if (aborted) {
      render("Canceled", [para("Nothing on the board was changed."), again], "error");
      return;
    }
    const nodes = [para(message)];
    if (connecting) {
      nodes.push(el("ul", { class: "plain" },
        el("li", {}, "Close other programs or browser tabs that use the board."),
        el("li", {}, "Unplug the board and turn it off: if its screen is still on, hold PWR for 2 seconds. Then plug it back in and try again."),
        el("li", {}, "Try another USB-C cable or port.")));
    }
    if (writeStarted) {
      nodes.push(para("The install didn't finish, so the board may not start right now. ",
        strong("Trying again usually fixes it."), " If it doesn't, unplug the board, plug it back in and try once more."));
    }
    nodes.push(para("Still stuck? Copy the text under Details and ", helpLink(), "."), again);
    render("Something went wrong", nodes, "error");
  }

  const SCREENS = {
    firmware: () => render("Getting ready", [para("Downloading and checking OpenSlate.")], "firmware"),
    connect,
    connecting: () => render("Connecting", [para("Checking the board. This takes a few seconds.")], "connecting"),
    replace: () => render("Replace the software on this board?", [
      para("This looks like a new board, or one with other software on it."),
      para("Installing replaces its software and clears ", strong("any settings saved on it"), "."),
      para("Make sure this is the Waveshare ESP32-S3-Touch-LCD-3.5B and not another device."),
      actions(button("Install OpenSlate", () => replace.settle("resolve")),
        button("Cancel", () => replace.settle("reject", canceled()), "quiet")),
    ], "replace"),
    writing,
    finishing: () => render("Finishing up", [para("Restarting the board.")], "finishing"),
    done: ({ version, updated }) => render(updated ? "OpenSlate is up to date" : "OpenSlate is installed", [
      para(`Version ${version} is on the board, and it starts by itself.`,
        updated ? " Your saved game and settings were kept." : ""),
      para("If the screen stays dark, unplug the board, plug it back in and press PWR."),
      actions(el("a", { class: "btn primary big", href: "guide.html" }, "How to use it"),
        updated ? null : el("a", { class: "btn secondary", href: "build.html#assembly-title" }, "Put it together")),
    ], "done"),
    error,
  };

  const warn = (e) => { e.preventDefault(); e.returnValue = ""; };

  return {
    log,
    showMessage(title, nodes) { render(title, nodes, "message"); },
    show(step, details) {
      log(`step: ${step}${details.message ? ` (${details.message})` : ""}`);
      // Warn before the page is closed while writing.
      if (step === "writing" || step === "finishing") window.addEventListener("beforeunload", warn);
      else window.removeEventListener("beforeunload", warn);
      SCREENS[step](details);
    },
    progress(done, total, label) {
      const pct = Math.floor((done / total) * 100);
      bar.fill.style.width = `${pct}%`;
      bar.track.setAttribute("aria-valuenow", String(pct));
      bar.pct.textContent = `${pct}%`;
      bar.label.textContent = label;
      const tenth = Math.floor(pct / 10);
      if (tenth !== lastTenth) { // announce every 10% only
        lastTenth = tenth;
        $("status").textContent = `${label}: ${pct}%`;
        log(`${label}: ${pct}%`);
      }
    },
    confirmReplace: replace.wait,
  };
}

/** Wire the Copy button of the Details log. */
export function wireLog(logBox, copyButton) {
  copyButton.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(logBox.textContent);
      copyButton.textContent = "Copied";
    } catch (_) {
      getSelection().selectAllChildren(logBox); // fall back to selecting the text
      copyButton.textContent = "Selected. Copy it with your keyboard.";
    }
    setTimeout(() => { copyButton.textContent = "Copy"; }, 2500);
  });
}
