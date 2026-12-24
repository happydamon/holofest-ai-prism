#include "holofest_display.h"

#include <algorithm>
#include <cmath>
#include <esp_log.h>

#include "backlight.h"
#include "display.h"

namespace holofest {

namespace {
constexpr const char* kTag = "HoloFestDisplay";
}  // namespace

void HoloFestDisplay::Bind(Display* display, Backlight* backlight,
                           TransformApplyFn transform_apply_fn) {
    display_ = display;
    backlight_ = backlight;
    transform_apply_fn_ = std::move(transform_apply_fn);
}

void HoloFestDisplay::SetDisplayTransform(int rotation_deg, bool mirror_x, bool mirror_y) {
    if (rotation_deg != 0 && rotation_deg != 90 && rotation_deg != 180 && rotation_deg != 270) {
        rotation_deg = 0;
    }
    rotation_deg_ = rotation_deg;
    mirror_x_ = mirror_x;
    mirror_y_ = mirror_y;
    if (transform_apply_fn_) {
        transform_apply_fn_(rotation_deg_, mirror_x_, mirror_y_);
    }
    ESP_LOGI(kTag, "SetDisplayTransform: rot=%d mirror_x=%d mirror_y=%d", rotation_deg_,
             mirror_x_ ? 1 : 0, mirror_y_ ? 1 : 0);
}

void HoloFestDisplay::SetPrismMirror(bool mirror_x, bool mirror_y) {
    SetDisplayTransform(rotation_deg_, mirror_x, mirror_y);
}

void HoloFestDisplay::SetBrightness(uint8_t brightness_percent) {
    brightness_ = static_cast<uint8_t>(std::clamp<int>(brightness_percent, 10, 100));
    if (backlight_ != nullptr) {
        backlight_->SetBrightness(brightness_, true);
    }
}

void HoloFestDisplay::SetBurnInProtection(bool enable) {
    burn_in_protect_ = enable;
}

void HoloFestDisplay::GetBurnInOffset(int64_t now_ms, int& dx, int& dy) const {
    if (!burn_in_protect_) {
        dx = 0;
        dy = 0;
        return;
    }
    // Every 3 minutes (180,000 ms) advance smoothly along an 8-point micro-orbit of radius 3 px.
    // Smooth cosine interpolation prevents jarring jumps while keeping AMOLED wear distributed.
    constexpr double kOrbitPeriodMs = 180000.0 * 4.0;  // full 360 deg in 12 minutes (3 min/quadrant)
    const double phase = (static_cast<double>(now_ms % static_cast<int64_t>(kOrbitPeriodMs)) /
                          kOrbitPeriodMs) *
                         6.283185307179586;
    dx = static_cast<int>(std::lround(3.0 * std::cos(phase)));
    dy = static_cast<int>(std::lround(3.0 * std::sin(phase)));
}

}  // namespace holofest
