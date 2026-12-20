// Shared constants for the OpenSlate install page.

/** USB ids of the ESP32-S3 built-in USB-Serial-JTAG port. */
export const USB_FILTERS = [{ usbVendorId: 0x303a, usbProductId: 0x1001 }];

export const CHIP = "ESP32-S3";
export const FLASH_SIZE = 16 * 1024 * 1024;
/** Capacity byte of the JEDEC flash ID for 16 MB (2^0x18). */
export const FLASH_CAPACITY_ID = 0x18;

export const PARTITION_TABLE_OFFSET = 0x8000;
/** Bytes of the partition table compared to detect a layout change. */
export const PARTITION_TABLE_COMPARE_LEN = 0xc00;
export const PARTITION_ENTRY_SIZE = 32;
export const PARTITION_MAGIC = [0xaa, 0x50];
export const PARTITION_TYPE_DATA = 1;

/** Serial buffer size; Chrome overflows with the 255 byte default. */
export const SERIAL_BUFFER_SIZE = 1048576;
export const BAUD_RATE = 115200;

export const RESET_PULSE_MS = 200;
export const DISCONNECT_TIMEOUT_MS = 5000;
export const MD5_ATTEMPTS = 3;
/** Smallest piece compareRegion splits down to. */
export const COMPARE_MIN = 64;
