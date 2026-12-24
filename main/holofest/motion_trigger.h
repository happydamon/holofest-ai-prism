#ifndef HOLOFEST_MOTION_TRIGGER_H
#define HOLOFEST_MOTION_TRIGGER_H

#include <atomic>
#include <cstdint>
#include <functional>

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace holofest {

// QMI8658 high-sensitivity stationary tap & double-tap detector tuned for a 160g glass prism
// resting on a desktop AMOLED display.
// - Reuses board's existing I2C bus (NEVER initializes a new I2C bus).
// - Runs a low-priority FreeRTOS task at 100Hz (10ms) with QMI8658 at +/-2g @ 250Hz ODR so short
//   5-15ms finger taps through the 40mm glass prism are captured reliably.
// - Detects ONLY high-frequency impact impulses against a self-calibrating noise floor
//   (NO tilt, NO roll/pitch, NO shake detection).
// - Reports estimated normalized tap coordinates (-1..+1) from lateral impulse direction so
//   fireworks/ripples pop near the tapped region instead of a fixed corner.
class MotionTrigger {
public:
    // norm_x, norm_y in [-1.0, +1.0] indicate estimated tap offset around prism center.
    using TapCallback = std::function<void(float norm_x, float norm_y)>;

    ~MotionTrigger();

    bool Initialize(i2c_master_bus_handle_t i2c_bus, TapCallback on_tap,
                    TapCallback on_double_tap);
    void Start();
    void Stop();

    void SetEnabled(bool enabled) { enabled_.store(enabled); }
    void SetSensitivity(int sensitivity);  // 1..10 (10 = most sensitive)

    bool IsReady() const { return ready_; }
    bool IsEnabled() const { return enabled_.load(); }
    int Sensitivity() const { return sensitivity_.load(); }

private:
    static void TaskEntry(void* arg);
    void PollLoop();
    bool WriteReg(uint8_t reg, uint8_t val);
    bool ReadRegs(uint8_t reg, uint8_t* buf, size_t len);
    bool ReadAccelXYZ(float& ax_g, float& ay_g, float& az_g);

    i2c_master_dev_handle_t dev_ = nullptr;
    TaskHandle_t task_handle_ = nullptr;
    TapCallback on_tap_;
    TapCallback on_double_tap_;

    bool ready_ = false;
    std::atomic<bool> running_{false};
    std::atomic<bool> enabled_{true};
    std::atomic<int> sensitivity_{6};
};

}  // namespace holofest

#endif  // HOLOFEST_MOTION_TRIGGER_H
