/**
 * @file        config.hpp
 * @brief       Tunable parameters for the magnetometer node
 * @author      Mat RB
 * @date        2026-11-19
 *
 * @details
 *   The board has the ESP32-S3, one QMC5883P, and one microSD card.
 *   Pins come from docs/pinout_gpio_mag_only.json.
 */

#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <stdint.h>

#include "i2c_api.hpp"
#include "sd_api.hpp"
#include "sensors/qmc5883p_api.hpp"

namespace proto_cfg {

/* --- QMC5883P --- */
/** DRDY is GPIO 10. The driver polls the status bit. No ISR is attached. */
static constexpr int8_t  kPinMagSda  = 46;
static constexpr int8_t  kPinMagScl  = 8;
static constexpr int8_t  kPinMagDrdy = 10;
static constexpr uint8_t kQmcAddr7   = 0x2CU;
static constexpr uint32_t kMagI2cHz  = 400000U;
static constexpr uint32_t kQmcPollTimeoutMs = 20U;
/** DRDY wait at 1500 Hz. This span covers a few sample periods. */
static constexpr uint32_t kQmcFastPollTimeoutMs = 4U;
static constexpr float kMagRate200Hz = 200.0f;
static constexpr float kMagRate1500Hz = 1500.0f;
static constexpr float kMagRange2Ga = 2.0f;
static constexpr float kMagRange8Ga = 8.0f;
static constexpr float kMagRange12Ga = 12.0f;
static constexpr float kMagRange30Ga = 30.0f;

/** Power-of-two FFT length for the device spectrum. */
static constexpr uint16_t kMagFftN = 128U;
static constexpr uint16_t kMagFftBins = kMagFftN / 2U;

/** Normal mode at 200 Hz. OSR1 is 8. OSR2 is 1. */
static inline void applyQmcRate200(qmc5883p_cfg_t& cfg)
{
    cfg.mode = qmc5883p_regs::eQmcModeNormal;
    cfg.odr = qmc5883p_regs::eQmcOdr200Hz;
    cfg.osr1 = qmc5883p_regs::eQmcOsr1_8;
    cfg.osr2 = qmc5883p_regs::eQmcOsr2_1;
    cfg.poll_timeout_ms = kQmcPollTimeoutMs;
}

/** Continuous mode at 1500 Hz. The ODR field does not set this rate. */
static inline void applyQmcRate1500(qmc5883p_cfg_t& cfg)
{
    cfg.mode = qmc5883p_regs::eQmcModeContinuous;
    // The chip ignores ODR in continuous mode. The field keeps a defined code.
    cfg.odr = qmc5883p_regs::eQmcOdr200Hz;
    cfg.osr1 = qmc5883p_regs::eQmcOsr1_1;
    cfg.osr2 = qmc5883p_regs::eQmcOsr2_1;
    cfg.poll_timeout_ms = kQmcFastPollTimeoutMs;
}

/* --- microSD (SPI) --- */
static constexpr int8_t  kPinSdMosi = 35;
static constexpr int8_t  kPinSdMiso = 37;
static constexpr int8_t  kPinSdSck  = 36;
static constexpr int8_t  kPinSdCs   = 38;

/** Flush both open CSV files on this period. The session stays open. */
static constexpr uint32_t kSdAutoSyncMs = 60000U;

/**
 * Transmit power codes for esp_wifi_set_max_tx_power().
 * The unit is 0.25 dBm. The name is the power the chip keeps.
 */
enum class eWifiTxPower : int8_t {
    eWifiTx20Dbm = 80,
    eWifiTx11Dbm = 44,
    eWifiTx8Dbm = 34,
    eWifiTx2Dbm = 8,
};

/** Radio stays off for this time so the supply capacitors can charge. */
static constexpr uint32_t kWifiStartDelayMs = 3000U;

/** Wi-Fi stack core. The TCP task stays on this core. */
static constexpr int kCoreWifi = 0;
/** Sample core. It stays free of the Wi-Fi stack. */
static constexpr int kCoreLog = 1;

/** Selected SoftAP power. Change this line before a new flash. */
static constexpr eWifiTxPower kWifiTxPower = eWifiTxPower::eWifiTx20Dbm;

static constexpr const char* kWifiApSsid = "ProtoMag";
static constexpr const char* kWifiApPass = "protomag1";
static constexpr uint8_t  kWifiApChannel = 1U;
static constexpr uint8_t  kWifiApMaxClients = 1U;
static constexpr uint16_t kWifiTcpPort = 3333U;

/** 1 gauss = 100 microtesla. Wire unit is uT. */
static constexpr float kGaussToUt = 100.0f;

static inline i2c_cfg_t makeMagI2cCfg(void)
{
    i2c_cfg_t cfg;
    cfg.port    = eI2cPort0;
    cfg.sda_pin = kPinMagSda;
    cfg.scl_pin = kPinMagScl;
    cfg.clk_hz  = kMagI2cHz;
    cfg.enable_internal_pullup = false;
    return cfg;
}

static inline qmc5883p_cfg_t makeQmc5883pCfg(void)
{
    qmc5883p_cfg_t cfg;
    cfg.addr7 = kQmcAddr7;
    cfg.range = qmc5883p_regs::eQmcRange8Ga;
    cfg.set_reset = qmc5883p_regs::eQmcSetResetOn;
    applyQmcRate200(cfg);
    return cfg;
}

static inline sd_cfg_t makeSdCfg(void)
{
    sd_cfg_t cfg;
    cfg.host = eSdSpiHost2;
    cfg.mosi_pin = kPinSdMosi;
    cfg.miso_pin = kPinSdMiso;
    cfg.sclk_pin = kPinSdSck;
    cfg.cs_pin = kPinSdCs;
    cfg.format_if_mount_failed = false;
    return cfg;
}

} /* namespace proto_cfg */

#endif /* CONFIG_HPP */
