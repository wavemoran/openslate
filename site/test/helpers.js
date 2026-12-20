import { createHash } from "node:crypto";

export const md5hex = (data) => createHash("md5").update(data).digest("hex");

function entry(type, subtype, offset, size, label) {
  const e = new Uint8Array(32);
  e.set([0xaa, 0x50, type, subtype]);
  const dv = new DataView(e.buffer);
  dv.setUint32(4, offset, true);
  dv.setUint32(8, size, true);
  e.set(new TextEncoder().encode(label), 12);
  return e;
}
/** The table in partitions.csv. */
export function slateTable() {
  const t = new Uint8Array(0xc00).fill(0xff);
  [entry(1, 2, 0x9000, 0x6000, "nvs"), entry(1, 1, 0xf000, 0x1000, "phy_init"),
    entry(0, 0, 0x10000, 0x400000, "factory"), entry(1, 2, 0x410000, 0x10000, "storage")]
    .forEach((e, i) => t.set(e, i * 32));
  return t;
}

/**
 * A fake ESPLoader over a 16 MB flash. `mangle` copies Chromium on macOS: a lone
 * 0xFF in an answer is lost, so the digest arrives short.
 */
export function fakeLoader({ mangle = false, failWriteAt = null, throwAll = false } = {}) {
  const flash = new Uint8Array(16 * 1024 * 1024).fill(0xff);
  const calls = { md5: 0, writes: [], drains: 0 };
  return {
    flash, calls,
    transport: { drainInput: async () => { calls.drains++; } },
    async flashMd5sum(address, size) {
      calls.md5++;
      if (throwAll) throw new Error("timeout");
      const hex = md5hex(flash.subarray(address, address + size));
      if (!mangle) return hex;
      const bytes = hex.match(/../g).filter((b) => b !== "ff");
      if (bytes.length !== 16 && calls.md5 % 2) throw new Error("short answer");
      return bytes.join("");
    },
    async writeFlash({ fileArray: [{ data, address }], reportProgress }) {
      calls.writes.push([address, data.length]);
      reportProgress(0, 1, 2);
      flash.set(data, address);
      if (address === failWriteAt) flash[address] ^= 1;
      reportProgress(0, 2, 2);
    },
  };
}
