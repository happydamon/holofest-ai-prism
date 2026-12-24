#include "holofest_rtc.h"

#include <cstdlib>
#include <cstring>
#include <esp_log.h>
#include <sys/time.h>

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestRtc";
constexpr uint8_t kPcf85063Addr = 0x51;
constexpr uint8_t kRegSeconds = 0x04;
constexpr int kMinValidYear = 2024;
}  // namespace

HoloFestRtc::~HoloFestRtc() {
    if (dev_ != nullptr) {
        i2c_master_bus_rm_device(dev_);
        dev_ = nullptr;
    }
}

uint8_t HoloFestRtc::BcdToDec(uint8_t bcd) {
    return static_cast<uint8_t>(((bcd >> 4) * 10) + (bcd & 0x0F));
}

uint8_t HoloFestRtc::DecToBcd(uint8_t dec) {
    return static_cast<uint8_t>(((dec / 10) << 4) | (dec % 10));
}

void HoloFestRtc::EnsureDefaultTimezone() {
    // xiaozhi's Ota::CheckVersion() already adds server timezone_offset (+8h) directly into
    // settimeofday() tv_sec and expects TZ=UTC0 (matching LvglDisplay::UpdateStatusBar()).
    // Never set TZ=CST-8 here, otherwise localtime_r() would double-add +8 hours!
}

bool HoloFestRtc::Initialize(i2c_master_bus_handle_t i2c_bus) {
    if (i2c_bus == nullptr) {
        return false;
    }
    if (i2c_master_probe(i2c_bus, kPcf85063Addr, 50) != ESP_OK) {
        ESP_LOGW(kTag, "PCF85063 RTC not detected at 0x%02X", kPcf85063Addr);
        return false;
    }
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = kPcf85063Addr;
    cfg.scl_speed_hz = 400 * 1000;
    if (i2c_master_bus_add_device(i2c_bus, &cfg, &dev_) != ESP_OK || dev_ == nullptr) {
        ESP_LOGW(kTag, "Failed to attach PCF85063 device handle");
        return false;
    }
    ready_ = true;
    ESP_LOGI(kTag, "PCF85063 RTC attached on shared I2C bus");
    return true;
}

bool HoloFestRtc::RestoreSystemTimeIfUnset() {
    if (!ready_ || dev_ == nullptr) {
        return false;
    }

    time_t now = std::time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    if (tm_now.tm_year + 1900 >= kMinValidYear) {
        return true;
    }

    uint8_t reg = kRegSeconds;
    uint8_t raw[7] = {};
    if (i2c_master_transmit_receive(dev_, &reg, 1, raw, sizeof(raw), 50) != ESP_OK) {
        ESP_LOGW(kTag, "PCF85063 read failed");
        return false;
    }
    if ((raw[0] & 0x80) != 0) {
        ESP_LOGW(kTag, "PCF85063 OS flag set; waiting for server time sync");
        return false;
    }

    struct tm rtc_tm = {};
    rtc_tm.tm_sec = BcdToDec(raw[0] & 0x7F);
    rtc_tm.tm_min = BcdToDec(raw[1] & 0x7F);
    rtc_tm.tm_hour = BcdToDec(raw[2] & 0x3F);
    rtc_tm.tm_mday = BcdToDec(raw[3] & 0x3F);
    rtc_tm.tm_wday = raw[4] & 0x07;
    rtc_tm.tm_mon = static_cast<int>(BcdToDec(raw[5] & 0x1F)) - 1;
    rtc_tm.tm_year = 100 + static_cast<int>(BcdToDec(raw[6]));

    if (rtc_tm.tm_year + 1900 < kMinValidYear || rtc_tm.tm_mon < 0 || rtc_tm.tm_mon > 11 ||
        rtc_tm.tm_mday < 1 || rtc_tm.tm_mday > 31) {
        return false;
    }

    rtc_tm.tm_isdst = 0;
    time_t epoch = mktime(&rtc_tm);
    if (epoch <= 0) {
        return false;
    }
    struct timeval tv = {.tv_sec = epoch, .tv_usec = 0};
    settimeofday(&tv, nullptr);
    ESP_LOGI(kTag, "Restored local time from PCF85063: %04d-%02d-%02d %02d:%02d:%02d",
             rtc_tm.tm_year + 1900, rtc_tm.tm_mon + 1, rtc_tm.tm_mday, rtc_tm.tm_hour,
             rtc_tm.tm_min, rtc_tm.tm_sec);
    return true;
}

bool HoloFestRtc::SyncFromSystemTime() {
    if (!ready_ || dev_ == nullptr) {
        return false;
    }
    time_t now = std::time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    const int year = tm_now.tm_year + 1900;
    if (year < kMinValidYear || year > 2099) {
        return false;
    }

    // Re-sync PCF85063 if not synced yet OR if server time corrected an earlier +8h offset.
    if (synced_this_boot_) {
        uint8_t reg = kRegSeconds;
        uint8_t raw[7] = {};
        if (i2c_master_transmit_receive(dev_, &reg, 1, raw, sizeof(raw), 50) == ESP_OK &&
            (raw[0] & 0x80) == 0) {
            const int rtc_h = BcdToDec(raw[2] & 0x3F);
            const int rtc_m = BcdToDec(raw[1] & 0x7F);
            if (rtc_h == tm_now.tm_hour && std::abs(rtc_m - tm_now.tm_min) <= 1) {
                return true;
            }
        }
    }

    uint8_t buf[8] = {};
    buf[0] = kRegSeconds;
    buf[1] = DecToBcd(static_cast<uint8_t>(tm_now.tm_sec)) & 0x7F;
    buf[2] = DecToBcd(static_cast<uint8_t>(tm_now.tm_min));
    buf[3] = DecToBcd(static_cast<uint8_t>(tm_now.tm_hour));
    buf[4] = DecToBcd(static_cast<uint8_t>(tm_now.tm_mday));
    buf[5] = static_cast<uint8_t>(tm_now.tm_wday & 0x07);
    buf[6] = DecToBcd(static_cast<uint8_t>(tm_now.tm_mon + 1));
    buf[7] = DecToBcd(static_cast<uint8_t>(year - 2000));

    if (i2c_master_transmit(dev_, buf, sizeof(buf), 50) != ESP_OK) {
        ESP_LOGW(kTag, "PCF85063 write failed");
        return false;
    }
    synced_this_boot_ = true;
    ESP_LOGI(kTag, "Synced PCF85063 RTC: %04d-%02d-%02d %02d:%02d:%02d", year, tm_now.tm_mon + 1,
             tm_now.tm_mday, tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);
    return true;
}

}  // namespace holofest
