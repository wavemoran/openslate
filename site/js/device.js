// Talking to the board: connecting, flash preparation, reset.
import { ESPLoader } from "../vendor/esptool-js/bundle.js";
import { RobustTransport, sleep, withTimeout } from "./transport.js";
import { BAUD_RATE, DISCONNECT_TIMEOUT_MS, RESET_PULSE_MS, SERIAL_BUFFER_SIZE } from "./constants.js";

/**
 * Open a serial port, reset the chip into the ROM loader and identify it.
 * On failure the port is closed again and the error is rethrown.
 * @param {object} port a Web Serial port
 * @param {{ESPLoader?: Function, Transport?: Function}} [deps] injectable for tests
 * @returns {Promise<{loader: object, transport: object}>}
 */
export async function openLoader(port, deps = {}) {
  const Loader = deps.ESPLoader ?? ESPLoader;
  const TransportClass = deps.Transport ?? RobustTransport;
  const transport = new TransportClass(port, false);
  const loader = new Loader({
    transport,
    baudrate: BAUD_RATE,
    romBaudrate: BAUD_RATE,
    serialOptions: { bufferSize: SERIAL_BUFFER_SIZE },
  });
  try {
    await loader.detectChip("default_reset");
  } catch (e) {
    await safeDisconnect(transport);
    throw e;
  }
  return { loader, transport };
}

/**
 * Upload the flasher stub, attach the flash and identify it. `chipName` is read
 * before the stub starts, so the caller can refuse a wrong chip.
 * @param {object} loader
 * @returns {Promise<{flashId: number, chipName: string}>}
 */
export async function prepareFlash(loader) {
  const chipName = loader.chip?.CHIP_NAME;
  await loader.runStub();
  await loader.flashSpiAttach(0);
  return { flashId: (await loader.readFlashId()) >>> 0, chipName };
}

/**
 * Reset the chip so it boots the installed app. esptool-js after("hard_reset")
 * never raises RTS, so pulse it ourselves.
 * @param {object} transport
 * @param {{sleep?: (ms: number) => Promise<void>}} [options]
 */
export async function resetToApp(transport, options = {}) {
  const sleepFn = options.sleep ?? sleep;
  await transport.setDTR(false);
  await transport.setRTS(true);
  await sleepFn(RESET_PULSE_MS);
  await transport.setRTS(false);
  await sleepFn(RESET_PULSE_MS);
}

/**
 * Close the port, ignoring errors and never hanging.
 * @param {object} transport
 * @param {number} [timeoutMs]
 */
export async function safeDisconnect(transport, timeoutMs = DISCONNECT_TIMEOUT_MS) {
  try {
    await withTimeout(transport.disconnect(), timeoutMs, "disconnect");
  } catch (_) { /* already closed or unplugged */ }
}
