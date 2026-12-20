import { test } from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { dataPartitions, expectedTable, fetchFirmware, parseFirmwareManifest, planInstall } from "../js/images.js";
import { slateTable } from "./helpers.js";

const parts = [
  { offset: 0, path: "bootloader.bin", data: new Uint8Array([0xe9, 1]) },
  { offset: 0x8000, path: "partition-table.bin", data: slateTable() },
  { offset: 0x10000, path: "openslate.bin", data: new Uint8Array([0xe9, 2]) },
];

test("dataPartitions lists nvs, phy_init and storage", () => {
  assert.deepEqual(dataPartitions(slateTable()).map((p) => [p.label, p.offset, p.size]),
    [["nvs", 0x9000, 0x6000], ["phy_init", 0xf000, 0x1000], ["storage", 0x410000, 0x10000]]);
  assert.deepEqual(dataPartitions(new Uint8Array(64).fill(0xff)), []);
});

test("planInstall: an update writes only the firmware and never touches saves", () => {
  const steps = planInstall({ parts, sameLayout: true });
  assert.deepEqual(steps.map((s) => s.address), [0, 0x8000, 0x10000]);
});

test("planInstall: a fresh install clears every data partition before the table", () => {
  const steps = planInstall({ parts, sameLayout: false });
  assert.deepEqual(steps.map((s) => s.address), [0x9000, 0xf000, 0x410000, 0, 0x8000, 0x10000]);
  assert.ok(steps[2].data.length === 0x10000 && steps[2].data.every((b) => b === 0xff));
});

test("planInstall and expectedTable refuse bad tables", () => {
  assert.throws(() => planInstall({ parts: [parts[0]], sameLayout: false }), /no partition table/);
  const t = slateTable();
  new DataView(t.buffer).setUint32(3 * 32 + 4, 0xfff000, true);
  assert.throws(() => planInstall({ parts: [{ offset: 0x8000, data: t }], sameLayout: false }), /storage does not fit/);
  const short = expectedTable([{ offset: 0x8000, data: slateTable().subarray(0, 128) }]);
  assert.deepEqual(short, slateTable());
});

const sha = (b) => createHash("sha256").update(b).digest("hex");
const manifest = () => ({
  version: "0.1.0", chip: "ESP32-S3",
  parts: parts.map((p) => ({ offset: p.offset, path: p.path, size: p.data.length, sha256: sha(p.data) })),
});

test("parseFirmwareManifest accepts a good manifest and sorts the parts", () => {
  const m = manifest();
  m.parts.reverse();
  assert.deepEqual(parseFirmwareManifest(m).parts.map((p) => p.offset), [0, 0x8000, 0x10000]);
});

test("parseFirmwareManifest refuses bad ones", () => {
  const bad = (change, pattern) => {
    const m = manifest();
    change(m);
    assert.throws(() => parseFirmwareManifest(m), pattern);
  };
  for (const v of [null, [], "x"]) assert.throws(() => parseFirmwareManifest(v), /not an object/);
  bad((m) => { m.version = ""; }, /version/);
  bad((m) => { m.chip = "ESP32-C3"; }, /unsupported chip/);
  bad((m) => { m.parts = []; }, /no parts/);
  bad((m) => { m.parts[0] = null; }, /not an object/);
  bad((m) => { m.parts[0].offset = 3; }, /bad offset/);
  bad((m) => { m.parts[0].path = "../x"; }, /bad path/);
  bad((m) => { m.parts[0].path = "a..b"; }, /bad path/);
  bad((m) => { m.parts[0].size = 0; }, /bad size/);
  bad((m) => { m.parts[2].size = 16 * 1024 * 1024; }, /does not fit/);
  bad((m) => { m.parts[0].sha256 = "x"; }, /bad sha256/);
  bad((m) => { m.parts[0].size = 0x9000; }, /overlap/);
  bad((m) => { m.parts.splice(1, 1); }, /no partition table/);
});

function server(m, files = Object.fromEntries(parts.map((p) => [p.path, p.data]))) {
  return async (url) => {
    const name = url.replace("firmware/", "");
    if (name === "manifest.json") return { ok: true, json: async () => m };
    if (!files[name]) return { ok: false, status: 404 };
    return { ok: true, arrayBuffer: async () => files[name].slice().buffer };
  };
}

test("fetchFirmware checks every file", async () => {
  const fw = await fetchFirmware(server(manifest()));
  assert.equal(fw.version, "0.1.0");
  assert.deepEqual(fw.parts.map((p) => p.offset), [0, 0x8000, 0x10000]);
  await assert.rejects(fetchFirmware(server(manifest(), {})), /HTTP 404/);
  const files = Object.fromEntries(parts.map((p) => [p.path, p.data]));
  await assert.rejects(fetchFirmware(server(manifest(), { ...files, "openslate.bin": new Uint8Array(3) })), /wrong size/);
  await assert.rejects(fetchFirmware(server(manifest(), { ...files, "openslate.bin": new Uint8Array(2) })), /checksum/);
});
