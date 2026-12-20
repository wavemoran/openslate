// The install flow. All I/O goes through the injected `deps` and `ui` objects, so every
// path can be driven by fakes in tests.
//
// ui: show(step, details), progress(done, total, label), log(line),
//   await confirmReplace()   resolves when the user agrees to replace what is on the board
// Steps: "firmware", "connect", "connecting", "replace", "writing", "finishing", "done", "error"
import { CHIP, FLASH_CAPACITY_ID, PARTITION_TABLE_OFFSET } from "./constants.js";
import { openLoader, prepareFlash, resetToApp, safeDisconnect } from "./device.js";
import { compareRegion, writeVerified } from "./flashio.js";
import { throwIfAborted } from "./transport.js";
import { expectedTable, fetchFirmware, planInstall } from "./images.js";

/**
 * Real dependencies for use in a browser.
 * @param {{requestPort: () => Promise<object>}} options supplied by the UI (called from a click)
 */
export function defaultDeps({ requestPort }) {
  return {
    fetchFirmware: () => fetchFirmware(globalThis.fetch.bind(globalThis)),
    requestPort, openLoader, prepareFlash, compareRegion, writeVerified, resetToApp, safeDisconnect,
  };
}

const why = (e) => (e && e.message ? e.message : String(e));

function assertRightBoard({ chipName, flashId }) {
  if (chipName !== CHIP) {
    throw new Error(`This is not the right board: it has an ${chipName ?? "unknown chip"}, ` +
      `and OpenSlate needs an ${CHIP}. Nothing was changed.`);
  }
  if (((flashId >>> 16) & 0xff) !== FLASH_CAPACITY_ID) {
    throw new Error(`This is not the right board: OpenSlate needs 16 MB of flash memory ` +
      `(flash ID 0x${flashId.toString(16)}). Nothing was changed.`);
  }
}

/**
 * Check the firmware, connect, write, verify and restart. Nothing is written to a
 * board without OpenSlate's layout before the user confirms. Never throws.
 * After any failure it is safe to run the whole install again (see planInstall).
 * @param {{ui: object, deps: object, signal?: AbortSignal}} options `signal` works until writing starts
 * @returns {Promise<{ok: true, updated: boolean} | {ok: false, error: Error, writeStarted: boolean}>}
 */
export async function runInstall({ ui, deps, signal }) {
  let conn = null;
  let connecting = false;
  let writeStarted = false;
  const onLog = (line) => ui.log(line);
  const restart = async () => {
    try { await deps.resetToApp(conn.transport); } catch (e) { onLog(`restart: ${why(e)}`); }
  };

  try {
    ui.show("firmware", {});
    const { version, parts } = await deps.fetchFirmware();
    ui.show("connect", { version });
    const port = await deps.requestPort();
    ui.show("connecting", {});
    connecting = true;
    conn = await deps.openLoader(port);
    const info = await deps.prepareFlash(conn.loader);
    connecting = false;
    assertRightBoard(info);

    const updated = await deps.compareRegion(
      conn.loader, PARTITION_TABLE_OFFSET, expectedTable(parts), { signal, onLog });
    if (!updated) {
      ui.show("replace", {});
      await ui.confirmReplace();
    }
    throwIfAborted(signal);

    const steps = planInstall({ parts, sameLayout: updated });
    const total = steps.reduce((n, s) => n + s.data.length, 0);
    let base = 0;
    ui.show("writing", { updated });
    writeStarted = true;
    for (const step of steps) {
      ui.progress(base, total, step.label);
      const before = base;
      await deps.writeVerified(conn.loader, step, {
        onLog, onProgress: (done) => ui.progress(before + done, total, step.label),
      });
      base += step.data.length;
    }

    ui.show("finishing", {});
    await restart(); // everything is written and checked, so trouble here is not a failure
    await deps.safeDisconnect(conn.transport);
    ui.show("done", { version, updated });
    return { ok: true, updated };
  } catch (error) {
    if (conn) {
      // Nothing was changed yet: let the board go back to what it was doing.
      if (!writeStarted) await restart();
      await deps.safeDisconnect(conn.transport);
    }
    ui.show("error", { message: why(error), aborted: error?.name === "AbortError", writeStarted, connecting });
    return { ok: false, error, writeStarted };
  }
}
