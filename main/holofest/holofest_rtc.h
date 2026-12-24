#ifndef HOLOFEST_RTC_H
#define HOLOFEST_RTC_H

#include <ctime>
#include <driver/i2c_master.h>

namespace holofest {

// Lightweight PCF85063A RTC helper reusing the board's existing I2C bus (NO new bus init).
// Restores wall-clock time on offline boot and syncs back once NTP/server time becomes valid.
class HoloFestRtc {
public:
    ~HoloFestRtc();

    // Probe PCF85063 at 0x51 on existing i2c_bus. Safe if chip is absent.
    bool Initialize(i2c_master_bus_handle_t i2c_bus);

    // If system time < 2024 and RTC holds valid time, apply it to system clock.
    bool RestoreSystemTimeIfUnset();

    // Write current system time into PCF85063 (call after NTP/server time sync).
    bool SyncFromSystemTime();

    bool IsReady() const { return ready_; }

private:
    static uint8_t BcdToDec(uint8_t bcd);
    static uint8_t DecToBcd(uint8_t dec);
    static void EnsureDefaultTimezone();

    i2c_master_dev_handle_t dev_ = nullptr;
    bool ready_ = false;
    bool synced_this_boot_ = false;
};

}  // namespace holofest

#endif  // HOLOFEST_RTC_H
