#include "motion_trigger.h"

#include <algorithm>
#include <cmath>

#include <esp_log.h>
#include <esp_timer.h>

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestMotion";

// QMI8658 I2C addresses (SA0=1 -> 0x6B, SA0=0 -> 0x6A)
constexpr uint8_t kQmiAddrHigh = 0x6B;
constexpr uint8_t kQmiAddrLow = 0x6A;
constexpr uint8_t kRegWhoAmI = 0x00;
constexpr uint8_t kQmiWhoAmIVal = 0x05;
constexpr uint8_t kRegCtrl1 = 0x02;
constexpr uint8_t kRegCtrl2 = 0x03;  // Accelerometer settings
constexpr uint8_t kRegCtrl5 = 0x06;  // Low-pass filter config (0x07 = 13.37% ODR -> ~67Hz @ 500Hz)
constexpr uint8_t kRegCtrl7 = 0x08;  // Sensor enable (bit 0 = Accel, bit 1 = Gyro)
constexpr uint8_t kRegAxL = 0x35;    // AX_L..AZ_H (6 bytes burst)

constexpr int kPollIntervalMs = 10;          // 100 Hz polling (catches 5-20ms glass tap impulses!)
constexpr int kWarmupSamples = 30;           // 300ms settling on boot/enable
constexpr int64_t kDebounceMs = 115;         // Ignore ringing immediately after impact
constexpr int64_t kDoubleTapMinMs = 125;     // Minimum gap between two deliberate taps
constexpr int64_t kDoubleTapMaxMs = 450;     // Max window for second tap
constexpr int64_t kDoubleTapCooldownMs = 540;
constexpr int64_t kSingleTapCooldownMs = 150;  // Fast responsive tap bursts
}  // namespace

MotionTrigger::~MotionTrigger() {
    Stop();
    if (dev_ != nullptr) {
        i2c_master_bus_rm_device(dev_);
        dev_ = nullptr;
    }
}

bool MotionTrigger::WriteReg(uint8_t reg, uint8_t val) {
    if (dev_ == nullptr) return false;
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev_, buf, sizeof(buf), 50) == ESP_OK;
}

bool MotionTrigger::ReadRegs(uint8_t reg, uint8_t* buf, size_t len) {
    if (dev_ == nullptr) return false;
    return i2c_master_transmit_receive(dev_, &reg, 1, buf, len, 50) == ESP_OK;
}

bool MotionTrigger::Initialize(i2c_master_bus_handle_t i2c_bus, TapCallback on_tap,
                               TapCallback on_double_tap) {
    on_tap_ = std::move(on_tap);
    on_double_tap_ = std::move(on_double_tap);

    if (i2c_bus == nullptr) {
        return false;
    }

    uint8_t found_addr = 0;
    for (uint8_t addr : {kQmiAddrHigh, kQmiAddrLow}) {
        if (i2c_master_probe(i2c_bus, addr, 50) == ESP_OK) {
            found_addr = addr;
            break;
        }
    }
    if (found_addr == 0) {
        ESP_LOGW(kTag, "QMI8658 IMU not detected on shared I2C bus (0x6B/0x6A)");
        return false;
    }

    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = found_addr;
    cfg.scl_speed_hz = 400 * 1000;
    if (i2c_master_bus_add_device(i2c_bus, &cfg, &dev_) != ESP_OK || dev_ == nullptr) {
        ESP_LOGW(kTag, "Failed to add QMI8658 handle at 0x%02X", found_addr);
        return false;
    }

    uint8_t whoami = 0;
    if (!ReadRegs(kRegWhoAmI, &whoami, 1) || whoami != kQmiWhoAmIVal) {
        ESP_LOGW(kTag, "Unexpected QMI8658 WHO_AM_I=0x%02X (expected 0x05)", whoami);
        i2c_master_bus_rm_device(dev_);
        dev_ = nullptr;
        return false;
    }

    // CTRL1: auto-increment address (bit 6 = 1), little-endian (bit 5 = 0)
    WriteReg(kRegCtrl1, 0x40);
    // CTRL2: Accelerometer +/-2g full scale (bits 6:4 = 000 -> 16384 LSB/g)
    //        ODR = 500Hz (bits 3:0 = 0100) for crisp oversampled tap detection.
    WriteReg(kRegCtrl2, 0x04);
    // CTRL5: Enable Accel LPF at 13.37% of ODR (~67Hz @ 500Hz): slashes thermal noise ~3x
    //        while passing 15-60Hz glass-prism tap shockwaves at full amplitude!
    WriteReg(kRegCtrl5, 0x07);
    // CTRL7: Enable Accelerometer ONLY (bit 0 = 1), keep Gyro disabled (stationary ornament).
    WriteReg(kRegCtrl7, 0x01);

    ready_ = true;
    ESP_LOGI(kTag, "QMI8658 ready at 0x%02X (+/-2g @ 500Hz + 67Hz LPF, 100Hz prism-tap monitor)",
             found_addr);
    return true;
}

void MotionTrigger::SetSensitivity(int sensitivity) {
    sensitivity_.store(std::clamp(sensitivity, 1, 10));
}

void MotionTrigger::Start() {
    if (!ready_ || running_.exchange(true)) {
        return;
    }
    if (xTaskCreate(TaskEntry, "holo_tap", 3072, this, 2, &task_handle_) != pdPASS) {
        running_.store(false);
        task_handle_ = nullptr;
        ESP_LOGE(kTag, "Failed to create QMI8658 tap monitor task");
    }
}

void MotionTrigger::Stop() { running_.store(false); }

void MotionTrigger::TaskEntry(void* arg) {
    auto* self = static_cast<MotionTrigger*>(arg);
    self->PollLoop();
    self->task_handle_ = nullptr;
    vTaskDelete(nullptr);
}

bool MotionTrigger::ReadAccelXYZ(float& ax_g, float& ay_g, float& az_g) {
    uint8_t raw[6] = {};
    if (!ReadRegs(kRegAxL, raw, sizeof(raw))) {
        return false;
    }
    const int16_t rx = static_cast<int16_t>((static_cast<uint16_t>(raw[1]) << 8) | raw[0]);
    const int16_t ry = static_cast<int16_t>((static_cast<uint16_t>(raw[3]) << 8) | raw[2]);
    const int16_t rz = static_cast<int16_t>((static_cast<uint16_t>(raw[5]) << 8) | raw[4]);
    // At +/-2g full scale, sensitivity is 16384 LSB/g.
    constexpr float kScale = 1.0f / 16384.0f;
    ax_g = static_cast<float>(rx) * kScale;
    ay_g = static_cast<float>(ry) * kScale;
    az_g = static_cast<float>(rz) * kScale;
    return true;
}

void MotionTrigger::PollLoop() {
    float bx = 0.0f, by = 0.0f, bz = 1.0f;
    float px = 0.0f, py = 0.0f, pz = 1.0f;
    float noise_floor = 0.003f;
    bool init = false;
    int warmup = kWarmupSamples;
    bool armed = true;
    int quiet_count = 0;

    int64_t last_tap_ms = 0;
    int64_t last_spike_ms = 0;
    int64_t cooldown_until_ms = 0;
    uint32_t tap_seq = 0;

    while (running_.load()) {
        vTaskDelay(pdMS_TO_TICKS(kPollIntervalMs));
        if (!enabled_.load()) {
            last_tap_ms = 0;
            init = false;
            warmup = kWarmupSamples;
            armed = true;
            quiet_count = 0;
            continue;
        }

        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        if (!ReadAccelXYZ(ax, ay, az)) {
            continue;
        }

        const int64_t now_ms = esp_timer_get_time() / 1000;
        if (!init) {
            bx = px = ax;
            by = py = ay;
            bz = pz = az;
            init = true;
            warmup = kWarmupSamples;
            armed = true;
            quiet_count = 0;
            continue;
        }

        // High-pass stationary shock & frame-to-frame jerk (rejects slow tilt, catches sharp taps!)
        const float dx = ax - bx;
        const float dy = ay - by;
        const float dz = az - bz;
        const float hp_g = std::sqrt(dx * dx + dy * dy + dz * dz);

        const float jx = ax - px;
        const float jy = ay - py;
        const float jz = az - pz;
        const float jerk_g = std::sqrt(jx * jx + jy * jy + jz * jz);

        // CRITICAL: Always update baseline & prev sample UNCONDITIONALLY so shifting/repositioning
        // the prism by a few degrees can NEVER latch up the detector into an infinite tap loop!
        bx = bx * 0.84f + ax * 0.16f;
        by = by * 0.84f + ay * 0.16f;
        bz = bz * 0.84f + az * 0.16f;
        px = ax;
        py = ay;
        pz = az;

        const float impulse_g = std::max(jerk_g, hp_g * 0.85f);

        if (warmup > 0) {
            --warmup;
            noise_floor = std::clamp(noise_floor * 0.90f + impulse_g * 0.10f, 0.0012f, 0.015f);
            if (warmup == 0) {
                const int s0 = std::clamp(sensitivity_.load(), 1, 10);
                ESP_LOGI(kTag, "QMI8658 quiet baseline settled: noise=%.4fg (sens=%d)",
                         noise_floor, s0);
            }
            continue;
        }

        // Calibrated for 160g glass prism + 67Hz hardware LPF:
        // sens=1 -> 0.095g, sens=6 (default) -> 0.028g, sens=10 -> 0.010g
        static constexpr float kThreshTable[10] = {
            0.095f, 0.078f, 0.062f, 0.048f, 0.038f,
            0.028f, 0.022f, 0.017f, 0.013f, 0.010f,
        };
        const int sens = std::clamp(sensitivity_.load(), 1, 10);
        const float base_thr = kThreshTable[sens - 1];
        const float eff_thr = std::max(base_thr, noise_floor * 3.6f + 0.0045f);

        // Track ambient desk noise floor whenever below threshold (never freezes)
        if (impulse_g < eff_thr * 1.10f) {
            noise_floor = std::clamp(noise_floor * 0.96f + impulse_g * 0.04f, 0.0012f, 0.015f);
        }

        // Rising-edge re-arming: signal MUST settle below 55% threshold for 30ms before re-firing!
        if (!armed) {
            if (impulse_g < eff_thr * 0.55f) {
                if (++quiet_count >= 3) {
                    armed = true;
                    quiet_count = 0;
                }
            } else {
                quiet_count = 0;
            }
            continue;
        }

        if (now_ms < cooldown_until_ms) {
            continue;
        }

        if (impulse_g >= eff_thr && (now_ms - last_spike_ms) >= kDebounceMs) {
            last_spike_ms = now_ms;
            armed = false;
            quiet_count = 0;
            ++tap_seq;

            // Estimate normalized tap location (-0.75..+0.75) from lateral impulse + varied spread
            const float lat_mag = std::sqrt(dx * dx + dy * dy) + 1e-4f;
            const float dir_x = std::clamp(dx / lat_mag, -1.0f, 1.0f);
            const float dir_y = std::clamp(dy / lat_mag, -1.0f, 1.0f);
            const float golden = static_cast<float>(tap_seq) * 2.39996f;
            const float nx = std::clamp(dir_x * 0.45f + std::cos(golden) * 0.35f, -0.78f, 0.78f);
            const float ny = std::clamp(dir_y * 0.35f - 0.18f + std::sin(golden) * 0.30f, -0.72f, 0.38f);

            const int64_t since_last = now_ms - last_tap_ms;
            if (last_tap_ms > 0 && since_last >= kDoubleTapMinMs && since_last <= kDoubleTapMaxMs) {
                last_tap_ms = 0;
                cooldown_until_ms = now_ms + kDoubleTapCooldownMs;
                ESP_LOGI(kTag, "Prism DoubleTap! impulse=%.4fg (thr=%.4fg, noise=%.4fg)",
                         impulse_g, eff_thr, noise_floor);
                if (on_double_tap_) {
                    on_double_tap_(nx, ny);
                }
            } else {
                // Fire single tap IMMEDIATELY (0ms lag!) so fireworks burst instantaneously!
                last_tap_ms = now_ms;
                cooldown_until_ms = now_ms + kSingleTapCooldownMs;
                ESP_LOGI(kTag, "Prism Tap! impulse=%.4fg (thr=%.4fg, noise=%.4fg, xy=%.2f,%.2f)",
                         impulse_g, eff_thr, noise_floor, nx, ny);
                if (on_tap_) {
                    on_tap_(nx, ny);
                }
            }
        }
    }
}

}  // namespace holofest
