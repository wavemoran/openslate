// Browser support check for the install page.

const MOBILE_RE = /Android|iPhone|iPad|iPod/i;

/** Detect the environment from the global navigator (browser only). */
export function detectEnvironment() {
  const nav = globalThis.navigator ?? {};
  return {
    userAgent: nav.userAgent ?? "",
    mobile: nav.userAgentData?.mobile === true,
    platform: nav.platform ?? "",
    maxTouchPoints: nav.maxTouchPoints ?? 0,
    hasSerial: !!nav.serial,
  };
}

/**
 * Decide whether this browser can run the installer.
 * @param {{userAgent?: string, mobile?: boolean, platform?: string, maxTouchPoints?: number, hasSerial?: boolean}} [env]
 * @returns {{ok: boolean, reason: "ok"|"mobile"|"no-serial", message: string}}
 */
export function checkSupport(env = detectEnvironment()) {
  const { userAgent = "", mobile = false, platform = "", maxTouchPoints = 0, hasSerial = false } = env;
  // iPads call themselves Macs, but Macs have no touch screen.
  const iPad = /Mac/i.test(platform) && maxTouchPoints > 1;
  if (mobile || MOBILE_RE.test(userAgent) || iPad) {
    return { ok: false, reason: "mobile", message: "Phones and tablets can't install OpenSlate. Please use a computer." };
  }
  if (!hasSerial) {
    return {
      ok: false, reason: "no-serial",
      message: "This browser can't talk to USB devices. Please use Chrome, Edge or Firefox 159 or newer on a computer.",
    };
  }
  return { ok: true, reason: "ok", message: "" };
}
