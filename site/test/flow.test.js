import { test } from "node:test";
import assert from "node:assert/strict";
import { defaultDeps, runInstall } from "../js/flow.js";
import { compareRegion, writeVerified } from "../js/flashio.js";
import { fakeLoader, slateTable } from "./helpers.js";

const FIRMWARE = {
  version: "0.1.0",
  parts: [
    { offset: 0, data: new Uint8Array([0xe9, 1, 2, 3]) },
    { offset: 0x8000, data: slateTable() },
    { offset: 0x10000, data: new Uint8Array([0xe9, 4, 5, 6]) },
  ],
};

// The real compare and write code over a fake board; everything else is recorded.
function world({ loader = fakeLoader(), installed = false, info = {}, ...over } = {}) {
  if (installed) loader.flash.set(slateTable(), 0x8000);
  const log = [];
  const shown = {};
  const ui = {
    show: (s, d) => { log.push(s); shown[s] = d; },
    progress: (done, total) => { assert.ok(done <= total); ui.last = [done, total]; },
    log: () => {},
    confirmReplace: async () => { log.push("confirmed"); },
    ...over.ui,
  };
  const deps = {
    fetchFirmware: async () => FIRMWARE,
    requestPort: async () => ({}),
    openLoader: async () => ({ loader, transport: {} }),
    prepareFlash: async () => ({ chipName: "ESP32-S3", flashId: 0x1840c8, ...info }),
    compareRegion, writeVerified,
    resetToApp: async () => { log.push("reset"); },
    safeDisconnect: async () => { log.push("closed"); },
    ...over.deps,
  };
  return { ui, deps, log, shown, loader };
}

test("update: keeps saves and asks nothing", async () => {
  const w = world({ installed: true });
  w.loader.flash.fill(0x42, 0x410000, 0x420000);
  assert.deepEqual(await runInstall(w), { ok: true, updated: true });
  assert.deepEqual(w.log, ["firmware", "connect", "connecting", "writing", "finishing", "reset", "closed", "done"]);
  assert.ok(w.loader.flash.subarray(0x410000, 0x420000).every((b) => b === 0x42));
  assert.deepEqual(w.shown.done, { version: "0.1.0", updated: true });
  assert.equal(w.ui.last[0], w.ui.last[1]);
});

test("update on a browser that mangles 0xFF still keeps saves", async () => {
  const w = world({ loader: fakeLoader({ mangle: true }), installed: true });
  w.loader.flash.fill(0x42, 0x410000, 0x420000);
  assert.deepEqual(await runInstall(w), { ok: true, updated: true });
  assert.equal(w.loader.flash[0x410000], 0x42);
});

test("fresh install: confirms first, then clears old data", async () => {
  const w = world();
  w.loader.flash.fill(0x42, 0x9000, 0x420000);
  const confirm = w.ui.confirmReplace;
  w.ui.confirmReplace = async () => { assert.equal(w.loader.calls.writes.length, 0); await confirm(); };
  assert.deepEqual(await runInstall(w), { ok: true, updated: false });
  assert.deepEqual(w.log.slice(2, 6), ["connecting", "replace", "confirmed", "writing"]);
  assert.ok(w.loader.flash.subarray(0x410000, 0x420000).every((b) => b === 0xff));
});

test("wrong chip or flash size: nothing is written", async () => {
  for (const [info, pattern] of [[{ chipName: "ESP32-C3" }, /ESP32-C3.*Nothing was changed/],
    [{ chipName: undefined }, /unknown chip/], [{ flashId: 0x1640c8 }, /16 MB.*Nothing was changed/]]) {
    const w = world({ info });
    const r = await runInstall(w);
    assert.match(r.error.message, pattern);
    assert.equal(w.loader.calls.writes.length, 0);
    assert.deepEqual(w.log.slice(-3), ["reset", "closed", "error"]);
  }
});

test("declining or canceling before writing changes nothing", async () => {
  const abort = Object.assign(new Error("Canceled"), { name: "AbortError" });
  const w = world({ ui: { confirmReplace: async () => { throw abort; } } });
  const r = await runInstall(w);
  assert.ok(!r.ok && !r.writeStarted && w.shown.error.aborted);
  assert.equal(w.loader.calls.writes.length, 0);

  const c = new AbortController();
  const w2 = world({ ui: { confirmReplace: async () => c.abort() } });
  assert.equal((await runInstall({ ...w2, signal: c.signal })).error.name, "AbortError");
  assert.equal(w2.loader.calls.writes.length, 0);
});

test("an unreadable board is an error, not a fresh install", async () => {
  const w = world({ loader: fakeLoader({ throwAll: true }) });
  assert.equal((await runInstall(w)).ok, false);
  assert.ok(!w.log.includes("replace"));
  assert.equal(w.loader.calls.writes.length, 0);
});

test("failure to connect is marked so the page can give tips", async () => {
  const w = world({ deps: { openLoader: async () => { throw "no answer"; } } });
  await runInstall(w);
  assert.deepEqual(w.shown.error, { message: "no answer", aborted: false, writeStarted: false, connecting: true });
  assert.ok(!w.log.includes("closed"));
});

test("firmware that can't be loaded stops before the board is touched", async () => {
  const w = world({ deps: { fetchFirmware: async () => { throw new Error("HTTP 404"); } } });
  await runInstall(w);
  assert.deepEqual(w.log, ["firmware", "error"]);
  assert.equal(w.shown.error.connecting, false);
});

test("a failed write closes without a restart, and a second run completes", async () => {
  for (const failWriteAt of [0x410000, 0, 0x8000, 0x10000]) {
    const loader = fakeLoader({ failWriteAt });
    loader.flash.fill(0x42, 0x410000, 0x420000);
    const w = world({ loader });
    const r = await runInstall(w);
    assert.ok(!r.ok && r.writeStarted && w.shown.error.writeStarted);
    assert.deepEqual(w.log.slice(-2), ["closed", "error"]);
    const good = fakeLoader();
    good.flash.set(loader.flash);
    const again = world({ loader: good });
    assert.equal((await runInstall(again)).ok, true);
    assert.ok(good.flash.subarray(0x410000, 0x420000).every((b) => b === 0xff), "no leftover data");
    assert.deepEqual(good.flash.subarray(0x8000, 0x8c00), slateTable());
  }
});

test("trouble restarting after a good write is still a success", async () => {
  const w = world({ installed: true, deps: { resetToApp: async () => { throw new Error("port closed"); } } });
  assert.equal((await runInstall(w)).ok, true);
});

test("defaultDeps has everything the flow needs", () => {
  const deps = defaultDeps({ requestPort: async () => {} });
  for (const k of Object.keys(world().deps)) assert.equal(typeof deps[k], "function", k);
});
