/*
 * ADAU1701 SigmaDSP Audio Codec Driver
 * Analog Devices ADAU1701 — 28/56-bit SigmaDSP Processor
 *
 * Control interface: I2C (2-byte subaddress)
 * Self-boot: DSP program is loaded from external EEPROM autonomously.
 * Volume/mute: written to DSP parameter RAM via safeload mechanism.
 */

#include <string.h>
#include <math.h>
#include <stdio.h>
#include "esp_log.h"
#include "driver/i2c.h"
#include "driver/gpio.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "board.h"

#include "adau1701.h"

static const char *TAG = "adau1701";

/* -----------------------------------------------------------------------
 * Internal state
 * --------------------------------------------------------------------- */
static bool  s_initialized = false;
static int   s_current_volume = 75;     /* cached volume 0-100 */
static bool  s_muted = false;

/* -----------------------------------------------------------------------
 * Program storage configuration
 * --------------------------------------------------------------------- */
#define ADAU1701_SPIFFS_PATH        "/spiffs/adau1701/adau1701.bin"
#define ADAU1701_NVS_NAMESPACE      "adau1701"
#define ADAU1701_NVS_KEY_PROG       "program"
#define ADAU1701_NVS_KEY_COUNT      "rec_count"
#define ADAU1701_FILE_MAGIC         0x41444131UL  /* 'ADA1' */
#define ADAU1701_FILE_VERSION       0x0001
#define ADAU1701_MAX_RECORD_LEN     1024          /* bytes per I2C record */
#define ADAU1701_MAX_PROG_SIZE      (32 * 1024)   /* 32 KB safety cap */

/* I2C port used by the board */
#define ADAU1701_I2C_PORT   I2C_NUM_0
#define ADAU1701_I2C_FREQ   400000      /* 400 kHz */
#define ADAU1701_I2C_TIMEOUT_MS  100

/* -----------------------------------------------------------------------
 * ADF HAL function table
 * --------------------------------------------------------------------- */
audio_hal_func_t AUDIO_ADAU1701_DEFAULT_HANDLE = {
    .audio_codec_initialize   = adau1701_init,
    .audio_codec_deinitialize = adau1701_deinit,
    .audio_codec_ctrl         = adau1701_ctrl_state,
    .audio_codec_config_iface = adau1701_config_i2s,
    .audio_codec_set_mute     = adau1701_set_voice_mute,
    .audio_codec_set_volume   = adau1701_set_voice_volume,
    .audio_codec_get_volume   = adau1701_get_voice_volume,
};

/* -----------------------------------------------------------------------
 * Low-level I2C helpers
 * --------------------------------------------------------------------- */

/**
 * @brief Write N bytes to an ADAU1701 register (2-byte subaddress).
 *
 * Packet format: [I2C_ADDR_W][SUBADR_HI][SUBADR_LO][data0 ... dataN-1]
 */
static esp_err_t adau1701_i2c_write(uint16_t subaddr, const uint8_t *data, size_t len)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    esp_err_t ret;

    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ADAU1701_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, (subaddr >> 8) & 0xFF, true);   /* subaddress MSB */
    i2c_master_write_byte(cmd, (subaddr)      & 0xFF, true);   /* subaddress LSB */
    if (data && len) {
        i2c_master_write(cmd, (uint8_t *)data, len, true);
    }
    i2c_master_stop(cmd);

    ret = i2c_master_cmd_begin(ADAU1701_I2C_PORT, cmd,
                               pdMS_TO_TICKS(ADAU1701_I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C write failed, subaddr=0x%04X: %s", subaddr, esp_err_to_name(ret));
    }
    return ret;
}

/**
 * @brief Read N bytes from an ADAU1701 register (2-byte subaddress).
 */
static esp_err_t adau1701_i2c_read(uint16_t subaddr, uint8_t *data, size_t len)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    esp_err_t ret;

    /* Write subaddress */
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ADAU1701_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, (subaddr >> 8) & 0xFF, true);
    i2c_master_write_byte(cmd, (subaddr)      & 0xFF, true);

    /* Repeated start + read */
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (ADAU1701_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    if (len > 1) {
        i2c_master_read(cmd, data, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, data + len - 1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);

    ret = i2c_master_cmd_begin(ADAU1701_I2C_PORT, cmd,
                               pdMS_TO_TICKS(ADAU1701_I2C_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C read failed, subaddr=0x%04X: %s", subaddr, esp_err_to_name(ret));
    }
    return ret;
}

/* -----------------------------------------------------------------------
 * Safeload write — glitch-free single-cell parameter RAM update
 *
 * Sequence (ADAU1701 datasheet §9):
 *   1. Write 5-byte data to SAFELOAD_DATA_0
 *   2. Write 2-byte address to SAFELOAD_ADDR_0
 *   3. Set bit[5] (IST) of DSP_CTRL to trigger the transfer
 * --------------------------------------------------------------------- */
static esp_err_t adau1701_safeload_write(uint16_t param_addr, uint32_t value_5_23)
{
    esp_err_t ret;

    /* Data: 5 bytes, MSB first (byte[0] is always 0 for 5.23 values ≤ 1.0) */
    uint8_t data[5] = {
        0x00,
        (value_5_23 >> 24) & 0xFF,
        (value_5_23 >> 16) & 0xFF,
        (value_5_23 >>  8) & 0xFF,
        (value_5_23)       & 0xFF,
    };
    ret = adau1701_i2c_write(ADAU1701_SAFELOAD_DATA_0, data, sizeof(data));
    if (ret != ESP_OK) return ret;

    /* Address: 2 bytes */
    uint8_t addr[2] = {
        (param_addr >> 8) & 0xFF,
        (param_addr)      & 0xFF,
    };
    ret = adau1701_i2c_write(ADAU1701_SAFELOAD_ADDR_0, addr, sizeof(addr));
    if (ret != ESP_OK) return ret;

    /* Trigger: read current DSP_CTRL, set bit 5 (IST), write back */
    uint8_t dsp_ctrl[2] = {0};
    ret = adau1701_i2c_read(ADAU1701_DSP_CTRL, dsp_ctrl, sizeof(dsp_ctrl));
    if (ret != ESP_OK) return ret;

    dsp_ctrl[1] |= (1 << 5); /* IST bit */
    ret = adau1701_i2c_write(ADAU1701_DSP_CTRL, dsp_ctrl, sizeof(dsp_ctrl));
    return ret;
}

/* -----------------------------------------------------------------------
 * Volume conversion
 *
 * Maps 0-100 linearly to 5.23 fixed-point gain:
 *   100  -> 0x00800000  (1.0, 0 dB)
 *    50  -> 0x00400000  (0.5, -6 dB)
 *     0  -> 0x00000000  (mute)
 * --------------------------------------------------------------------- */
static uint32_t volume_to_fixpt(int volume)
{
    if (volume <= 0) return ADAU1701_FIXPT_ZERO;
    if (volume >= 100) return ADAU1701_FIXPT_ONE;

    /* Linear: gain = volume/100.0, scaled to 5.23 */
    uint32_t fixpt = (uint32_t)(((float)volume / 100.0f) * (float)ADAU1701_FIXPT_ONE);
    return fixpt;
}

/* -----------------------------------------------------------------------
 * Public API
 * --------------------------------------------------------------------- */

bool adau1701_initialized(void)
{
    return s_initialized;
}

/* -----------------------------------------------------------------------
 * Program binary format (stored in SPIFFS or NVS):
 *
 *  Header (8 bytes):
 *    [0..3] uint32_t magic    = 0x41444131  ('ADA1')
 *    [4..5] uint16_t version  = 0x0001
 *    [6..7] uint16_t n_recs   — number of I2C write records
 *
 *  Record (variable):
 *    [0..1] uint16_t subaddr  — ADAU1701 subaddress, big-endian
 *    [2..3] uint16_t datalen  — number of data bytes following
 *    [4..4+datalen-1] uint8_t data[]
 *
 *  Records repeat n_recs times.
 *  The file is generated by the adau1701_export tool or manually from a
 *  SigmaStudio download capture.
 * --------------------------------------------------------------------- */

/* -----------------------------------------------------------------------
 * Internal: write one program record to ADAU1701 via I2C
 * --------------------------------------------------------------------- */
static esp_err_t adau1701_write_record(uint16_t subaddr,
                                       const uint8_t *data, uint16_t datalen)
{
    if (datalen == 0) return ESP_OK;
    return adau1701_i2c_write(subaddr, data, datalen);
}

/* -----------------------------------------------------------------------
 * Internal: parse and replay the program buffer
 * --------------------------------------------------------------------- */
static esp_err_t adau1701_replay_program(const uint8_t *buf, size_t buf_len)
{
    if (buf_len < 8) {
        ESP_LOGE(TAG, "Program buffer too small (%u bytes)", (unsigned)buf_len);
        return ESP_ERR_INVALID_SIZE;
    }

    /* Check magic */
    uint32_t magic = ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16)
                   | ((uint32_t)buf[2] <<  8) |  (uint32_t)buf[3];
    if (magic != ADAU1701_FILE_MAGIC) {
        ESP_LOGE(TAG, "Invalid program magic: 0x%08" PRIX32 " (expected 0x%08" PRIX32 ")",
                 magic, (uint32_t)ADAU1701_FILE_MAGIC);
        return ESP_ERR_INVALID_ARG;
    }

    uint16_t version = ((uint16_t)buf[4] << 8) | buf[5];
    uint16_t n_recs  = ((uint16_t)buf[6] << 8) | buf[7];
    ESP_LOGI(TAG, "Program: version=0x%04X, records=%u", version, n_recs);

    size_t offset = 8;
    for (uint16_t i = 0; i < n_recs; i++) {
        if (offset + 4 > buf_len) {
            ESP_LOGE(TAG, "Truncated record header at offset %u", (unsigned)offset);
            return ESP_ERR_INVALID_SIZE;
        }

        uint16_t subaddr = ((uint16_t)buf[offset] << 8) | buf[offset + 1];
        uint16_t datalen = ((uint16_t)buf[offset + 2] << 8) | buf[offset + 3];
        offset += 4;

        if (datalen > ADAU1701_MAX_RECORD_LEN) {
            ESP_LOGE(TAG, "Record %u: datalen %u exceeds max %u",
                     i, datalen, ADAU1701_MAX_RECORD_LEN);
            return ESP_ERR_INVALID_SIZE;
        }
        if (offset + datalen > buf_len) {
            ESP_LOGE(TAG, "Record %u: data truncated at offset %u", i, (unsigned)offset);
            return ESP_ERR_INVALID_SIZE;
        }

        esp_err_t ret = adau1701_write_record(subaddr, buf + offset, datalen);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Record %u: I2C write to 0x%04X failed: %s",
                     i, subaddr, esp_err_to_name(ret));
            return ret;
        }
        offset += datalen;
    }

    ESP_LOGI(TAG, "Program loaded: %u records, %u bytes", n_recs, (unsigned)offset);
    return ESP_OK;
}

/* -----------------------------------------------------------------------
 * Load ADAU1701 program from SPIFFS file
 *
 * File path: /spiffs/adau1701/adau1701.bin
 * Place adau1701.bin in the spiffs_image/ directory before building.
 * --------------------------------------------------------------------- */
esp_err_t adau1701_load_program_from_spiffs(void)
{
    ESP_LOGI(TAG, "Loading program from SPIFFS: %s", ADAU1701_SPIFFS_PATH);

    FILE *f = fopen(ADAU1701_SPIFFS_PATH, "rb");
    if (f == NULL) {
        ESP_LOGE(TAG, "Cannot open %s", ADAU1701_SPIFFS_PATH);
        return ESP_ERR_NOT_FOUND;
    }

    /* Get file size */
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize <= 0 || fsize > ADAU1701_MAX_PROG_SIZE) {
        ESP_LOGE(TAG, "Invalid file size: %ld bytes", fsize);
        fclose(f);
        return ESP_ERR_INVALID_SIZE;
    }

    uint8_t *buf = malloc((size_t)fsize);
    if (buf == NULL) {
        ESP_LOGE(TAG, "Cannot allocate %ld bytes", fsize);
        fclose(f);
        return ESP_ERR_NO_MEM;
    }

    size_t rd = fread(buf, 1, (size_t)fsize, f);
    fclose(f);

    if (rd != (size_t)fsize) {
        ESP_LOGE(TAG, "Read error: expected %ld, got %u", fsize, (unsigned)rd);
        free(buf);
        return ESP_FAIL;
    }

    esp_err_t ret = adau1701_replay_program(buf, (size_t)fsize);
    free(buf);
    return ret;
}

/* -----------------------------------------------------------------------
 * Load ADAU1701 program from NVS
 *
 * The program blob is stored in NVS namespace "adau1701", key "program".
 * Use adau1701_save_program_to_nvs() to write it once over OTA/USB.
 * --------------------------------------------------------------------- */
esp_err_t adau1701_load_program_from_nvs(void)
{
    ESP_LOGI(TAG, "Loading program from NVS (ns=%s, key=%s)",
             ADAU1701_NVS_NAMESPACE, ADAU1701_NVS_KEY_PROG);

    nvs_handle_t nvs;
    esp_err_t ret = nvs_open(ADAU1701_NVS_NAMESPACE, NVS_READONLY, &nvs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS open failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Query blob size */
    size_t blob_size = 0;
    ret = nvs_get_blob(nvs, ADAU1701_NVS_KEY_PROG, NULL, &blob_size);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS get size failed: %s", esp_err_to_name(ret));
        nvs_close(nvs);
        return ret;
    }

    if (blob_size == 0 || blob_size > ADAU1701_MAX_PROG_SIZE) {
        ESP_LOGE(TAG, "Invalid NVS blob size: %u bytes", (unsigned)blob_size);
        nvs_close(nvs);
        return ESP_ERR_INVALID_SIZE;
    }

    uint8_t *buf = malloc(blob_size);
    if (buf == NULL) {
        ESP_LOGE(TAG, "Cannot allocate %u bytes", (unsigned)blob_size);
        nvs_close(nvs);
        return ESP_ERR_NO_MEM;
    }

    ret = nvs_get_blob(nvs, ADAU1701_NVS_KEY_PROG, buf, &blob_size);
    nvs_close(nvs);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS read failed: %s", esp_err_to_name(ret));
        free(buf);
        return ret;
    }

    ret = adau1701_replay_program(buf, blob_size);
    free(buf);
    return ret;
}

/* -----------------------------------------------------------------------
 * Save ADAU1701 program blob to NVS
 *
 * Call once to persist a program received over UART/OTA/HTTP.
 * Subsequent boots use adau1701_load_program_from_nvs().
 * --------------------------------------------------------------------- */
esp_err_t adau1701_save_program_to_nvs(const uint8_t *buf, size_t len)
{
    if (buf == NULL || len == 0 || len > ADAU1701_MAX_PROG_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs;
    esp_err_t ret = nvs_open(ADAU1701_NVS_NAMESPACE, NVS_READWRITE, &nvs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS open (rw) failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = nvs_set_blob(nvs, ADAU1701_NVS_KEY_PROG, buf, len);
    if (ret == ESP_OK) {
        ret = nvs_commit(nvs);
    }
    nvs_close(nvs);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "Program saved to NVS (%u bytes)", (unsigned)len);
    } else {
        ESP_LOGE(TAG, "NVS save failed: %s", esp_err_to_name(ret));
    }
    return ret;
}

/* -----------------------------------------------------------------------
 * Load program: SPIFFS first, fall back to NVS
 * --------------------------------------------------------------------- */
esp_err_t adau1701_load_program(void)
{
    esp_err_t ret = adau1701_load_program_from_spiffs();
    if (ret == ESP_OK) {
        return ESP_OK;
    }
    ESP_LOGW(TAG, "SPIFFS load failed (%s), trying NVS...", esp_err_to_name(ret));
    return adau1701_load_program_from_nvs();
}

esp_err_t adau1701_init(audio_hal_codec_config_t *cfg)
{
    if (s_initialized) {
        ESP_LOGW(TAG, "Already initialized");
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Initializing ADAU1701 (I2C addr=0x%02X)", ADAU1701_I2C_ADDR);

    /* Init I2C master if not yet done */
    i2c_config_t i2c_cfg = {
        .mode             = I2C_MODE_MASTER,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = ADAU1701_I2C_FREQ,
    };

    /* Obtain pin numbers from board BSP */
    get_i2c_pins(ADAU1701_I2C_PORT, &i2c_cfg);

    esp_err_t ret = i2c_param_config(ADAU1701_I2C_PORT, &i2c_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2c_param_config failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = i2c_driver_install(ADAU1701_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if (ret == ESP_ERR_INVALID_STATE) {
        /* Driver already installed — treat as OK */
        ESP_LOGD(TAG, "I2C driver already installed");
    } else if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2c_driver_install failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Verify chip responds (ping: write subaddress 0x0800, read 2 bytes) */
    uint8_t probe[2] = {0};
    ret = adau1701_i2c_read(ADAU1701_HIBERNATE, probe, sizeof(probe));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADAU1701 not found on I2C bus (addr=0x%02X)", ADAU1701_I2C_ADDR);
        return ret;
    }
    ESP_LOGI(TAG, "ADAU1701 detected, hibernate reg=0x%02X%02X", probe[0], probe[1]);

    /* Wake from hibernate if needed (bit 0 of hibernate register) */
    if (probe[1] & 0x01) {
        uint8_t wake[2] = {probe[0], probe[1] & ~0x01};
        ret = adau1701_i2c_write(ADAU1701_HIBERNATE, wake, sizeof(wake));
        if (ret != ESP_OK) return ret;
        ESP_LOGI(TAG, "ADAU1701 woken from hibernate");
    }

    /* Load DSP program from SPIFFS or NVS */
    ret = adau1701_load_program();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Program load failed (%s), chip may use self-boot EEPROM",
                 esp_err_to_name(ret));
        /* Non-fatal: ADAU1701 can still self-boot from external EEPROM */
    }

    /* Apply default volume */
    ret = adau1701_set_voice_volume(s_current_volume);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Could not set default volume: %s", esp_err_to_name(ret));
    }

    s_initialized = true;
    ESP_LOGI(TAG, "ADAU1701 initialized successfully");
    return ESP_OK;
}

esp_err_t adau1701_deinit(void)
{
    if (!s_initialized) {
        return ESP_OK;
    }

    /* Mute before shutdown */
    adau1701_set_voice_mute(true);

    /* Put chip to hibernate */
    uint8_t hibernate[2] = {0x00, 0x01};
    adau1701_i2c_write(ADAU1701_HIBERNATE, hibernate, sizeof(hibernate));

    i2c_driver_delete(ADAU1701_I2C_PORT);
    s_initialized = false;
    ESP_LOGI(TAG, "ADAU1701 deinitialized");
    return ESP_OK;
}

esp_err_t adau1701_ctrl_state(audio_hal_codec_mode_t mode, audio_hal_ctrl_t ctrl_state)
{
    ESP_LOGD(TAG, "ctrl_state: mode=%d state=%d", mode, ctrl_state);
    /* ADAU1701 runs the DSP program autonomously; no explicit start/stop needed */
    return ESP_OK;
}

esp_err_t adau1701_config_i2s(audio_hal_codec_mode_t mode, audio_hal_codec_i2s_iface_t *iface)
{
    if (iface == NULL) return ESP_ERR_INVALID_ARG;
    ESP_LOGD(TAG, "config_i2s: mode=%d bits=%d fmt=%d",
             mode, iface->bits, iface->fmt);
    /*
     * The ADAU1701 serial port is configured by the SigmaStudio program
     * burned into the EEPROM. No runtime reconfiguration is performed here.
     */
    return ESP_OK;
}

esp_err_t adau1701_set_voice_mute(bool mute)
{
    esp_err_t ret;
    uint32_t gain = mute ? ADAU1701_FIXPT_ZERO : volume_to_fixpt(s_current_volume);

    ESP_LOGD(TAG, "set_mute: %s (gain=0x%08" PRIX32 ")", mute ? "ON" : "OFF", gain);

    ret = adau1701_safeload_write(ADAU1701_VOL_PARAM_ADDR, gain);
    if (ret == ESP_OK) {
        s_muted = mute;
    }
    return ret;
}

esp_err_t adau1701_set_voice_volume(int volume)
{
    if (volume < 0)   volume = 0;
    if (volume > 100) volume = 100;

    s_current_volume = volume;

    if (s_muted) {
        /* Keep muted — just cache the value */
        return ESP_OK;
    }

    uint32_t gain = volume_to_fixpt(volume);
    ESP_LOGD(TAG, "set_volume: %d%% (gain=0x%08" PRIX32 ")", volume, gain);

    return adau1701_safeload_write(ADAU1701_VOL_PARAM_ADDR, gain);
}

esp_err_t adau1701_get_voice_volume(int *volume)
{
    if (volume == NULL) return ESP_ERR_INVALID_ARG;
    *volume = s_current_volume;
    return ESP_OK;
}
