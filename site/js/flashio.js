// Verified flash writing on top of an esptool-js ESPLoader running the stub.
import { md5, toHex } from "./md5.js";
import { COMPARE_MIN, MD5_ATTEMPTS } from "./constants.js";
import { throwIfAborted } from "./transport.js";

const hx = (n) => "0x" + (n >>> 0).toString(16);

// esptool-js pads images to a multiple of 4 bytes with 0xFF before writing.
function padTo4(data) {
  if (data.length % 4 === 0) return data;
  const out = new Uint8Array(data.length + (4 - (data.length % 4))).fill(0xff);
  out.set(data);
  return out;
}

/**
 * Whether flash holds exactly `data`, by comparing MD5 digests.
 *
 * Chrome and other Chromium browsers on macOS damage 0xFF bytes coming from the
 * board, so a digest that contains 0xFF can never arrive intact there, however
 * often it is asked for. When the expected digest contains one, or no answer was
 * readable, the region is split in two and each half is compared by itself (with
 * another digest). A false "no" would fail a good install or clear saved games,
 * so an unreadable answer throws instead of counting as a difference.
 *
 * @param {object} loader esptool-js ESPLoader (stub running)
 * @param {number} address
 * @param {Uint8Array} data length must be a multiple of 4
 * @param {{signal?: AbortSignal, onLog?: (msg: string) => void, attempts?: number}} [options]
 * @returns {Promise<boolean>}
 */
export async function compareRegion(loader, address, data, options = {}) {
  const { signal, onLog, attempts = MD5_ATTEMPTS } = options;
  const digest = md5(data);
  const expected = toHex(digest);
  let answered = false;
  let problem = "";
  for (let n = 0; n < attempts; n++) {
    throwIfAborted(signal);
    try {
      const got = String(await loader.flashMd5sum(address, data.length)).toLowerCase();
      if (got === expected) return true;
      answered = true;
      problem = `board ${got}, expected ${expected}`;
    } catch (e) {
      problem = e && e.message ? e.message : String(e);
    }
    onLog?.(`compare ${hx(address)}+${hx(data.length)} attempt ${n + 1}/${attempts}: ${problem}`);
    await loader.transport?.drainInput?.();
  }
  if (data.length > COMPARE_MIN && (!answered || digest.includes(0xff))) {
    const half = (data.length >>> 1) & ~3;
    return (await compareRegion(loader, address, data.subarray(0, half), options)) &&
      (await compareRegion(loader, address + half, data.subarray(half), options));
  }
  if (!answered) throw new Error(`Could not check the board's memory at ${hx(address)} (${problem})`);
  return false;
}

/**
 * Write one image, then check it against what is in flash.
 * @param {object} loader esptool-js ESPLoader (stub running)
 * @param {{address: number, data: Uint8Array}} image
 * @param {{onProgress?: (done: number) => void, onLog?: (msg: string) => void, signal?: AbortSignal}} [options]
 *   Progress counts uncompressed bytes.
 * @returns {Promise<void>}
 */
export async function writeVerified(loader, { address, data }, options = {}) {
  const { onProgress, signal } = options;
  throwIfAborted(signal);
  await loader.writeFlash({
    fileArray: [{ data, address }],
    flashMode: "keep",
    flashFreq: "keep",
    flashSize: "keep",
    compress: true,
    eraseAll: false,
    reportProgress: (_index, written, compressedTotal) => {
      onProgress?.(compressedTotal > 0 ? Math.floor(data.length * (written / compressedTotal)) : data.length);
    },
  });
  if (!(await compareRegion(loader, address, padTo4(data), options))) {
    throw new Error(`The check after writing failed at ${hx(address)}.`);
  }
  onProgress?.(data.length);
}
