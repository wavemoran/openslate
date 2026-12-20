// Pure helpers for flash images: partition tables, install planning and the firmware manifest.
import {
  CHIP, FLASH_SIZE, PARTITION_ENTRY_SIZE, PARTITION_MAGIC, PARTITION_TABLE_COMPARE_LEN,
  PARTITION_TABLE_OFFSET, PARTITION_TYPE_DATA,
} from "./constants.js";
import { sha256Hex } from "./hash.js";

/**
 * Data partitions (type 1) of a partition table image, stopping at the first
 * entry without the 0xAA50 magic.
 * @param {Uint8Array} table
 * @returns {{offset: number, size: number, label: string}[]}
 */
export function dataPartitions(table) {
  const found = [];
  const dv = new DataView(table.buffer, table.byteOffset, table.byteLength);
  for (let i = 0; i + PARTITION_ENTRY_SIZE <= table.length; i += PARTITION_ENTRY_SIZE) {
    if (table[i] !== PARTITION_MAGIC[0] || table[i + 1] !== PARTITION_MAGIC[1]) break;
    if (table[i + 2] !== PARTITION_TYPE_DATA) continue;
    let label = "";
    for (let j = i + 12; j < i + 28 && table[j] !== 0; j++) label += String.fromCharCode(table[j]);
    found.push({ offset: dv.getUint32(i + 4, true), size: dv.getUint32(i + 8, true), label });
  }
  return found;
}

const tablePart = (parts) => {
  const table = parts.find((p) => p.offset === PARTITION_TABLE_OFFSET);
  if (!table) throw new Error("The firmware has no partition table at 0x8000.");
  return table;
};

/** The bytes flash holds at 0x8000 when this firmware's partition table is installed. */
export function expectedTable(parts) {
  const wanted = new Uint8Array(PARTITION_TABLE_COMPARE_LEN).fill(0xff);
  wanted.set(tablePart(parts).data.subarray(0, PARTITION_TABLE_COMPARE_LEN));
  return wanted;
}

/**
 * Work out what to write. With the same partition table already on the board
 * (an update), only the firmware is written, so saved games and settings stay.
 * Otherwise every data partition is cleared first: it holds another program's
 * data. Clearing comes before the new table, so an interrupted install that is
 * started again can't mistake old data for saves.
 * @param {{parts: {offset: number, data: Uint8Array, path?: string}[], sameLayout: boolean}} input
 * @returns {{label: string, address: number, data: Uint8Array}[]}
 */
export function planInstall({ parts, sameLayout }) {
  const steps = [];
  if (!sameLayout) {
    for (const p of dataPartitions(tablePart(parts).data)) {
      if (p.offset + p.size > FLASH_SIZE) throw new Error(`Partition ${p.label} does not fit in flash.`);
      steps.push({ label: "Clearing old data", address: p.offset, data: new Uint8Array(p.size).fill(0xff) });
    }
  }
  for (const p of parts) steps.push({ label: "Writing OpenSlate", address: p.offset, data: p.data });
  return steps;
}

/**
 * Validate a firmware manifest object and return a normalized copy.
 * @param {unknown} json
 * @returns {{version: string, chip: string, parts: {offset: number, path: string, size: number, sha256: string}[]}}
 */
export function parseFirmwareManifest(json) {
  const fail = (msg) => { throw new Error(`Invalid firmware manifest: ${msg}`); };
  if (!json || typeof json !== "object" || Array.isArray(json)) fail("not an object");
  const { version, chip, parts } = json;
  if (typeof version !== "string" || !version) fail("missing version");
  if (chip !== CHIP) fail(`unsupported chip ${JSON.stringify(chip)}`);
  if (!Array.isArray(parts) || parts.length === 0) fail("no parts");
  const out = parts.map((p, i) => {
    if (!p || typeof p !== "object") fail(`part ${i} is not an object`);
    const { offset, path, size, sha256 } = p;
    if (!Number.isInteger(offset) || offset < 0 || offset % 4 !== 0) fail(`part ${i} has a bad offset`);
    if (typeof path !== "string" || !/^[A-Za-z0-9][A-Za-z0-9._-]*$/.test(path) || path.includes("..")) {
      fail(`part ${i} has a bad path`);
    }
    if (!Number.isInteger(size) || size <= 0) fail(`part ${i} has a bad size`);
    if (offset + size > FLASH_SIZE) fail(`part ${i} does not fit in flash`);
    if (typeof sha256 !== "string" || !/^[0-9a-f]{64}$/i.test(sha256)) fail(`part ${i} has a bad sha256`);
    return { offset, path, size, sha256: sha256.toLowerCase() };
  }).sort((a, b) => a.offset - b.offset);
  for (let i = 1; i < out.length; i++) {
    if (out[i - 1].offset + out[i - 1].size > out[i].offset) fail("parts overlap");
  }
  if (!out.some((p) => p.offset === PARTITION_TABLE_OFFSET)) fail("no partition table at 0x8000");
  return { version, chip, parts: out };
}

/**
 * Fetch the manifest and every part from the same origin and verify size and SHA-256.
 * @param {(url: string) => Promise<Response>} fetchFn
 * @param {string} [baseUrl] directory holding manifest.json, with trailing slash
 * @returns {Promise<{version: string, parts: {offset: number, path: string, data: Uint8Array}[]}>}
 */
export async function fetchFirmware(fetchFn, baseUrl = "firmware/") {
  const get = async (name) => {
    const res = await fetchFn(baseUrl + name);
    if (!res.ok) throw new Error(`Could not download ${name} (HTTP ${res.status}).`);
    return res;
  };
  const manifest = parseFirmwareManifest(await (await get("manifest.json")).json());
  const parts = await Promise.all(manifest.parts.map(async (p) => {
    const data = new Uint8Array(await (await get(p.path)).arrayBuffer());
    if (data.length !== p.size) {
      throw new Error(`${p.path} has the wrong size (${data.length}, expected ${p.size}).`);
    }
    if ((await sha256Hex(data)) !== p.sha256) throw new Error(`${p.path} failed its checksum.`);
    return { offset: p.offset, path: p.path, data };
  }));
  return { version: manifest.version, parts };
}
