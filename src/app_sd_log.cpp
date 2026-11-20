/**
 * @file        app_sd_log.cpp
 * @brief       Session binary writer for mag samples and FFT records
 */

#include "app_sd_log.hpp"

#include "config.hpp"
#include "sd_api.hpp"

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_log.h"

static const char* TAG = "APP_SD";
static constexpr size_t kDirLen = 32U;
static constexpr size_t kPathLen = 48U;
struct mag_rec_t {
    uint32_t t_ms;
    float x_ut;
    float y_ut;
    float z_ut;
    float rate_hz;
};

struct fft_rec_hdr_t {
    uint32_t t_ms;
    float rate_hz;
    uint16_t bins;
    uint16_t reserved;
};

static constexpr size_t kMagBurstCount = 16U;
static_assert(sizeof(mag_rec_t) == 20U, "mag record size");
static_assert(sizeof(fft_rec_hdr_t) == 12U, "fft header size");

static SdCard s_card(proto_cfg::makeSdCfg());
static bool s_card_present = false;
static FILE* s_mag = nullptr;
static FILE* s_fft = nullptr;
static char s_dir[kDirLen] = {};
static uint32_t s_samples = 0U;
// Internal DRAM (BSS). Do not allocate this buffer on the heap or in PSRAM.
static mag_rec_t s_mag_burst[kMagBurstCount];
static uint8_t s_mag_burst_count = 0U;

// Write the RAM block to the FILE buffer. app_sd_sync flushes that buffer.
static esp_err_t writeMagBurstFile(void)
{
    if (s_mag_burst_count == 0U) {
        return ESP_OK;
    }
    if (s_mag == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const size_t bytes = sizeof(mag_rec_t) * s_mag_burst_count;
    const size_t wrote = fwrite(s_mag_burst, 1U, bytes, s_mag);
    if (wrote != bytes) {
        ESP_LOGW(TAG, "mag burst write failed");
        return ESP_FAIL;
    }
    s_mag_burst_count = 0U;
    return ESP_OK;
}

static esp_err_t fsyncFile(FILE* file)
{
    if (file == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const int fd = fileno(file);
    if (fd < 0) {
        return ESP_FAIL;
    }
    if (fsync(fd) != 0) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

static esp_err_t writeMagBurst(uint32_t t_ms, float x_ut, float y_ut, float z_ut, float rate_hz)
{
    if (s_mag_burst_count >= kMagBurstCount) {
        const esp_err_t err = writeMagBurstFile();
        if (err != ESP_OK) {
            return err;
        }
    }
    mag_rec_t& rec = s_mag_burst[s_mag_burst_count];
    rec.t_ms = t_ms;
    rec.x_ut = x_ut;
    rec.y_ut = y_ut;
    rec.z_ut = z_ut;
    rec.rate_hz = rate_hz;
    s_mag_burst_count++;
    if (s_mag_burst_count >= kMagBurstCount) {
        return writeMagBurstFile();
    }
    return ESP_OK;
}

static esp_err_t readSeq(uint32_t& seq)
{
    seq = 1U;
    FILE* file = fopen("/sdcard/SEQ.TXT", "r");
    if (file == nullptr) {
        return ESP_OK;
    }
    unsigned long value = 1U;
    if (fscanf(file, "%lu", &value) != 1) {
        value = 1U;
    }
    fclose(file);
    if (value == 0U || value > 9999U) {
        value = 1U;
    }
    seq = static_cast<uint32_t>(value);
    return ESP_OK;
}

static void writeSeq(uint32_t seq)
{
    FILE* file = fopen("/sdcard/SEQ.TXT", "w");
    if (file == nullptr) {
        ESP_LOGW(TAG, "SEQ.TXT write failed");
        return;
    }
    fprintf(file, "%lu\n", static_cast<unsigned long>(seq));
    fclose(file);
}

esp_err_t app_sd_init(void)
{
    const esp_err_t err = s_card.init();
    if (err != ESP_OK) {
        s_card_present = false;
        ESP_LOGW(TAG, "microSD not found: %s", esp_err_to_name(err));
        return err;
    }
    s_card_present = true;
    return ESP_OK;
}

esp_err_t app_sd_start_session(void)
{
    if (!s_card_present) {
        return ESP_OK;
    }
    if (s_mag != nullptr) {
        return ESP_OK;
    }
    uint32_t seq = 1U;
    (void)readSeq(seq);
    snprintf(s_dir, sizeof(s_dir), "/sdcard/s%04lu", static_cast<unsigned long>(seq));
    if (mkdir(s_dir, 0775) != 0 && errno != EEXIST) {
        ESP_LOGE(TAG, "mkdir %s failed", s_dir);
        return ESP_FAIL;
    }
    writeSeq(seq + 1U);

    char path[kPathLen];
    snprintf(path, sizeof(path), "%s/mag.bin", s_dir);
    s_mag = fopen(path, "wb");
    if (s_mag == nullptr) {
        ESP_LOGE(TAG, "open %s failed", path);
        return ESP_FAIL;
    }
    if (fwrite("MAGBIN01", 1U, 8U, s_mag) != 8U) {
        fclose(s_mag);
        s_mag = nullptr;
        return ESP_FAIL;
    }

    snprintf(path, sizeof(path), "%s/fft.bin", s_dir);
    s_fft = fopen(path, "wb");
    if (s_fft == nullptr) {
        ESP_LOGE(TAG, "open %s failed", path);
        fclose(s_mag);
        s_mag = nullptr;
        return ESP_FAIL;
    }
    if (fwrite("FFTBIN01", 1U, 8U, s_fft) != 8U) {
        fclose(s_fft);
        fclose(s_mag);
        s_fft = nullptr;
        s_mag = nullptr;
        return ESP_FAIL;
    }
    s_mag_burst_count = 0U;
    s_samples = 0U;
    ESP_LOGI(TAG, "session %s open", s_dir);
    return ESP_OK;
}

esp_err_t app_sd_write_mag(uint32_t t_ms, float x_ut, float y_ut, float z_ut, float rate_hz)
{
    if (!s_card_present) {
        return ESP_OK;
    }
    if (s_mag == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const esp_err_t err = writeMagBurst(t_ms, x_ut, y_ut, z_ut, rate_hz);
    if (err != ESP_OK) {
        return err;
    }
    s_samples++;
    return ESP_OK;
}

esp_err_t app_sd_write_fft(uint32_t t_ms,
                           float rate_hz,
                           const float* mx,
                           const float* my,
                           const float* mz,
                           const float* mabs,
                           uint16_t bins)
{
    if (!s_card_present) {
        return ESP_OK;
    }
    if (s_fft == nullptr || mx == nullptr || my == nullptr ||
        mz == nullptr || mabs == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    fft_rec_hdr_t hdr = {};
    hdr.t_ms = t_ms;
    hdr.rate_hz = rate_hz;
    hdr.bins = bins;
    if (fwrite(&hdr, 1U, sizeof(hdr), s_fft) != sizeof(hdr)) {
        return ESP_FAIL;
    }
    const size_t axis_bytes = sizeof(float) * bins;
    if (fwrite(mx, 1U, axis_bytes, s_fft) != axis_bytes ||
        fwrite(my, 1U, axis_bytes, s_fft) != axis_bytes ||
        fwrite(mz, 1U, axis_bytes, s_fft) != axis_bytes ||
        fwrite(mabs, 1U, axis_bytes, s_fft) != axis_bytes) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t app_sd_sync(void)
{
    if (!s_card_present) {
        return ESP_OK;
    }
    if (s_mag == nullptr || s_fft == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    const esp_err_t burst_err = writeMagBurstFile();
    if (burst_err != ESP_OK) {
        return burst_err;
    }
    if (fflush(s_mag) != 0) {
        ESP_LOGW(TAG, "mag fflush failed");
        return ESP_FAIL;
    }
    if (fflush(s_fft) != 0) {
        ESP_LOGW(TAG, "fft fflush failed");
        return ESP_FAIL;
    }
    if (fsyncFile(s_mag) != ESP_OK) {
        ESP_LOGW(TAG, "mag fsync failed");
        return ESP_FAIL;
    }
    if (fsyncFile(s_fft) != ESP_OK) {
        ESP_LOGW(TAG, "fft fsync failed");
        return ESP_FAIL;
    }
    return ESP_OK;
}

void app_sd_stop_session(void)
{
    if (!s_card_present) {
        return;
    }
    if (s_mag != nullptr || s_fft != nullptr) {
        if (app_sd_sync() != ESP_OK) {
            ESP_LOGW(TAG, "sync before close failed");
        }
    }
    if (s_mag != nullptr) {
        fclose(s_mag);
        s_mag = nullptr;
    }
    s_mag_burst_count = 0U;
    if (s_fft != nullptr) {
        fclose(s_fft);
        s_fft = nullptr;
    }
    if (s_dir[0] == '\0') {
        return;
    }
    ESP_LOGI(TAG, "session %s/mag.bin %s/fft.bin samples=%lu",
             s_dir, s_dir, static_cast<unsigned long>(s_samples));
}
