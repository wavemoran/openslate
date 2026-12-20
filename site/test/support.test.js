import { test } from "node:test";
import assert from "node:assert/strict";
import { checkSupport, detectEnvironment } from "../js/support.js";

test("browser support", () => {
  const cases = [
    [{ platform: "MacIntel", hasSerial: true }, "ok"],
    [{ platform: "Win32", maxTouchPoints: 10, hasSerial: true }, "ok"],
    [{ platform: "MacIntel" }, "no-serial"],
    [{ platform: "MacIntel", maxTouchPoints: 5, hasSerial: true }, "mobile"],
    [{ userAgent: "Mozilla/5.0 (iPhone; CPU iPhone OS 27_0)" }, "mobile"],
    [{ userAgent: "Mozilla/5.0 (Linux; Android 17)", hasSerial: true }, "mobile"],
    [{ mobile: true, hasSerial: true }, "mobile"],
  ];
  for (const [env, reason] of cases) {
    const r = checkSupport(env);
    assert.equal(r.reason, reason);
    assert.equal(r.ok, reason === "ok");
    assert.equal(r.message === "", r.ok);
  }
  assert.equal(typeof detectEnvironment().hasSerial, "boolean");
  assert.equal(checkSupport().ok, false);
});
