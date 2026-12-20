#include "pmic.h"

#include "board.h"
#include "esp_log.h"

#define REG_CHIP_ID     0x03
#define CHIP_ID         0x4A
#define REG_OFF_CTRL    0x10   // bit 0: power off now
#define OFF_NOW_BIT     0x01
#define REG_KEY_CTRL    0x22   // bit 1: a long press of the key powers off
#define KEY_OFF_BIT     0x02
#define REG_STATUS1     0x00   // bit 5: VBUS good, bit 3: battery present
#define VBUS_GOOD_BIT   0x20
#define BAT_PRESENT_BIT 0x08
#define REG_STATUS2     0x01   // bits 6:5: 01 charging, 10 discharging, 00 standby
#define REG_GAUGE       0xA4   // fuel gauge percent
#define REG_ON_SOURCE   0x20   // power-on source, one bit per source (see slate_charge_mode.h)
#define I2C_TIMEOUT_MS  100

static const char *TAG = "pmic";

static i2c_master_dev_handle_t s_dev;

static esp_err_t reg_read(uint8_t reg, uint8_t *value)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, value, 1, I2C_TIMEOUT_MS);
}

static esp_err_t reg_write(uint8_t reg, uint8_t value)
{
    const uint8_t data[2] = { reg, value };
    return i2c_master_transmit(s_dev, data, sizeof(data), I2C_TIMEOUT_MS);
}

esp_err_t pmic_init(i2c_master_bus_handle_t bus)
{
    if (s_dev) {
        return ESP_OK;   // already added and checked (charging mode starts it early)
    }
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BOARD_I2C_ADDR_AXP2101,
        .scl_speed_hz = BOARD_I2C_FREQ_HZ,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    if (err != ESP_OK) {
        s_dev = NULL;
        ESP_LOGE(TAG, "cannot add the PMIC to the bus: %s", esp_err_to_name(err));
        return err;
    }

    uint8_t id = 0;
    err = reg_read(REG_CHIP_ID, &id);
    if (err == ESP_OK && id != CHIP_ID) {
        ESP_LOGE(TAG, "unexpected chip id 0x%02X (wanted 0x%02X)", id, CHIP_ID);
        err = ESP_ERR_NOT_FOUND;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "cannot read the chip id: %s", esp_err_to_name(err));
    }
    if (err != ESP_OK) {
        i2c_master_bus_rm_device(s_dev);   // never write to a chip that is not ours
        s_dev = NULL;
        return err;
    }

    uint8_t key = 0;
    if (reg_read(REG_KEY_CTRL, &key) == ESP_OK && !(key & KEY_OFF_BIT)) {
        ESP_LOGW(TAG, "the chip's long-press power-off backstop is off");
    }
    return ESP_OK;
}

esp_err_t pmic_power_off(void)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t value = 0;
    esp_err_t err = reg_read(REG_OFF_CTRL, &value);
    if (err != ESP_OK) {
        return err;
    }
    return reg_write(REG_OFF_CTRL, (uint8_t)(value | OFF_NOW_BIT));
}

esp_err_t pmic_read_battery(pmic_battery_t *out)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t status1 = 0;
    uint8_t status2 = 0;
    esp_err_t err = reg_read(REG_STATUS1, &status1);
    if (err != ESP_OK) {
        return err;
    }
    err = reg_read(REG_STATUS2, &status2);
    if (err != ESP_OK) {
        return err;
    }
    const bool present = (status1 & BAT_PRESENT_BIT) != 0;
    int percent = -1;
    if (present) {
        uint8_t gauge = 0;
        err = reg_read(REG_GAUGE, &gauge);
        if (err != ESP_OK) {
            return err;
        }
        percent = gauge <= 100 ? gauge : -1;
    }
    out->present = present;
    out->percent = percent;
    out->usb = (status1 & VBUS_GOOD_BIT) != 0;
    out->charging = present && ((status2 >> 5) & 0x03) == 0x01;
    return ESP_OK;
}

esp_err_t pmic_power_on_source(uint8_t *out)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t value = 0;
    const esp_err_t err = reg_read(REG_ON_SOURCE, &value);
    if (err == ESP_OK) {
        *out = value;
    }
    return err;
}

esp_err_t pmic_vbus_good(bool *out)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t status1 = 0;
    const esp_err_t err = reg_read(REG_STATUS1, &status1);
    if (err == ESP_OK) {
        *out = (status1 & VBUS_GOOD_BIT) != 0;
    }
    return err;
}
