import { test } from "node:test";
import assert from "node:assert/strict";
import { compareRegion, writeVerified } from "../js/flashio.js";
import { fakeLoader, md5hex, slateTable } from "./helpers.js";

// Data whose digest contains 0xFF (or doesn't), found by trying seeds.
function dataWithDigest(size, wantFF) {
  for (let seed = 0; ; seed++) {
    const d = new Uint8Array(size);
    for (let i = 0; i < size; i++) d[i] = (i * 31 + seed * 17 + (i >> 8) + (seed >> 4) * (i & 7)) & 0xff;
    new DataView(d.buffer).setUint32(0, seed);
    if (md5hex(d).match(/../g).includes("ff") === wantFF) return d;
  }
}

test("compareRegion: equal and different regions", async () => {
  const l = fakeLoader();
  const d = dataWithDigest(4096, false);
  l.flash.set(d, 0x10000);
  assert.equal(await compareRegion(l, 0x10000, d), true);
  assert.equal(l.calls.md5, 1);
  l.flash[0x10000 + 2000] ^= 1;
  assert.equal(await compareRegion(l, 0x10000, d), false);
  assert.equal(l.calls.md5, 4, "three attempts, and no split for a clean digest");
});

test("compareRegion: digests with 0xFF are settled by splitting (Chromium on macOS)", async () => {
  for (const size of [128, 4096, 100004]) {
    const l = fakeLoader({ mangle: true });
    const d = dataWithDigest(size, true);
    l.flash.set(d, 0x20000);
    assert.equal(await compareRegion(l, 0x20000, d), true);
    assert.ok(l.calls.md5 > 1);
    for (const at of [0, size >> 1, size - 1]) {
      l.flash[0x20000 + at] ^= 1;
      assert.equal(await compareRegion(l, 0x20000, d), false, `difference at ${at}`);
      l.flash[0x20000 + at] ^= 1;
    }
  }
});

test("compareRegion: many sizes and contents never give a wrong answer when mangled", async () => {
  for (let i = 0; i < 300; i++) {
    const l = fakeLoader({ mangle: true });
    const d = new Uint8Array(256 + 4 * i);
    new DataView(d.buffer).setUint32(4, i * 2654435761 >>> 0);
    l.flash.set(d, 0);
    assert.equal(await compareRegion(l, 0, d), true);
    l.flash[i % d.length] ^= 0x10;
    assert.equal(await compareRegion(l, 0, d), false);
  }
});

test("compareRegion: the real partition table, mangled, over an erased and an equal region", async () => {
  const l = fakeLoader({ mangle: true });
  assert.equal(await compareRegion(l, 0x8000, slateTable()), false);
  l.flash.set(slateTable(), 0x8000);
  assert.equal(await compareRegion(l, 0x8000, slateTable()), true);
});

test("compareRegion: no readable answer throws instead of reporting a difference", async () => {
  const l = fakeLoader({ throwAll: true });
  const lines = [];
  await assert.rejects(compareRegion(l, 0x8000, slateTable(), { onLog: (m) => lines.push(m) }), /0x8000.*timeout/);
  assert.ok(lines.length >= 3 && l.calls.drains >= 3);
});

test("compareRegion and writeVerified stop when aborted", async () => {
  const signal = AbortSignal.abort();
  const l = fakeLoader();
  await assert.rejects(compareRegion(l, 0, new Uint8Array(4), { signal }), { name: "AbortError" });
  await assert.rejects(writeVerified(l, { address: 0, data: new Uint8Array(4) }, { signal }), { name: "AbortError" });
  assert.equal(l.calls.writes.length, 0);
});

test("writeVerified writes, reports progress and checks, padding odd sizes", async () => {
  const l = fakeLoader();
  const seen = [];
  await writeVerified(l, { address: 0x10000, data: new Uint8Array(10).fill(7) }, { onProgress: (n) => seen.push(n) });
  assert.deepEqual(l.calls.writes, [[0x10000, 10]]);
  assert.deepEqual(seen, [5, 10, 10]);
});

test("writeVerified fails when flash differs afterward", async () => {
  const l = fakeLoader({ failWriteAt: 0x10000 });
  await assert.rejects(writeVerified(l, { address: 0x10000, data: new Uint8Array(512).fill(7) }),
    /check after writing failed at 0x10000/);
});
