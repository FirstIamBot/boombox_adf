/*
 * ADAU1701 SigmaDSP Audio Codec Driver
 * Analog Devices ADAU1701 — 28/56-bit SigmaDSP Processor
 *
 * Control interface: I2C (2-byte subaddress)
 * Audio interface:   I2S (Master/Slave)
 *
 * Self-boot mode: ADAU1701 loads program from external EEPROM at startup.
 * This driver handles I2C init, volume and mute control via safeload writes.
 */

#ifndef __ADAU1701_H__
#define __ADAU1701_H__

#include "audio_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -----------------------------------------------------------------------
 * I2C address (7-bit)
 *   ADDR1=0, ADDR0=0  -> 0x34
 *   ADDR1=0, ADDR0=1  -> 0x35
 *   ADDR1=1, ADDR0=0  -> 0x36
 *   ADDR1=1, ADDR0=1  -> 0x37
 * --------------------------------------------------------------------- */
#define ADAU1701_I2C_ADDR               0x34

/* -----------------------------------------------------------------------
 * Hardware register subaddresses (16-bit big-endian)
 * --------------------------------------------------------------------- */
#define ADAU1701_HIBERNATE              0x0800  /**< Hibernate register */
#define ADAU1701_PLL_CTRL0              0x0808  /**< PLL control byte 0 */
#define ADAU1701_PLL_CTRL1              0x0809  /**< PLL control byte 1 */
#define ADAU1701_SERIAL_PORT0           0x0819  /**< Serial port control 0 */
#define ADAU1701_SERIAL_PORT1           0x081A  /**< Serial port control 1 */
#define ADAU1701_SERIAL_INPUT_ROUTING   0x081C  /**< Serial input routing */
#define ADAU1701_SERIAL_OUTPUT_ROUTING  0x081D  /**< Serial output routing */
#define ADAU1701_DSP_CTRL               0x081E  /**< DSP run/hold control */
#define ADAU1701_CLK_CTRL               0x081F  /**< Clock control */
#define ADAU1701_AUX_ADC_DATA0          0x0820  /**< AUX ADC data ch.0 */

/* -----------------------------------------------------------------------
 * Safeload registers — used for glitch-free parameter RAM writes
 *   Data:    0x0001–0x0005  (5 bytes each, 5.23 fixed-point)
 *   Address: 0x0006–0x000A  (2 bytes each, param RAM address)
 *   Trigger: bit[5] of DSP_CTRL (0x081E)
 * --------------------------------------------------------------------- */
#define ADAU1701_SAFELOAD_DATA_0        0x0001
#define ADAU1701_SAFELOAD_DATA_1        0x0002
#define ADAU1701_SAFELOAD_DATA_2        0x0003
#define ADAU1701_SAFELOAD_DATA_3        0x0004
#define ADAU1701_SAFELOAD_DATA_4        0x0005
#define ADAU1701_SAFELOAD_ADDR_0        0x0006
#define ADAU1701_SAFELOAD_ADDR_1        0x0007
#define ADAU1701_SAFELOAD_ADDR_2        0x0008
#define ADAU1701_SAFELOAD_ADDR_3        0x0009
#define ADAU1701_SAFELOAD_ADDR_4        0x000A

/* -----------------------------------------------------------------------
 * DSP fixed-point (5.23) constants
 * --------------------------------------------------------------------- */
#define ADAU1701_FIXPT_ONE              0x00800000  /**< 1.0 in 5.23 = 0 dB */
#define ADAU1701_FIXPT_ZERO             0x00000000  /**< 0.0 = mute */

/* -----------------------------------------------------------------------
 * Parameter RAM addresses — must match SigmaStudio program export.
 * Override in sdkconfig or pass via menuconfig.
 * --------------------------------------------------------------------- */
#ifndef CONFIG_ADAU1701_VOL_PARAM_ADDR
#define ADAU1701_VOL_PARAM_ADDR         0x0009  /**< Main volume cell address */
#else
#define ADAU1701_VOL_PARAM_ADDR         CONFIG_ADAU1701_VOL_PARAM_ADDR
#endif

/* -----------------------------------------------------------------------
 * ADF HAL handle
 * --------------------------------------------------------------------- */
extern audio_hal_func_t AUDIO_ADAU1701_DEFAULT_HANDLE;

/* -----------------------------------------------------------------------
 * API
 * --------------------------------------------------------------------- */

/**
 * @brief Check if ADAU1701 has been initialized.
 * @return true if initialized, false otherwise.
 */
bool adau1701_initialized(void);

/**
 * @brief Initialize ADAU1701.
 *
 * Initialises the I2C master (if not already initialised), checks that the
 * chip responds on the I2C bus and optionally wakes it from hibernate.
 * The DSP program is loaded from the on-board EEPROM autonomously (self-boot).
 *
 * @param cfg  Audio HAL codec configuration (sample rate / bit depth / mode).
 * @return ESP_OK on success, ESP_FAIL on I2C error.
 */
esp_err_t adau1701_init(audio_hal_codec_config_t *cfg);

/**
 * @brief Deinitialize ADAU1701 and release I2C resources.
 * @return ESP_OK
 */
esp_err_t adau1701_deinit(void);

/**
 * @brief Set codec operating mode (encode / decode / both).
 * @param mode       Codec mode.
 * @param ctrl_state Start or stop.
 * @return ESP_OK
 */
esp_err_t adau1701_ctrl_state(audio_hal_codec_mode_t mode, audio_hal_ctrl_t ctrl_state);

/**
 * @brief Configure I2S interface parameters.
 *
 * The ADAU1701's serial port is configured during self-boot via EEPROM.
 * This function stores the requested configuration for reference; hardware
 * registers are not altered unless a full re-initialisation is required.
 *
 * @param mode   Codec mode.
 * @param iface  I2S interface configuration.
 * @return ESP_OK
 */
esp_err_t adau1701_config_i2s(audio_hal_codec_mode_t mode, audio_hal_codec_i2s_iface_t *iface);

/**
 * @brief Mute or unmute audio output.
 *
 * Writes a zero (mute) or 0 dB (unmute) value to the volume parameter cell
 * in the DSP's parameter RAM using the safeload mechanism.
 *
 * @param mute true = mute, false = unmute.
 * @return ESP_OK on success, ESP_FAIL on I2C error.
 */
esp_err_t adau1701_set_voice_mute(bool mute);

/**
 * @brief Set output volume.
 *
 * Converts a linear 0-100 % value to a 5.23 fixed-point gain coefficient
 * and writes it to the DSP parameter RAM via safeload.
 *
 * Volume curve: linear dB mapping
 *   100 → 0 dB  (0x00800000)
 *     0 → mute  (0x00000000)
 *
 * @param volume Volume level, 0–100.
 * @return ESP_OK on success, ESP_FAIL on I2C error.
 */
esp_err_t adau1701_set_voice_volume(int volume);

/**
 * @brief Get current volume level.
 *
 * Returns the last volume value set by @ref adau1701_set_voice_volume.
 * (Reading back parameter RAM over I2C is not supported in self-boot mode.)
 *
 * @param[out] volume Pointer to store the volume value (0–100).
 * @return ESP_OK
 */
esp_err_t adau1701_get_voice_volume(int *volume);

/* -----------------------------------------------------------------------
 * Program loading
 * --------------------------------------------------------------------- */

/**
 * @brief Load DSP program from SPIFFS.
 *
 * Reads /spiffs/adau1701.bin and writes it to the ADAU1701 via I2C.
 * Place the generated adau1701.bin in the spiffs_image/ directory.
 *
 * Binary file format:
 *   Header (8 bytes):
 *     [0..3] uint32_t magic   = 0x41444131 ('ADA1')
 *     [4..5] uint16_t version = 0x0001
 *     [6..7] uint16_t n_recs  — number of I2C write records
 *   Record (per record):
 *     [0..1] uint16_t subaddr — ADAU1701 subaddress, big-endian
 *     [2..3] uint16_t datalen — data byte count
 *     [4..] uint8_t data[datalen]
 *
 * @return ESP_OK on success, ESP_ERR_NOT_FOUND if file absent.
 */
esp_err_t adau1701_load_program_from_spiffs(void);

/**
 * @brief Load DSP program from NVS.
 *
 * Reads blob from NVS namespace "adau1701", key "program".
 * Same binary format as the SPIFFS file.
 *
 * @return ESP_OK on success.
 */
esp_err_t adau1701_load_program_from_nvs(void);

/**
 * @brief Save DSP program blob to NVS.
 *
 * Persists a program (e.g. received over HTTP/UART) for future boots.
 * The blob must use the same binary format as the SPIFFS file.
 *
 * @param buf  Pointer to the program binary data.
 * @param len  Length of the data in bytes.
 * @return ESP_OK on success.
 */
esp_err_t adau1701_save_program_to_nvs(const uint8_t *buf, size_t len);

/**
 * @brief Load DSP program: try SPIFFS first, fall back to NVS.
 *
 * Called automatically from adau1701_init(). Can also be called
 * explicitly to reload the program at runtime.
 *
 * @return ESP_OK if program loaded successfully from either source.
 */
esp_err_t adau1701_load_program(void);

#ifdef __cplusplus
}
#endif

#endif /* __ADAU1701_H__ */
