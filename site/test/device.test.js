import { test } from "node:test";
import assert from "node:assert/strict";
import { openLoader, prepareFlash, resetToApp, safeDisconnect } from "../js/device.js";

class FakeTransport { constructor(port) { this.port = port; } async disconnect() { this.closed = true; } }

test("openLoader connects, and closes the port on failure", async () => {
  let made;
  class Loader { constructor(o) { made = o; } async detectChip(mode) { assert.equal(mode, "default_reset"); } }
  const { transport } = await openLoader("port", { ESPLoader: Loader, Transport: FakeTransport });
  assert.equal(transport.port, "port");
  assert.ok(made.serialOptions.bufferSize > 255);
  class Bad extends Loader { async detectChip() { throw new Error("no answer"); } }
  await assert.rejects(openLoader("port", { ESPLoader: Bad, Transport: FakeTransport }), /no answer/);
  assert.ok(made.transport.closed);
});

test("prepareFlash starts the stub and reports chip and flash ID", async () => {
  const calls = [];
  const loader = {
    chip: { CHIP_NAME: "ESP32-S3" },
    runStub: async () => calls.push("stub"), flashSpiAttach: async () => calls.push("attach"),
    readFlashId: async () => 0x1840c8,
  };
  assert.deepEqual(await prepareFlash(loader), { flashId: 0x1840c8, chipName: "ESP32-S3" });
  assert.deepEqual(calls, ["stub", "attach"]);
});

test("resetToApp pulses RTS with DTR low", async () => {
  const calls = [];
  await resetToApp({ setDTR: async (v) => calls.push(["dtr", v]), setRTS: async (v) => calls.push(["rts", v]) },
    { sleep: async () => calls.push("wait") });
  assert.deepEqual(calls, [["dtr", false], ["rts", true], "wait", ["rts", false], "wait"]);
});

test("safeDisconnect never throws or hangs", async () => {
  await safeDisconnect({ disconnect: async () => { throw new Error("gone"); } });
  await safeDisconnect({ disconnect: () => new Promise(() => {}) }, 5);
});
