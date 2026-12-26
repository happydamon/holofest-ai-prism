#include "holo_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>

#include <esp_heap_caps.h>
#include <esp_log.h>

namespace holofest {

namespace {

constexpr const char* kTag = "HoloRenderer";
constexpr float kPi = 3.14159265f;
constexpr float kTwoPi = 6.28318530f;

constexpr uint8_t kGlowKernel5[25] = {
     8,  24,  40,  24,   8,
    24,  92, 152,  92,  24,
    40, 152, 255, 152,  40,
    24,  92, 152,  92,  24,
     8,  24,  40,  24,   8,
};

// ==================== Anti-Aliased Grayscale Sprites (Flash ROM, 0 RAM) ====================

constexpr uint8_t kSpriteSnowflake15[15 * 15] = {
      0,   0,   0,   0,   0,   0,  32, 168,  32,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,  48, 120, 235, 120,  48,   0,   0,   0,   0,   0,
      0,   0,  40,  16,   0,   0,  84, 210,  84,   0,   0,  16,  40,   0,   0,
      0, 128, 195,  90,  24,   0,  36, 185,  36,   0,  24,  90, 195, 128,   0,
      0,  28,  95, 190, 130,  42,  24, 190,  24,  42, 130, 190,  95,  28,   0,
      0,   0,  24,  70, 155, 215, 145, 220, 145, 215, 155,  70,  24,   0,   0,
      0,   0,   0,   0,  35, 150, 240, 255, 240, 150,  35,   0,   0,   0,   0,
      0,   0,   0,   0,   0,  75, 220, 255, 220,  75,   0,   0,   0,   0,   0,
      0,   0,   0,   0,  35, 150, 240, 255, 240, 150,  35,   0,   0,   0,   0,
      0,   0,  24,  70, 155, 215, 145, 220, 145, 215, 155,  70,  24,   0,   0,
      0,  28,  95, 190, 130,  42,  24, 190,  24,  42, 130, 190,  95,  28,   0,
      0, 128, 195,  90,  24,   0,  36, 185,  36,   0,  24,  90, 195, 128,   0,
      0,   0,  40,  16,   0,   0,  84, 210,  84,   0,   0,  16,  40,   0,   0,
      0,   0,   0,   0,   0,  48, 120, 235, 120,  48,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,  32, 168,  32,   0,   0,   0,   0,   0,   0,
};

constexpr uint8_t kSpriteSnowflake9[9 * 9] = {
      0,   0,   0,  24, 185,  24,   0,   0,   0,
      0,  96,  32,  48, 225,  48,  32,  96,   0,
      0,  48, 185,  96, 195,  96, 185,  48,   0,
      0,   0,  80, 215, 255, 215,  80,   0,   0,
      0,   0,  40, 185, 255, 185,  40,   0,   0,
      0,   0,  80, 215, 255, 215,  80,   0,   0,
      0,  48, 185,  96, 195,  96, 185,  48,   0,
      0,  96,  32,  48, 225,  48,  32,  96,   0,
      0,   0,   0,  24, 185,  24,   0,   0,   0,
};

constexpr uint8_t kSpritePetal11[11 * 11] = {
      0,   0,   0,  36, 145, 180, 145,  36,   0,   0,   0,
      0,   0,  20, 110, 220, 240, 220, 110,  20,   0,   0,
      0,  95, 185, 145, 185, 215, 185, 145, 185,  95,   0,
     75, 210, 240, 200, 155, 205, 155, 200, 240, 210,  75,
     65, 195, 235, 220, 210, 255, 210, 220, 235, 195,  65,
      0,  80, 165, 205, 245, 255, 245, 205, 165,  80,   0,
      0,  30, 130, 215, 235, 215, 235, 215, 130,  30,   0,
      0,  85, 215, 240, 175,  70, 175, 240, 215,  85,   0,
      0, 120, 235, 225, 110,   0, 110, 225, 235, 120,   0,
      0,  55, 150, 115,  24,   0,  24, 115, 150,  55,   0,
      0,   0,  24,   0,   0,   0,   0,   0,  24,   0,   0,
};

constexpr uint8_t kSpriteMaple13[13 * 13] = {
      0,   0,   0,   0,   0,  28, 190,  28,   0,   0,   0,   0,   0,
      0,   0,   0,   0,  32, 135, 235, 135,  32,   0,   0,   0,   0,
      0,  24,  10,   0,  75, 200, 250, 200,  75,   0,  10,  24,   0,
      0,  95, 165,  65, 115, 220, 255, 220, 115,  65, 165,  95,   0,
     48, 185, 235, 195, 185, 230, 255, 230, 185, 195, 235, 185,  48,
      0, 110, 205, 240, 235, 245, 255, 245, 235, 240, 205, 110,   0,
      0,  24, 130, 215, 245, 255, 255, 255, 245, 215, 130,  24,   0,
      0,  75, 185, 225, 235, 250, 255, 250, 235, 225, 185,  75,   0,
      0,  36, 120, 165, 195, 235, 255, 235, 195, 165, 120,  36,   0,
      0,   0,  16,  55,  95, 165, 220, 165,  95,  55,  16,   0,   0,
      0,   0,   0,   0,   0,  40, 195,  40,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0, 155,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,  90,   0,   0,   0,   0,   0,   0,
};

constexpr uint8_t kSpriteGinkgo13[13 * 13] = {
      0,   0,  24,  95, 135,  48,   0,  48, 135,  95,  24,   0,   0,
      0,  48, 165, 225, 235, 155,  32, 155, 235, 225, 165,  48,   0,
     28, 155, 230, 250, 245, 210, 110, 210, 245, 250, 230, 155,  28,
     65, 200, 245, 255, 250, 235, 195, 235, 250, 255, 245, 200,  65,
     48, 185, 235, 255, 255, 250, 240, 250, 255, 255, 235, 185,  48,
      0, 105, 195, 240, 255, 255, 255, 255, 255, 240, 195, 105,   0,
      0,  24, 110, 190, 240, 255, 255, 255, 240, 190, 110,  24,   0,
      0,   0,  28, 105, 195, 245, 255, 245, 195, 105,  28,   0,   0,
      0,   0,   0,  24, 105, 210, 255, 210, 105,  24,   0,   0,   0,
      0,   0,   0,   0,  24, 110, 230, 110,  24,   0,   0,   0,   0,
      0,   0,   0,   0,   0,  24, 185,  24,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0, 140,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,  85,   0,   0,   0,   0,   0,   0,
};

constexpr uint8_t kSpriteStar13[13 * 13] = {
      0,   0,   0,   0,   0,   0,  95,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,  16, 155,  16,   0,   0,   0,   0,   0,
      0,   0,  28,   0,   0,  32, 200,  32,   0,   0,  28,   0,   0,
      0,   0,   0,  68,  18,  58, 235,  58,  18,  68,   0,   0,   0,
      0,   0,   0,  18, 128, 130, 250, 130, 128,  18,   0,   0,   0,
      0,  16,  32,  58, 130, 225, 255, 225, 130,  58,  32,  16,   0,
     95, 155, 200, 235, 250, 255, 255, 255, 250, 235, 200, 155,  95,
      0,  16,  32,  58, 130, 225, 255, 225, 130,  58,  32,  16,   0,
      0,   0,   0,  18, 128, 130, 250, 130, 128,  18,   0,   0,   0,
      0,   0,   0,  68,  18,  58, 235,  58,  18,  68,   0,   0,   0,
      0,   0,  28,   0,   0,  32, 200,  32,   0,   0,  28,   0,   0,
      0,   0,   0,   0,   0,  16, 155,  16,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,  95,   0,   0,   0,   0,   0,   0,
};

constexpr uint8_t kSpriteHeart11[11 * 11] = {
      0,   0,  48, 120,  48,   0,  48, 120,  48,   0,   0,
      0, 110, 225, 255, 215,  90, 215, 255, 225, 110,   0,
     55, 220, 255, 255, 255, 225, 255, 255, 255, 220,  55,
     65, 225, 255, 255, 255, 255, 255, 255, 255, 225,  65,
     28, 175, 245, 255, 255, 255, 255, 255, 245, 175,  28,
      0,  85, 205, 250, 255, 255, 255, 250, 205,  85,   0,
      0,  16, 115, 220, 255, 255, 255, 220, 115,  16,   0,
      0,   0,  28, 130, 230, 255, 230, 130,  28,   0,   0,
      0,   0,   0,  36, 150, 240, 150,  36,   0,   0,   0,
      0,   0,   0,   0,  48, 170,  48,   0,   0,   0,   0,
      0,   0,   0,   0,   0,  55,   0,   0,   0,   0,   0,
};

constexpr uint8_t kSpriteCoin11[11 * 11] = {
      0,   0,   0,  55, 145, 185, 145,  55,   0,   0,   0,
      0,   0, 125, 225, 255, 255, 255, 225, 125,   0,   0,
      0, 125, 245, 255, 235, 225, 235, 255, 245, 125,   0,
     55, 225, 255, 225, 110,  90, 110, 225, 255, 225,  55,
    145, 255, 235, 110,   0,   0,   0, 110, 235, 255, 145,
    185, 255, 225,  90,   0,   0,   0,  90, 225, 255, 185,
    145, 255, 235, 110,   0,   0,   0, 110, 235, 255, 145,
     55, 225, 255, 225, 110,  90, 110, 225, 255, 225,  55,
      0, 125, 245, 255, 235, 225, 235, 255, 245, 125,   0,
      0,   0, 125, 225, 255, 255, 255, 225, 125,   0,   0,
      0,   0,   0,  55, 145, 185, 145,  55,   0,   0,   0,
};

constexpr uint8_t kSpriteGhost15[15 * 15] = {
      0,   0,   0,   0,   0,  55, 130, 160, 130,  55,   0,   0,   0,   0,   0,
      0,   0,   0,  36, 125, 200, 235, 245, 235, 200, 125,  36,   0,   0,   0,
      0,   0,  48, 155, 225, 245, 250, 250, 250, 245, 225, 155,  48,   0,   0,
      0,  28, 140, 220, 245, 240, 240, 245, 240, 240, 245, 220, 140,  28,   0,
      0,  65, 185, 235, 180,  40, 185, 240, 185,  40, 180, 235, 185,  65,   0,
      0,  90, 205, 235, 110,   0, 165, 235, 165,   0, 110, 235, 205,  90,   0,
      0, 105, 215, 235, 195,  85, 210, 235, 210,  85, 195, 235, 215, 105,   0,
      0, 105, 215, 235, 235, 225, 220, 210, 220, 225, 235, 235, 215, 105,   0,
      0,  95, 200, 225, 225, 215, 140, 100, 140, 215, 225, 225, 200,  95,   0,
      0,  80, 185, 210, 210, 200, 195, 190, 195, 200, 210, 210, 185,  80,   0,
      0,  65, 165, 195, 195, 185, 180, 180, 180, 185, 195, 195, 165,  65,   0,
      0,  48, 140, 175, 165, 140, 160, 175, 160, 140, 165, 175, 140,  48,   0,
      0,  36, 120, 140,  95,  45, 120, 155, 120,  45,  95, 140, 120,  36,   0,
      0,  20,  85,  60,  16,   0,  65, 105,  65,   0,  16,  60,  85,  20,   0,
      0,   0,  32,   0,   0,   0,   0,  40,   0,   0,   0,   0,  32,   0,   0,
};

inline void UnpackRgb(uint32_t rgb, uint8_t& r, uint8_t& g, uint8_t& b) {
    r = static_cast<uint8_t>((rgb >> 16) & 0xFFu);
    g = static_cast<uint8_t>((rgb >> 8) & 0xFFu);
    b = static_cast<uint8_t>(rgb & 0xFFu);
}

}  // namespace

HoloRenderer::~HoloRenderer() { Shutdown(); }

bool HoloRenderer::Initialize() {
    if (IsReady()) return true;

    for (int i = 0; i < kTrigN; ++i) {
        sin_lut_[i] = std::sin(static_cast<float>(i) * (kTwoPi / static_cast<float>(kTrigN)));
    }

    const size_t fb_bytes = static_cast<size_t>(kPixelCount) * sizeof(uint16_t);
    const size_t cloud_bytes = static_cast<size_t>(kMaxCloud) * sizeof(CloudPoint);
    const size_t edge_bytes = static_cast<size_t>(kMaxEdges) * sizeof(Edge3D);
    const size_t burst_bytes = static_cast<size_t>(kMaxBursts) * sizeof(FireworkBurst);

    fb_ = static_cast<uint16_t*>(heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    cloud_ = static_cast<CloudPoint*>(
        heap_caps_malloc(cloud_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    edges_ = static_cast<Edge3D*>(
        heap_caps_malloc(edge_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    bursts_ = static_cast<FireworkBurst*>(
        heap_caps_malloc(burst_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));

    if (!IsReady()) {
        ESP_LOGE(kTag, "PSRAM alloc failed");
        Shutdown();
        return false;
    }

    std::memset(fb_, 0, fb_bytes);
    std::memset(cloud_, 0, cloud_bytes);
    std::memset(edges_, 0, edge_bytes);
    std::memset(bursts_, 0, burst_bytes);
    std::memset(ambient_, 0, sizeof(ambient_));
    std::memset(ripples_, 0, sizeof(ripples_));

    ESP_LOGI(kTag,
             "Native HD 3D Engine ready in PSRAM: fb=%uB (%dx%d), cloud=%d, edges=%d",
             static_cast<unsigned>(fb_bytes), kWidth, kHeight, kMaxCloud, kMaxEdges);
    return true;
}

void HoloRenderer::Shutdown() {
    if (fb_) { heap_caps_free(fb_); fb_ = nullptr; }
    if (cloud_) { heap_caps_free(cloud_); cloud_ = nullptr; }
    if (edges_) { heap_caps_free(edges_); edges_ = nullptr; }
    if (bursts_) { heap_caps_free(bursts_); bursts_ = nullptr; }
}

uint32_t HoloRenderer::NextRand() {
    uint32_t x = rng_state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state_ = x ? x : 0xA341316Cu;
    return rng_state_;
}

float HoloRenderer::Rand01() { return static_cast<float>(NextRand() & 0xFFFFu) * (1.0f / 65535.0f); }
float HoloRenderer::RandRange(float lo, float hi) { return lo + (hi - lo) * Rand01(); }

float HoloRenderer::FastSin(float rad) const {
    const int idx = static_cast<int>(rad * (static_cast<float>(kTrigN) / kTwoPi)) & (kTrigN - 1);
    return sin_lut_[idx];
}

float HoloRenderer::FastCos(float rad) const {
    const int idx =
        (static_cast<int>(rad * (static_cast<float>(kTrigN) / kTwoPi)) + (kTrigN / 4)) & (kTrigN - 1);
    return sin_lut_[idx];
}

void HoloRenderer::ClearBuffer() {
    if (fb_ != nullptr) {
        std::memset(fb_, 0, static_cast<size_t>(kPixelCount) * sizeof(uint16_t));
    }
}

void HoloRenderer::DecayFrameBuffer(bool /*strong_trail*/) {
    // Pure crisp frame clear (write-only burst zero, ~1.2ms vs ~4ms PSRAM read-modify-write):
    // Eliminates ALL ghosting/smearing trails on tumbling snowflakes, petals, leaves & lanterns
    // while fireworks, rain streaks & intro spiral draw explicit silky tapered trails!
    std::memset(fb_, 0, static_cast<size_t>(kPixelCount) * sizeof(uint16_t));
}

void HoloRenderer::AddPixel(int x, int y, int r, int g, int b) {
    if (static_cast<unsigned>(x) >= static_cast<unsigned>(kWidth) ||
        static_cast<unsigned>(y) >= static_cast<unsigned>(kHeight)) {
        return;
    }
    if ((r | g | b) <= 0) return;

    const int dr = r >> 3;
    const int dg = g >> 2;
    const int db = b >> 3;
    if ((dr | dg | db) == 0) return;

    uint16_t& dst = fb_[y * kWidth + x];
    const uint16_t cur = dst;
    int nr = static_cast<int>(cur >> 11) + dr;
    int ng = static_cast<int>((cur >> 5) & 0x3Fu) + dg;
    int nb = static_cast<int>(cur & 0x1Fu) + db;

    int ov = 0;
    if (nr > 31) { ov += (nr - 31); nr = 31; }
    if (ng > 63) { ov += (ng - 63) >> 1; ng = 63; }
    if (nb > 31) { ov += (nb - 31); nb = 31; }
    if (ov > 0) {
        const int bleed = (ov + 1) >> 1;
        nr = std::min(31, nr + bleed);
        ng = std::min(63, ng + (bleed << 1));
        nb = std::min(31, nb + bleed);
    }
    dst = static_cast<uint16_t>((nr << 11) | (ng << 5) | nb);
}

void HoloRenderer::AddDot2x2(int x, int y, int r, int g, int b) {
    // 2x2 luminous micro-jewel (4x more light area than invisible 1px specks on 314 PPI AMOLED!)
    AddPixel(x, y, r, g, b);
    const int r1 = (r * 225) >> 8;
    const int g1 = (g * 225) >> 8;
    const int b1 = (b * 225) >> 8;
    AddPixel(x + 1, y, r1, g1, b1);
    AddPixel(x, y + 1, r1, g1, b1);
    const int r2 = (r * 165) >> 8;
    const int g2 = (g * 165) >> 8;
    const int b2 = (b * 165) >> 8;
    AddPixel(x + 1, y + 1, r2, g2, b2);
}

void HoloRenderer::AddGlow3(int x, int y, int r, int g, int b) {
    // Rich 3x3 glowing fairy-light orb with warm white-tinted core + bright halo ring
    const int cr = std::min(255, r + ((255 - r) >> 3));
    const int cg = std::min(255, g + ((255 - g) >> 3));
    const int cb = std::min(255, b + ((255 - b) >> 3));
    AddPixel(x, y, cr, cg, cb);
    const int r1 = (r * 196) >> 8;
    const int g1 = (g * 196) >> 8;
    const int b1 = (b * 196) >> 8;
    AddPixel(x - 1, y, r1, g1, b1);
    AddPixel(x + 1, y, r1, g1, b1);
    AddPixel(x, y - 1, r1, g1, b1);
    AddPixel(x, y + 1, r1, g1, b1);
    const int r2 = (r * 112) >> 8;
    const int g2 = (g * 112) >> 8;
    const int b2 = (b * 112) >> 8;
    AddPixel(x - 1, y - 1, r2, g2, b2);
    AddPixel(x + 1, y - 1, r2, g2, b2);
    AddPixel(x - 1, y + 1, r2, g2, b2);
    AddPixel(x + 1, y + 1, r2, g2, b2);
}

void HoloRenderer::AddGlow5(int x, int y, int r, int g, int b) {
    if (x < -2 || x >= kWidth + 2 || y < -2 || y >= kHeight + 2) return;
    int idx = 0;
    for (int dy = -2; dy <= 2; ++dy) {
        const int py = y + dy;
        for (int dx = -2; dx <= 2; ++dx, ++idx) {
            const int w = kGlowKernel5[idx];
            AddPixel(x + dx, py, (r * w) >> 8, (g * w) >> 8, (b * w) >> 8);
        }
    }
}

void HoloRenderer::DrawDiamondGlint(int x, int y, int r, int g, int b, int arm) {
    // Blazing 3x3 jewel heart + bright 4-point diamond diffraction rays (pops vividly through glass!)
    const int cr = std::min(255, r + 115);
    const int cg = std::min(255, g + 115);
    const int cb = std::min(255, b + 115);
    AddPixel(x, y, cr, cg, cb);
    const int r1 = (r * 215) >> 8, g1 = (g * 215) >> 8, b1 = (b * 215) >> 8;
    AddPixel(x - 1, y, r1, g1, b1);
    AddPixel(x + 1, y, r1, g1, b1);
    AddPixel(x, y - 1, r1, g1, b1);
    AddPixel(x, y + 1, r1, g1, b1);
    const int rd = (r * 130) >> 8, gd = (g * 130) >> 8, bd = (b * 130) >> 8;
    AddPixel(x - 1, y - 1, rd, gd, bd);
    AddPixel(x + 1, y - 1, rd, gd, bd);
    AddPixel(x - 1, y + 1, rd, gd, bd);
    AddPixel(x + 1, y + 1, rd, gd, bd);
    if (arm >= 2) {
        const int r2 = (r * 135) >> 8, g2 = (g * 135) >> 8, b2 = (b * 135) >> 8;
        AddPixel(x - 2, y, r2, g2, b2);
        AddPixel(x + 2, y, r2, g2, b2);
        AddPixel(x, y - 2, r2, g2, b2);
        AddPixel(x, y + 2, r2, g2, b2);
    }
    if (arm >= 3) {
        const int r3 = (r * 85) >> 8, g3 = (g * 85) >> 8, b3 = (b * 85) >> 8;
        AddPixel(x - 3, y, r3, g3, b3);
        AddPixel(x + 3, y, r3, g3, b3);
        AddPixel(x, y - 3, r3, g3, b3);
        AddPixel(x, y + 3, r3, g3, b3);
    }
    if (arm >= 4) {
        const int r4 = (r * 48) >> 8, g4 = (g * 48) >> 8, b4 = (b * 48) >> 8;
        AddPixel(x - 4, y, r4, g4, b4);
        AddPixel(x + 4, y, r4, g4, b4);
        AddPixel(x, y - 4, r4, g4, b4);
        AddPixel(x, y + 4, r4, g4, b4);
    }
}

void HoloRenderer::DrawGlowLine(float x0, float y0, float x1, float y1, int r, int g, int b,
                                bool thick) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float dist = std::max(std::fabs(dx), std::fabs(dy));
    const int steps = std::min(220, std::max(1, static_cast<int>(dist)));
    const float sx = dx / static_cast<float>(steps);
    const float sy = dy / static_cast<float>(steps);
    float x = x0;
    float y = y0;
    const int hr = (r * 92) >> 8;
    const int hg = (g * 92) >> 8;
    const int hb = (b * 92) >> 8;
    const int cr = std::min(255, r + ((255 - r) >> 2));
    const int cg = std::min(255, g + ((255 - g) >> 2));
    const int cb = std::min(255, b + ((255 - b) >> 2));
    for (int i = 0; i <= steps; ++i) {
        const int ix = static_cast<int>(x + 0.5f);
        const int iy = static_cast<int>(y + 0.5f);
        if (thick) {
            AddPixel(ix, iy, cr, cg, cb);
            AddPixel(ix - 1, iy, hr, hg, hb);
            AddPixel(ix + 1, iy, hr, hg, hb);
            AddPixel(ix, iy - 1, hr, hg, hb);
            AddPixel(ix, iy + 1, hr, hg, hb);
        } else {
            AddPixel(ix, iy, r, g, b);
            AddPixel(ix + 1, iy, hr, hg, hb);
            AddPixel(ix, iy + 1, hr, hg, hb);
        }
        x += sx;
        y += sy;
    }
}

void HoloRenderer::DrawSprite(int cx, int cy, const uint8_t* mask, int w, int h, int r, int g,
                              int b, float gain) {
    const int hw = w >> 1;
    const int hh = h >> 1;
    if (cx + hw < 0 || cx - hw >= kWidth || cy + hh < 0 || cy - hh >= kHeight) return;
    const int g_fix = std::clamp(static_cast<int>(gain * 256.0f), 0, 512);
    if (g_fix == 0) return;

    for (int j = 0; j < h; ++j) {
        const int py = cy - hh + j;
        if (static_cast<unsigned>(py) >= static_cast<unsigned>(kHeight)) continue;
        const uint8_t* row = mask + j * w;
        for (int i = 0; i < w; ++i) {
            const uint8_t m = row[i];
            if (m < 22) continue;
            const int sc = (static_cast<int>(m) * g_fix) >> 8;
            AddPixel(cx - hw + i, py, (r * sc) >> 8, (g * sc) >> 8, (b * sc) >> 8);
        }
    }
}

// -------------------- High-Res 360x360 Overlay Primitives (Unified on fb_) --------------------

void HoloRenderer::AddHiPixel(int x, int y, int r, int g, int b) { AddPixel(x, y, r, g, b); }

void HoloRenderer::AddHiGlow3(int x, int y, int r, int g, int b) { AddGlow3(x, y, r, g, b); }

void HoloRenderer::DrawHiLine(float x0, float y0, float x1, float y1, int r, int g, int b,
                              bool thick) {
    DrawGlowLine(x0, y0, x1, y1, r, g, b, thick);
}

void HoloRenderer::DrawHiCrystalSnowflake(float cx, float cy, float radius, float rot, float tilt_x,
                                          float tilt_y, int r, int g, int b, float gain) {
    if (cx + radius + 3.0f < 0.0f || cx - radius - 3.0f >= static_cast<float>(kWidth) ||
        cy + radius + 3.0f < 0.0f || cy - radius - 3.0f >= static_cast<float>(kHeight)) {
        return;
    }

    // Gentle, serene 3D tumbling perspective foreshortening (zero harsh flicker or smearing!)
    float ctx = FastCos(tilt_x);
    float cty = FastCos(tilt_y);
    if (std::fabs(ctx) < 0.30f) ctx = (ctx >= 0.0f) ? 0.30f : -0.30f;
    if (std::fabs(cty) < 0.32f) cty = (cty >= 0.0f) ? 0.32f : -0.32f;
    const float sty = FastSin(tilt_y) * 0.22f;

    // Soft natural specular light sheen as flake gently turns
    const float spec = 0.82f + 0.18f * std::fabs(ctx * cty);
    const float eff_gain = gain * spec;
    const int mr = static_cast<int>(r * eff_gain);
    const int mg = static_cast<int>(g * eff_gain);
    const int mb = static_cast<int>(b * eff_gain);
    const int br = (mr * 205) >> 8;
    const int bg = (mg * 205) >> 8;
    const int bb = (mb * 205) >> 8;

    auto projX = [&](float lx) { return cx + lx * cty; };
    auto projY = [&](float lx, float ly) { return cy + ly * ctx + lx * sty; };

    float hex_x[6], hex_y[6];
    const bool has_barbs = (radius >= 4.8f);
    const bool has_inner_hex = (radius >= 8.0f);

    for (int k = 0; k < 6; ++k) {
        const float a = rot + static_cast<float>(k) * (kPi / 3.0f);
        const float ca = FastCos(a);
        const float sa = FastSin(a);
        const float ex = ca * radius;
        const float ey = sa * radius;
        DrawHiLine(cx, cy, projX(ex), projY(ex, ey), mr, mg, mb, false);

        if (has_barbs) {
            const float b_pos = radius * 0.60f;
            const float bx = ca * b_pos;
            const float by = sa * b_pos;
            const float b_len = radius * 0.34f;
            const float a1 = a + 1.02f;
            const float a2 = a - 1.02f;
            const float pbx = projX(bx), pby = projY(bx, by);
            const float b1x = bx + FastCos(a1) * b_len, b1y = by + FastSin(a1) * b_len;
            const float b2x = bx + FastCos(a2) * b_len, b2y = by + FastSin(a2) * b_len;
            DrawHiLine(pbx, pby, projX(b1x), projY(b1x, b1y), br, bg, bb, false);
            DrawHiLine(pbx, pby, projX(b2x), projY(b2x, b2y), br, bg, bb, false);
        }

        if (has_inner_hex) {
            const float ix = ca * (radius * 0.32f);
            const float iy = sa * (radius * 0.32f);
            hex_x[k] = projX(ix);
            hex_y[k] = projY(ix, iy);
        }
    }

    if (has_inner_hex) {
        const int hr = (mr * 175) >> 8, hg = (mg * 175) >> 8, hb = (mb * 175) >> 8;
        for (int k = 0; k < 6; ++k) {
            const int nk = (k + 1) % 6;
            DrawHiLine(hex_x[k], hex_y[k], hex_x[nk], hex_y[nk], hr, hg, hb, false);
        }
    }

    // Crisp crystalline center glint scaled harmoniously to flake size
    const int icx = static_cast<int>(cx + 0.5f);
    const int icy = static_cast<int>(cy + 0.5f);
    if (radius >= 7.5f) {
        AddHiGlow3(icx, icy, static_cast<int>(255 * eff_gain), static_cast<int>(255 * eff_gain),
                   static_cast<int>(255 * eff_gain));
    } else {
        AddDot2x2(icx, icy, static_cast<int>(240 * eff_gain), static_cast<int>(248 * eff_gain),
                  static_cast<int>(255 * eff_gain));
    }
}

// True 5-pointed faceted golden crown star (matching reference image!) with warm golden halo & lens flare
void HoloRenderer::DrawFivePointGoldStar(float cx, float cy, float radius, float t_sec,
                                         float gain) {
    if (gain <= 0.02f) return;
    const float breath = 0.94f + 0.10f * FastSin(t_sec * 3.2f);
    const float r_out = radius * breath;
    const float r_in = r_out * 0.41f;
    const int icx = static_cast<int>(cx + 0.5f);
    const int icy = static_cast<int>(cy + 0.5f);

    // 1. Soft warm golden radial halo bloom behind the star
    const int bloom_r = static_cast<int>(r_out * 0.95f);
    const int bloom_r2 = bloom_r * bloom_r;
    for (int dy = -bloom_r; dy <= bloom_r; ++dy) {
        for (int dx = -bloom_r; dx <= bloom_r; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 > bloom_r2) continue;
            const float fall = 1.0f - (static_cast<float>(d2) / static_cast<float>(bloom_r2));
            const float w = fall * fall * 0.36f * gain;
            AddPixel(icx + dx, icy + dy, static_cast<int>(255 * w), static_cast<int>(205 * w),
                     static_cast<int>(78 * w));
        }
    }

    // 2. Layered concentric faceted 5-pointed star fill (golden outer rim -> luminous white-gold heart)
    float vx[10], vy[10];
    for (int k = 0; k < 10; ++k) {
        const float a = -kPi * 0.5f + static_cast<float>(k) * (kPi / 5.0f);
        const float rr = (k & 1) ? r_in : r_out;
        vx[k] = FastCos(a) * rr;
        vy[k] = FastSin(a) * rr;
    }
    for (int layer = 1; layer <= 8; ++layer) {
        const float sc = static_cast<float>(layer) / 8.0f;
        const float inv = 1.0f - sc;
        const int lr = static_cast<int>((255.0f) * gain * (0.68f + 0.32f * inv));
        const int lg = static_cast<int>((196.0f + 56.0f * inv) * gain * (0.68f + 0.32f * inv));
        const int lb = static_cast<int>((68.0f + 172.0f * inv) * gain * (0.68f + 0.32f * inv));
        for (int k = 0; k < 10; ++k) {
            const int nk = (k + 1) % 10;
            DrawGlowLine(cx + vx[k] * sc, cy + vy[k] * sc, cx + vx[nk] * sc, cy + vy[nk] * sc, lr,
                         lg, lb, false);
        }
    }

    // 3. Bright 5-facet crystalline ridge highlights from heart to all 5 star tips
    for (int k = 0; k < 10; k += 2) {
        DrawGlowLine(cx, cy, cx + vx[k], cy + vy[k], static_cast<int>(255 * gain),
                     static_cast<int>(245 * gain), static_cast<int>(195 * gain), false);
    }

    // 4. Delicate 4-ray diamond diffraction spikes & pure white-hot jewel heart
    const float flare = r_out * 1.48f;
    const int fr = static_cast<int>(255 * gain * 0.72f);
    const int fg = static_cast<int>(232 * gain * 0.72f);
    const int fb = static_cast<int>(155 * gain * 0.72f);
    DrawGlowLine(cx - flare, cy, cx + flare, cy, fr, fg, fb, false);
    DrawGlowLine(cx, cy - flare * 1.1f, cx, cy + flare * 0.9f, fr, fg, fb, false);
    AddGlow5(icx, icy, static_cast<int>(255 * gain), static_cast<int>(252 * gain),
             static_cast<int>(230 * gain));
}

void HoloRenderer::DrawHiStarburst(float cx, float cy, float radius, int r, int g, int b,
                                   float gain) {
    const int mr = static_cast<int>(r * gain);
    const int mg = static_cast<int>(g * gain);
    const int mb = static_cast<int>(b * gain);
    // Main 4 crisp long rays (vertical + horizontal)
    DrawHiLine(cx - radius, cy, cx + radius, cy, mr, mg, mb, false);
    DrawHiLine(cx, cy - radius, cx, cy + radius, mr, mg, mb, false);
    // Secondary 4 diagonal rays
    const float dr = radius * 0.58f;
    const int sr = (mr * 170) >> 8;
    const int sg = (mg * 170) >> 8;
    const int sb = (mb * 170) >> 8;
    DrawHiLine(cx - dr, cy - dr, cx + dr, cy + dr, sr, sg, sb, false);
    DrawHiLine(cx - dr, cy + dr, cx + dr, cy - dr, sr, sg, sb, false);
    // Brilliant pure-white star core
    const int icx = static_cast<int>(cx + 0.5f);
    const int icy = static_cast<int>(cy + 0.5f);
    AddHiGlow3(icx, icy, static_cast<int>(255 * gain), static_cast<int>(255 * gain),
               static_cast<int>(255 * gain));
    AddHiGlow3(icx - 1, icy, mr, mg, mb);
    AddHiGlow3(icx + 1, icy, mr, mg, mb);
    AddHiGlow3(icx, icy - 1, mr, mg, mb);
    AddHiGlow3(icx, icy + 1, mr, mg, mb);
}

void HoloRenderer::DrawHiSprite2x(int cx, int cy, const uint8_t* mask, int w, int h, int r, int g,
                                  int b, float gain) {
    const int hw = w;
    const int hh = h;
    if (cx + hw < 0 || cx - hw >= kWidth || cy + hh < 0 || cy - hh >= kHeight) return;
    const int g_fix = std::clamp(static_cast<int>(gain * 256.0f), 0, 512);
    if (g_fix == 0) return;

    for (int j = 0; j < h; ++j) {
        const int py = cy - hh + j * 2;
        if (static_cast<unsigned>(py) >= static_cast<unsigned>(kHeight - 1)) continue;
        const uint8_t* row = mask + j * w;
        for (int i = 0; i < w; ++i) {
            const uint8_t m = row[i];
            if (m < 24) continue;
            const int sc = (static_cast<int>(m) * g_fix) >> 8;
            const int pr = (r * sc) >> 8;
            const int pg = (g * sc) >> 8;
            const int pb = (b * sc) >> 8;
            const int px = cx - hw + i * 2;
            AddHiPixel(px, py, pr, pg, pb);
            AddHiPixel(px + 1, py, pr, pg, pb);
            AddHiPixel(px, py + 1, pr, pg, pb);
            AddHiPixel(px + 1, py + 1, pr, pg, pb);
        }
    }
}

void HoloRenderer::ResolveColor(uint8_t slot, uint8_t& r, uint8_t& g, uint8_t& b) const {
    switch (slot & 7u) {
        case 0: UnpackRgb(recipe_.primary_color, r, g, b); break;
        case 1: UnpackRgb(recipe_.secondary_color, r, g, b); break;
        case 2: UnpackRgb(recipe_.particle_color, r, g, b); break;
        case 3: r = 255; g = 252; b = 244; break;  // Starlight Pure Diamond White
        case 4: r = 255; g = 212; b = 92; break;   // Champagne Gold (spiral ribbons & warm ornaments)
        case 5: r = 255; g = 56; b = 108; break;   // Ruby Rose Red (ornaments & festive jewels)
        case 6: r = 196; g = 132; b = 255; break;  // Royal Amethyst Violet (aurora & jewel accents)
        default: r = 56; g = 138; b = 255; break;  // Deep Sapphire Ice Blue
    }
}

bool HoloRenderer::Project3D(float x, float y, float z, float cosY, float sinY, int cx, int cy,
                             float& out_x, float& out_y, float& out_z) const {
    const float rx = x * cosY + z * sinY;
    const float rz = -x * sinY + z * cosY;
    // Elevated 18-degree downward camera pitch (cos=0.9511, sin=0.3090) for strong 3D tabletop depth!
    const float ry = y * 0.9511f - rz * 0.3090f;
    const float rz2 = y * 0.3090f + rz * 0.9511f;
    // Native 384x456 full-prism projection: dramatic enlarged presence filling ~92% prism height!
    const float denom = 2.32f + rz2;
    if (denom < 0.55f) return false;
    const float inv_z = 576.0f / denom;
    out_x = static_cast<float>(cx) + rx * inv_z;
    out_y = static_cast<float>(cy) + ry * inv_z;
    out_z = rz2;
    return (out_x >= 4.0f && out_x <= static_cast<float>(kWidth - 5) && out_y >= 4.0f &&
            out_y <= static_cast<float>(kHeight - 5));
}

void HoloRenderer::AddCloudPt(float x, float y, float z, uint8_t col_slot, uint8_t flags,
                              uint8_t weight) {
    if (cloud_count_ >= kMaxCloud) return;
    CloudPoint& pt = cloud_[cloud_count_++];
    pt.hx = x; pt.hy = y; pt.hz = z;
    pt.ox = pt.oy = pt.oz = 0.0f;
    pt.vx = pt.vy = pt.vz = 0.0f;
    pt.color_slot = col_slot;
    pt.flags = flags;
    pt.phase = static_cast<uint8_t>(NextRand() & 0xFFu);
    pt.weight = weight;
}

void HoloRenderer::AddEdge3D(float x0, float y0, float z0, float x1, float y1, float z1,
                             uint8_t col_slot, uint8_t flags, uint8_t weight, uint8_t thick) {
    if (edge_count_ >= kMaxEdges) return;
    Edge3D& e = edges_[edge_count_++];
    e.x0 = x0; e.y0 = y0; e.z0 = z0;
    e.x1 = x1; e.y1 = y1; e.z1 = z1;
    e.color_slot = col_slot;
    e.flags = flags;
    e.weight = weight;
    e.thick = thick;
}

void HoloRenderer::AddPoly3D(const float* xs, const float* ys, const float* zs, int n, bool closed,
                             uint8_t col_slot, uint8_t flags, uint8_t weight, uint8_t thick) {
    if (n < 2) return;
    const int segs = closed ? n : (n - 1);
    for (int i = 0; i < segs; ++i) {
        const int j = (i + 1) % n;
        AddEdge3D(xs[i], ys[i], zs ? zs[i] : 0.0f, xs[j], ys[j], zs ? zs[j] : 0.0f, col_slot,
                  flags, weight, thick);
    }
}

// ==================== 4 Hero Festivals + 1 Custom Anniversary ====================

// 1. Christmas (Reference-Photo Ultra-Vivid Jewel-Dust Tree: 960 glowing sapphire-cyan-emerald
//    conifer stardust + 320 blazing gold spiral ribbon + 64 ruby/gold/violet ornaments + 100 base stars!)
void HoloRenderer::BuildChristmas() {
    oscillate_yaw_ = false;
    // 1) 960 lush volumetric twinkling pine-tree jewel particles (6 sculpted conifer bough tiers)
    for (int i = 0; i < 960; ++i) {
        const float u = std::sqrt(Rand01());
        const float y = -0.68f + u * 1.24f;
        const float tier = 0.80f + 0.20f * std::sin(u * 6.0f * kTwoPi);
        const float radial_fill = (i % 4 == 0) ? RandRange(0.25f, 0.72f) : RandRange(0.66f, 1.05f);
        const float r = (0.035f + u * 0.60f) * tier * radial_fill;
        const float ang = RandRange(0.0f, kTwoPi);
        uint8_t col = 0;
        const float c_pick = Rand01();
        if (u > 0.75f && c_pick < 0.60f) {
            col = 1;  // Emerald-aqua skirt glow
        } else if (c_pick < 0.34f) {
            col = 7;  // Rich sapphire ice blue
        } else if (c_pick < 0.66f) {
            col = 0;  // Luminous glacial cyan
        } else if (c_pick < 0.85f) {
            col = 2;  // Ice-white shimmer
        } else {
            col = 3;  // Pure diamond starlight white
        }
        const uint8_t fl = kFlagTwinkle | ((i & 1) ? kFlagLarge : 0) |
                           ((c_pick > 0.68f) ? kFlagBright : 0);
        AddCloudPt(std::cos(ang) * r, y, std::sin(ang) * r, col, fl,
                   static_cast<uint8_t>(RandRange(200.0f, 255.0f)));
    }
    // 2) 320 blazing Champagne-Gold double-strand 4.5-turn spiral ribbon wrapping the entire tree!
    for (int i = 0; i < 320; ++i) {
        const float u = static_cast<float>(i) / 319.0f;
        const float y = -0.66f + u * 1.22f + RandRange(-0.011f, 0.011f);
        const float ang = u * 4.5f * kTwoPi + ((i & 1) ? 0.055f : -0.055f);
        const float r = (0.052f + u * 0.620f) + RandRange(-0.012f, 0.012f);
        const uint8_t col = (i % 3 == 0) ? 3 : 4;  // White-hot diamond spine + warm champagne gold
        AddCloudPt(std::cos(ang) * r, y, std::sin(ang) * r, col,
                   kFlagTwinkle | kFlagLarge | kFlagBright, 255);
    }
    // 3) 64 vibrant colorful glowing ornaments & mini gift lights (ruby red, gold, violet, pearl)
    static constexpr uint8_t kOrnColors[4] = {5, 4, 6, 3};
    for (int i = 0; i < 64; ++i) {
        const float u = 0.12f + 0.84f * (static_cast<float>(i) / 63.0f);
        const float y = -0.66f + u * 1.20f;
        const float tier = 0.84f + 0.16f * std::sin(u * 6.0f * kTwoPi);
        const float r = (0.05f + u * 0.61f) * tier * RandRange(0.92f, 1.06f);
        const float ang = static_cast<float>(i) * 2.39996f;
        const uint8_t oc = kOrnColors[i & 3];
        AddCloudPt(std::cos(ang) * r, y, std::sin(ang) * r, oc,
                   kFlagTwinkle | kFlagLarge | kFlagBright, 255);
        AddCloudPt(std::cos(ang + 0.035f) * (r + 0.015f), y + 0.015f,
                   std::sin(ang + 0.035f) * (r + 0.015f), (oc == 3) ? 4 : 3,
                   kFlagTwinkle | kFlagLarge | kFlagBright, 245);
    }
    // 4) 100 radiant emerald-aqua & gold base skirt stars hovering above the holographic rings
    for (int i = 0; i < 100; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / 100.0f);
        const float r = 0.56f + RandRange(-0.06f, 0.07f);
        AddCloudPt(std::cos(ang) * r, 0.54f + RandRange(-0.03f, 0.02f), std::sin(ang) * r,
                   (i % 5 == 0) ? 4 : ((i % 3 == 0) ? 0 : 1),
                   kFlagTwinkle | kFlagLarge | kFlagBright, 250);
    }
}

// 2. Spring Festival (Chinese Palace Red Lantern + Gold Ribs + "福" Diamond + Swaying Tassels)
void HoloRenderer::BuildSpringLantern() {
    oscillate_yaw_ = false;
    AddEdge3D(0.0f, -0.74f, 0.0f, 0.0f, -0.48f, 0.0f, 1, kFlagBright, 245, 1);
    for (int rib = 0; rib < 6; ++rib) {
        const float phi = static_cast<float>(rib) * (kTwoPi / 6.0f);
        const float cp = std::cos(phi), sp = std::sin(phi);
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        for (int s = 0; s <= 8; ++s) {
            const float th = 0.17f * kPi + (static_cast<float>(s) / 8.0f) * 0.66f * kPi;
            const float r = 0.58f * std::pow(std::sin(th), 0.78f);
            const float y = -0.09f - 0.43f * std::cos(th);
            const float x = cp * r, z = sp * r;
            if (s > 0) AddEdge3D(px, py, pz, x, y, z, (rib & 1) ? 0 : 1, kFlagBright, 235, 1);
            px = x; py = y; pz = z;
        }
    }
    for (int cap = 0; cap < 2; ++cap) {
        const float cy = (cap == 0) ? -0.47f : 0.29f;
        float xs[10], ys[10], zs[10];
        for (int i = 0; i < 10; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 10.0f);
            xs[i] = std::cos(a) * 0.26f; ys[i] = cy; zs[i] = std::sin(a) * 0.26f;
        }
        AddPoly3D(xs, ys, zs, 10, true, 1, kFlagBright, 245, 1);
    }
    const float dx[4] = {0.0f, 0.21f, 0.0f, -0.21f};
    const float dy[4] = {-0.29f, -0.09f, 0.11f, -0.09f};
    AddPoly3D(dx, dy, nullptr, 4, true, 3, kFlagBright | kFlagNoRotate, 250, 1);
    AddEdge3D(-0.08f, -0.14f, 0.0f, 0.08f, -0.14f, 0.0f, 1, kFlagBright | kFlagNoRotate, 240, 1);
    AddEdge3D(0.0f, -0.21f, 0.0f, 0.0f, 0.02f, 0.0f, 1, kFlagBright | kFlagNoRotate, 240, 1);

    for (int t = -3; t <= 3; ++t) {
        const float tx = static_cast<float>(t) * 0.042f;
        AddEdge3D(tx, 0.30f, 0.0f, tx * 1.15f, 0.68f, 0.0f, (t == 0) ? 1 : 0,
                  kFlagSway | kFlagBright, 225, 1);
    }
    for (int i = 0; i < 820; ++i) {
        const float th = 0.17f * kPi + Rand01() * 0.66f * kPi;
        const float phi = RandRange(0.0f, kTwoPi);
        const bool inner = (i % 4 == 0);
        const float r = (inner ? RandRange(0.18f, 0.44f) : 0.57f) * std::pow(std::sin(th), 0.78f);
        const uint8_t col = inner ? ((i % 8 == 0) ? 3 : 4)
                                  : ((i % 5 == 0) ? 4 : ((i % 7 == 0) ? 5 : 0));
        AddCloudPt(std::cos(phi) * r, -0.09f - 0.42f * std::cos(th), std::sin(phi) * r, col,
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0) | (inner ? kFlagBright : 0),
                   static_cast<uint8_t>(RandRange(165.0f, 252.0f)));
    }
    // 96 swaying champagne-gold tassel stardust beads
    for (int i = 0; i < 96; ++i) {
        const float tx = RandRange(-0.14f, 0.14f);
        const float ty = RandRange(0.31f, 0.69f);
        AddCloudPt(tx, ty, RandRange(-0.06f, 0.06f), (i % 3 == 0) ? 4 : 0,
                   kFlagSway | kFlagTwinkle | ((i % 5 == 0) ? kFlagLarge : 0), 235);
    }
}

// 3. Halloween (Front-facing Jack-o'-Lantern + 420 shimmering orange-violet cloud pts)
void HoloRenderer::BuildHalloween() {
    oscillate_yaw_ = true;
    const float rib_z[4] = {-0.26f, -0.08f, 0.08f, 0.22f};
    const float rib_s[4] = {0.82f, 1.0f, 1.0f, 0.88f};
    for (int r_i = 0; r_i < 4; ++r_i) {
        float xs[16], ys[16], zs[16];
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 16.0f);
            xs[i] = std::cos(a) * 0.62f * rib_s[r_i];
            ys[i] = 0.04f + std::sin(a) * 0.45f * rib_s[r_i];
            zs[i] = rib_z[r_i];
        }
        AddPoly3D(xs, ys, zs, 16, true, (r_i == 0 || r_i == 3) ? 1 : 0, kFlagBright, 210,
                  (r_i == 1 || r_i == 2) ? 1 : 0);
    }
    const float sx[4] = {-0.05f, -0.03f, 0.06f, 0.14f};
    const float sy[4] = {-0.39f, -0.53f, -0.61f, -0.57f};
    AddPoly3D(sx, sy, nullptr, 4, false, 1, kFlagBright, 245, 1);

    const float lex[3] = {-0.33f, -0.11f, -0.22f}, ley[3] = {-0.04f, -0.02f, -0.20f};
    const float rex[3] = {0.11f, 0.33f, 0.22f}, rey[3] = {-0.02f, -0.04f, -0.20f};
    const float nx[3] = {-0.06f, 0.06f, 0.0f}, ny[3] = {0.09f, 0.09f, 0.00f};
    const float fez[3] = {0.29f, 0.31f, 0.30f};
    AddPoly3D(lex, ley, fez, 3, true, 3, kFlagBright, 255, 1);
    AddPoly3D(rex, rey, fez, 3, true, 3, kFlagBright, 255, 1);
    AddPoly3D(nx, ny, fez, 3, true, 3, kFlagBright, 245, 1);
    const float mx[9] = {-0.37f, -0.27f, -0.18f, -0.09f, 0.0f, 0.09f, 0.18f, 0.27f, 0.37f};
    const float my[9] = {0.14f, 0.25f, 0.18f, 0.28f, 0.19f, 0.28f, 0.18f, 0.25f, 0.14f};
    const float mz[9] = {0.25f, 0.28f, 0.30f, 0.31f, 0.31f, 0.31f, 0.30f, 0.28f, 0.25f};
    AddPoly3D(mx, my, mz, 9, false, 3, kFlagBright, 255, 1);

    for (int i = 0; i < 780; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = std::sqrt(Rand01());
        const float lobe = 0.90f + 0.10f * std::cos(a * 8.0f);
        const bool candle_core = (r < 0.42f && (i % 3 == 0));
        const uint8_t col = candle_core ? 4
                                        : ((r > 0.80f || std::sin(a) > 0.38f) ? 6 : 0);
        AddCloudPt(std::cos(a) * 0.59f * r * lobe, 0.04f + std::sin(a) * 0.43f * r,
                   RandRange(-0.24f, 0.22f), col,
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0) | (candle_core ? kFlagBright : 0),
                   static_cast<uint8_t>(RandRange(170.0f, 248.0f)));
    }
}

// 4. Mid-Autumn (Glowing Full Moon + Unmistakable Sitting Jade Rabbit 玉兔 + Saturn Stardust Ring)
void HoloRenderer::BuildMidAutumn() {
    oscillate_yaw_ = true;
    float xs[24], ys[24];
    for (int i = 0; i < 24; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 24.0f);
        xs[i] = std::cos(a) * 0.46f;
        ys[i] = -0.10f + std::sin(a) * 0.46f;
    }
    AddPoly3D(xs, ys, nullptr, 24, true, 0, kFlagBright | kFlagNoRotate, 245, 1);

    // Classic Chinese Jade Rabbit (玉兔) sitting silhouette inside the moon!
    const float rx[13] = {
        -0.14f, -0.18f, -0.10f, -0.02f, 0.06f, 0.10f, 0.15f,
         0.10f,  0.14f,  0.18f,  0.12f, 0.02f, -0.14f};
    const float ry[13] = {
         0.12f,  0.00f, -0.08f, -0.10f, -0.22f, -0.34f, -0.22f,
        -0.12f, -0.06f,  0.04f,  0.12f,  0.14f,  0.12f};
    const float rz[13] = {
        0.18f, 0.18f, 0.18f, 0.18f, 0.18f, 0.18f, 0.18f,
        0.18f, 0.18f, 0.18f, 0.18f, 0.18f, 0.18f};
    AddPoly3D(rx, ry, rz, 13, false, 3, kFlagBright, 255, 1);
    // Second rabbit ear + round fluffy tail
    AddEdge3D(0.02f, -0.14f, 0.18f, -0.02f, -0.32f, 0.18f, 3, kFlagBright, 245, 1);
    AddEdge3D(-0.17f, 0.06f, 0.18f, -0.22f, 0.03f, 0.18f, 3, kFlagBright, 245, 1);

    // Drifting golden cloud beneath moon
    const float cx1[7] = {-0.62f, -0.44f, -0.26f, -0.06f, 0.14f, 0.34f, 0.52f};
    const float cy1[7] = {0.26f, 0.20f, 0.26f, 0.21f, 0.27f, 0.21f, 0.26f};
    AddPoly3D(cx1, cy1, nullptr, 7, false, 1, kFlagBright | kFlagSway, 230, 1);

    // Luminous pearlescent 3D lunar sphere (560 pts) + dual-band Saturn stardust ring (340 pts)
    for (int i = 0; i < 560; ++i) {
        const float r = std::sqrt(Rand01()) * 0.45f;
        const float a = RandRange(0.0f, kTwoPi);
        const float lx = std::cos(a) * r, ly = -0.10f + std::sin(a) * r;
        const float z_sphere = std::sqrt(std::max(0.0f, 0.46f * 0.46f - r * r)) *
                               ((i & 1) ? 0.42f : -0.32f);
        const uint8_t col = (i % 5 == 0) ? 3 : ((i % 3 == 0) ? 4 : 0);
        AddCloudPt(lx, ly, z_sphere, col,
                   kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0) | ((r > 0.38f) ? kFlagBright : 0),
                   static_cast<uint8_t>(RandRange(155.0f, 248.0f)));
    }
    for (int i = 0; i < 340; ++i) {
        const float phi = static_cast<float>(i) * (kTwoPi / 340.0f);
        const float r = ((i & 1) ? 0.62f : 0.72f) + RandRange(-0.04f, 0.05f);
        const float lx = std::cos(phi) * r, lz = std::sin(phi) * r;
        AddCloudPt(lx, -0.10f - lz * 0.40f, lz * 0.91f, (i % 4 == 0) ? 3 : ((i & 1) ? 4 : 1),
                   kFlagBright | kFlagTwinkle | ((i % 5 == 0) ? kFlagLarge : 0), 245);
    }
}

// 5. Custom Day / Birthday (Two-Tier Starlight Cake + 3 Tall Candles + 420 pts)
void HoloRenderer::BuildBirthday() {
    oscillate_yaw_ = false;
    float btx[14], bty[14], btz[14], bby[14], utx[12], uty[12], utz[12];
    for (int i = 0; i < 14; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 14.0f);
        btx[i] = std::cos(a) * 0.57f; btz[i] = std::sin(a) * 0.57f;
        bty[i] = 0.14f + 0.025f * std::sin(a * 7.0f); bby[i] = 0.49f;
    }
    AddPoly3D(btx, bty, btz, 14, true, 1, kFlagBright, 240, 1);
    AddPoly3D(btx, bby, btz, 14, true, 0, kFlagBright, 220, 1);
    for (int k = 0; k < 4; ++k) {
        const int idx = (k * 14) / 4;
        AddEdge3D(btx[idx], bty[idx], btz[idx], btx[idx], bby[idx], btz[idx], 0, kFlagBright, 200, 0);
    }
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 12.0f);
        utx[i] = std::cos(a) * 0.37f; utz[i] = std::sin(a) * 0.37f; uty[i] = -0.18f;
    }
    AddPoly3D(utx, uty, utz, 12, true, 1, kFlagBright, 245, 1);
    for (int k = 0; k < 4; ++k) {
        const int idx = (k * 12) / 4;
        AddEdge3D(utx[idx], -0.18f, utz[idx], utx[idx], 0.14f, utz[idx], 0, kFlagBright, 210, 0);
    }
    const float c_ang[3] = {0.0f, 2.094f, 4.188f};
    for (int c = 0; c < 3; ++c) {
        const float cx = std::cos(c_ang[c]) * 0.17f, cz = std::sin(c_ang[c]) * 0.17f;
        AddEdge3D(cx, -0.18f, cz, cx, -0.45f, cz, 2, kFlagBright, 245, 1);
        AddEdge3D(cx, -0.47f, cz, cx, -0.61f, cz, 3, kFlagCandle | kFlagSway | kFlagBright, 255, 1);
        for (int k = 0; k < 24; ++k) {
            const float u = Rand01(), r = 0.045f * std::sin(u * kPi), a = RandRange(0.0f, kTwoPi);
            AddCloudPt(cx + std::cos(a) * r, -0.47f - u * 0.15f, cz + std::sin(a) * r,
                       (u < 0.5f) ? 3 : 1, kFlagCandle | kFlagSway | kFlagBright | kFlagLarge, 255);
        }
    }
    for (int i = 0; i < 720; ++i) {
        const bool upper = (i < 300);
        const float phi = RandRange(0.0f, kTwoPi);
        const float r = (upper ? 0.36f : 0.56f) * RandRange(0.86f, 1.02f);
        const float y = upper ? RandRange(-0.17f, 0.13f) : RandRange(0.15f, 0.48f);
        const uint8_t col = (i % 5 == 0) ? 4 : ((i % 4 == 0) ? 2 : ((i % 7 == 0) ? 1 : 0));
        AddCloudPt(std::cos(phi) * r, y, std::sin(phi) * r, col,
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0) | ((i % 11 == 0) ? kFlagBright : 0),
                   static_cast<uint8_t>(RandRange(175.0f, 248.0f)));
    }
    // 64 colorful glowing frosting jewel pearls along both cake tiers
    static constexpr uint8_t kSprinkleCols[4] = {4, 5, 6, 3};
    for (int i = 0; i < 64; ++i) {
        const bool upper = (i < 28);
        const float phi = static_cast<float>(i) * (kTwoPi / (upper ? 28.0f : 36.0f));
        const float r = upper ? 0.38f : 0.58f;
        const float y = upper ? -0.17f : 0.15f;
        AddCloudPt(std::cos(phi) * r, y, std::sin(phi) * r, kSprinkleCols[i & 3],
                   kFlagTwinkle | kFlagLarge | kFlagBright, 255);
    }
}

// ==================== 24 UNIQUE TRADITIONAL CHINESE SOLAR TERM 3D SCULPTURES ====================

// Group 1: 立春(0 春燕衔春) / 雨水(1 古风油纸伞) / 惊蛰(2 雷公连鼓与紫电)
void HoloRenderer::BuildSpringRain(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 立春: 3D 展翅剪尾春燕 + 下方破土嫩芽
        const float body_x[5] = {-0.26f, -0.06f, 0.18f, 0.32f, 0.16f};
        const float body_y[5] = {0.06f, -0.08f, -0.14f, -0.10f, 0.02f};
        AddPoly3D(body_x, body_y, nullptr, 5, true, 0, kFlagBright, 250, 1);
        // Sweeping swallow left & right wings (展翅春燕!)
        const float lw_x[5] = {-0.04f, -0.26f, -0.58f, -0.34f, -0.10f};
        const float lw_y[5] = {-0.10f, -0.38f, -0.52f, -0.16f, -0.02f};
        const float lw_z[5] = {0.02f, 0.10f, 0.14f, 0.06f, 0.0f};
        AddPoly3D(lw_x, lw_y, lw_z, 5, false, 2, kFlagBright | kFlagSway, 250, 1);
        const float rw_x[5] = {0.06f, 0.24f, 0.56f, 0.36f, 0.14f};
        const float rw_y[5] = {-0.12f, -0.44f, -0.54f, -0.22f, -0.08f};
        const float rw_z[5] = {-0.02f, -0.08f, -0.12f, -0.05f, 0.0f};
        AddPoly3D(rw_x, rw_y, rw_z, 5, false, 1, kFlagBright | kFlagSway, 245, 1);
        // Iconic forked scissor tail (剪刀燕尾!)
        AddEdge3D(-0.24f, 0.04f, 0.0f, -0.54f, 0.16f, 0.04f, 0, kFlagBright, 245, 1);
        AddEdge3D(-0.22f, 0.06f, 0.0f, -0.46f, 0.28f, -0.04f, 0, kFlagBright, 245, 1);
        // Sprout rising beneath
        AddEdge3D(0.0f, 0.52f, 0.0f, 0.0f, 0.22f, 0.0f, 0, kFlagBright, 235, 1);
        AddEdge3D(0.0f, 0.34f, 0.0f, -0.18f, 0.20f, 0.04f, 0, kFlagBright, 235, 1);
        AddEdge3D(0.0f, 0.32f, 0.0f, 0.18f, 0.18f, -0.04f, 0, kFlagBright, 235, 1);
    } else if (variant == 1) {
        // 雨水: 3D 江南古风油纸伞 (Tilted traditional oil-paper umbrella!)
        constexpr int kRibs = 10;
        const float tx = 0.08f, ty = -0.42f;
        float rim_x[kRibs], rim_y[kRibs], rim_z[kRibs];
        for (int i = 0; i < kRibs; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / static_cast<float>(kRibs));
            // Slightly tilted canopy
            const float lx = std::cos(a) * 0.58f;
            const float lz = std::sin(a) * 0.58f;
            rim_x[i] = lx + 0.02f;
            rim_y[i] = -0.10f + lx * 0.18f;
            rim_z[i] = lz;
            AddEdge3D(tx, ty, 0.0f, rim_x[i], rim_y[i], rim_z[i], (i & 1) ? 0 : 1, kFlagBright,
                      230, 1);
        }
        AddPoly3D(rim_x, rim_y, rim_z, kRibs, true, 2, kFlagBright, 245, 1);
        // Bamboo handle + curved J-hook grip
        AddEdge3D(tx, ty, 0.0f, -0.06f, 0.44f, 0.0f, 1, kFlagBright, 245, 1);
        AddEdge3D(-0.06f, 0.44f, 0.0f, -0.16f, 0.48f, 0.0f, 1, kFlagBright, 240, 1);
        AddEdge3D(-0.16f, 0.48f, 0.0f, -0.20f, 0.40f, 0.0f, 1, kFlagBright, 230, 1);
    } else {
        // 惊蛰: 传统雷公连鼓环 (Ring of 5 Thunder Drums + Central Electric Bolt Emblem)
        float rx[18], ry[18];
        for (int i = 0; i < 18; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 18.0f);
            rx[i] = std::cos(a) * 0.48f; ry[i] = -0.08f + std::sin(a) * 0.48f;
        }
        AddPoly3D(rx, ry, nullptr, 18, true, 1, kFlagBright, 225, 1);
        // 5 small thunder drums around the ring
        for (int d = 0; d < 5; ++d) {
            const float a = -kPi * 0.5f + static_cast<float>(d) * (kTwoPi / 5.0f);
            const float cx = std::cos(a) * 0.48f, cy = -0.08f + std::sin(a) * 0.48f;
            float dx[6], dy[6];
            for (int k = 0; k < 6; ++k) {
                const float ka = static_cast<float>(k) * (kTwoPi / 6.0f);
                dx[k] = cx + std::cos(ka) * 0.11f; dy[k] = cy + std::sin(ka) * 0.11f;
            }
            AddPoly3D(dx, dy, nullptr, 6, true, 0, kFlagBright, 245, 1);
        }
        // Central blazing jagged thunderbolt icon
        const float bx[6] = {0.08f, -0.14f, 0.04f, -0.12f, 0.16f, -0.02f};
        const float by[6] = {-0.38f, -0.10f, -0.10f, 0.24f, -0.02f, -0.02f};
        AddPoly3D(bx, by, nullptr, 6, false, 2, kFlagBright, 255, 1);
    }

    // Lush 380-pt swirling vitality stardust
    for (int i = 0; i < 380; ++i) {
        const float u = static_cast<float>(i) / 379.0f;
        const float a = u * 4.0f * kTwoPi + RandRange(-0.2f, 0.2f);
        const float r = 0.10f + 0.46f * std::sin(u * kPi) + RandRange(-0.06f, 0.06f);
        AddCloudPt(std::cos(a) * r, 0.48f - u * 0.96f, std::sin(a) * r,
                   (i % 4 == 0) ? 2 : ((i & 1) ? 0 : 1),
                   kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0), 205);
    }
}

// Group 2: 春分(0 中华太极阴阳双鱼) / 清明(1 传统沙燕纸鸢与垂柳) / 谷雨(2 国色三层牡丹)
void HoloRenderer::BuildSpringBlossom(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 春分: 中华太极阴阳双鱼图 (Classic Chinese Taiji Yin-Yang Equinox Symbol!)
        float ox[24], oy[24];
        for (int i = 0; i < 24; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 24.0f);
            ox[i] = std::cos(a) * 0.54f; oy[i] = -0.06f + std::sin(a) * 0.54f;
        }
        AddPoly3D(ox, oy, nullptr, 24, true, 0, kFlagBright, 245, 1);
        // S-curve divider splitting Yin & Yang
        float sx[17], sy[17];
        for (int i = 0; i <= 16; ++i) {
            const float u = static_cast<float>(i) / 16.0f;
            if (u <= 0.5f) {
                const float a = -kPi * 0.5f + (u * 2.0f) * kPi;
                sx[i] = std::cos(a) * 0.27f;
                sy[i] = -0.33f + std::sin(a) * 0.27f;
            } else {
                const float a = -kPi * 0.5f - ((u - 0.5f) * 2.0f) * kPi;
                sx[i] = std::cos(a) * 0.27f;
                sy[i] = 0.21f + std::sin(a) * 0.27f;
            }
        }
        AddPoly3D(sx, sy, nullptr, 17, false, 3, kFlagBright, 255, 1);
        // Yin & Yang eyes
        for (int eye = 0; eye < 2; ++eye) {
            const float ey = (eye == 0) ? -0.33f : 0.21f;
            float ex[10], ey_a[10];
            for (int k = 0; k < 10; ++k) {
                const float a = static_cast<float>(k) * (kTwoPi / 10.0f);
                ex[k] = std::cos(a) * 0.08f; ey_a[k] = ey + std::sin(a) * 0.08f;
            }
            AddPoly3D(ex, ey_a, nullptr, 10, true, (eye == 0) ? 1 : 0, kFlagBright, 255, 1);
        }
        // Fill Yin half (cool cyan) and Yang half (sakura pink) with 420 shimmering particles!
        for (int i = 0; i < 420; ++i) {
            const float r = std::sqrt(Rand01()) * 0.51f;
            const float a = RandRange(0.0f, kTwoPi);
            const float x = std::cos(a) * r, y = -0.06f + std::sin(a) * r;
            const bool is_yang = (x > 0.0f && y < 0.21f) || (x * x + (y + 0.33f) * (y + 0.33f) < 0.072f);
            AddCloudPt(x, y, RandRange(-0.08f, 0.08f), is_yang ? 0 : 1,
                       kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0), 210);
        }
        return;
    }

    if (variant == 1) {
        // 清明: 传统沙燕纸鸢 (Traditional Chinese Swallow Kite + Long Flowing Tail + Willow Strands)
        const float kx[4] = {0.0f, 0.44f, 0.0f, -0.44f};
        const float ky[4] = {-0.58f, -0.22f, 0.14f, -0.22f};
        AddPoly3D(kx, ky, nullptr, 4, true, 0, kFlagBright, 250, 1);
        // Cross bamboo kite spars + decorative inner diamond
        AddEdge3D(0.0f, -0.58f, 0.02f, 0.0f, 0.14f, 0.02f, 1, kFlagBright, 240, 1);
        AddEdge3D(-0.44f, -0.22f, 0.02f, 0.44f, -0.22f, 0.02f, 1, kFlagBright, 240, 1);
        const float ix[4] = {0.0f, 0.22f, 0.0f, -0.22f}, iy[4] = {-0.40f, -0.22f, -0.04f, -0.22f};
        AddPoly3D(ix, iy, nullptr, 4, true, 2, kFlagBright, 235, 0);
        // Flowing kite tail ribbon + kite string
        const float tx[6] = {0.0f, 0.10f, -0.08f, 0.12f, -0.06f, 0.06f};
        const float ty[6] = {0.14f, 0.26f, 0.36f, 0.46f, 0.56f, 0.64f};
        AddPoly3D(tx, ty, nullptr, 6, false, 1, kFlagBright | kFlagSway, 240, 1);
        // Graceful swaying willow strands on left & right edges
        for (int w = 0; w < 4; ++w) {
            const float wx = (w < 2) ? (-0.68f + w * 0.14f) : (0.54f + (w - 2) * 0.14f);
            AddEdge3D(wx, -0.66f, -0.10f, wx + 0.05f, 0.22f, -0.10f, 0, kFlagSway, 170, 0);
        }
    } else {
        // 谷雨: 国色三层牡丹 ("谷雨三朝看牡丹" - Lush 3-tier Peony Blossom!)
        const int counts[3] = {8, 6, 5};
        const float rads[3] = {0.56f, 0.38f, 0.20f};
        const uint8_t cols[3] = {0, 1, 2};
        for (int tier = 0; tier < 3; ++tier) {
            const int n = counts[tier];
            for (int p = 0; p < n; ++p) {
                const float ba = static_cast<float>(p) * (kTwoPi / static_cast<float>(n)) +
                                 static_cast<float>(tier) * 0.35f;
                const float ca = std::cos(ba), sa = std::sin(ba);
                const float px = -sa, py = ca;
                const float R = rads[tier];
                const float W = R * 0.34f;
                const float z0 = static_cast<float>(tier) * 0.06f;
                const float xs[5] = {0.0f, ca * R * 0.55f - px * W, ca * R,
                                     ca * R * 0.55f + px * W, 0.0f};
                const float ys[5] = {-0.06f, -0.06f + sa * R * 0.55f - py * W, -0.06f + sa * R,
                                     -0.06f + sa * R * 0.55f + py * W, -0.06f};
                const float zs[5] = {z0, z0 + 0.05f, z0 + 0.02f, z0 + 0.05f, z0};
                AddPoly3D(xs, ys, zs, 5, false, cols[tier], kFlagBright, 240, 1);
            }
        }
    }

    for (int i = 0; i < 380; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = std::sqrt(Rand01()) * 0.54f;
        AddCloudPt(std::cos(a) * r, -0.08f + std::sin(a) * r, RandRange(-0.12f, 0.14f),
                   (i % 4 == 0) ? 2 : ((i & 1) ? 0 : 1),
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0), 200);
    }
}

// Group 3: 立夏(0 东方墨竹) / 小满(1 风吹金麦穗) / 芒种(2 荷塘蜻蜓立荷苞)
void HoloRenderer::BuildSummerLotus(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 立夏: 东方翠竹 (3 Bamboo Stalks with Distinct Bamboo Nodes + Sharp Bamboo Leaf Clusters!)
        const float bx[3] = {-0.26f, 0.04f, 0.30f};
        const float btop[3] = {-0.46f, -0.64f, -0.38f};
        for (int s = 0; s < 3; ++s) {
            const float x = bx[s];
            AddEdge3D(x, 0.54f, 0.0f, x + 0.04f, btop[s], 0.0f, 0, kFlagBright, 245, 1);
            // Distinct horizontal bamboo joints (竹节!)
            for (int j = 0; j < 4; ++j) {
                const float jy = 0.36f - static_cast<float>(j) * 0.24f;
                if (jy < btop[s] + 0.05f) break;
                AddEdge3D(x - 0.045f, jy, 0.02f, x + 0.065f, jy, 0.02f, 2, kFlagBright, 250, 1);
                // Sharp slender bamboo leaves sprouting from node
                const float dir = ((s + j) & 1) ? 1.0f : -1.0f;
                AddEdge3D(x + 0.01f, jy, 0.02f, x + dir * 0.26f, jy - 0.14f, 0.06f, 1,
                          kFlagBright | kFlagSway, 235, 1);
                AddEdge3D(x + 0.01f, jy, 0.02f, x + dir * 0.22f, jy + 0.04f, 0.04f, 0,
                          kFlagBright | kFlagSway, 225, 0);
            }
        }
    } else if (variant == 1) {
        // 小满: 三株饱满低垂鎏金麦穗 (3 Heavy Golden Wheat Ears swaying in early summer breeze!)
        const float wx[3] = {-0.28f, 0.0f, 0.28f};
        const float curve[3] = {-0.14f, 0.10f, 0.16f};
        for (int w = 0; w < 3; ++w) {
            const float x0 = wx[w];
            const float x_mid = x0 + curve[w] * 0.4f;
            const float x_top = x0 + curve[w];
            // Slender wheat stalk
            AddEdge3D(x0, 0.54f, 0.0f, x_mid, -0.05f, 0.0f, 1, kFlagBright, 225, 1);
            AddEdge3D(x_mid, -0.05f, 0.0f, x_top, -0.54f, 0.02f, 0, kFlagBright | kFlagSway, 245, 1);
            // 6 pairs of plump golden wheat kernels + whiskers along top ear
            for (int k = 0; k < 6; ++k) {
                const float u = static_cast<float>(k) / 5.0f;
                const float kx = x_mid + (x_top - x_mid) * u;
                const float ky = -0.06f - u * 0.44f;
                AddEdge3D(kx, ky, 0.02f, kx - 0.09f, ky - 0.10f, 0.04f, 0, kFlagBright | kFlagSway, 245, 1);
                AddEdge3D(kx, ky, 0.02f, kx + 0.09f, ky - 0.10f, -0.02f, 2, kFlagBright | kFlagSway, 245, 1);
            }
        }
    } else {
        // 芒种: 荷塘蜻蜓立荷苞 ("小荷才露尖尖角，早有蜻蜓立上头"!)
        // Pointed lotus bud rising from water
        AddEdge3D(0.0f, 0.54f, 0.0f, 0.0f, 0.22f, 0.0f, 0, kFlagBright, 235, 1);
        const float bud_x[5] = {0.0f, -0.18f, 0.0f, 0.18f, 0.0f};
        const float bud_y[5] = {0.24f, 0.04f, -0.14f, 0.04f, 0.24f};
        AddPoly3D(bud_x, bud_y, nullptr, 5, false, 1, kFlagBright, 250, 1);
        // Unmistakable 4-winged Glowing Dragonfly perched right atop the lotus bud!
        AddEdge3D(-0.10f, -0.22f, 0.04f, 0.42f, -0.44f, 0.04f, 2, kFlagBright, 255, 1);  // Slender tail + body
        // Upper & lower left wings
        AddEdge3D(0.0f, -0.26f, 0.05f, -0.46f, -0.52f, 0.12f, 0, kFlagBright | kFlagSway, 250, 1);
        AddEdge3D(-0.46f, -0.52f, 0.12f, -0.32f, -0.34f, 0.08f, 0, kFlagBright | kFlagSway, 240, 0);
        AddEdge3D(-0.32f, -0.34f, 0.08f, 0.0f, -0.26f, 0.05f, 0, kFlagBright | kFlagSway, 240, 0);
        // Upper & lower right wings
        AddEdge3D(0.04f, -0.28f, 0.05f, -0.34f, -0.12f, 0.10f, 2, kFlagBright | kFlagSway, 240, 1);
        AddEdge3D(0.04f, -0.28f, 0.05f, 0.36f, -0.62f, -0.06f, 0, kFlagBright | kFlagSway, 250, 1);
        AddEdge3D(0.36f, -0.62f, -0.06f, 0.20f, -0.38f, -0.02f, 0, kFlagBright | kFlagSway, 235, 0);
    }

    for (int i = 0; i < 380; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = RandRange(0.08f, 0.56f);
        AddCloudPt(std::cos(a) * r, RandRange(-0.48f, 0.46f), std::sin(a) * r * 0.6f,
                   (i % 3 == 0) ? 2 : ((i & 1) ? 0 : 1),
                   kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0), 195);
    }
}

// Group 4: 夏至(0 浑天星仪曜阳) / 小暑(1 江南宫廷团扇) / 大暑(2 九瓣盛放夏荷)
void HoloRenderer::BuildSummerSun(uint8_t variant) {
    if (variant == 0) {
        // 夏至: 古代浑天星仪 + 十二芒鎏金曜阳 (360-deg Armillary Sphere!)
        oscillate_yaw_ = false;
        float cx[16], cy[16];
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 16.0f);
            cx[i] = std::cos(a) * 0.25f; cy[i] = -0.06f + std::sin(a) * 0.25f;
        }
        AddPoly3D(cx, cy, nullptr, 16, true, 3, kFlagBright | kFlagNoRotate, 255, 1);
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 12.0f);
            const float r1 = (i & 1) ? 0.46f : 0.62f;
            AddEdge3D(std::cos(a) * 0.29f, -0.06f + std::sin(a) * 0.29f, 0.0f,
                      std::cos(a) * r1, -0.06f + std::sin(a) * r1, 0.0f, (i & 1) ? 1 : 0,
                      kFlagBright | kFlagNoRotate, 240, 1);
        }
        const float tilts[2] = {0.48f, -0.68f}, rads[2] = {0.56f, 0.68f};
        for (int g = 0; g < 2; ++g) {
            float rx[20], ry[20], rz[20];
            const float ct = std::cos(tilts[g]), st = std::sin(tilts[g]);
            for (int i = 0; i < 20; ++i) {
                const float a = static_cast<float>(i) * (kTwoPi / 20.0f);
                const float lx = std::cos(a) * rads[g];
                rx[i] = lx * ct; ry[i] = -0.06f + lx * st; rz[i] = std::sin(a) * rads[g];
            }
            AddPoly3D(rx, ry, rz, 20, true, g, kFlagBright | (g == 1 ? kFlagRingB : 0), 230, 1);
        }
    } else if (variant == 1) {
        // 小暑: 江南宫廷圆形团扇 (Traditional Chinese Round Silk Fan + Handle + Tassel!)
        oscillate_yaw_ = true;
        float fx[24], fy[24];
        for (int i = 0; i < 24; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 24.0f);
            fx[i] = std::cos(a) * 0.46f; fy[i] = -0.18f + std::sin(a) * 0.42f;
        }
        AddPoly3D(fx, fy, nullptr, 24, true, 0, kFlagBright, 250, 1);
        // Fan bamboo ribs radiating from base of fan
        for (int r = -3; r <= 3; ++r) {
            const float a = -kPi * 0.5f + static_cast<float>(r) * 0.34f;
            AddEdge3D(0.0f, 0.24f, 0.02f, std::cos(a) * 0.42f, -0.18f + std::sin(a) * 0.38f, 0.02f,
                      1, kFlagBright, 200, 0);
        }
        // Wooden fan handle + hanging silk tassel
        AddEdge3D(0.0f, 0.24f, 0.0f, 0.0f, 0.52f, 0.0f, 2, kFlagBright, 250, 1);
        AddEdge3D(0.0f, 0.52f, 0.0f, 0.08f, 0.66f, 0.02f, 1, kFlagSway | kFlagBright, 235, 1);
        AddEdge3D(0.0f, 0.52f, 0.0f, -0.06f, 0.64f, -0.02f, 0, kFlagSway | kFlagBright, 235, 0);
    } else {
        // 大暑: 盛放九瓣大夏荷 + 碧绿大荷叶托盘
        oscillate_yaw_ = true;
        float px[16], py[16], pz[16];
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 16.0f);
            px[i] = std::cos(a) * 0.64f; py[i] = 0.32f; pz[i] = std::sin(a) * 0.64f;
        }
        AddPoly3D(px, py, pz, 16, true, 1, kFlagBright, 215, 1);
        const float pa[7] = {0.0f, -0.44f, 0.44f, -0.86f, 0.86f, -1.24f, 1.24f};
        const float pl[7] = {0.68f, 0.62f, 0.62f, 0.55f, 0.55f, 0.45f, 0.45f};
        for (int p = 0; p < 7; ++p) {
            const float sa = std::sin(pa[p]), ca = std::cos(pa[p]), L = pl[p], W = L * 0.28f;
            const float lx[5] = {0.0f, sa * L * 0.5f - ca * W, sa * L, sa * L * 0.5f + ca * W, 0.0f};
            const float ly[5] = {0.28f, 0.28f - ca * L * 0.5f - sa * W, 0.28f - ca * L,
                                 0.28f - ca * L * 0.5f + sa * W, 0.28f};
            AddPoly3D(lx, ly, nullptr, 5, false, (p < 3) ? 0 : 2, kFlagBright | kFlagBreath, 245, 1);
        }
    }

    for (int i = 0; i < 380; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = std::sqrt(Rand01()) * 0.50f;
        AddCloudPt(std::cos(a) * r, -0.10f + std::sin(a) * r, RandRange(-0.18f, 0.18f),
                   (i % 3 == 0) ? 2 : ((i & 1) ? 0 : 1),
                   kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0), 210);
    }
}

// Group 5: 立秋(0 一叶知秋梧桐叶) / 处暑(1 江南乌篷小舟与银河) / 白露(2 蒹葭芦苇与水晶露珠)
void HoloRenderer::BuildAutumnMoon(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 立秋: 一叶知秋 · 宽大三裂中国梧桐叶 (Chinese Parasol Leaf!)
        const float px[13] = {
            0.0f, -0.26f, -0.54f, -0.34f, -0.26f, 0.0f,
            0.26f, 0.34f, 0.54f, 0.26f, 0.0f};
        const float py[11] = {
            0.26f, 0.20f, -0.06f, -0.20f, -0.38f, -0.58f,
            -0.38f, -0.20f, -0.06f, 0.20f, 0.26f};
        AddPoly3D(px, py, nullptr, 11, false, 0, kFlagBright, 250, 1);
        AddEdge3D(0.0f, 0.26f, 0.0f, 0.03f, 0.56f, 0.0f, 1, kFlagBright, 245, 1);
        AddEdge3D(0.0f, 0.20f, 0.03f, 0.0f, -0.50f, 0.04f, 2, kFlagBright, 220, 0);
        AddEdge3D(0.0f, 0.14f, 0.03f, -0.44f, -0.08f, 0.04f, 2, kFlagBright, 210, 0);
        AddEdge3D(0.0f, 0.14f, 0.03f, 0.44f, -0.08f, 0.04f, 2, kFlagBright, 210, 0);
    } else if (variant == 1) {
        // 处暑: 江南乌篷小舟 + 璀璨斜贯银河 (Jiangnan Covered Wooden Boat under Milky Way!)
        const float hull_x[6] = {-0.62f, -0.44f, 0.44f, 0.62f, 0.48f, -0.48f};
        const float hull_y[6] = {0.20f, 0.36f, 0.36f, 0.20f, 0.26f, 0.26f};
        AddPoly3D(hull_x, hull_y, nullptr, 6, true, 0, kFlagBright | kFlagSway, 250, 1);
        // Arched bamboo canopy (乌篷船篷!)
        const float can_x[7] = {-0.26f, -0.24f, -0.12f, 0.0f, 0.12f, 0.24f, 0.26f};
        const float can_y[7] = {0.24f, 0.08f, -0.02f, -0.05f, -0.02f, 0.08f, 0.24f};
        AddPoly3D(can_x, can_y, nullptr, 7, false, 1, kFlagBright | kFlagSway, 245, 1);
        // Hanging prow lantern + oar
        AddEdge3D(0.54f, 0.22f, 0.02f, 0.56f, 0.04f, 0.02f, 2, kFlagBright, 240, 1);
        AddEdge3D(-0.34f, 0.26f, 0.04f, -0.56f, 0.48f, 0.04f, 0, kFlagSway, 215, 0);
    } else {
        // 白露: 蒹葭苍苍(芦苇) + 顶部垂悬高光水晶大露珠 + 清冷弯月
        float dx[20], dy[20];
        for (int i = 0; i < 20; ++i) {
            const float t = static_cast<float>(i) * (kTwoPi / 20.0f);
            dx[i] = 0.28f * std::sin(t) * (0.52f + 0.48f * std::sin(t * 0.5f));
            dy[i] = -0.08f - 0.36f * std::cos(t);
        }
        AddPoly3D(dx, dy, nullptr, 20, true, 0, kFlagBright, 255, 1);
        const float hx[4] = {-0.11f, -0.15f, -0.13f, -0.07f};
        const float hy[4] = {-0.02f, 0.08f, 0.16f, 0.20f};
        AddPoly3D(hx, hy, nullptr, 4, false, 3, kFlagBright, 255, 1);
        // Swaying reed stalks (蒹葭芦苇) framing left & right
        AddEdge3D(-0.56f, 0.52f, -0.04f, -0.44f, -0.44f, 0.02f, 1, kFlagSway | kFlagBright, 220, 1);
        AddEdge3D(0.56f, 0.52f, -0.04f, 0.42f, -0.38f, 0.02f, 1, kFlagSway | kFlagBright, 220, 1);
    }

    // Sweeping Milky Way / autumn stardust (420 pts)
    for (int i = 0; i < 420; ++i) {
        const float s = RandRange(-0.88f, 0.88f);
        const float ay = -0.30f + s * 0.28f - 0.12f * std::cos(s * 2.2f) + RandRange(-0.14f, 0.14f);
        AddCloudPt(s, ay, -0.26f + RandRange(-0.14f, 0.14f),
                   (i % 4 == 0) ? 3 : ((i & 1) ? 1 : 0),
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0), 215);
    }
}

// Group 6: 秋分(0 金扇双银杏) / 寒露(1 东篱十六瓣秋菊) / 霜降(2 霜染五角红枫)
void HoloRenderer::BuildAutumnLeaves(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 秋分: 鎏金扇形银杏叶
        const float gx[13] = {
            0.0f, -0.22f, -0.48f, -0.60f, -0.46f, -0.18f, 0.0f,
            0.18f, 0.46f, 0.60f, 0.48f, 0.22f, 0.0f};
        const float gy[13] = {
            0.22f, 0.06f, -0.14f, -0.34f, -0.49f, -0.47f, -0.26f,
            -0.47f, -0.49f, -0.34f, -0.14f, 0.06f, 0.22f};
        AddPoly3D(gx, gy, nullptr, 13, false, 0, kFlagBright, 250, 1);
        AddEdge3D(0.0f, 0.22f, 0.0f, 0.04f, 0.56f, 0.0f, 1, kFlagBright, 240, 1);
        for (int v = -2; v <= 2; ++v) {
            if (v == 0) continue;
            AddEdge3D(0.0f, 0.18f, 0.03f, static_cast<float>(v) * 0.21f, -0.35f, 0.05f, 2,
                      kFlagBright, 200, 0);
        }
    } else if (variant == 1) {
        // 寒露: 东篱十六瓣金秋菊花 ("采菊东篱下" - 16-petal Chrysanthemum!)
        for (int p = 0; p < 16; ++p) {
            const float a = static_cast<float>(p) * (kTwoPi / 16.0f);
            const float ca = std::cos(a), sa = std::sin(a);
            const float px = -sa, py = ca;
            const float R = (p & 1) ? 0.54f : 0.44f;
            const float W = 0.065f;
            const float xs[4] = {ca * 0.10f, ca * R * 0.65f - px * W, ca * R, ca * R * 0.65f + px * W};
            const float ys[4] = {-0.08f + sa * 0.10f, -0.08f + sa * R * 0.65f - py * W,
                                 -0.08f + sa * R, -0.08f + sa * R * 0.65f + py * W};
            AddPoly3D(xs, ys, nullptr, 4, true, (p & 1) ? 0 : 1, kFlagBright, 235, 0);
        }
        // Golden chrysanthemum heart + slender stem
        AddEdge3D(0.0f, 0.36f, 0.0f, 0.04f, 0.56f, 0.0f, 1, kFlagBright, 230, 1);
    } else {
        // 霜降: 霜染五角红枫叶
        const float mx[17] = {
            0.0f, -0.10f, -0.39f, -0.27f, -0.60f, -0.31f, -0.22f, -0.12f, 0.0f,
            0.12f, 0.22f, 0.31f, 0.60f, 0.27f, 0.39f, 0.10f, 0.0f};
        const float my[17] = {
            0.26f, 0.24f, 0.28f, 0.08f, -0.06f, -0.18f, -0.43f, -0.28f, -0.59f,
            -0.28f, -0.43f, -0.18f, -0.06f, 0.08f, 0.28f, 0.24f, 0.26f};
        AddPoly3D(mx, my, nullptr, 17, false, 0, kFlagBright, 250, 1);
        AddEdge3D(0.0f, 0.26f, 0.0f, 0.03f, 0.56f, 0.0f, 1, kFlagBright, 240, 1);
        AddEdge3D(0.0f, 0.22f, 0.03f, 0.0f, -0.50f, 0.05f, 2, kFlagBright, 215, 0);
        AddEdge3D(0.0f, 0.22f, 0.03f, -0.49f, -0.06f, 0.04f, 2, kFlagBright, 200, 0);
        AddEdge3D(0.0f, 0.22f, 0.03f, 0.49f, -0.06f, 0.04f, 2, kFlagBright, 200, 0);
    }

    for (int i = 0; i < 380; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = std::sqrt(Rand01()) * 0.56f;
        AddCloudPt(std::cos(a) * r, -0.08f + std::sin(a) * r * 0.8f, RandRange(-0.18f, 0.18f),
                   (variant == 2 && i < 95) ? 2 : ((i % 3 == 0) ? 1 : 0),
                   kFlagTwinkle | ((i % 6 == 0) ? kFlagLarge : 0), 195);
    }
}

// Group 7: 立冬(0 围炉煮茶壶与热雾) / 小雪(1 江南飞檐雪亭) / 大雪(2 巨型六角雪花+极光)
void HoloRenderer::BuildWinterFrost(uint8_t variant) {
    oscillate_yaw_ = true;
    if (variant == 0) {
        // 立冬: 围炉煮茶 · 传统中式提梁茶壶 + 袅袅热茶雾气!
        float bx[16], by[16];
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 16.0f);
            bx[i] = std::cos(a) * 0.38f;
            by[i] = 0.14f + std::sin(a) * 0.28f;
        }
        AddPoly3D(bx, by, nullptr, 16, true, 0, kFlagBright, 250, 1);
        // Lid & finial knob
        AddEdge3D(-0.18f, -0.14f, 0.0f, 0.18f, -0.14f, 0.0f, 2, kFlagBright, 245, 1);
        AddEdge3D(0.0f, -0.14f, 0.0f, 0.0f, -0.22f, 0.0f, 2, kFlagBright, 250, 1);
        // Curved spout (壶嘴) on left
        const float spx[4] = {-0.34f, -0.52f, -0.58f, -0.54f};
        const float spy[4] = {0.14f, 0.06f, -0.10f, -0.16f};
        AddPoly3D(spx, spy, nullptr, 4, false, 0, kFlagBright, 245, 1);
        // Arched overhead handle (提梁!)
        float hx[11], hy[11];
        for (int i = 0; i <= 10; ++i) {
            const float a = kPi + (static_cast<float>(i) / 10.0f) * kPi;
            hx[i] = std::cos(a) * 0.30f;
            hy[i] = -0.10f + std::sin(a) * 0.32f;
        }
        AddPoly3D(hx, hy, nullptr, 11, false, 2, kFlagBright, 240, 1);
        // Rising fragrant steam wisps above spout & lid!
        for (int s = 0; s < 3; ++s) {
            const float ox = -0.46f + static_cast<float>(s) * 0.26f;
            const float stx[4] = {ox, ox - 0.05f, ox + 0.05f, ox - 0.02f};
            const float sty[4] = {-0.24f, -0.38f, -0.52f, -0.66f};
            AddPoly3D(stx, sty, nullptr, 4, false, 1, kFlagSway | kFlagBright, 215, 0);
        }
    } else if (variant == 1) {
        // 小雪: 江南双层翘角飞檐雪亭 (Traditional Chinese Upturned-Eaves Pavilion!)
        // Top finial + upper upturned roof eaves
        AddEdge3D(0.0f, -0.68f, 0.0f, 0.0f, -0.56f, 0.0f, 2, kFlagBright, 250, 1);
        const float r1x[5] = {-0.50f, -0.34f, 0.0f, 0.34f, 0.50f};
        const float r1y[5] = {-0.34f, -0.28f, -0.56f, -0.28f, -0.34f};
        AddPoly3D(r1x, r1y, nullptr, 5, false, 0, kFlagBright, 255, 1);
        AddEdge3D(-0.42f, -0.28f, 0.0f, 0.42f, -0.28f, 0.0f, 2, kFlagBright, 230, 1);
        // Second lower upturned eaves
        const float r2x[5] = {-0.62f, -0.46f, 0.0f, 0.46f, 0.62f};
        const float r2y[5] = {-0.08f, -0.02f, -0.26f, -0.02f, -0.08f};
        AddPoly3D(r2x, r2y, nullptr, 5, false, 0, kFlagBright, 255, 1);
        AddEdge3D(-0.54f, -0.02f, 0.0f, 0.54f, -0.02f, 0.0f, 2, kFlagBright, 235, 1);
        // 4 pavilion columns + stone base platform
        const float colx[4] = {-0.36f, -0.14f, 0.14f, 0.36f};
        for (int c = 0; c < 4; ++c) {
            AddEdge3D(colx[c], -0.02f, 0.0f, colx[c], 0.42f, 0.0f, 1, kFlagBright, 235, 1);
        }
        AddEdge3D(-0.52f, 0.42f, 0.0f, 0.52f, 0.42f, 0.0f, 2, kFlagBright, 245, 1);
        AddEdge3D(-0.58f, 0.49f, 0.0f, 0.58f, 0.49f, 0.0f, 0, kFlagBright, 225, 1);
    } else {
        // 大雪: 巨型六角晶体雪花雕塑 + 流动极光幕布
        float hx[6], hy[6];
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 6.0f);
            hx[i] = std::cos(a) * 0.16f; hy[i] = -0.06f + std::sin(a) * 0.16f;
        }
        AddPoly3D(hx, hy, nullptr, 6, true, 3, kFlagBright, 250, 1);
        for (int arm = 0; arm < 6; ++arm) {
            const float a = static_cast<float>(arm) * (kTwoPi / 6.0f);
            const float ca = std::cos(a), sa = std::sin(a);
            AddEdge3D(ca * 0.16f, -0.06f + sa * 0.16f, 0.0f, ca * 0.62f, -0.06f + sa * 0.62f, 0.0f,
                      0, kFlagBright, 250, 1);
            const float bpos[2] = {0.32f, 0.48f}, blen[2] = {0.20f, 0.14f};
            for (int b = 0; b < 2; ++b) {
                const float bx = ca * bpos[b], by = -0.06f + sa * bpos[b];
                for (int side = -1; side <= 1; side += 2) {
                    const float ba = a + static_cast<float>(side) * (kPi / 3.0f);
                    AddEdge3D(bx, by, 0.0f, bx + std::cos(ba) * blen[b], by + std::sin(ba) * blen[b],
                              0.03f * static_cast<float>(side), 2, kFlagBright, 225, 0);
                }
            }
        }
        for (int i = 0; i < 140; ++i) {
            const float u = static_cast<float>(i) / 139.0f;
            AddCloudPt(-0.82f + u * 1.64f, -0.64f + std::sin(u * 5.0f) * 0.09f + RandRange(-0.06f, 0.06f),
                       -0.28f, (i & 1) ? 1 : 0, kFlagNoRotate | kFlagTwinkle | kFlagSway, 210);
        }
    }

    for (int i = 0; i < 340; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = RandRange(0.08f, 0.60f);
        AddCloudPt(std::cos(a) * r, -0.06f + std::sin(a) * r, RandRange(-0.14f, 0.14f),
                   (i % 3 == 0) ? 2 : 0, kFlagTwinkle | ((i % 7 == 0) ? kFlagLarge : 0), 195);
    }
}

// Group 8: 冬至(0 暖金八角团圆宫灯) / 小寒(1 岁寒迎客青松) / 大寒(2 踏雪寻梅·折枝红梅)
void HoloRenderer::BuildWinterLantern(uint8_t variant) {
    oscillate_yaw_ = true;
    // Serene outer frost halo (110 delicate ice-blue mist particles — never looks like chaotic flying snow!)
    for (int i = 0; i < 110; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 110.0f) * 2.0f;
        const float r = RandRange(0.64f, 0.74f);
        AddCloudPt(std::cos(a) * r, RandRange(-0.34f, 0.30f), std::sin(a) * r, 1,
                   kFlagTwinkle | ((i % 8 == 0) ? kFlagLarge : 0), 155);
    }

    if (variant == 0) {
        // 冬至: 中式暖金八角团圆宫灯
        float ox[8], oy[8];
        for (int i = 0; i < 8; ++i) {
            const float a = (static_cast<float>(i) + 0.5f) * (kTwoPi / 8.0f);
            ox[i] = std::cos(a) * 0.40f; oy[i] = -0.06f + std::sin(a) * 0.40f;
        }
        AddPoly3D(ox, oy, nullptr, 8, true, 0, kFlagBright, 255, 1);
        AddEdge3D(0.0f, -0.64f, 0.0f, 0.0f, -0.46f, 0.0f, 0, kFlagBright, 240, 1);
        AddEdge3D(0.0f, 0.34f, 0.0f, 0.0f, 0.60f, 0.0f, 0, kFlagSway | kFlagBright, 240, 1);
        for (int i = 0; i < 220; ++i) {
            const float r = std::sqrt(Rand01()) * 0.34f, a = RandRange(0.0f, kTwoPi);
            AddCloudPt(std::cos(a) * r, -0.06f + std::sin(a) * r, RandRange(-0.14f, 0.14f),
                       (r < 0.15f) ? 3 : 0, kFlagBright | kFlagTwinkle, 240);
        }
    } else if (variant == 1) {
        // 小寒: 岁寒迎客青松 (Chinese Welcoming Pine Tree: Gnarled Trunk + 3 Layered Pine Canopy Clouds!)
        const float tx[6] = {-0.14f, -0.06f, 0.04f, -0.04f, 0.02f, -0.06f};
        const float ty[6] = {0.52f, 0.30f, 0.10f, -0.12f, -0.32f, -0.44f};
        AddPoly3D(tx, ty, nullptr, 6, false, 2, kFlagBright, 235, 1);
        // Reaching welcoming branch to right + 3 layered flat pine needle canopy clouds
        AddEdge3D(0.02f, 0.02f, 0.0f, 0.42f, -0.06f, 0.04f, 2, kFlagBright, 230, 1);
        const float cx[3] = {-0.14f, 0.28f, -0.02f};
        const float cy[3] = {-0.46f, -0.10f, -0.24f};
        const float cw[3] = {0.30f, 0.26f, 0.34f};
        for (int c = 0; c < 3; ++c) {
            float px[10], py[10];
            for (int k = 0; k < 10; ++k) {
                const float a = static_cast<float>(k) * (kTwoPi / 10.0f);
                px[k] = cx[c] + std::cos(a) * cw[c];
                py[k] = cy[c] + std::sin(a) * 0.10f;
            }
            AddPoly3D(px, py, nullptr, 10, true, 0, kFlagBright, 250, 1);
            for (int p = 0; p < 70; ++p) {
                const float a = RandRange(0.0f, kTwoPi), r = std::sqrt(Rand01());
                AddCloudPt(cx[c] + std::cos(a) * cw[c] * r, cy[c] + std::sin(a) * 0.09f * r,
                           RandRange(-0.08f, 0.08f), (p % 5 == 0) ? 2 : 0, kFlagTwinkle, 220);
            }
        }
    } else {
        // 大寒: 踏雪寻梅 (Oriental Gnarled Plum Branch + 4 Blazing 5-Petal Vermilion Plum Blossoms!)
        const float bx[5] = {-0.48f, -0.20f, 0.04f, 0.28f, 0.48f};
        const float by[5] = {0.32f, 0.14f, 0.02f, -0.18f, -0.34f};
        AddPoly3D(bx, by, nullptr, 5, false, 2, kFlagBright, 215, 1);
        AddEdge3D(-0.16f, 0.12f, 0.0f, -0.32f, -0.18f, 0.04f, 2, kFlagBright, 200, 0);
        AddEdge3D(0.10f, -0.02f, 0.0f, 0.34f, 0.14f, -0.04f, 2, kFlagBright, 200, 0);
        const float fx[4] = {-0.28f, 0.02f, 0.30f, 0.26f};
        const float fy[4] = {-0.14f, 0.00f, -0.22f, 0.14f};
        const float fr[4] = {0.14f, 0.18f, 0.15f, 0.13f};
        for (int f = 0; f < 4; ++f) {
            float px[10], py[10];
            for (int k = 0; k < 10; ++k) {
                const float a = static_cast<float>(k) * (kTwoPi / 10.0f);
                const float r = (k & 1) ? (fr[f] * 0.55f) : fr[f];
                px[k] = fx[f] + std::cos(a) * r; py[k] = fy[f] + std::sin(a) * r;
            }
            AddPoly3D(px, py, nullptr, 10, true, 0, kFlagBright, 255, 1);
            for (int s = 0; s < 48; ++s) {
                const float a = RandRange(0.0f, kTwoPi), r = RandRange(0.0f, fr[f] * 0.78f);
                AddCloudPt(fx[f] + std::cos(a) * r, fy[f] + std::sin(a) * r, 0.05f,
                           (s < 12) ? 3 : 0, kFlagBright | kFlagLarge | kFlagTwinkle, 250);
            }
        }
    }
}

void HoloRenderer::RebuildScene() {
    cloud_count_ = 0;
    edge_count_ = 0;
    oscillate_yaw_ = false;
    if (recipe_.motif_mode != MotifMode::kBuiltinTemplate) return;

    switch (recipe_.builtin_template) {
        case VisualTemplate::kChristmas: BuildChristmas(); break;
        case VisualTemplate::kSpringFestival: BuildSpringLantern(); break;
        case VisualTemplate::kHalloween: BuildHalloween(); break;
        case VisualTemplate::kMidAutumn: BuildMidAutumn(); break;
        case VisualTemplate::kCustomDay: BuildBirthday(); break;
        case VisualTemplate::kTermSpringRain: BuildSpringRain(recipe_.template_variant); break;
        case VisualTemplate::kTermSpringBlossom: BuildSpringBlossom(recipe_.template_variant); break;
        case VisualTemplate::kTermSummerLotus: BuildSummerLotus(recipe_.template_variant); break;
        case VisualTemplate::kTermSummerSun: BuildSummerSun(recipe_.template_variant); break;
        case VisualTemplate::kTermAutumnMoon: BuildAutumnMoon(recipe_.template_variant); break;
        case VisualTemplate::kTermAutumnLeaves: BuildAutumnLeaves(recipe_.template_variant); break;
        case VisualTemplate::kTermWinterFrost: BuildWinterFrost(recipe_.template_variant); break;
        case VisualTemplate::kTermWinterLantern: BuildWinterLantern(recipe_.template_variant); break;
    }

    // HD Contour Volumetric Jewel-Dust Enrichment Pass for ALL 24 Solar Terms & Edge Sculptures:
    // Wraps every traditional silhouette in ~650 vivid shimmering 3D stardust & diamond-glint jewels!
    if (edge_count_ > 0 && recipe_.builtin_template != VisualTemplate::kChristmas) {
        const int target_enrich = std::min(650, std::max(0, kMaxCloud - cloud_count_ - 130));
        for (int i = 0; i < target_enrich; ++i) {
            const Edge3D& e = edges_[i % edge_count_];
            const float u = Rand01();
            const float px = e.x0 + (e.x1 - e.x0) * u + RandRange(-0.028f, 0.028f);
            const float py = e.y0 + (e.y1 - e.y0) * u + RandRange(-0.028f, 0.028f);
            const float pz = e.z0 + (e.z1 - e.z0) * u + RandRange(-0.052f, 0.052f);
            const uint8_t col = (i % 7 == 0) ? 3 : ((i % 11 == 0) ? 4 : e.color_slot);
            const uint8_t fl = (e.flags & (kFlagSway | kFlagBreath | kFlagNoRotate | kFlagRingB |
                                           kFlagCandle)) |
                               kFlagTwinkle | ((i & 1) ? kFlagLarge : 0) |
                               ((i % 3 == 0) ? kFlagBright : 0);
            AddCloudPt(px, py, pz, col, fl, static_cast<uint8_t>(RandRange(200.0f, 255.0f)));
        }
    }

    // Atmospheric volumetric diamond stardust nebula around EVERY sculpture (vivid collector depth!)
    const int nebula_pts = std::min(128, kMaxCloud - cloud_count_);
    for (int i = 0; i < nebula_pts; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = RandRange(0.46f, 0.86f);
        const float y = RandRange(-0.68f, 0.54f);
        const uint8_t col = (i % 4 == 0) ? 3 : ((i % 3 == 0) ? 2 : (i & 1));
        AddCloudPt(std::cos(a) * r, y, std::sin(a) * r, col,
                   kFlagTwinkle | kFlagRingB | ((i % 3 == 0) ? kFlagLarge : 0),
                   static_cast<uint8_t>(RandRange(145.0f, 225.0f)));
    }
}

// ==================== 7 Live Holographic Weather 3D Sculptures ====================

void HoloRenderer::BuildWeatherScene(WeatherCondition cond) {
    cloud_count_ = 0;
    edge_count_ = 0;
    oscillate_yaw_ = true;

    auto addCloudPuff = [&](float cx, float cy, float cz, float rx, float ry, float rz, int pts,
                            uint8_t col_a, uint8_t col_b) {
        // Scale volumetric cloud density +95% for ultra-vivid native 360x360 jewel-dust clouds!
        const int scaled_pts = (pts * 195) / 100;
        for (int i = 0; i < scaled_pts; ++i) {
            const float u = RandRange(-1.0f, 1.0f);
            const float th = RandRange(0.0f, kTwoPi);
            const float rad = std::cbrt(Rand01());
            const float sr = std::sqrt(std::max(0.0f, 1.0f - u * u));
            const float px = cx + rad * sr * std::cos(th) * rx;
            const float py = cy + rad * u * ry;
            const float pz = cz + rad * sr * std::sin(th) * rz;
            AddCloudPt(px, py, pz, (u < -0.15f) ? col_b : col_a,
                       kFlagTwinkle | ((i & 1) ? kFlagLarge : 0) |
                           ((u < -0.35f) ? kFlagBright : 0),
                       static_cast<uint8_t>(RandRange(190.0f, 255.0f)));
        }
    };

    // Helper: crisp iconic cumulus cloud silhouette (glowing contour outline + soft volumetric interior!)
    auto addIconCloud = [&](float cx, float cy, float cz, float sc, uint8_t outline_col,
                            uint8_t fill_col, uint8_t hi_col) {
        // Classic unmistakable flat-bottom 3-dome cumulus cloud contour (26 smooth vertices)
        float ox[26], oy[26], oz[26];
        int n = 0;
        // Bottom flat base: left -> right
        ox[n] = cx - 0.44f * sc; oy[n] = cy + 0.14f * sc; oz[n] = cz; ++n;
        ox[n] = cx + 0.44f * sc; oy[n] = cy + 0.14f * sc; oz[n] = cz; ++n;
        // Right puff arc (bottom-right up to right shoulder)
        for (int i = 0; i <= 6; ++i) {
            const float a = 0.50f * kPi - (static_cast<float>(i) / 6.0f) * (1.28f * kPi);
            ox[n] = cx + (0.34f + std::cos(a) * 0.21f) * sc;
            oy[n] = cy + (-0.01f + std::sin(a) * 0.16f) * sc;
            oz[n] = cz;
            ++n;
        }
        // Tall central cumulus dome (right shoulder over apex to left shoulder)
        for (int i = 0; i <= 8; ++i) {
            const float a = -0.16f * kPi - (static_cast<float>(i) / 8.0f) * (0.82f * kPi);
            ox[n] = cx + (0.02f + std::cos(a) * 0.30f) * sc;
            oy[n] = cy + (-0.11f + std::sin(a) * 0.27f) * sc;
            oz[n] = cz;
            ++n;
        }
        // Left puff arc (left shoulder down to bottom-left)
        for (int i = 0; i <= 6; ++i) {
            const float a = -0.78f * kPi - (static_cast<float>(i) / 6.0f) * (0.72f * kPi);
            ox[n] = cx + (-0.33f + std::cos(a) * 0.22f) * sc;
            oy[n] = cy + (-0.01f + std::sin(a) * 0.16f) * sc;
            oz[n] = cz;
            ++n;
        }
        AddPoly3D(ox, oy, oz, n, true, outline_col, kFlagBright, 250, 1);
        // Subtle 3D rim depth line slightly behind front outline
        for (int i = 0; i < n; ++i) oz[i] = cz - 0.10f * sc;
        AddPoly3D(ox, oy, oz, n, true, fill_col, 0, 175, 0);

        // Soft luminous puff fill strictly inside the 3 cloud domes
        addCloudPuff(cx - 0.30f * sc, cy - 0.01f * sc, cz, 0.22f * sc, 0.15f * sc, 0.14f * sc, 95,
                     fill_col, hi_col);
        addCloudPuff(cx + 0.02f * sc, cy - 0.12f * sc, cz + 0.02f * sc, 0.29f * sc, 0.23f * sc,
                     0.18f * sc, 155, fill_col, hi_col);
        addCloudPuff(cx + 0.31f * sc, cy - 0.01f * sc, cz, 0.21f * sc, 0.15f * sc, 0.14f * sc, 90,
                     fill_col, hi_col);
    };

    switch (cond) {
        case WeatherCondition::kSunnyDay: {
            // Harmonious radiant 3D golden sun: glowing core + clean circular corona + 12 balanced sculpted light beams!
            oscillate_yaw_ = true;
            constexpr float cy = -0.07f;
            // 1. Rich luminous 3D solar sphere (incandescent white-gold core -> radiant amber surface)
            for (int i = 0; i < 460; ++i) {
                const float u = RandRange(-1.0f, 1.0f);
                const float th = RandRange(0.0f, kTwoPi);
                const float r = 0.27f * (0.35f + 0.65f * std::cbrt(Rand01()));
                const float sr = std::sqrt(std::max(0.0f, 1.0f - u * u));
                AddCloudPt(r * sr * std::cos(th), cy + r * u, r * sr * std::sin(th),
                           (r < 0.15f) ? 3 : ((r < 0.22f) ? 4 : 0),
                           kFlagTwinkle | kFlagBright | ((i % 3 == 0) ? kFlagLarge : 0), 252);
            }
            // 2. Crisp glowing circular solar corona ring (cohesive halo framing the sun disc!)
            {
                constexpr int kRingN = 28;
                float rx[kRingN], ry[kRingN];
                for (int i = 0; i < kRingN; ++i) {
                    const float a = static_cast<float>(i) * (kTwoPi / static_cast<float>(kRingN));
                    rx[i] = std::cos(a) * 0.30f;
                    ry[i] = cy + std::sin(a) * 0.30f;
                }
                AddPoly3D(rx, ry, nullptr, kRingN, true, 4, kFlagBright | kFlagBreath, 240, 1);
            }
            // 3. 12 harmonious sculpted tapered sunbeams (alternating long/short, soft gap from disc, gentle breathing!)
            for (int i = 0; i < 12; ++i) {
                const float a = static_cast<float>(i) * (kTwoPi / 12.0f) - kPi * 0.5f;
                const float ca = std::cos(a), sa = std::sin(a);
                const float tx = -sa, ty = ca;
                const bool primary = ((i & 1) == 0);
                const float r0 = 0.36f;
                const float r1 = primary ? 0.60f : 0.49f;
                const float hw = primary ? 0.032f : 0.022f;
                // Sculpted diamond-tapered golden ray triangle (base -> luminous tip)
                const float bx0 = ca * r0 + tx * hw, by0 = cy + sa * r0 + ty * hw;
                const float bx1 = ca * r0 - tx * hw, by1 = cy + sa * r0 - ty * hw;
                const float tipx = ca * r1, tipy = cy + sa * r1;
                const uint8_t col = primary ? 4 : 0;
                AddEdge3D(bx0, by0, 0.0f, tipx, tipy, 0.0f, col, kFlagBright | kFlagBreath, 242, primary ? 1 : 0);
                AddEdge3D(bx1, by1, 0.0f, tipx, tipy, 0.0f, col, kFlagBright | kFlagBreath, 242, primary ? 1 : 0);
                AddEdge3D(bx0, by0, 0.0f, bx1, by1, 0.0f, col, kFlagBright | kFlagBreath, 210, 0);
                // Soft golden stardust flowing cleanly inside each sunbeam
                const int pts = primary ? 26 : 16;
                for (int p = 0; p < pts; ++p) {
                    const float u = Rand01();
                    const float r = r0 + u * (r1 - r0);
                    const float w = hw * (1.0f - u) * RandRange(-0.9f, 0.9f);
                    AddCloudPt(ca * r + tx * w, cy + sa * r + ty * w, RandRange(-0.03f, 0.03f),
                               (u < 0.35f) ? 3 : col,
                               kFlagTwinkle | kFlagBreath | ((p % 4 == 0) ? kFlagLarge : 0),
                               static_cast<uint8_t>(245 - static_cast<int>(u * 65.0f)));
                }
            }
            break;
        }
        case WeatherCondition::kClearNight: {
            // Exact closed geometric crescent moon (zero gap at tips!) + serene twinkling stars!
            oscillate_yaw_ = true;
            constexpr float cy = -0.08f;
            constexpr float R1 = 0.46f;
            constexpr float R2 = 0.37f;
            constexpr float d = 0.21f;  // Cutout circle centered at (+d, 0) in local moon coords
            // Exact circle-circle intersection points: x_int = (R1^2 - R2^2 + d^2)/(2d)
            const float x_int = (R1 * R1 - R2 * R2 + d * d) / (2.0f * d);
            const float y_int = std::sqrt(std::max(0.001f, R1 * R1 - x_int * x_int));
            const float a1_top = std::atan2(y_int, x_int);
            const float a2_top = std::atan2(y_int, x_int - d);
            // Romantic -22 deg upward tilt so the crescent cradles the starry night sky
            const float tilt = -0.38f;
            const float ct = std::cos(tilt), st = std::sin(tilt);
            auto rotX = [&](float lx, float ly) { return lx * ct - ly * st + 0.02f; };
            auto rotY = [&](float lx, float ly) { return cy + lx * st + ly * ct; };

            // Single 100% closed continuous crescent outline polygon (outer arc -> inner arc back to exact tip!)
            constexpr int kOutN = 22;
            constexpr int kInN = 18;
            constexpr int kTotalN = kOutN + kInN;
            float mx[kTotalN], my[kTotalN];
            for (int i = 0; i < kOutN; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(kOutN);
                const float a = a1_top + u * (kTwoPi - 2.0f * a1_top);
                const float lx = std::cos(a) * R1;
                const float ly = std::sin(a) * R1;
                mx[i] = rotX(lx, ly);
                my[i] = rotY(lx, ly);
            }
            for (int i = 0; i < kInN; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(kInN);
                const float a = (kTwoPi - a2_top) - u * (kTwoPi - 2.0f * a2_top);
                const float lx = d + std::cos(a) * R2;
                const float ly = std::sin(a) * R2;
                mx[kOutN + i] = rotX(lx, ly);
                my[kOutN + i] = rotY(lx, ly);
            }
            AddPoly3D(mx, my, nullptr, kTotalN, true, 4, kFlagBright, 250, 1);

            // Dense luminous moonlight stardust fill strictly inside the exact same crescent region!
            int added = 0;
            for (int tries = 0; tries < 2800 && added < 560; ++tries) {
                const float lx = RandRange(-R1, x_int);
                const float ly = RandRange(-R1, R1);
                const float r1_sq = lx * lx + ly * ly;
                const float dx2 = lx - d;
                const float r2_sq = dx2 * dx2 + ly * ly;
                if (r1_sq <= (R1 - 0.01f) * (R1 - 0.01f) && r2_sq >= (R2 + 0.01f) * (R2 + 0.01f)) {
                    const bool near_rim = (r1_sq > (R1 - 0.06f) * (R1 - 0.06f));
                    AddCloudPt(rotX(lx, ly), rotY(lx, ly), RandRange(-0.07f, 0.07f),
                               near_rim ? 3 : ((added % 3 == 0) ? 4 : 2),
                               kFlagTwinkle | kFlagBright | ((added % 4 == 0) ? kFlagLarge : 0),
                               248);
                    ++added;
                }
            }

            // 3 delicate 4-point twinkling companion stars nestled in the crescent's hollow!
            static constexpr float kStarPos[3][3] = {
                {0.24f, -0.22f, 0.065f},
                {0.38f, -0.04f, 0.045f},
                {0.18f,  0.04f, 0.038f},
            };
            for (int s = 0; s < 3; ++s) {
                const float sx = kStarPos[s][0], sy = kStarPos[s][1], sr = kStarPos[s][2];
                AddEdge3D(sx - sr, sy, 0.04f, sx + sr, sy, 0.04f, 3, kFlagBright | kFlagBreath, 250, 0);
                AddEdge3D(sx, sy - sr * 1.2f, 0.04f, sx, sy + sr * 1.2f, 0.04f, 3,
                          kFlagBright | kFlagBreath, 250, 0);
                AddCloudPt(sx, sy, 0.04f, 4, kFlagTwinkle | kFlagBright | kFlagLarge, 255);
            }
            // Subtle distant starry sky dust
            for (int i = 0; i < 160; ++i) {
                const float sx = RandRange(-0.76f, 0.76f);
                const float sy = RandRange(-0.56f, 0.36f);
                AddCloudPt(sx, sy, RandRange(-0.32f, -0.14f), (i % 3 == 0) ? 3 : ((i & 1) ? 0 : 1),
                           kFlagTwinkle | kFlagRingB, static_cast<uint8_t>(RandRange(115.0f, 190.0f)));
            }
            break;
        }
        case WeatherCondition::kCloudy: {
            // Iconic partly-cloudy / overcast: unmistakable outlined 3-dome cumulus cloud + peeking golden sun!
            oscillate_yaw_ = true;
            // Warm radiant sun disc + 7 crisp golden rays peeking behind upper-right cloud shoulder
            const float sx = 0.28f, sy = -0.28f, sz = -0.16f;
            for (int i = 0; i < 150; ++i) {
                const float a = RandRange(0.0f, kTwoPi);
                const float r = 0.18f * std::sqrt(Rand01());
                AddCloudPt(sx + std::cos(a) * r, sy + std::sin(a) * r, sz,
                           (r < 0.09f) ? 3 : 4, kFlagTwinkle | kFlagBright | kFlagLarge, 248);
            }
            for (int k = 0; k < 8; ++k) {
                const float a = -1.75f + static_cast<float>(k) * 0.44f;
                AddEdge3D(sx + std::cos(a) * 0.21f, sy + std::sin(a) * 0.21f, sz,
                          sx + std::cos(a) * 0.32f, sy + std::sin(a) * 0.32f, sz,
                          4, kFlagBright, 240, 1);
            }
            // Secondary soft silver back-cloud on upper-left for 3D depth
            addIconCloud(-0.22f, -0.16f, -0.18f, 0.58f, 1, 0, 3);
            // Primary iconic glowing foreground cumulus cloud
            addIconCloud(0.02f, 0.10f, 0.04f, 1.04f, 3, 0, 3);
            break;
        }
        case WeatherCondition::kRain: {
            // Unmistakable rain icon: high outlined steel-blue raincloud + 7 bold glowing 3D rain shafts & drops!
            oscillate_yaw_ = true;
            addIconCloud(0.0f, -0.28f, 0.02f, 0.96f, 0, 1, 2);
            // Two staggered rows of bold angled electric-cyan rain streaks + bright water droplets right under cloud
            static constexpr float kDropX[7] = {-0.34f, -0.20f, -0.06f, 0.08f, 0.22f, 0.36f, -0.12f};
            static constexpr float kDropY0[7] = {-0.08f, 0.02f, -0.09f, 0.04f, -0.07f, 0.01f, 0.16f};
            static constexpr float kDropLen[7] = {0.22f, 0.24f, 0.26f, 0.22f, 0.25f, 0.21f, 0.22f};
            for (int i = 0; i < 7; ++i) {
                const float x0 = kDropX[i], y0 = kDropY0[i];
                const float x1 = x0 - 0.075f, y1 = y0 + kDropLen[i];
                const float z = ((i & 1) ? 0.06f : -0.05f);
                AddEdge3D(x0, y0, z, x1, y1, z, (i & 1) ? 2 : 0, kFlagBright | kFlagSway, 250, 1);
                // Bright crystalline raindrop bead at bottom tip
                for (int d = 0; d < 12; ++d) {
                    const float u = static_cast<float>(d) / 11.0f;
                    AddCloudPt(x0 + (x1 - x0) * u + RandRange(-0.008f, 0.008f),
                               y0 + (y1 - y0) * u, z, (d > 8) ? 3 : 0,
                               kFlagTwinkle | kFlagBright | ((d > 9) ? kFlagLarge : 0), 245);
                }
            }
            break;
        }
        case WeatherCondition::kThunderstorm: {
            // Dramatic dark-violet stormcloud perched high + bold iconic jagged golden-yellow lightning bolt!
            oscillate_yaw_ = true;
            addIconCloud(0.0f, -0.32f, 0.02f, 1.00f, 1, 0, 1);
            // Thick double-edge golden-white lightning bolt plunging right beneath cloud center
            const float bxL[6] = {0.06f, -0.14f, 0.02f, -0.14f, 0.18f, 0.02f};
            const float byL[6] = {-0.14f, 0.10f, 0.10f, 0.42f, 0.06f, 0.06f};
            AddPoly3D(bxL, byL, nullptr, 6, true, 4, kFlagBright | kFlagNoRotate, 255, 1);
            const float bxCore[4] = {0.05f, -0.09f, 0.07f, -0.10f};
            const float byCore[4] = {-0.12f, 0.08f, 0.08f, 0.38f};
            AddPoly3D(bxCore, byCore, nullptr, 4, false, 3, kFlagBright | kFlagNoRotate, 255, 1);
            // Electric sparks crackling along the bolt
            for (int i = 0; i < 140; ++i) {
                const int seg = i % 3;
                const float u = Rand01();
                const float px = bxCore[seg] + (bxCore[seg + 1] - bxCore[seg]) * u + RandRange(-0.04f, 0.04f);
                const float py = byCore[seg] + (byCore[seg + 1] - byCore[seg]) * u + RandRange(-0.03f, 0.03f);
                AddCloudPt(px, py, RandRange(-0.04f, 0.04f), (i % 3 == 0) ? 3 : 4,
                           kFlagTwinkle | kFlagBright | ((i % 4 == 0) ? kFlagLarge : 0), 252);
            }
            break;
        }
        case WeatherCondition::kSnow: {
            // 100% distinct from Rain! Giant rotating 3D hexagonal crystal snowflake sculpture (NO raincloud!)
            oscillate_yaw_ = false;
            constexpr float cy = -0.06f;
            // 6 main crystalline arms + 2 tiers of symmetrical V-barbs + glowing hexagonal ice prism core
            for (int k = 0; k < 6; ++k) {
                const float a = static_cast<float>(k) * (kPi / 3.0f) - kPi * 0.5f;
                const float ca = std::cos(a), sa = std::sin(a);
                // Main crystal spine
                AddEdge3D(0.0f, cy, 0.0f, ca * 0.58f, cy + sa * 0.58f, 0.0f, 3, kFlagBright, 255, 1);
                // Inner V-barbs at 42% radius
                const float bx1 = ca * 0.25f, by1 = cy + sa * 0.25f;
                AddEdge3D(bx1, by1, 0.0f, bx1 + std::cos(a + 1.04f) * 0.16f,
                          by1 + std::sin(a + 1.04f) * 0.16f, 0.03f, 0, kFlagBright, 240, 1);
                AddEdge3D(bx1, by1, 0.0f, bx1 + std::cos(a - 1.04f) * 0.16f,
                          by1 + std::sin(a - 1.04f) * 0.16f, -0.03f, 0, kFlagBright, 240, 1);
                // Outer V-barbs at 72% radius
                const float bx2 = ca * 0.42f, by2 = cy + sa * 0.42f;
                AddEdge3D(bx2, by2, 0.0f, bx2 + std::cos(a + 1.04f) * 0.15f,
                          by2 + std::sin(a + 1.04f) * 0.15f, -0.03f, 2, kFlagBright, 245, 0);
                AddEdge3D(bx2, by2, 0.0f, bx2 + std::cos(a - 1.04f) * 0.15f,
                          by2 + std::sin(a - 1.04f) * 0.15f, 0.03f, 2, kFlagBright, 245, 0);
                // Dense shimmering frost jewel dust hugging every crystal arm
                for (int s = 0; s < 75; ++s) {
                    const float r = RandRange(0.05f, 0.59f);
                    const float spread = RandRange(-0.025f, 0.025f);
                    AddCloudPt(ca * r - sa * spread, cy + sa * r + ca * spread,
                               RandRange(-0.05f, 0.05f),
                               (s % 3 == 0) ? 3 : ((s & 1) ? 0 : 1),
                               kFlagTwinkle | kFlagBright | ((s % 5 == 0) ? kFlagLarge : 0), 245);
                }
            }
            // Inner glowing hexagonal ice crystal ring
            float hx[6], hy[6];
            for (int k = 0; k < 6; ++k) {
                const float a = static_cast<float>(k) * (kPi / 3.0f) - kPi * 0.5f;
                hx[k] = std::cos(a) * 0.21f;
                hy[k] = cy + std::sin(a) * 0.21f;
            }
            AddPoly3D(hx, hy, nullptr, 6, true, 0, kFlagBright, 250, 1);
            // Orthogonal 3D tilted crystal halo so it looks stunning even edge-on while rotating
            for (int i = 0; i < 160; ++i) {
                const float a = static_cast<float>(i) * (kTwoPi / 160.0f);
                AddCloudPt(std::cos(a) * 0.48f, cy + std::sin(a) * 0.16f, std::sin(a) * 0.48f,
                           (i % 4 == 0) ? 3 : 1, kFlagTwinkle | kFlagRingB, 215);
            }
            break;
        }
        case WeatherCondition::kFogWind: {
            oscillate_yaw_ = true;
            const float wy[4] = {-0.34f, -0.12f, 0.10f, 0.30f};
            const float wl[4] = {0.58f, 0.72f, 0.64f, 0.50f};
            for (int r = 0; r < 4; ++r) {
                float sx[14], sy[14];
                for (int i = 0; i < 14; ++i) {
                    const float u = static_cast<float>(i) / 13.0f;
                    sx[i] = -wl[r] + u * (wl[r] * 1.95f);
                    sy[i] = wy[r] + std::sin(u * kTwoPi * 0.9f + static_cast<float>(r) * 1.1f) * 0.08f;
                }
                AddPoly3D(sx, sy, nullptr, 14, false, (r & 1) ? 0 : 2, kFlagSway | kFlagBright, 225, 0);
                const float cx0 = sx[13], cy0 = sy[13] - 0.07f;
                float cx[9], cy[9];
                for (int k = 0; k < 9; ++k) {
                    const float a = 1.57f - (static_cast<float>(k) / 8.0f) * 4.4f;
                    const float rad = 0.085f * (1.0f - static_cast<float>(k) * 0.06f);
                    cx[k] = cx0 + std::cos(a) * rad;
                    cy[k] = cy0 + std::sin(a) * rad;
                }
                AddPoly3D(cx, cy, nullptr, 9, false, 0, kFlagSway | kFlagBright, 235, 0);
            }
            for (int i = 0; i < 660; ++i) {
                const float px = RandRange(-0.78f, 0.78f);
                const float py = RandRange(-0.46f, 0.42f);
                AddCloudPt(px, py, RandRange(-0.24f, 0.24f), (i % 3 == 0) ? 2 : ((i & 1) ? 0 : 1),
                           kFlagTwinkle | kFlagSway | ((i % 5 == 0) ? kFlagLarge : 0),
                           static_cast<uint8_t>(RandRange(130.0f, 225.0f)));
            }
            break;
        }
    }

    const int nebula_pts = std::min(88, kMaxCloud - cloud_count_);
    for (int i = 0; i < nebula_pts; ++i) {
        const float a = RandRange(0.0f, kTwoPi);
        const float r = RandRange(0.50f, 0.86f);
        const float y = RandRange(-0.66f, 0.52f);
        AddCloudPt(std::cos(a) * r, y, std::sin(a) * r, (i % 4 == 0) ? 3 : ((i % 3 == 0) ? 2 : (i & 1)),
                   kFlagTwinkle | kFlagRingB, static_cast<uint8_t>(RandRange(100.0f, 175.0f)));
    }
}

void HoloRenderer::ConfigureWeather(WeatherCondition cond, bool reset_intro) {
    scene_mode_ = SceneMode::kWeather;
    weather_mode_ = true;
    weather_cond_ = cond;
    recipe_.ResetDefaults();
    recipe_.trails_enabled = true;
    recipe_.glow_intensity = 86;
    recipe_.spin_speed = 36;

    switch (cond) {
        case WeatherCondition::kSunnyDay:
            recipe_.primary_color = 0xF59E0B;
            recipe_.secondary_color = 0xFB7185;
            recipe_.particle_color = 0xFFFBEB;
            recipe_.spin_speed = 46;
            break;
        case WeatherCondition::kClearNight:
            recipe_.primary_color = 0x93C5FD;
            recipe_.secondary_color = 0x6366F1;
            recipe_.particle_color = 0xFEF3C7;
            recipe_.spin_speed = 28;
            break;
        case WeatherCondition::kCloudy:
            recipe_.primary_color = 0x94A3B8;
            recipe_.secondary_color = 0x38BDF8;
            recipe_.particle_color = 0xFDE68A;
            recipe_.spin_speed = 24;
            break;
        case WeatherCondition::kRain:
            recipe_.primary_color = 0x38BDF8;
            recipe_.secondary_color = 0x818CF8;
            recipe_.particle_color = 0xE0F2FE;
            recipe_.spin_speed = 26;
            break;
        case WeatherCondition::kThunderstorm:
            recipe_.primary_color = 0x818CF8;
            recipe_.secondary_color = 0xC084FC;
            recipe_.particle_color = 0xFEF08A;
            recipe_.spin_speed = 32;
            break;
        case WeatherCondition::kSnow:
            recipe_.primary_color = 0x7DD3FC;
            recipe_.secondary_color = 0xA5B4FC;
            recipe_.particle_color = 0xFFFFFF;
            recipe_.spin_speed = 26;
            break;
        case WeatherCondition::kFogWind:
            recipe_.primary_color = 0x2DD4BF;
            recipe_.secondary_color = 0x94A3B8;
            recipe_.particle_color = 0xE2E8F0;
            recipe_.spin_speed = 34;
            break;
    }

    glow_gain_ = 0.84f + (static_cast<float>(recipe_.glow_intensity) / 100.0f) * 0.88f;
    blow_timer_ = 0.0f;
    sparkle_wave_ = 0.0f;
    ghost_pop_timer_ = 0.0f;
    candle_blown_until_ms_ = 0;
    snowstorm_until_ms_ = 0;
    lightning_.active = false;
    if (reset_intro) {
        intro_t_ = 0.0f;
        intro_finale_fired_ = false;
        ambient_fx_cooldown_ = 4.2f;
    }

    for (int i = 0; i < kMaxBursts; ++i) bursts_[i].active = false;
    for (int i = 0; i < kMaxRipples; ++i) ripples_[i].active = false;

    BuildWeatherScene(cond);
    InitAmbientPool();
    if (reset_intro) {
        ClearBuffer();
    }
}

void HoloRenderer::BuildClockScene() {
    // Pure distraction-free luxury chronometer: zero floating background dust!
    cloud_count_ = 0;
    edge_count_ = 0;
    oscillate_yaw_ = false;
}

void HoloRenderer::BuildPetScene() {
    // Pure pitch-black ElectronBot OLED face: zero floating background dust!
    cloud_count_ = 0;
    edge_count_ = 0;
    oscillate_yaw_ = false;
}

void HoloRenderer::ConfigureClock(bool reset_intro) {
    scene_mode_ = SceneMode::kClock;
    weather_mode_ = false;
    recipe_.ResetDefaults();
    recipe_.primary_color = 0x22D3EE;
    recipe_.secondary_color = 0x818CF8;
    recipe_.particle_color = 0xFEF3C7;
    recipe_.glow_intensity = 88;
    recipe_.spin_speed = 24;
    glow_gain_ = 0.84f + (static_cast<float>(recipe_.glow_intensity) / 100.0f) * 0.88f;
    blow_timer_ = 0.0f;
    sparkle_wave_ = 0.0f;
    ghost_pop_timer_ = 0.0f;
    candle_blown_until_ms_ = 0;
    snowstorm_until_ms_ = 0;
    lightning_.active = false;
    if (reset_intro) {
        intro_t_ = 1.6f;  // Crisp brisk entry so time is immediately readable!
        intro_finale_fired_ = true;
        ambient_fx_cooldown_ = 9.0f;
    }
    for (int i = 0; i < kMaxBursts; ++i) bursts_[i].active = false;
    for (int i = 0; i < kMaxRipples; ++i) ripples_[i].active = false;
    BuildClockScene();
    InitAmbientPool();
    if (reset_intro) ClearBuffer();
}

void HoloRenderer::ConfigurePet(PetEmotion emotion, bool reset_intro) {
    scene_mode_ = SceneMode::kPet;
    weather_mode_ = false;
    pet_emotion_ = emotion;
    pet_override_until_ms_ = 0;
    recipe_.ResetDefaults();
    recipe_.primary_color = 0x22D3EE;
    recipe_.secondary_color = 0x38BDF8;
    recipe_.particle_color = 0xE6FCFF;
    recipe_.glow_intensity = 90;
    recipe_.spin_speed = 26;
    glow_gain_ = 0.84f + (static_cast<float>(recipe_.glow_intensity) / 100.0f) * 0.88f;
    blow_timer_ = 0.0f;
    sparkle_wave_ = 0.0f;
    ghost_pop_timer_ = 0.0f;
    candle_blown_until_ms_ = 0;
    snowstorm_until_ms_ = 0;
    lightning_.active = false;
    if (reset_intro) {
        intro_t_ = 2.6f;  // Eyes wake up immediately with a crisp blink!
        intro_finale_fired_ = true;
        pet_blink_timer_ = 0.35f;
        pet_blink_phase_ = 0.0f;
        ambient_fx_cooldown_ = 10.0f;
    }
    for (int i = 0; i < kMaxBursts; ++i) bursts_[i].active = false;
    for (int i = 0; i < kMaxRipples; ++i) ripples_[i].active = false;
    BuildPetScene();
    InitAmbientPool();
    if (reset_intro) ClearBuffer();
}

void HoloRenderer::SetPetEmotion(PetEmotion emotion, bool voice_speaking) {
    pet_emotion_ = emotion;
    pet_speaking_mouth_ = voice_speaking;
}

HoloRenderer::PetEmotion HoloRenderer::ParsePetEmotion(const char* emotion_str) {
    if (emotion_str == nullptr || emotion_str[0] == '\0') return PetEmotion::kNeutral;
    if (std::strstr(emotion_str, "happy") || std::strstr(emotion_str, "laugh") ||
        std::strstr(emotion_str, "funny") || std::strstr(emotion_str, "delicious") ||
        std::strstr(emotion_str, "开心") || std::strstr(emotion_str, "笑")) {
        return PetEmotion::kHappy;
    }
    if (std::strstr(emotion_str, "lov") || std::strstr(emotion_str, "wink") ||
        std::strstr(emotion_str, "kiss") || std::strstr(emotion_str, "爱") ||
        std::strstr(emotion_str, "心")) {
        return PetEmotion::kLoving;
    }
    if (std::strstr(emotion_str, "surpris") || std::strstr(emotion_str, "shock") ||
        std::strstr(emotion_str, "astonish") || std::strstr(emotion_str, "惊")) {
        return PetEmotion::kSurprised;
    }
    if (std::strstr(emotion_str, "think") || std::strstr(emotion_str, "confus") ||
        std::strstr(emotion_str, "curious") || std::strstr(emotion_str, "思")) {
        return PetEmotion::kThinking;
    }
    if (std::strstr(emotion_str, "sad") || std::strstr(emotion_str, "cry") ||
        std::strstr(emotion_str, "embarrass") || std::strstr(emotion_str, "伤") ||
        std::strstr(emotion_str, "哭")) {
        return PetEmotion::kSad;
    }
    if (std::strstr(emotion_str, "angry") || std::strstr(emotion_str, "mad") ||
        std::strstr(emotion_str, "怒") || std::strstr(emotion_str, "生气")) {
        return PetEmotion::kAngry;
    }
    if (std::strstr(emotion_str, "sleep") || std::strstr(emotion_str, "tired") ||
        std::strstr(emotion_str, "cool") || std::strstr(emotion_str, "困")) {
        return PetEmotion::kSleepy;
    }
    if (std::strstr(emotion_str, "listen")) return PetEmotion::kListening;
    if (std::strstr(emotion_str, "speak")) return PetEmotion::kSpeaking;
    return PetEmotion::kNeutral;
}

const char* HoloRenderer::PetEmotionNameZh(PetEmotion emo) {
    switch (emo) {
        case PetEmotion::kNeutral:   return "待机灵眸";
        case PetEmotion::kListening: return "专注聆听";
        case PetEmotion::kSpeaking:  return "声波对话";
        case PetEmotion::kHappy:     return "开心笑眼";
        case PetEmotion::kLoving:    return "心动爱心";
        case PetEmotion::kSurprised: return "惊喜睁眼";
        case PetEmotion::kThinking:  return "好奇思考";
        case PetEmotion::kSad:       return "委屈泪光";
        case PetEmotion::kAngry:     return "傲娇怒目";
        case PetEmotion::kSleepy:    return "慵懒微眯";
    }
    return "待机灵眸";
}

HoloRenderer::PetEmotion HoloRenderer::NextPetEmotion(PetEmotion cur, int delta) {
    constexpr int kCount = 10;
    int idx = (static_cast<int>(cur) + delta) % kCount;
    if (idx < 0) idx += kCount;
    return static_cast<PetEmotion>(idx);
}

// ==================== Calm Ambient Sprites, Ripples, Fireworks, Lightning ====================

void HoloRenderer::Configure(const SceneRecipe& recipe) {
    scene_mode_ = SceneMode::kFestival;
    weather_mode_ = false;
    recipe_ = recipe;
    recipe_.Sanitize();
    glow_gain_ = 0.84f + (static_cast<float>(recipe_.glow_intensity) / 100.0f) * 0.88f;
    blow_timer_ = 0.0f;
    intro_t_ = 0.0f;
    intro_finale_fired_ = false;
    sparkle_wave_ = 0.0f;
    ghost_pop_timer_ = 0.0f;
    candle_blown_until_ms_ = 0;
    snowstorm_until_ms_ = 0;
    lightning_.active = false;
    ambient_fx_cooldown_ = 4.5f;  // Let the 4.0s cinematic intro play cleanly first!

    for (int i = 0; i < kMaxBursts; ++i) bursts_[i].active = false;
    for (int i = 0; i < kMaxRipples; ++i) ripples_[i].active = false;

    RebuildScene();
    InitAmbientPool();
    ClearBuffer();
}

void HoloRenderer::InitAmbientPool() {
    std::memset(ambient_, 0, sizeof(ambient_));
    ambient_count_ = std::clamp<int>(recipe_.particle_density / 2 + 6, 12, 18);

    if (scene_mode_ == SceneMode::kClock) {
        ambient_count_ = 0;
    } else if (scene_mode_ == SceneMode::kPet) {
        ambient_count_ = 0;
    } else if (weather_mode_) {
        switch (weather_cond_) {
            case WeatherCondition::kRain:         ambient_count_ = 24; break;
            case WeatherCondition::kThunderstorm: ambient_count_ = 24; break;
            case WeatherCondition::kSnow:         ambient_count_ = 18; break;
            case WeatherCondition::kClearNight:   ambient_count_ = 10; break;
            case WeatherCondition::kSunnyDay:     ambient_count_ = 8;  break;
            default:                              ambient_count_ = 8;  break;
        }
    } else if (recipe_.motif_mode == MotifMode::kBuiltinTemplate) {
        if (recipe_.builtin_template == VisualTemplate::kChristmas) ambient_count_ = 15;
        else if (recipe_.builtin_template == VisualTemplate::kTermWinterFrost) ambient_count_ = 15;
        else if (recipe_.builtin_template == VisualTemplate::kTermWinterLantern) ambient_count_ = 10;
        else if (recipe_.builtin_template == VisualTemplate::kTermSpringRain) ambient_count_ = 16;
        else if (recipe_.builtin_template == VisualTemplate::kTermSummerLotus) ambient_count_ = 14;
        else if (recipe_.builtin_template == VisualTemplate::kMidAutumn) ambient_count_ = 8;
        else if (recipe_.builtin_template == VisualTemplate::kHalloween) ambient_count_ = 8;
    }
    for (int i = 0; i < ambient_count_; ++i) {
        RespawnAmbient(ambient_[i], true);
        // Evenly stagger vertical height & balanced natural 3-tier sizes across the full obsidian sky!
        if (ambient_[i].kind == SpriteKind::kSnowflake15 ||
            ambient_[i].kind == SpriteKind::kSnowflake9) {
            const int tier = i % 3;  // Balanced mix: 0=far tiny, 1=mid medium, 2=near hero crystal
            ambient_[i].z = (tier == 0) ? 0.65f : ((tier == 1) ? 0.0f : -0.65f);
            ambient_[i].scale = (tier == 0) ? RandRange(3.2f, 4.4f)
                                            : ((tier == 1) ? RandRange(5.2f, 7.2f)
                                                           : RandRange(8.2f, 10.2f));
            ambient_[i].vy = (tier == 0) ? RandRange(9.5f, 12.5f)
                                         : ((tier == 1) ? RandRange(13.5f, 17.5f)
                                                        : RandRange(18.5f, 23.0f));
            ambient_[i].y = 18.0f + (static_cast<float>(i) + 0.5f) *
                                        (static_cast<float>(kHeight - 52) / static_cast<float>(ambient_count_));
            // Spread naturally across the entire sky width (no stiff side-rail columns!)
            ambient_[i].x = RandRange(24.0f, static_cast<float>(kWidth - 24));
        } else if (ambient_[i].kind == SpriteKind::kPetal11 ||
                   ambient_[i].kind == SpriteKind::kMaple13 ||
                   ambient_[i].kind == SpriteKind::kGinkgo13) {
            ambient_[i].y = (static_cast<float>(i) + 0.5f) *
                            (static_cast<float>(kHeight) / static_cast<float>(ambient_count_));
        }
    }
}

void HoloRenderer::RespawnAmbient(AmbientItem& it, bool initial_scatter) {
    it.active = 1;
    it.phase = RandRange(0.0f, kTwoPi);
    // Explicit 3-layer parallax depth: Far (+0.65), Mid (0.0), Near (-0.65)
    static constexpr float kDepthLayers[3] = {0.65f, 0.0f, -0.65f};
    const int layer = static_cast<int>(NextRand() % 3u);
    it.z = kDepthLayers[layer];
    it.scale = (layer == 0) ? RandRange(3.2f, 4.4f)
                            : ((layer == 1) ? RandRange(5.2f, 7.2f) : RandRange(8.2f, 10.2f));
    it.spin_speed = RandRange(0.18f, 0.48f) * ((NextRand() & 1) ? 1.0f : -1.0f);
    const float layer_speed = (layer == 0) ? 0.56f : ((layer == 1) ? 1.00f : 1.48f);
    it.life = 0.0f;
    it.max_life = 999.0f;
    it.color_slot = (NextRand() % 3 == 0) ? 1 : 2;

    SpriteKind kind = SpriteKind::kStar13;
    if (scene_mode_ == SceneMode::kClock) {
        kind = (NextRand() % 3 == 0) ? SpriteKind::kStar13 : SpriteKind::kFirefly;
        it.color_slot = (NextRand() % 3 == 0) ? 4 : 0;
    } else if (scene_mode_ == SceneMode::kPet) {
        kind = (pet_emotion_ == PetEmotion::kLoving) ? SpriteKind::kHeart11 : SpriteKind::kFirefly;
        it.color_slot = (pet_emotion_ == PetEmotion::kLoving) ? 5 : 0;
    } else if (weather_mode_) {
        switch (weather_cond_) {
            case WeatherCondition::kRain:
            case WeatherCondition::kThunderstorm:
                kind = SpriteKind::kRainStreak;
                it.color_slot = 0;
                break;
            case WeatherCondition::kSnow:
                kind = (it.z > 0.1f) ? SpriteKind::kSnowflake15 : SpriteKind::kSnowflake9;
                it.color_slot = 2;
                break;
            case WeatherCondition::kClearNight:
                kind = SpriteKind::kStar13;
                it.color_slot = 2;
                break;
            case WeatherCondition::kSunnyDay:
                kind = SpriteKind::kFirefly;
                it.color_slot = 2;
                break;
            default:
                kind = SpriteKind::kDot;
                it.color_slot = 2;
                break;
        }
    } else if (recipe_.motif_mode == MotifMode::kBuiltinTemplate) {
        switch (recipe_.builtin_template) {
            case VisualTemplate::kChristmas:
            case VisualTemplate::kTermWinterFrost:
                kind = (it.z > 0.1f) ? SpriteKind::kSnowflake15 : SpriteKind::kSnowflake9;
                it.color_slot = 2;
                break;
            case VisualTemplate::kTermSpringRain:
                kind = (recipe_.template_variant == 0) ? SpriteKind::kPetal11 : SpriteKind::kRainStreak;
                it.color_slot = 0;
                break;
            case VisualTemplate::kTermSpringBlossom:
                kind = SpriteKind::kPetal11;
                it.color_slot = (NextRand() & 1) ? 0 : 2;
                break;
            case VisualTemplate::kTermSummerLotus:
                kind = SpriteKind::kFirefly;
                it.color_slot = 2;
                break;
            case VisualTemplate::kTermAutumnLeaves:
                kind = (recipe_.template_variant == 0) ? SpriteKind::kGinkgo13 : SpriteKind::kMaple13;
                it.color_slot = (NextRand() & 1) ? 0 : 1;
                break;
            case VisualTemplate::kTermWinterLantern:
                kind = SpriteKind::kSnowflake9;
                it.color_slot = 1;
                break;
            case VisualTemplate::kMidAutumn:
                kind = (NextRand() % 2 == 0) ? SpriteKind::kLantern : SpriteKind::kDot;
                it.color_slot = 1;
                break;
            case VisualTemplate::kCustomDay:
                kind = (NextRand() % 2 == 0) ? SpriteKind::kHeart11 : SpriteKind::kBubble;
                it.color_slot = (NextRand() % 3);
                break;
            default:
                kind = SpriteKind::kDot;
                break;
        }
    } else {
        switch (recipe_.particle_shape) {
            case ParticleShape::kSnow: kind = (it.z > 0.1f) ? SpriteKind::kSnowflake15 : SpriteKind::kSnowflake9; break;
            case ParticleShape::kPetal: kind = SpriteKind::kPetal11; break;
            case ParticleShape::kFirefly: kind = SpriteKind::kFirefly; break;
            case ParticleShape::kCoin: kind = SpriteKind::kCoin11; break;
            case ParticleShape::kHeart: kind = SpriteKind::kHeart11; break;
            case ParticleShape::kMeteor: kind = SpriteKind::kRainStreak; break;
            default: kind = SpriteKind::kStar13; break;
        }
    }
    it.kind = kind;

    // Natural multi-scale snowfall across the full 360x440 sky with gentle breeze drift!
    if (kind == SpriteKind::kSnowflake15 || kind == SpriteKind::kSnowflake9) {
        it.x = RandRange(24.0f, static_cast<float>(kWidth - 24));
        it.y = initial_scatter ? RandRange(18.0f, static_cast<float>(kHeight - 34)) : 12.0f;
        it.vx = RandRange(-2.2f, 2.2f) * layer_speed;
        it.vy = RandRange(14.5f, 18.5f) * layer_speed;
    } else if (kind == SpriteKind::kPetal11 || kind == SpriteKind::kMaple13 ||
               kind == SpriteKind::kGinkgo13) {
        const bool left_side = (NextRand() & 1) != 0;
        it.x = left_side ? RandRange(24.0f, 106.0f) : RandRange(254.0f, 336.0f);
        it.y = initial_scatter ? RandRange(24.0f, static_cast<float>(kHeight - 46)) : 12.0f;
        it.vx = RandRange(-1.4f, 1.4f) * layer_speed;
        it.vy = RandRange(13.0f, 18.5f) * layer_speed;
    } else if (kind == SpriteKind::kRainStreak) {
        it.x = RandRange(36.0f, static_cast<float>(kWidth - 36));
        it.y = initial_scatter ? RandRange(24.0f, static_cast<float>(kHeight - 85)) : 20.0f;
        it.vx = -22.0f * layer_speed;
        it.vy = 158.0f * layer_speed;
    } else if (kind == SpriteKind::kLantern || kind == SpriteKind::kBubble || kind == SpriteKind::kHeart11) {
        const bool left_side = (NextRand() & 1) != 0;
        it.x = left_side ? RandRange(26.0f, 106.0f) : RandRange(254.0f, 334.0f);
        it.y = initial_scatter ? RandRange(40.0f, static_cast<float>(kHeight - 44))
                               : RandRange(static_cast<float>(kHeight - 64), static_cast<float>(kHeight - 28));
        it.vx = RandRange(-1.8f, 1.8f) * layer_speed;
        it.vy = -RandRange(16.0f, 24.0f) * layer_speed;
    } else {
        it.x = RandRange(30.0f, static_cast<float>(kWidth - 30));
        it.y = RandRange(30.0f, static_cast<float>(kHeight - 50));
        it.vx = RandRange(-5.5f, 5.5f) * layer_speed;
        it.vy = RandRange(-4.5f, 4.5f) * layer_speed;
    }
}

void HoloRenderer::SpawnRipple(float cx, float cz, uint8_t color_slot, float max_r) {
    for (int i = 0; i < kMaxRipples; ++i) {
        if (!ripples_[i].active) {
            ripples_[i].active = 1;
            ripples_[i].cx = cx; ripples_[i].cz = cz;
            ripples_[i].radius = 0.05f; ripples_[i].max_radius = max_r;
            ripples_[i].life = 0.0f; ripples_[i].max_life = 1.0f;
            ripples_[i].color_slot = color_slot;
            return;
        }
    }
}

void HoloRenderer::SpawnFirework(float cx, float cy, bool launch_from_bottom, uint32_t col_a,
                                 uint32_t col_b) {
    int slot = 0;
    float oldest = -1.0f;
    for (int i = 0; i < kMaxBursts; ++i) {
        if (!bursts_[i].active) { slot = i; break; }
        if (bursts_[i].age > oldest) { oldest = bursts_[i].age; slot = i; }
    }
    FireworkBurst& b = bursts_[slot];
    b.active = true;
    b.rising = launch_from_bottom;
    b.rx = cx;
    b.ry = launch_from_bottom ? static_cast<float>(kHeight - 36) : cy;
    b.target_y = cy;
    b.age = 0.0f;
    b.duration = 1.78f;
    b.col_a = col_a;
    b.col_b = col_b;

    // Grand 56-ray dual-ring starburst (~115-145px diameter in 360x360 space!)
    for (int i = 0; i < kRaysPerBurst; ++i) {
        const float ang = static_cast<float>(i) * (kTwoPi / static_cast<float>(kRaysPerBurst)) +
                          RandRange(-0.035f, 0.035f);
        const float speed = (i % 3 == 0) ? RandRange(72.0f, 118.0f) : RandRange(138.0f, 232.0f);
        b.rays[i].x = cx;
        b.rays[i].y = cy;
        b.rays[i].vx = std::cos(ang) * speed;
        b.rays[i].vy = std::sin(ang) * speed;
        b.rays[i].color_slot = (i % 3 == 0) ? 1 : 0;
        b.rays[i].twinkle = static_cast<uint8_t>(NextRand() & 0xFFu);
    }
}

void HoloRenderer::SpawnLightning(float start_x) {
    lightning_.active = true;
    lightning_.timer = 0.0f;
    lightning_.duration = 0.42f;
    int x = (start_x >= 0.0f) ? std::clamp(static_cast<int>(start_x), 48, kWidth - 48)
                              : static_cast<int>(RandRange(96.0f, 264.0f));
    int y = 8;
    for (int i = 0; i < 10; ++i) {
        lightning_.pts_x[i] = static_cast<int16_t>(x);
        lightning_.pts_y[i] = static_cast<int16_t>(y);
        x = std::clamp(x + static_cast<int>(RandRange(-32.0f, 32.0f)), 24, kWidth - 24);
        y += 40;
    }
    int fx = lightning_.pts_x[3], fy = lightning_.pts_y[3];
    const int dir = (NextRand() & 1) ? 1 : -1;
    for (int i = 0; i < 5; ++i) {
        lightning_.fork_x[i] = static_cast<int16_t>(fx);
        lightning_.fork_y[i] = static_cast<int16_t>(fy);
        fx = std::clamp(fx + dir * static_cast<int>(RandRange(10.0f, 26.0f)), 16, kWidth - 16);
        fy += 28;
    }
    SpawnRipple(0.0f, 0.0f, 2, 0.85f);
}

void HoloRenderer::TriggerBlowScatter(float strength) {
    blow_timer_ = 2.4f;
    for (int i = 0; i < cloud_count_; ++i) {
        CloudPoint& p = cloud_[i];
        const float ang = RandRange(0.0f, kTwoPi);
        const float sp = RandRange(1.4f, 3.2f) * strength;
        p.vx = std::cos(ang) * sp + 0.6f * strength;
        p.vy = RandRange(-1.6f, 1.0f) * strength;
        p.vz = std::sin(ang) * sp;
    }
    SpawnRipple(0.0f, 0.0f, 0, 0.90f);
}

void HoloRenderer::TriggerEffect(EffectType effect, int64_t now_ms) {
    TriggerEffectAt(effect, now_ms, static_cast<float>(kWidth) * 0.5f,
                    static_cast<float>(kHeight) * 0.36f, false);
}

void HoloRenderer::TriggerEffectAt(EffectType effect, int64_t now_ms, float fx, float fy,
                                   bool has_pos) {
    if (!IsReady() || effect == EffectType::kNone) return;
    const float tx = std::clamp(fx, 44.0f, static_cast<float>(kWidth - 44));
    const float ty = std::clamp(fy, 44.0f, static_cast<float>(kHeight - 44));
    const float rx = std::clamp((tx - static_cast<float>(kWidth) * 0.5f) / 145.0f, -0.62f, 0.62f);
    const float rz = std::clamp((ty - static_cast<float>(kHeight) * 0.58f) / 165.0f, -0.48f, 0.48f);

    // ElectronBot Particle Pet clean physical reactions on tap / double-tap / blow!
    if (scene_mode_ == SceneMode::kPet) {
        if (effect == EffectType::kWindBlow) {
            pet_override_emo_ = PetEmotion::kSurprised;
            pet_override_until_ms_ = now_ms + 2200;
            TriggerBlowScatter(1.1f);
            return;
        } else if (effect == EffectType::kFireworks || effect == EffectType::kCoinRain ||
                   effect == EffectType::kSnowStorm) {
            pet_override_emo_ = PetEmotion::kLoving;
            pet_override_until_ms_ = now_ms + 3000;
            return;
        } else {
            // Single tap switches directly to the next ElectronBot expression (handled by manager)
            // — clear temporary override & trigger a crisp natural blink, ZERO messy clutter!
            pet_override_until_ms_ = 0;
            pet_blink_phase_ = 0.01f;
            return;
        }
    }

    switch (effect) {
        case EffectType::kSparkle:
            sparkle_wave_ = 1.15f;
            SpawnRipple(has_pos ? rx : 0.0f, has_pos ? rz : 0.0f, 2, has_pos ? 0.65f : 0.88f);
            if (weather_mode_ && (weather_cond_ == WeatherCondition::kRain ||
                                  weather_cond_ == WeatherCondition::kThunderstorm)) {
                SpawnRipple(has_pos ? rx : -0.28f, has_pos ? rz : 0.15f, 0, 0.48f);
                SpawnRipple(has_pos ? rx * 0.5f : 0.26f, has_pos ? -rz * 0.4f : -0.14f, 2, 0.42f);
            } else {
                const float bx = has_pos ? tx : RandRange(78.0f, 282.0f);
                const float by = has_pos ? ty : RandRange(56.0f, 168.0f);
                SpawnFirework(bx, by, false, recipe_.primary_color, recipe_.particle_color);
            }
            break;
        case EffectType::kSnowStorm:
            snowstorm_until_ms_ = now_ms + 8000;
            for (int i = ambient_count_; i < std::min(kMaxAmbient, ambient_count_ + 12); ++i) {
                if (ambient_[i].active) {
                    // Extend existing storm flake smoothly instead of teleporting it mid-air!
                    ambient_[i].max_life = std::max(ambient_[i].max_life, ambient_[i].life + 6.0f);
                    continue;
                }
                RespawnAmbient(ambient_[i], false);
                ambient_[i].kind = (i & 1) ? SpriteKind::kSnowflake15 : SpriteKind::kSnowflake9;
                ambient_[i].x = RandRange(44.0f, 316.0f);
                ambient_[i].y = RandRange(14.0f, 44.0f);
                ambient_[i].color_slot = 2;
                ambient_[i].max_life = 8.0f;
            }
            break;
        case EffectType::kFireworks:
            if (has_pos) {
                // Burst immediately RIGHT AT the tapped coordinates!
                SpawnFirework(tx, ty, false, recipe_.primary_color, recipe_.particle_color);
            } else {
                SpawnFirework(RandRange(72.0f, 150.0f), RandRange(54.0f, 118.0f), true,
                              recipe_.primary_color, recipe_.secondary_color);
                SpawnFirework(RandRange(220.0f, 296.0f), RandRange(48.0f, 108.0f), false,
                              recipe_.secondary_color, 0xFFFFFF);
            }
            break;
        case EffectType::kCoinRain:
            if (has_pos) {
                SpawnFirework(tx, ty, false, 0xFFBD4A, 0xFF2442);
            } else {
                SpawnFirework(108.0f, 76.0f, false, 0xFFBD4A, 0xFF2442);
                SpawnFirework(252.0f, 72.0f, false, 0xFFF2C6, 0xFFBD4A);
            }
            for (int i = ambient_count_; i < std::min(kMaxAmbient, ambient_count_ + 14); ++i) {
                AmbientItem& it = ambient_[i];
                it.active = 1; it.kind = SpriteKind::kCoin11;
                it.x = has_pos ? std::clamp(tx + RandRange(-70.0f, 70.0f), 28.0f, 332.0f)
                               : RandRange(28.0f, 332.0f);
                it.y = has_pos ? std::clamp(ty + RandRange(-30.0f, 20.0f), 20.0f, 220.0f)
                               : RandRange(14.0f, 78.0f);
                it.z = -0.35f;
                it.vx = RandRange(-8.0f, 8.0f); it.vy = RandRange(52.0f, 86.0f);
                it.color_slot = 1; it.life = 0.0f; it.max_life = 4.0f;
            }
            break;
        case EffectType::kGhostPop:
            ghost_pop_timer_ = 1.25f;
            SpawnRipple(has_pos ? rx : 0.0f, has_pos ? rz : 0.0f, 1, 0.88f);
            break;
        case EffectType::kLanternFly:
            for (int i = ambient_count_; i < std::min(kMaxAmbient, ambient_count_ + 5); ++i) {
                AmbientItem& it = ambient_[i];
                it.active = 1; it.kind = SpriteKind::kLantern;
                it.x = has_pos ? std::clamp(tx + RandRange(-45.0f, 45.0f), 42.0f, 318.0f)
                               : RandRange(48.0f, 312.0f);
                it.y = has_pos ? std::clamp(ty + RandRange(-15.0f, 30.0f), 90.0f, static_cast<float>(kHeight - 36))
                               : RandRange(static_cast<float>(kHeight - 96), static_cast<float>(kHeight - 36));
                it.z = 0.0f;
                it.vx = RandRange(-5.0f, 5.0f); it.vy = -RandRange(28.0f, 44.0f);
                it.color_slot = 1; it.life = 0.0f; it.max_life = 6.5f;
            }
            break;
        case EffectType::kThunder:
            SpawnLightning(has_pos ? tx : -1.0f);
            break;
        case EffectType::kPetals:
            for (int i = ambient_count_; i < std::min(kMaxAmbient, ambient_count_ + 14); ++i) {
                AmbientItem& it = ambient_[i];
                it.active = 1;
                it.kind = (recipe_.builtin_template == VisualTemplate::kTermAutumnLeaves)
                              ? SpriteKind::kMaple13 : SpriteKind::kPetal11;
                it.x = has_pos ? std::clamp(tx + RandRange(-55.0f, 55.0f), 28.0f, 332.0f)
                               : RandRange(28.0f, 332.0f);
                it.y = has_pos ? std::clamp(ty + RandRange(-35.0f, 35.0f), 24.0f, 260.0f)
                               : RandRange(20.0f, 108.0f);
                it.z = -0.35f;
                it.vx = RandRange(-22.0f, 22.0f); it.vy = RandRange(24.0f, 46.0f);
                it.color_slot = (i & 1) ? 0 : 2; it.life = 0.0f; it.max_life = 4.5f;
            }
            break;
        case EffectType::kWindBlow:
            TriggerBlowScatter(1.0f);
            break;
        case EffectType::kCandleBlow:
            candle_blown_until_ms_ = now_ms + 7500;
            for (int i = ambient_count_; i < std::min(kMaxAmbient, ambient_count_ + 12); ++i) {
                AmbientItem& it = ambient_[i];
                it.active = 1; it.kind = SpriteKind::kSmoke;
                it.x = static_cast<float>(kWidth) * 0.5f + RandRange(-34.0f, 34.0f);
                it.y = static_cast<float>(kHeight) * 0.34f + RandRange(-12.0f, 10.0f);
                it.z = 0.2f; it.vx = RandRange(-7.0f, 7.0f); it.vy = -RandRange(26.0f, 44.0f);
                it.color_slot = 2; it.life = 0.0f; it.max_life = 2.5f;
            }
            SpawnFirework(96.0f, 76.0f, false, 0xFDE68A, 0xF472B6);
            SpawnFirework(264.0f, 72.0f, false, 0x67E8F9, 0xFDE68A);
            SpawnFirework(180.0f, 52.0f, false, 0xFFB84D, 0xFFFFFF);
            break;
        default: break;
    }
}

// ==================== Fast Render Pipeline ====================

void HoloRenderer::RenderBaseRings(float t_sec, int cx, int cy, float gain, float intro_u) {
    uint8_t r0, g0, b0, r1, g1, b1, r2, g2, b2;
    ResolveColor(0, r0, g0, b0);
    ResolveColor(1, r1, g1, b1);
    ResolveColor(2, r2, g2, b2);

    // Smooth radial pedestal expansion during first 0.85s of the 4s theme intro
    const float ped_u = std::clamp(intro_u * 4.7f, 0.0f, 1.0f);
    const float ped_ease = 1.0f - (1.0f - ped_u) * (1.0f - ped_u) * (1.0f - ped_u);
    if (ped_ease <= 0.01f) return;

    const float base_y = 0.50f;
    // Triple-ring luxury astrolabe projection pedestal (ultra-fine high-res native 384x456 rings!)
    const float ring_radii[3] = {0.65f * ped_ease, 0.48f * ped_ease, 0.30f * ped_ease};
    const int ring_dots[3] = {104, 72, 40};
    const float ring_speeds[3] = {0.48f, -0.78f, 1.15f};

    for (int ri = 0; ri < 3; ++ri) {
        const int n = ring_dots[ri];
        const float rad = ring_radii[ri];
        const float rot = t_sec * ring_speeds[ri];
        const uint8_t cr = (ri == 0) ? r0 : ((ri == 1) ? r1 : r2);
        const uint8_t cg = (ri == 0) ? g0 : ((ri == 1) ? g1 : g2);
        const uint8_t cb = (ri == 0) ? b0 : ((ri == 1) ? b1 : b2);
        for (int i = 0; i < n; ++i) {
            const float phi = static_cast<float>(i) * (kTwoPi / static_cast<float>(n)) + rot;
            float sx, sy, sz;
            if (!Project3D(FastCos(phi) * rad, base_y, FastSin(phi) * rad, 1.0f, 0.0f, cx, cy, sx,
                           sy, sz)) continue;
            // Dual opposing comet-light highlights + dramatic front-bright / back-dim 3D depth!
            const float w0 = 0.5f + 0.5f * FastSin(phi * 2.0f - t_sec * 2.4f);
            const float comet = w0 * w0 * w0;
            const float wave = (ri == 0) ? (0.45f + 0.85f * comet)
                                         : (0.50f + 0.50f * FastSin(phi * 3.0f + t_sec * 2.1f));
            // Strong Z-depth attenuation: front hemisphere 1.28x, back hemisphere 0.34x (vivid through glass!)
            const float z_norm = std::clamp((0.75f - sz) * (1.0f / 1.50f), 0.0f, 1.0f);
            const float z_fade = 0.34f + 0.96f * (z_norm * z_norm);
            const float br =
                gain * ped_ease * wave * z_fade * (ri == 0 ? 1.10f : (ri == 1 ? 0.96f : 0.74f));
            const int ix = static_cast<int>(sx + 0.5f), iy = static_cast<int>(sy + 0.5f);
            if (sz < 0.02f && ((ri == 0 && comet > 0.55f) || (i % 2 == 0))) {
                AddGlow3(ix, iy, static_cast<int>(cr * br), static_cast<int>(cg * br),
                         static_cast<int>(cb * br));
            } else {
                AddDot2x2(ix, iy, static_cast<int>(cr * br), static_cast<int>(cg * br),
                          static_cast<int>(cb * br));
            }
        }
    }

    for (int i = 0; i < kMaxRipples; ++i) {
        BaseRipple& rp = ripples_[i];
        if (!rp.active) continue;
        const float u = rp.life / rp.max_life;
        const float fade = (1.0f - u) * (1.0f - u) * gain;
        uint8_t rr, rg, rb;
        ResolveColor(rp.color_slot, rr, rg, rb);
        for (int k = 0; k < 32; ++k) {
            const float phi = static_cast<float>(k) * (kTwoPi / 32.0f);
            float sx, sy, sz;
            if (Project3D(rp.cx + FastCos(phi) * rp.radius, base_y,
                          rp.cz + FastSin(phi) * rp.radius, 1.0f, 0.0f, cx, cy, sx, sy, sz)) {
                AddPixel(static_cast<int>(sx), static_cast<int>(sy), static_cast<int>(rr * fade),
                         static_cast<int>(rg * fade), static_cast<int>(rb * fade));
            }
        }
    }
}

// Cinematic 4.0s ascending spiral vortex ring climbing from pedestal to crown as sculpture forms!
void HoloRenderer::RenderIntroSpiralRing(float t_sec, int cx, int cy, float gain) {
    if (intro_t_ >= 3.95f) return;
    const float u = std::clamp((intro_t_ - 0.25f) / 3.35f, 0.0f, 1.0f);
    if (u <= 0.0f) return;

    // Smooth ease-in-out climb from bottom (y=+0.62) up to crown (y=-0.76)
    const float ease = u * u * (3.0f - 2.0f * u);
    const float ring_y = 0.62f - ease * 1.38f;
    // Taper radius gently as the spiral ascends (especially iconic cone taper on Christmas!)
    const bool is_cone = (recipe_.motif_mode == MotifMode::kBuiltinTemplate &&
                          recipe_.builtin_template == VisualTemplate::kChristmas);
    const float ring_r = is_cone ? (0.64f * (1.0f - ease * 0.88f) + 0.08f)
                                 : (0.62f * (1.0f - 0.35f * ease) + 0.14f * FastSin(ease * kPi));
    const float fade = (u < 0.82f) ? std::min(1.0f, u * 4.5f) : (1.0f - (u - 0.82f) / 0.18f);

    uint8_t r0, g0, b0, r2, g2, b2;
    ResolveColor(0, r0, g0, b0);
    ResolveColor(2, r2, g2, b2);

    // Draw a 1.5-turn rising glowing comet ribbon of 56 crisp star beads!
    constexpr int kRibbonDots = 56;
    const float head_ang = intro_t_ * 5.2f;
    for (int i = 0; i < kRibbonDots; ++i) {
        const float frac = static_cast<float>(i) / static_cast<float>(kRibbonDots - 1);
        const float ang = head_ang - frac * 1.45f * kTwoPi;
        const float dy = frac * 0.14f;
        const float rr = ring_r * (1.0f + frac * 0.10f);
        float sx, sy, sz;
        if (!Project3D(FastCos(ang) * rr, ring_y + dy, FastSin(ang) * rr, 1.0f, 0.0f, cx, cy, sx,
                       sy, sz)) continue;
        const float tail = (1.0f - frac) * (1.0f - frac * 0.45f) * fade * gain * 1.35f;
        const int ix = static_cast<int>(sx + 0.5f), iy = static_cast<int>(sy + 0.5f);
        if (i < 8) {
            AddGlow3(ix, iy, static_cast<int>(std::min(255, r2 + 80) * tail),
                     static_cast<int>(std::min(255, g2 + 80) * tail),
                     static_cast<int>(std::min(255, b2 + 80) * tail));
        } else {
            AddGlow3(ix, iy, static_cast<int>(r0 * tail), static_cast<int>(g0 * tail),
                     static_cast<int>(b0 * tail));
        }
    }
}

void HoloRenderer::RenderEdges3D(float t_sec, float cosY, float sinY, int cx, int cy, float gain,
                                 int64_t now_ms) {
    if (edge_count_ <= 0) return;
    float edge_fade = 1.0f;
    if (blow_timer_ > 1.35f) edge_fade = std::clamp((2.4f - blow_timer_) * 0.25f, 0.08f, 0.35f);
    else if (blow_timer_ > 0.0f) edge_fade = std::clamp(1.0f - (blow_timer_ / 1.35f) * 0.75f, 0.25f, 1.0f);

    // Ascending 4.0s intro scanline height (edges illuminate smoothly from bottom to top!)
    const bool in_intro = (intro_t_ < 4.0f);
    const float intro_u = std::clamp((intro_t_ - 0.25f) / 3.35f, 0.0f, 1.0f);
    const float intro_ease = intro_u * intro_u * (3.0f - 2.0f * intro_u);
    const float scan_y = 0.66f - intro_ease * 1.48f;

    const bool candles_out = (now_ms < candle_blown_until_ms_);
    const float cosY2 = FastCos(-yaw_ * 1.3f), sinY2 = FastSin(-yaw_ * 1.3f);
    const float lotus_br = 1.0f + 0.08f * FastSin(t_sec * 1.5f);
    const float sway_dx = 0.045f * FastSin(t_sec * 3.4f);

    uint8_t pal_r[8], pal_g[8], pal_b[8];
    for (int s = 0; s < 8; ++s) ResolveColor(static_cast<uint8_t>(s), pal_r[s], pal_g[s], pal_b[s]);

    for (int i = 0; i < edge_count_; ++i) {
        const Edge3D& e = edges_[i];
        if (candles_out && (e.flags & kFlagCandle)) continue;
        float x0 = e.x0, y0 = e.y0, z0 = e.z0, x1 = e.x1, y1 = e.y1, z1 = e.z1;
        float intro_edge_gain = 1.0f;
        if (in_intro) {
            const float mid_y = 0.5f * (y0 + y1);
            if (mid_y < scan_y) continue;
            intro_edge_gain = std::clamp((mid_y - scan_y) * 5.0f, 0.0f, 1.0f);
            if (intro_edge_gain <= 0.04f) continue;
        }
        if (e.flags & kFlagBreath) { x0 *= lotus_br; z0 *= lotus_br; x1 *= lotus_br; z1 *= lotus_br; }
        if (e.flags & kFlagSway) x1 += sway_dx;
        const float uc = (e.flags & kFlagNoRotate) ? 1.0f : ((e.flags & kFlagRingB) ? cosY2 : cosY);
        const float us = (e.flags & kFlagNoRotate) ? 0.0f : ((e.flags & kFlagRingB) ? sinY2 : sinY);
        float sx0, sy0, sz0, sx1, sy1, sz1;
        if (!Project3D(x0, y0, z0, uc, us, cx, cy, sx0, sy0, sz0) ||
            !Project3D(x1, y1, z1, uc, us, cx, cy, sx1, sy1, sz1)) continue;
        const float z_mid = (sz0 + sz1) * 0.5f;
        const float z_norm = std::clamp((0.68f - z_mid) * (1.0f / 1.36f), 0.0f, 1.0f);
        // Strong 3D Z-contrast: front edges shine vividly (1.28x), far rear edges ~34%!
        const float z_br = 0.34f + 0.94f * (z_norm * z_norm);
        const float sc = (static_cast<float>(e.weight) * (1.0f / 255.0f)) * z_br * gain *
                         edge_fade * intro_edge_gain * 0.90f;
        const uint8_t cs = e.color_slot & 7u;
        DrawGlowLine(sx0, sy0, sx1, sy1, static_cast<int>(pal_r[cs] * sc),
                     static_cast<int>(pal_g[cs] * sc), static_cast<int>(pal_b[cs] * sc),
                     (e.thick != 0 && z_mid < 0.20f));
    }
}

void HoloRenderer::RenderPointCloud(float dt_sec, float t_sec, float cosY, float sinY, int cx,
                                    int cy, float gain, int64_t now_ms) {
    const float cosY2 = FastCos(-yaw_ * 1.35f), sinY2 = FastSin(-yaw_ * 1.35f);
    const bool candles_out = (now_ms < candle_blown_until_ms_);
    const bool blowing = (blow_timer_ > 0.0f);
    const bool coalescing = (blow_timer_ > 0.0f && blow_timer_ < 1.55f);
    const float lotus_breath = 1.0f + 0.08f * FastSin(t_sec * 1.5f);

    // 4.0s Cinematic Ascending Spiral Materialization Intro!
    const bool in_intro = (intro_t_ < 4.0f);
    const float intro_u = std::clamp((intro_t_ - 0.25f) / 3.35f, 0.0f, 1.0f);
    const float intro_ease = intro_u * intro_u * (3.0f - 2.0f * intro_u);

    uint8_t pal_r[8], pal_g[8], pal_b[8];
    for (int s = 0; s < 8; ++s) ResolveColor(static_cast<uint8_t>(s), pal_r[s], pal_g[s], pal_b[s]);
    const float wave_y = 0.70f - (1.15f - sparkle_wave_) * 1.40f;

    for (int i = 0; i < cloud_count_; ++i) {
        CloudPoint& p = cloud_[i];
        if (candles_out && (p.flags & kFlagCandle)) continue;

        if (blowing) {
            if (!coalescing) {
                p.ox += p.vx * dt_sec; p.oy += p.vy * dt_sec; p.oz += p.vz * dt_sec;
                const float drag = std::max(0.0f, 1.0f - 1.6f * dt_sec);
                p.vx *= drag; p.vy *= drag; p.vz *= drag;
            } else {
                const float pull = std::min(1.0f, 4.5f * dt_sec);
                p.ox -= p.ox * pull; p.oy -= p.oy * pull; p.oz -= p.oz * pull;
            }
        } else if (p.ox != 0.0f || p.oy != 0.0f || p.oz != 0.0f) {
            p.ox = p.oy = p.oz = 0.0f;
        }

        float x = p.hx + p.ox, y = p.hy + p.oy, z = p.hz + p.oz;
        float intro_flash = 1.0f;
        if (in_intro) {
            // Normalize particle height: 0.0 at pedestal bottom (+0.62) -> 1.0 at crown (-0.74)
            const float h_norm = std::clamp((0.62f - p.hy) / 1.36f, 0.0f, 1.0f);
            const float reveal_start = h_norm * 0.78f;
            const float local_u = (intro_ease - reveal_start) / 0.22f;
            if (local_u <= 0.0f) continue;  // Wait for ascending spiral vortex to reach this height!
            if (local_u < 1.0f) {
                const float inv = 1.0f - local_u;
                const float inv2 = inv * inv;
                // Spiral inward from spinning halo ring & lift upward into exact 3D coordinate!
                const float swirl = inv2 * 4.2f;
                const float cs = FastCos(swirl), ss = FastSin(swirl);
                const float scale_r = 1.0f + inv2 * 0.42f;
                const float nx = (x * cs + z * ss) * scale_r;
                const float nz = (-x * ss + z * cs) * scale_r;
                x = nx;
                z = nz;
                y += inv2 * 0.18f;
                // White-hot materialization ignition flare right as the spiral locks in!
                intro_flash = (0.35f + 0.65f * local_u) * (1.0f + 1.35f * inv * local_u * 4.0f);
            }
        }

        if (p.flags & kFlagBreath) { x *= lotus_breath; z *= lotus_breath; }
        if (p.flags & kFlagSway) {
            x += 0.038f * FastSin(t_sec * 3.4f + y * 4.5f + static_cast<float>(p.phase) * 0.024f);
        }

        const float uc = (p.flags & kFlagNoRotate) ? 1.0f : ((p.flags & kFlagRingB) ? cosY2 : cosY);
        const float us = (p.flags & kFlagNoRotate) ? 0.0f : ((p.flags & kFlagRingB) ? sinY2 : sinY);
        float sx, sy, sz;
        if (!Project3D(x, y, z, uc, us, cx, cy, sx, sy, sz)) continue;

        // Vivid 3D Z-axis brightness & size contrast engineered for 314 PPI AMOLED + 50:50 glass prism:
        // - Front bright jewels: blazing 3x3 gem + 4-point diamond star glint!
        // - Mid/front particles: rich 3x3 glowing fairy-light orbs (100%-145%!)
        // - Back hemisphere particles: crisp 2x2 luminous micro-jewels (36%-55%) -> NEVER invisible 1px dust!
        const float z_norm = std::clamp((0.65f - sz) * (1.0f / 1.30f), 0.0f, 1.0f);
        const float z_bright = 0.36f + 1.12f * (z_norm * z_norm);
        float tw = 1.0f;
        if (p.flags & kFlagTwinkle) {
            tw = 0.64f + 0.36f * FastSin(t_sec * 4.8f + static_cast<float>(p.phase) * 0.0245f);
        }
        // Subtle living crystalline sheen sweeping smoothly upward across every 3D sculpture
        const float s_band = 0.5f + 0.5f * FastSin(y * 4.2f - t_sec * 1.55f);
        const float sheen = 1.0f + 0.32f * (s_band * s_band * s_band);

        float boost = ((p.flags & kFlagBright) ? 1.44f : 1.18f) * sheen * intro_flash;
        if (sparkle_wave_ > 0.0f) {
            const float dy_w = std::fabs(y - wave_y);
            if (dy_w < 0.18f) boost += (1.0f - dy_w / 0.18f) * 1.4f;
        }
        const float sc = (static_cast<float>(p.weight) * (1.0f / 255.0f)) * z_bright * tw * boost * gain;
        const uint8_t cs = p.color_slot & 7u;
        const int pr = static_cast<int>(pal_r[cs] * sc);
        const int pg = static_cast<int>(pal_g[cs] * sc);
        const int pb = static_cast<int>(pal_b[cs] * sc);
        const int ix = static_cast<int>(sx + 0.5f), iy = static_cast<int>(sy + 0.5f);

        if ((p.flags & (kFlagLarge | kFlagBright)) == (kFlagLarge | kFlagBright) && sz < 0.04f &&
            tw > 0.76f) {
            // Front hero jewel / ornament / ribbon glint: blazing 3x3 gem + diamond star spikes!
            DrawDiamondGlint(ix, iy, pr, pg, pb, (sz < -0.22f) ? 4 : 3);
        } else if ((sz < 0.04f) || ((p.flags & kFlagLarge) && sz < 0.24f)) {
            AddGlow3(ix, iy, pr, pg, pb);
        } else {
            AddDot2x2(ix, iy, pr, pg, pb);
        }
    }
}

void HoloRenderer::RenderDoodleMotif(float t_sec, int cx, int cy, float gain) {
    const int cnt = std::min<int>(recipe_.doodle_count, SceneRecipe::kMaxDoodlePoints);
    if (cnt <= 0) {
        uint8_t r, g, b; ResolveColor(0, r, g, b);
        DrawHiStarburst(static_cast<float>(cx), static_cast<float>(cy - 12), 24.0f, r, g, b,
                        gain * 1.3f);
        return;
    }
    const float fy = FastSin(t_sec * 2.0f) * 5.0f, sx = FastCos(t_sec * 1.3f) * 4.0f;
    float px = 0.0f, py = 0.0f;
    bool has = false;
    for (int i = 0; i < cnt; ++i) {
        const DoodlePoint& dp = recipe_.doodle_points[i];
        const float x = static_cast<float>(cx - 168) + (static_cast<float>(dp.x) * 336.0f / 255.0f) + sx;
        const float y = static_cast<float>(cy - 180) + (static_cast<float>(dp.y) * 360.0f / 255.0f) + fy;
        uint8_t r, g, b;
        UnpackRgb(recipe_.doodle_palette[dp.color_idx % SceneRecipe::kDoodlePaletteSize], r, g, b);
        if ((dp.flags & 1u) != 0 || !has) {
            AddGlow5(static_cast<int>(x), static_cast<int>(y), static_cast<int>(r * gain),
                     static_cast<int>(g * gain), static_cast<int>(b * gain));
        } else {
            DrawGlowLine(px, py, x, y, static_cast<int>(r * gain), static_cast<int>(g * gain),
                         static_cast<int>(b * gain), true);
        }
        px = x; py = y; has = true;
    }
}

void HoloRenderer::RenderPixelArtMotif(float t_sec, int cx, int cy, float gain) {
    if (!recipe_.has_pixel_art) {
        uint8_t r, g, b; ResolveColor(0, r, g, b);
        DrawHiStarburst(static_cast<float>(cx), static_cast<float>(cy - 12), 24.0f, r, g, b,
                        gain * 1.3f);
        return;
    }
    const float sw = FastSin(t_sec * 1.15f) * 0.26f;
    const float cosY = FastCos(sw), sinY = FastSin(sw);
    for (int py = 0; py < SceneRecipe::kPixelGridSize; ++py) {
        for (int px = 0; px < SceneRecipe::kPixelGridSize; ++px) {
            const uint8_t idx = recipe_.GetPixel(px, py);
            if (idx == 0) continue;
            uint8_t r, g, b;
            UnpackRgb(recipe_.pixel_palette[idx], r, g, b);
            float sx, sy, sz;
            if (!Project3D((static_cast<float>(px) - 15.5f) * (1.22f / 32.0f),
                           (static_cast<float>(py) - 15.5f) * (1.22f / 32.0f) - 0.08f, 0.0f, cosY,
                           sinY, cx, cy, sx, sy, sz)) continue;
            AddGlow5(static_cast<int>(sx + 0.5f), static_cast<int>(sy + 0.5f),
                     static_cast<int>(r * gain), static_cast<int>(g * gain),
                     static_cast<int>(b * gain));
        }
    }
}

// Native 360x360 Hero Overlays: faceted 5-point gold star for Christmas & orbiting ghosts for Halloween!
void HoloRenderer::RenderHeroOverlays(float t_sec, float /*cosY*/, float /*sinY*/, int cx, int cy,
                                      float gain, int64_t /*now_ms*/) {
    if (scene_mode_ != SceneMode::kFestival) return;
    if (recipe_.motif_mode != MotifMode::kBuiltinTemplate) return;
    if (recipe_.builtin_template == VisualTemplate::kChristmas) {
        // Faceted 5-pointed radiant golden star crowns the tree as the ascending spiral arrives!
        const float crown_u = std::clamp((intro_t_ - 3.05f) / 0.85f, 0.0f, 1.0f);
        if (crown_u <= 0.01f) return;
        float sx, sy, sz;
        if (Project3D(0.0f, -0.74f, 0.0f, 1.0f, 0.0f, cx, cy, sx, sy, sz)) {
            DrawFivePointGoldStar(sx, sy, 23.0f, t_sec, gain * crown_u * 1.15f);
        }
    } else if (recipe_.builtin_template == VisualTemplate::kHalloween) {
        const float ghost_u = std::clamp((intro_t_ - 2.2f) / 1.2f, 0.0f, 1.0f);
        if (ghost_u <= 0.02f) return;
        uint8_t gr, gg, gb;
        ResolveColor(2, gr, gg, gb);
        for (int i = 0; i < 2; ++i) {
            const float gx = (i == 0 ? -0.68f : 0.68f) + FastSin(t_sec * 1.4f + i * 3.1f) * 0.08f;
            const float gy = -0.22f + FastCos(t_sec * 2.0f + i * 2.0f) * 0.14f;
            float sx, sy, sz;
            if (Project3D(gx, gy, 0.15f, 1.0f, 0.0f, cx, cy, sx, sy, sz)) {
                DrawHiSprite2x(static_cast<int>(sx), static_cast<int>(sy), kSpriteGhost15, 15, 15,
                               gr, gg, gb, gain * ghost_u * 0.92f);
            }
        }
    }
}

void HoloRenderer::UpdateAndRenderAmbient(float dt_sec, float t_sec, float gain, int64_t now_ms) {
    const bool storm = (now_ms < snowstorm_until_ms_);
    // Fade ambient sprites in gracefully during the 4s ascending intro so the opening feels theatrical
    const float intro_amb = std::clamp((intro_t_ - 1.2f) / 2.0f, 0.0f, 1.0f);
    if (intro_amb <= 0.01f && !storm) return;

    for (int i = 0; i < kMaxAmbient; ++i) {
        AmbientItem& it = ambient_[i];
        if (!it.active) continue;

        it.life += dt_sec;
        // Only expire temporary burst slots (i >= ambient_count_) by max_life; permanent slots wrap seamlessly!
        if (i >= ambient_count_ && it.life >= it.max_life) {
            it.active = 0;
            continue;
        }

        const float prev_x = it.x, prev_y = it.y;
        if (it.kind == SpriteKind::kRainStreak) {
            it.x += it.vx * dt_sec; it.y += it.vy * dt_sec;
            if (it.y > static_cast<float>(kHeight - 102) && it.y < static_cast<float>(kHeight - 54) &&
                (NextRand() % 4 == 0)) {
                const float rx = (it.x - static_cast<float>(kWidth) * 0.5f) * (1.0f / 138.0f);
                const float rz = RandRange(-0.4f, 0.4f);
                if (rx * rx + rz * rz < 0.56f) SpawnRipple(rx, rz, 0, RandRange(0.20f, 0.36f));
            }
            if (it.y > static_cast<float>(kHeight - 52) || it.x < 6.0f) {
                if (i < ambient_count_) RespawnAmbient(it, false);
                else it.active = 0;
                continue;
            }
        } else if (it.kind == SpriteKind::kFirefly) {
            it.x += (it.vx + FastSin(t_sec * 1.3f + it.phase) * 14.0f) * dt_sec;
            it.y += (it.vy + FastCos(t_sec * 1.1f + it.phase) * 12.0f) * dt_sec;
            if (it.x < 18.0f || it.x > static_cast<float>(kWidth - 18)) it.vx = -it.vx;
            if (it.y < 24.0f || it.y > static_cast<float>(kHeight - 28)) it.vy = -it.vy;
        } else if (it.kind == SpriteKind::kSnowflake15 || it.kind == SpriteKind::kSnowflake9) {
            // Natural organic fluttering drift across the tall 360x440 sky with 2-harmonic winter breeze!
            const float breeze_mul = (it.z > 0.30f) ? 0.55f : ((it.z < -0.30f) ? 1.25f : 0.90f);
            const float sway =
                (FastSin(t_sec * 0.75f + it.phase) * (storm ? 22.0f : 7.5f) +
                 FastSin(t_sec * 1.65f + it.phase * 2.1f) * (storm ? 8.0f : 3.2f)) *
                breeze_mul;
            it.x += (it.vx + sway) * dt_sec;
            it.y += it.vy * dt_sec * (storm ? 2.0f : 1.0f);
            if (it.x < 16.0f) it.x = static_cast<float>(kWidth - 16);
            else if (it.x > static_cast<float>(kWidth - 16)) it.x = 16.0f;
            if (it.y > static_cast<float>(kHeight - 20)) {
                if (i < ambient_count_) {
                    // Seamless continuous wrap to top with fresh horizontal position (zero pop-in!)
                    it.x = RandRange(24.0f, static_cast<float>(kWidth - 24));
                    it.y = 12.0f;
                    it.phase = RandRange(0.0f, kTwoPi);
                } else {
                    it.active = 0;
                    continue;
                }
            }
        } else {
            const float sway = FastSin(t_sec * 1.1f + it.phase) * (storm ? 26.0f : 4.0f);
            it.x += (it.vx + sway) * dt_sec;
            it.y += it.vy * dt_sec * (storm ? 2.2f : 1.0f);
            if (it.x < -16.0f) it.x = static_cast<float>(kWidth + 14);
            if (it.x > static_cast<float>(kWidth + 16)) it.x = -14.0f;
            if (it.y > static_cast<float>(kHeight + 18) || it.y < -24.0f) {
                if (i < ambient_count_) RespawnAmbient(it, false);
                else it.active = 0;
                continue;
            }
        }

        uint8_t r, g, b;
        ResolveColor(it.color_slot, r, g, b);
        // Soft 4-edge safe-zone fade (28px soft feather on all 4 borders -> ZERO hard edge-clipping!)
        float edge_env = 1.0f;
        if (it.x < 36.0f) edge_env = std::min(edge_env, std::clamp((it.x - 10.0f) / 26.0f, 0.0f, 1.0f));
        else if (it.x > static_cast<float>(kWidth - 36)) edge_env = std::min(edge_env, std::clamp((static_cast<float>(kWidth - 10) - it.x) / 26.0f, 0.0f, 1.0f));
        if (it.y < 38.0f) edge_env = std::min(edge_env, std::clamp((it.y - 10.0f) / 28.0f, 0.0f, 1.0f));
        else if (it.y > static_cast<float>(kHeight - 40)) edge_env = std::min(edge_env, std::clamp((static_cast<float>(kHeight - 12) - it.y) / 28.0f, 0.0f, 1.0f));
        if (edge_env <= 0.02f) continue;

        // 3-layer parallax brightness & size: Far (+0.65) gentle/small, Mid (0) crisp, Near (-0.65) bright/bold!
        const float amb_env = storm ? 1.0f : intro_amb;
        const float depth_br = (it.z > 0.30f) ? 0.54f : ((it.z < -0.30f) ? 1.15f : 0.82f);
        const float depth_sz = (it.z > 0.30f) ? 0.78f : ((it.z < -0.30f) ? 1.10f : 0.92f);
        const float alpha = gain * amb_env * edge_env * depth_br;
        const int ix = static_cast<int>(it.x + 0.5f), iy = static_cast<int>(it.y + 0.5f);

        switch (it.kind) {
            case SpriteKind::kSnowflake15:
            case SpriteKind::kSnowflake9: {
                const float rad = (it.scale > 1.0f) ? it.scale : (6.0f * depth_sz);
                const float spin = t_sec * it.spin_speed + it.phase;
                const float tilt_x = FastSin(t_sec * 0.55f + it.phase * 1.7f) * 0.92f;
                const float tilt_y = FastCos(t_sec * 0.42f + it.phase * 2.3f) * 0.72f;
                DrawHiCrystalSnowflake(it.x, it.y, rad, spin, tilt_x, tilt_y, r, g, b, alpha);
                break;
            }
            case SpriteKind::kPetal11:
                DrawHiSprite2x(ix, iy, kSpritePetal11, 11, 11, r, g, b, alpha * 0.92f); break;
            case SpriteKind::kMaple13:
                DrawHiSprite2x(ix, iy, kSpriteMaple13, 13, 13, r, g, b, alpha * 0.92f); break;
            case SpriteKind::kGinkgo13:
                DrawHiSprite2x(ix, iy, kSpriteGinkgo13, 13, 13, r, g, b, alpha * 0.92f); break;
            case SpriteKind::kStar13:
                DrawHiStarburst(it.x, it.y, 8.5f, r, g, b, alpha * 0.85f); break;
            case SpriteKind::kHeart11:
                DrawHiSprite2x(ix, iy, kSpriteHeart11, 11, 11, r, g, b, alpha * 0.90f); break;
            case SpriteKind::kCoin11:
                DrawHiSprite2x(ix, iy, kSpriteCoin11, 11, 11, 255, 200, 76, alpha); break;
            case SpriteKind::kRainStreak:
                DrawHiLine(prev_x, prev_y, it.x, it.y, static_cast<int>(r * alpha * 0.85f),
                           static_cast<int>(g * alpha * 0.85f),
                           static_cast<int>(b * alpha * 0.85f), false); break;
            case SpriteKind::kFirefly: {
                const float s0 = 0.5f + 0.5f * FastSin(t_sec * 2.6f + it.phase);
                const float pulse = 0.25f + 0.75f * (s0 * s0);
                AddHiGlow3(ix, iy, static_cast<int>(r * alpha * pulse),
                           static_cast<int>(g * alpha * pulse), static_cast<int>(b * alpha * pulse));
                AddHiGlow3(ix + 1, iy + 1, static_cast<int>(r * alpha * pulse * 0.7f),
                           static_cast<int>(g * alpha * pulse * 0.7f),
                           static_cast<int>(b * alpha * pulse * 0.7f));
                break;
            }
            case SpriteKind::kLantern: {
                const float sc = alpha * (0.88f + 0.14f * FastSin(t_sec * 8.0f + it.phase));
                const int cr = static_cast<int>(255 * sc), cg = static_cast<int>(150 * sc),
                          cb = static_cast<int>(48 * sc);
                DrawHiLine(it.x - 8, it.y - 10, it.x + 8, it.y - 10, cr, cg, cb, false);
                DrawHiLine(it.x - 8, it.y - 10, it.x - 5, it.y + 7, cr, cg, cb, false);
                DrawHiLine(it.x + 8, it.y - 10, it.x + 5, it.y + 7, cr, cg, cb, false);
                DrawHiLine(it.x - 5, it.y + 7, it.x + 5, it.y + 7, cr, cg, cb, false);
                AddHiGlow3(ix, iy + 1, static_cast<int>(255 * sc), static_cast<int>(232 * sc),
                           static_cast<int>(148 * sc));
                break;
            }
            case SpriteKind::kSmoke: {
                const float fade = (1.0f - it.life / it.max_life) * 0.65f * gain;
                AddHiGlow3(ix, iy, static_cast<int>(170 * fade), static_cast<int>(225 * fade),
                           static_cast<int>(245 * fade));
                break;
            }
            default:
                AddHiGlow3(ix, iy, static_cast<int>(r * alpha), static_cast<int>(g * alpha),
                           static_cast<int>(b * alpha)); break;
        }
    }
}

void HoloRenderer::UpdateAndRenderFireworks(float dt_sec, float gain) {
    for (int bi = 0; bi < kMaxBursts; ++bi) {
        FireworkBurst& b = bursts_[bi];
        if (!b.active) continue;
        uint8_t ra, ga, ba, rb, gb, bb;
        UnpackRgb(b.col_a, ra, ga, ba);
        UnpackRgb(b.col_b, rb, gb, bb);
        if (b.rising) {
            const float prev_y = b.ry;
            b.ry -= 240.0f * dt_sec;
            DrawHiLine(b.rx, prev_y, b.rx, b.ry, static_cast<int>(rb * gain),
                       static_cast<int>(gb * gain), static_cast<int>(bb * gain), true);
            if (b.ry <= b.target_y) { b.rising = false; b.age = 0.0f; }
            continue;
        }
        b.age += dt_sec;
        if (b.age >= b.duration) { b.active = false; continue; }
        const float progress = b.age / b.duration;
        const float fade = (1.0f - progress) * (1.0f - progress) * gain * 1.45f;
        const float drag = std::max(0.0f, 1.0f - 1.82f * dt_sec);
        const float grav = 24.0f * dt_sec;
        // Brief bright core flash on ignition
        if (b.age < 0.24f) {
            const float fl = (1.0f - b.age / 0.24f) * gain;
            DrawHiStarburst(b.rx, b.target_y, 12.0f * fl, 255, 248, 225, fl);
        }
        // Silky long tapered light filaments (~115-145px wide radiant starburst!)
        const float tail_s = std::clamp(0.11f + progress * 0.14f, 0.10f, 0.24f);
        for (int i = 0; i < kRaysPerBurst; ++i) {
            FireworkRay& ray = b.rays[i];
            ray.x += ray.vx * dt_sec;
            ray.y += ray.vy * dt_sec;
            ray.vx *= drag;
            ray.vy = ray.vy * drag + grav;
            const uint8_t cr = (ray.color_slot == 0) ? ra : rb;
            const uint8_t cg = (ray.color_slot == 0) ? ga : gb;
            const uint8_t cb = (ray.color_slot == 0) ? ba : bb;
            // Soft border feather so firework rays fade gently instead of flat-clipping at edges!
            float f_env = 1.0f;
            if (ray.x < 34.0f) f_env = std::min(f_env, std::clamp((ray.x - 8.0f) / 26.0f, 0.0f, 1.0f));
            else if (ray.x > static_cast<float>(kWidth - 34)) f_env = std::min(f_env, std::clamp((static_cast<float>(kWidth - 8) - ray.x) / 26.0f, 0.0f, 1.0f));
            if (ray.y < 34.0f) f_env = std::min(f_env, std::clamp((ray.y - 8.0f) / 26.0f, 0.0f, 1.0f));
            else if (ray.y > static_cast<float>(kHeight - 34)) f_env = std::min(f_env, std::clamp((static_cast<float>(kHeight - 8) - ray.y) / 26.0f, 0.0f, 1.0f));
            if (f_env <= 0.02f) continue;
            const float rf = fade * f_env;
            const float tx = ray.x - ray.vx * tail_s;
            const float ty = ray.y - ray.vy * tail_s;
            DrawHiLine(tx, ty, ray.x, ray.y, static_cast<int>(cr * rf * 0.85f),
                       static_cast<int>(cg * rf * 0.85f), static_cast<int>(cb * rf * 0.85f),
                       false);
            // Sparkling bright head tip on every ray
            AddHiGlow3(static_cast<int>(ray.x + 0.5f), static_cast<int>(ray.y + 0.5f),
                       static_cast<int>(std::min(255, cr + 70) * rf),
                       static_cast<int>(std::min(255, cg + 70) * rf),
                       static_cast<int>(std::min(255, cb + 70) * rf));
        }
    }
}

void HoloRenderer::UpdateAndRenderLightning(float dt_sec, float gain) {
    if (!lightning_.active) return;
    lightning_.timer += dt_sec;
    if (lightning_.timer >= lightning_.duration) { lightning_.active = false; return; }
    const float u = lightning_.timer / lightning_.duration;
    const float sc = std::clamp(((u < 0.3f) ? 1.0f : (1.0f - u) * 1.4f) * gain, 0.0f, 1.3f);
    for (int i = 0; i < 9; ++i) {
        DrawHiLine(lightning_.pts_x[i], lightning_.pts_y[i], lightning_.pts_x[i + 1],
                   lightning_.pts_y[i + 1], static_cast<int>(215 * sc),
                   static_cast<int>(195 * sc), static_cast<int>(255 * sc), true);
    }
    for (int i = 0; i < 4; ++i) {
        DrawHiLine(lightning_.fork_x[i], lightning_.fork_y[i], lightning_.fork_x[i + 1],
                   lightning_.fork_y[i + 1], static_cast<int>(170 * sc),
                   static_cast<int>(150 * sc), static_cast<int>(255 * sc), false);
    }
}

void HoloRenderer::UpdateAndRenderGhostPop(float dt_sec, int cx, int cy, float gain) {
    if (ghost_pop_timer_ <= 0.0f) return;
    ghost_pop_timer_ = std::max(0.0f, ghost_pop_timer_ - dt_sec);
    const float u = 1.0f - (ghost_pop_timer_ / 1.25f);
    const int scale = std::clamp(1 + static_cast<int>(u * 6.0f), 1, 6);
    const float fade = (u < 0.65f) ? 1.0f : (1.0f - (u - 0.65f) / 0.35f);
    const float sc = fade * gain * 1.25f;
    const int half = (15 * scale) / 2;
    for (int j = 0; j < 15; ++j) {
        for (int i = 0; i < 15; ++i) {
            const uint8_t m = kSpriteGhost15[j * 15 + i];
            if (m < 28) continue;
            const int v = static_cast<int>(static_cast<float>(m) * sc);
            const int bx = cx - half + i * scale, by = cy - half + j * scale;
            for (int sy = 0; sy < scale; ++sy)
                for (int sx = 0; sx < scale; ++sx)
                    AddHiPixel(bx + sx, by + sy, (v * 185) >> 8, (v * 235) >> 8, v);
        }
    }
}

void HoloRenderer::DrawNeonStroke(float x0, float y0, float x1, float y1, int r, int g, int b,
                                  float radius) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.01f) {
        AddGlow5(static_cast<int>(x0 + 0.5f), static_cast<int>(y0 + 0.5f), r, g, b);
        return;
    }
    const int steps = std::min(160, std::max(1, static_cast<int>(len * 1.15f)));
    const float sx = dx / static_cast<float>(steps);
    const float sy = dy / static_cast<float>(steps);
    const float nx = -dy / len;
    const float ny = dx / len;

    // 3-layer optical neon profile: soft wide aura -> crisp luminous body -> pearl-white core
    const int ar = (r * 68) >> 8, ag = (g * 68) >> 8, ab = (b * 68) >> 8;
    const int br = (r * 175) >> 8, bg = (g * 175) >> 8, bb = (b * 175) >> 8;
    const int cr = std::min(255, r + ((255 - r) * 3) / 4);
    const int cg = std::min(255, g + ((255 - g) * 3) / 4);
    const int cb = std::min(255, b + ((255 - b) * 3) / 4);

    float x = x0, y = y0;
    if (radius >= 2.2f) {
        for (int i = 0; i <= steps; ++i) {
            const int ix = static_cast<int>(x + 0.5f);
            const int iy = static_cast<int>(y + 0.5f);
            // Soft outer neon halo (±2.6px normal offset)
            AddPixel(static_cast<int>(x + nx * 2.6f + 0.5f), static_cast<int>(y + ny * 2.6f + 0.5f),
                     ar, ag, ab);
            AddPixel(static_cast<int>(x - nx * 2.6f + 0.5f), static_cast<int>(y - ny * 2.6f + 0.5f),
                     ar, ag, ab);
            // Rich luminous body (±1.3px normal offset)
            AddPixel(static_cast<int>(x + nx * 1.3f + 0.5f), static_cast<int>(y + ny * 1.3f + 0.5f),
                     br, bg, bb);
            AddPixel(static_cast<int>(x - nx * 1.3f + 0.5f), static_cast<int>(y - ny * 1.3f + 0.5f),
                     br, bg, bb);
            // Blazing pearl-white core (3-pixel cross for rock-solid legibility)
            AddPixel(ix, iy, cr, cg, cb);
            AddPixel(ix + 1, iy, br, bg, bb);
            AddPixel(ix, iy + 1, br, bg, bb);
            x += sx;
            y += sy;
        }
        // Soft rounded capsule end-caps (half intensity so mitered joints blend seamlessly)
        AddGlow5(static_cast<int>(x0 + 0.5f), static_cast<int>(y0 + 0.5f), br >> 1, bg >> 1,
                 bb >> 1);
        AddGlow5(static_cast<int>(x1 + 0.5f), static_cast<int>(y1 + 0.5f), br >> 1, bg >> 1,
                 bb >> 1);
    } else {
        for (int i = 0; i <= steps; ++i) {
            const int ix = static_cast<int>(x + 0.5f);
            const int iy = static_cast<int>(y + 0.5f);
            AddPixel(ix, iy, cr, cg, cb);
            AddPixel(static_cast<int>(x + nx + 0.5f), static_cast<int>(y + ny + 0.5f), ar, ag, ab);
            AddPixel(static_cast<int>(x - nx + 0.5f), static_cast<int>(y - ny + 0.5f), ar, ag, ab);
            x += sx;
            y += sy;
        }
    }
}

void HoloRenderer::DrawBevelNeonDigit(float ox, float oy, float w, float h, int digit, int r,
                                      int g, int b, bool thick) {
    if (digit < 0 || digit > 9) return;
    const float rad = thick ? 2.6f : 1.1f;
    const float xL = ox;
    const float xR = ox + w;
    const float xC = ox + w * 0.5f;
    const float yT = oy;
    const float yM = oy + h * 0.5f;
    const float yB = oy + h;
    // Chamfered architectural bevel corners (luxury Swiss/chronograph proportions!)
    const float ch = std::min(w, h * 0.5f) * 0.22f;

    auto seg = [&](float ax, float ay, float bx, float by) {
        DrawNeonStroke(ax, ay, bx, by, r, g, b, rad);
    };

    switch (digit) {
        case 0:
            seg(xL + ch, yT, xR - ch, yT);
            seg(xR - ch, yT, xR, yT + ch);
            seg(xR, yT + ch, xR, yB - ch);
            seg(xR, yB - ch, xR - ch, yB);
            seg(xR - ch, yB, xL + ch, yB);
            seg(xL + ch, yB, xL, yB - ch);
            seg(xL, yB - ch, xL, yT + ch);
            seg(xL, yT + ch, xL + ch, yT);
            break;
        case 1:
            // Visually centered clean horology numeral '1'
            seg(xC - w * 0.22f, yT + ch * 1.1f, xC + w * 0.04f, yT);
            seg(xC + w * 0.04f, yT, xC + w * 0.04f, yB);
            seg(xC - w * 0.24f, yB, xC + w * 0.30f, yB);
            break;
        case 2:
            seg(xL + ch, yT, xR - ch, yT);
            seg(xR - ch, yT, xR, yT + ch);
            seg(xR, yT + ch, xR, yM - ch);
            seg(xR, yM - ch, xR - ch, yM);
            seg(xR - ch, yM, xL + ch, yM);
            seg(xL + ch, yM, xL, yM + ch);
            seg(xL, yM + ch, xL, yB);
            seg(xL, yB, xR, yB);
            break;
        case 3:
            seg(xL + ch, yT, xR - ch, yT);
            seg(xR - ch, yT, xR, yT + ch);
            seg(xR, yT + ch, xR, yM - ch);
            seg(xR, yM - ch, xR - ch, yM);
            seg(xL + w * 0.22f, yM, xR - ch, yM);
            seg(xR - ch, yM, xR, yM + ch);
            seg(xR, yM + ch, xR, yB - ch);
            seg(xR, yB - ch, xR - ch, yB);
            seg(xR - ch, yB, xL + ch, yB);
            break;
        case 4:
            seg(xL, yT, xL, yM - ch * 0.4f);
            seg(xL, yM - ch * 0.4f, xL + ch * 0.5f, yM);
            seg(xL + ch * 0.5f, yM, xR, yM);
            seg(xR - w * 0.14f, yT, xR - w * 0.14f, yB);
            break;
        case 5:
            seg(xR, yT, xL, yT);
            seg(xL, yT, xL, yM);
            seg(xL, yM, xR - ch, yM);
            seg(xR - ch, yM, xR, yM + ch);
            seg(xR, yM + ch, xR, yB - ch);
            seg(xR, yB - ch, xR - ch, yB);
            seg(xR - ch, yB, xL + ch, yB);
            break;
        case 6:
            seg(xR - ch, yT, xL + ch, yT);
            seg(xL + ch, yT, xL, yT + ch);
            seg(xL, yT + ch, xL, yB - ch);
            seg(xL, yB - ch, xL + ch, yB);
            seg(xL + ch, yB, xR - ch, yB);
            seg(xR - ch, yB, xR, yB - ch);
            seg(xR, yB - ch, xR, yM + ch);
            seg(xR, yM + ch, xR - ch, yM);
            seg(xR - ch, yM, xL, yM);
            break;
        case 7:
            seg(xL, yT, xR, yT);
            seg(xR, yT, xL + w * 0.34f, yB);
            break;
        case 8:
            seg(xL + ch, yT, xR - ch, yT);
            seg(xR - ch, yT, xR, yT + ch);
            seg(xR, yT + ch, xR, yM - ch);
            seg(xR, yM - ch, xR - ch, yM);
            seg(xR - ch, yM, xL + ch, yM);
            seg(xL + ch, yM, xL, yM - ch);
            seg(xL, yM - ch, xL, yT + ch);
            seg(xL, yT + ch, xL + ch, yT);
            seg(xR - ch, yM, xR, yM + ch);
            seg(xR, yM + ch, xR, yB - ch);
            seg(xR, yB - ch, xR - ch, yB);
            seg(xR - ch, yB, xL + ch, yB);
            seg(xL + ch, yB, xL, yB - ch);
            seg(xL, yB - ch, xL, yM + ch);
            seg(xL, yM + ch, xL + ch, yM);
            break;
        case 9:
            seg(xR, yM, xL + ch, yM);
            seg(xL + ch, yM, xL, yM - ch);
            seg(xL, yM - ch, xL, yT + ch);
            seg(xL, yT + ch, xL + ch, yT);
            seg(xL + ch, yT, xR - ch, yT);
            seg(xR - ch, yT, xR, yT + ch);
            seg(xR, yT + ch, xR, yB - ch);
            seg(xR, yB - ch, xR - ch, yB);
            seg(xR - ch, yB, xL + ch, yB);
            break;
        default:
            break;
    }
}

void HoloRenderer::RenderClockScene(float t_sec, int cx, int cy, float gain) {
    time_t now = std::time(nullptr);
    struct tm tm_now = {};
    localtime_r(&now, &tm_now);
    const bool time_valid = (tm_now.tm_year + 1900 >= 2024);
    const int hour = time_valid ? tm_now.tm_hour : 12;
    const int min = time_valid ? tm_now.tm_min : 0;
    const int sec = time_valid ? tm_now.tm_sec : (static_cast<int>(t_sec) % 60);
    const int mon = time_valid ? (tm_now.tm_mon + 1) : 12;
    const int mday = time_valid ? tm_now.tm_mday : 26;

    // Exact geometric screen center (cx=192, cy=228 -> dead-center of the 480x480 prism!)
    const float fcx = static_cast<float>(cx);
    const float fcy = static_cast<float>(cy);

    // Smooth continuous sub-second sweep synced to wall-clock seconds
    static int s_last_sec = -1;
    static float s_sec_base_t = 0.0f;
    if (sec != s_last_sec) {
        s_last_sec = sec;
        s_sec_base_t = t_sec;
    }
    const float sub_sec = std::clamp(t_sec - s_sec_base_t, 0.0f, 0.999f);
    const float sec_cont = static_cast<float>(sec) + sub_sec;
    const float sec_ang = (sec_cont / 60.0f) * kTwoPi - kPi * 0.5f;

    // 1. Razor-Sharp Luxury Concentric Chronometer Bezel (Zero wobble, zero noisy dots!)
    const float tap_boost = 1.0f + sparkle_wave_ * 0.45f;
    const float bezel_gain = gain * tap_boost;
    constexpr float kROuter = 172.0f;
    constexpr float kRInner = 144.0f;
    constexpr int kRingSteps = 180;
    for (int i = 0; i < kRingSteps; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / static_cast<float>(kRingSteps)) - kPi * 0.5f;
        const float ca = std::cos(a), sa = std::sin(a);

        // Compute angular distance behind the sweeping second comet head (0..2pi)
        float da = sec_ang - a;
        while (da < 0.0f) da += kTwoPi;
        while (da >= kTwoPi) da -= kTwoPi;

        // Crisp continuous outer sapphire-cyan bezel + glowing 65-degree sweeping comet arc!
        const float ox = fcx + ca * kROuter;
        const float oy = fcy + sa * kROuter;
        if (da < 1.15f) {
            const float u = 1.0f - (da / 1.15f);
            const float tail = u * u;
            const int rr = static_cast<int>((46.0f + 209.0f * tail) * bezel_gain);
            const int gg = static_cast<int>((165.0f + 78.0f * tail) * bezel_gain);
            const int bb = static_cast<int>((215.0f - 45.0f * tail) * bezel_gain);
            AddGlow3(static_cast<int>(ox + 0.5f), static_cast<int>(oy + 0.5f), rr, gg, bb);
        } else {
            AddDot2x2(static_cast<int>(ox + 0.5f), static_cast<int>(oy + 0.5f),
                      static_cast<int>(38 * bezel_gain), static_cast<int>(138 * bezel_gain),
                      static_cast<int>(188 * bezel_gain));
        }

        // Subtle crisp inner precision chapter ring at R=144px
        const float ix_p = fcx + ca * kRInner;
        const float iy_p = fcy + sa * kRInner;
        const float inner_dim = (i % 3 == 0) ? 0.56f : 0.34f;
        AddPixel(static_cast<int>(ix_p + 0.5f), static_cast<int>(iy_p + 0.5f),
                 static_cast<int>(54 * bezel_gain * inner_dim),
                 static_cast<int>(172 * bezel_gain * inner_dim),
                 static_cast<int>(218 * bezel_gain * inner_dim));
    }

    // 2. 60 High-Horology Chapter-Ring Indices (12/3/6/9 Champagne-Gold Batons + 8 Hour Batons + 48 Ticks)
    for (int i = 0; i < 60; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 60.0f) - kPi * 0.5f;
        const float ca = std::cos(a), sa = std::sin(a);

        float da = sec_ang - a;
        while (da < 0.0f) da += kTwoPi;
        while (da >= kTwoPi) da -= kTwoPi;
        const float wake = (da < 0.90f) ? (1.0f - da / 0.90f) : 0.0f;

        if (i % 15 == 0) {
            // 12, 3, 6, 9 o'clock clean unified sculpted champagne-gold cardinal baton indices!
            const float r_in = (i == 0) ? 145.0f : 147.0f;
            const float x0 = fcx + ca * r_in;
            const float y0 = fcy + sa * r_in;
            const float x1 = fcx + ca * 169.0f;
            const float y1 = fcy + sa * 169.0f;
            DrawNeonStroke(x0, y0, x1, y1, static_cast<int>(255 * gain),
                           static_cast<int>(210 * gain), static_cast<int>(90 * gain), 2.4f);
            if (i == 0) {
                // Subtle golden diamond jewel pip at 12 o'clock inner tip
                DrawDiamondGlint(static_cast<int>(fcx + ca * 136.0f + 0.5f),
                                 static_cast<int>(fcy + sa * 136.0f + 0.5f),
                                 static_cast<int>(255 * gain), static_cast<int>(224 * gain),
                                 static_cast<int>(125 * gain), 3);
            } else {
                AddGlow3(static_cast<int>(fcx + ca * 137.0f + 0.5f),
                         static_cast<int>(fcy + sa * 137.0f + 0.5f),
                         static_cast<int>(255 * gain), static_cast<int>(220 * gain),
                         static_cast<int>(110 * gain));
            }
        } else if (i % 5 == 0) {
            // Remaining 8 hour batons: bold luminous ice-cyan / white indices
            const float br = (0.86f + 0.35f * wake) * gain;
            const float x0 = fcx + ca * 151.0f;
            const float y0 = fcy + sa * 151.0f;
            const float x1 = fcx + ca * 168.0f;
            const float y1 = fcy + sa * 168.0f;
            DrawGlowLine(x0, y0, x1, y1, static_cast<int>(115 * br), static_cast<int>(232 * br),
                         static_cast<int>(255 * br), true);
        } else {
            // 48 fine chronometer minute/second ticks that glow warmly as the comet sweeps past
            const float br = (0.42f + 0.85f * wake * wake) * gain;
            const float x0 = fcx + ca * 160.0f;
            const float y0 = fcy + sa * 160.0f;
            const float x1 = fcx + ca * 168.0f;
            const float y1 = fcy + sa * 168.0f;
            DrawGlowLine(x0, y0, x1, y1, static_cast<int>((48.0f + 195.0f * wake) * br),
                         static_cast<int>((182.0f + 48.0f * wake) * br),
                         static_cast<int>((228.0f - 78.0f * wake) * br), false);
        }
    }

    // 3. Analog Hour & Minute Jewels Riding Cleanly on the Inner Chapter Ring (R = 144px)
    {
        const float hr_frac = (static_cast<float>(hour % 12) + static_cast<float>(min) / 60.0f) / 12.0f;
        const float hr_ang = hr_frac * kTwoPi - kPi * 0.5f;
        const float hca = std::cos(hr_ang), hsa = std::sin(hr_ang);
        DrawGlowLine(fcx + hca * 134.0f, fcy + hsa * 134.0f, fcx + hca * 145.0f,
                     fcy + hsa * 145.0f, static_cast<int>(255 * gain), static_cast<int>(200 * gain),
                     static_cast<int>(84 * gain), true);
        DrawDiamondGlint(static_cast<int>(fcx + hca * 144.0f + 0.5f),
                         static_cast<int>(fcy + hsa * 144.0f + 0.5f),
                         static_cast<int>(255 * gain), static_cast<int>(214 * gain),
                         static_cast<int>(96 * gain), 3);

        const float mn_frac = (static_cast<float>(min) + sec_cont / 60.0f) / 60.0f;
        const float mn_ang = mn_frac * kTwoPi - kPi * 0.5f;
        const float mca = std::cos(mn_ang), msa = std::sin(mn_ang);
        DrawGlowLine(fcx + mca * 137.0f, fcy + msa * 137.0f, fcx + mca * 146.0f,
                     fcy + msa * 146.0f, static_cast<int>(135 * gain), static_cast<int>(242 * gain),
                     static_cast<int>(255 * gain), true);
    }

    // Blazing diamond second-comet head gliding along outer bezel R=172px
    DrawDiamondGlint(static_cast<int>(fcx + std::cos(sec_ang) * kROuter + 0.5f),
                     static_cast<int>(fcy + std::sin(sec_ang) * kROuter + 0.5f),
                     static_cast<int>(255 * gain), static_cast<int>(242 * gain),
                     static_cast<int>(175 * gain), 4);

    // 4. Dead-Center Symmetrical Digital Chronometer Layout inside (fcx, fcy)
    //    Top: MM · DD   |   Center: Bold Sculpted HH : MM   |   Bottom: · SS ·
    const int dr = static_cast<int>(64 * gain);
    const int dg = static_cast<int>(224 * gain);
    const int db = static_cast<int>(255 * gain);
    const int gr = static_cast<int>(255 * gain * 0.92f);
    const int gg = static_cast<int>(210 * gain * 0.92f);
    const int gb = static_cast<int>(108 * gain * 0.92f);

    // Helper: gracefully tapered horizontal hairline centered at fcx
    auto drawTaperLine = [&](float ly, float half_w) {
        const int hw = static_cast<int>(half_w);
        const int iy = static_cast<int>(ly + 0.5f);
        for (int dx = -hw; dx <= hw; ++dx) {
            const float u = 1.0f - std::fabs(static_cast<float>(dx)) / half_w;
            const float f = u * u * 0.72f * gain;
            AddPixel(cx + dx, iy, static_cast<int>(76 * f), static_cast<int>(195 * f),
                     static_cast<int>(238 * f));
        }
    };

    // Row 1 (Top): Date  MM · DD  centered horizontally at fcx, y = fcy - 80 .. fcy - 60
    {
        const float sw = 14.0f, sh = 20.0f, sg = 6.0f, dot_gap = 14.0f;
        const float date_w = sw * 4.0f + sg * 2.0f + dot_gap;
        const float dx0 = fcx - date_w * 0.5f;
        const float dy0 = fcy - 80.0f;
        DrawBevelNeonDigit(dx0, dy0, sw, sh, (mon / 10) % 10, gr, gg, gb, false);
        DrawBevelNeonDigit(dx0 + sw + sg, dy0, sw, sh, mon % 10, gr, gg, gb, false);
        AddGlow3(static_cast<int>(fcx + 0.5f), static_cast<int>(dy0 + sh * 0.50f), gr, gg, gb);
        const float dd0 = dx0 + sw * 2.0f + sg + dot_gap;
        DrawBevelNeonDigit(dd0, dy0, sw, sh, (mday / 10) % 10, gr, gg, gb, false);
        DrawBevelNeonDigit(dd0 + sw + sg, dy0, sw, sh, mday % 10, gr, gg, gb, false);
    }
    drawTaperLine(fcy - 48.0f, 64.0f);

    // Row 2 (Dead-Center Hero): Bold Sculpted Luminous  HH : MM  centered EXACTLY at (fcx, fcy)!
    {
        const float dw = 38.0f, dh = 68.0f, gap = 12.0f, col_gap = 26.0f;
        const float total_w = dw * 4.0f + gap * 2.0f + col_gap;
        const float start_x = fcx - total_w * 0.5f;
        const float start_y = fcy - dh * 0.5f;

        DrawBevelNeonDigit(start_x, start_y, dw, dh, (hour / 10) % 10, dr, dg, db, true);
        DrawBevelNeonDigit(start_x + dw + gap, start_y, dw, dh, hour % 10, dr, dg, db, true);
        const float min_x = start_x + dw * 2.0f + gap + col_gap;
        DrawBevelNeonDigit(min_x, start_y, dw, dh, (min / 10) % 10, dr, dg, db, true);
        DrawBevelNeonDigit(min_x + dw + gap, start_y, dw, dh, min % 10, dr, dg, db, true);

        // Breathing champagne-gold twin diamond colon strictly centered at fcx
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * FastSin(t_sec * kTwoPi));
        const int cr = static_cast<int>(255 * gain * pulse);
        const int cg = static_cast<int>(218 * gain * pulse);
        const int cb = static_cast<int>(112 * gain * pulse);
        DrawDiamondGlint(static_cast<int>(fcx + 0.5f), static_cast<int>(fcy - 14.0f), cr, cg, cb, 3);
        DrawDiamondGlint(static_cast<int>(fcx + 0.5f), static_cast<int>(fcy + 14.0f), cr, cg, cb, 3);
    }
    drawTaperLine(fcy + 48.0f, 64.0f);

    // Row 3 (Bottom): Live Seconds  · SS ·  centered symmetrically at fcx, y = fcy + 60 .. fcy + 80
    {
        const float sw = 14.0f, sh = 20.0f, sg = 6.0f;
        const float sec_w = sw * 2.0f + sg;
        const float sx0 = fcx - sec_w * 0.5f;
        const float sy0 = fcy + 60.0f;
        AddGlow3(static_cast<int>(sx0 - 11.0f), static_cast<int>(sy0 + sh * 0.5f), gr, gg, gb);
        DrawBevelNeonDigit(sx0, sy0, sw, sh, (sec / 10) % 10, dr, dg, db, false);
        DrawBevelNeonDigit(sx0 + sw + sg, sy0, sw, sh, sec % 10, dr, dg, db, false);
        AddGlow3(static_cast<int>(sx0 + sec_w + 11.0f), static_cast<int>(sy0 + sh * 0.5f), gr, gg, gb);
    }
}

void HoloRenderer::RenderPetScene(float dt_sec, float t_sec, int cx, int cy, float gain,
                                  int64_t now_ms) {
    const PetEmotion emo =
        (now_ms < pet_override_until_ms_) ? pet_override_emo_ : pet_emotion_;

    // Organic saccadic eye gaze & smooth natural blinking
    pet_gaze_timer_ -= dt_sec;
    if (pet_gaze_timer_ <= 0.0f) {
        if (emo == PetEmotion::kListening || emo == PetEmotion::kSpeaking ||
            emo == PetEmotion::kHappy || emo == PetEmotion::kLoving) {
            pet_gaze_tx_ = RandRange(-5.0f, 5.0f);
            pet_gaze_ty_ = RandRange(-3.0f, 3.0f);
            pet_gaze_timer_ = RandRange(1.4f, 2.4f);
        } else if (emo == PetEmotion::kThinking) {
            pet_gaze_tx_ = 16.0f;
            pet_gaze_ty_ = -11.0f;
            pet_gaze_timer_ = 2.0f;
        } else {
            const int r = static_cast<int>(NextRand() % 5u);
            pet_gaze_tx_ = (r == 0) ? 0.0f : RandRange(-18.0f, 18.0f);
            pet_gaze_ty_ = (r == 0) ? 0.0f : RandRange(-10.0f, 8.0f);
            pet_gaze_timer_ = RandRange(1.8f, 3.6f);
        }
    }
    const float gaze_k = std::min(1.0f, dt_sec * 6.5f);
    pet_gaze_x_ += (pet_gaze_tx_ - pet_gaze_x_) * gaze_k;
    pet_gaze_y_ += (pet_gaze_ty_ - pet_gaze_y_) * gaze_k;

    pet_blink_timer_ -= dt_sec;
    if (pet_blink_timer_ <= 0.0f && pet_blink_phase_ <= 0.0f) {
        pet_blink_phase_ = 0.001f;
        pet_blink_timer_ = RandRange(2.8f, 5.2f);
    }
    float blink_open = 1.0f;
    if (pet_blink_phase_ > 0.0f) {
        pet_blink_phase_ += dt_sec * 4.8f;  // Smooth ~0.21s blink cycle
        if (pet_blink_phase_ >= 1.0f) {
            pet_blink_phase_ = 0.0f;
        } else {
            blink_open = std::max(0.08f, std::fabs(std::cos(pet_blink_phase_ * kPi)));
        }
    }
    if (emo == PetEmotion::kHappy || emo == PetEmotion::kLoving) {
        blink_open = 1.0f;  // Keep expressive arcs / hearts crisp
    }

    // Choose emotion-driven signature neon color palette (ElectronBot cyber glow!)
    int er = 38, eg = 222, eb = 255;    // Iconic ElectronBot glacier-cyan
    int hr = 230, hg = 252, hb = 255;   // Diamond specular highlight
    switch (emo) {
        case PetEmotion::kListening: er = 32;  eg = 242; eb = 220; break;
        case PetEmotion::kSpeaking:  er = 56;  eg = 216; eb = 255; break;
        case PetEmotion::kHappy:     er = 64;  eg = 236; eb = 245; break;
        case PetEmotion::kLoving:    er = 255; eg = 76;  eb = 148; hr = 255; hg = 215; hb = 235; break;
        case PetEmotion::kSurprised: er = 125; eg = 228; eb = 255; break;
        case PetEmotion::kThinking:  er = 160; eg = 152; eb = 255; break;
        case PetEmotion::kSad:       er = 96;  eg = 178; eb = 255; break;
        case PetEmotion::kAngry:     er = 255; eg = 62;  eb = 72;  hr = 255; hg = 210; hb = 120; break;
        case PetEmotion::kSleepy:    er = 255; eg = 196; eb = 92;  hr = 255; hg = 244; hb = 200; break;
        default: break;
    }

    const float breath_y = FastSin(t_sec * 2.1f) * 4.5f;
    const float blow_jitter = (blow_timer_ > 0.0f) ? (blow_timer_ / 2.4f) : 0.0f;
    // Dead-centered inside the 480x480 prism (no bottom ring, pure obsidian background!)
    const float base_y = static_cast<float>(cy) - 18.0f + breath_y + pet_gaze_y_;
    const float eye_sep = 78.0f;
    const float left_x = static_cast<float>(cx) - eye_sep + pet_gaze_x_;
    const float right_x = static_cast<float>(cx) + eye_sep + pet_gaze_x_;

    // Helper: draw one ElectronBot glowing holographic dot-matrix squircle eye!
    auto drawMatrixEye = [&](float ex, float ey, float rx, float ry, float top_cut_slope,
                             float bot_raise, bool is_left) {
        const float eff_ry = std::max(5.0f, ry * blink_open);
        const int step = 6;
        const int max_dx = static_cast<int>(rx + 2.0f);
        const int max_dy = static_cast<int>(eff_ry + 2.0f);
        for (int dy = -max_dy; dy <= max_dy; dy += step) {
            const float ny = static_cast<float>(dy) / eff_ry;
            for (int dx = -max_dx; dx <= max_dx; dx += step) {
                const float nx = static_cast<float>(dx) / rx;
                // Squircle distance (n=3.4 gives ElectronBot's signature soft rounded-rect eye!)
                const float ax = std::fabs(nx), ay = std::fabs(ny);
                const float d = ax * ax * ax * std::sqrt(ax + 0.001f) +
                                ay * ay * ay * std::sqrt(ay + 0.001f);
                if (d > 1.0f) continue;

                // Optional eyelid slant (angry / sad / sleepy)
                const float side_nx = is_left ? nx : -nx;
                if (top_cut_slope != 0.0f) {
                    const float cut_y = -0.35f + side_nx * top_cut_slope;
                    if (ny < cut_y) continue;
                }
                if (bot_raise > 0.0f && ny > (1.0f - bot_raise) - 0.18f * (1.0f - nx * nx)) {
                    continue;
                }

                // Shimmering holographic sheen sweeping subtly upward + bright specular catchlight
                const float sheen = 0.80f + 0.28f * (0.5f + 0.5f * FastSin(ny * 3.8f - t_sec * 2.6f));
                const float edge_boost = (d > 0.62f) ? 1.24f : 0.96f;
                const float sc = gain * sheen * edge_boost;

                // Wind blow scatter offset when user blows on prism!
                float ox = 0.0f, oy = 0.0f;
                if (blow_jitter > 0.01f) {
                    const float h = static_cast<float>(((dx * 37 + dy * 17) & 63) - 32);
                    ox = blow_jitter * blow_jitter * (h * 2.4f + 26.0f);
                    oy = blow_jitter * blow_jitter * (FastSin(h) * 32.0f);
                }

                const int px = static_cast<int>(ex + static_cast<float>(dx) + ox + 0.5f);
                const int py = static_cast<int>(ey + static_cast<float>(dy) + oy + 0.5f);
                if (d > 0.68f) {
                    AddGlow3(px, py, static_cast<int>(er * sc), static_cast<int>(eg * sc),
                             static_cast<int>(eb * sc));
                } else {
                    AddDot2x2(px, py, static_cast<int>(er * sc * 0.92f),
                              static_cast<int>(eg * sc * 0.92f),
                              static_cast<int>(eb * sc * 0.92f));
                }
            }
        }
        // Iconic bright white specular cornea glint in upper-left of each eye (when open!)
        if (eff_ry > 16.0f && blow_jitter < 0.2f) {
            const int gx = static_cast<int>(ex - rx * 0.34f);
            const int gy = static_cast<int>(ey - eff_ry * 0.34f);
            DrawDiamondGlint(gx, gy, static_cast<int>(hr * gain), static_cast<int>(hg * gain),
                             static_cast<int>(hb * gain), 4);
            AddGlow3(gx + 10, gy + 11, static_cast<int>(hr * gain * 0.72f),
                     static_cast<int>(hg * gain * 0.72f), static_cast<int>(hb * gain * 0.72f));
        }
    };

    if (emo == PetEmotion::kHappy) {
        // Classic ElectronBot joyful crescent squint eyes ^ ^ + warm pink particle cheek blushes!
        for (int side = 0; side < 2; ++side) {
            const float ex = (side == 0) ? left_x : right_x;
            for (int layer = -1; layer <= 1; ++layer) {
                for (int i = 0; i <= 18; ++i) {
                    const float u = static_cast<float>(i) / 18.0f;
                    const float a = kPi * (0.12f + u * 0.76f);
                    const float px = ex - std::cos(a) * 44.0f;
                    const float py = base_y + 14.0f - std::sin(a) * (34.0f + static_cast<float>(layer) * 5.0f);
                    const float tw = 0.85f + 0.25f * FastSin(t_sec * 5.0f + static_cast<float>(i) * 0.5f);
                    AddGlow3(static_cast<int>(px), static_cast<int>(py),
                             static_cast<int>(er * gain * tw), static_cast<int>(eg * gain * tw),
                             static_cast<int>(eb * gain * tw));
                }
            }
            // Rosy glowing particle cheek blush beneath outer eye corner
            const float bx = ex + (side == 0 ? -24.0f : 24.0f);
            const float by = base_y + 38.0f;
            for (int k = 0; k < 12; ++k) {
                const float a = static_cast<float>(k) * (kTwoPi / 12.0f) + t_sec * 0.6f;
                const float rr = (k & 1) ? 14.0f : 7.0f;
                AddGlow3(static_cast<int>(bx + std::cos(a) * rr * 1.4f),
                         static_cast<int>(by + std::sin(a) * rr * 0.75f),
                         static_cast<int>(255 * gain * 0.72f), static_cast<int>(82 * gain * 0.72f),
                         static_cast<int>(154 * gain * 0.72f));
            }
        }
    } else if (emo == PetEmotion::kLoving) {
        // Dual pulsing glowing ruby-pink particle hearts for eyes!
        const float beat = 1.0f + 0.10f * FastSin(t_sec * 6.5f);
        for (int side = 0; side < 2; ++side) {
            const float ex = (side == 0) ? left_x : right_x;
            for (int ring = 0; ring < 3; ++ring) {
                const float sc = (1.0f - static_cast<float>(ring) * 0.28f) * 2.55f * beat;
                const int pts = (ring == 0) ? 44 : 24;
                for (int i = 0; i < pts; ++i) {
                    const float th = static_cast<float>(i) * (kTwoPi / static_cast<float>(pts));
                    const float s = std::sin(th);
                    const float hx = 16.0f * s * s * s * sc;
                    const float hy = -(13.0f * std::cos(th) - 5.0f * std::cos(2.0f * th) -
                                       2.0f * std::cos(3.0f * th) - std::cos(4.0f * th)) * sc;
                    AddGlow3(static_cast<int>(ex + hx), static_cast<int>(base_y + hy),
                             static_cast<int>(er * gain), static_cast<int>(eg * gain),
                             static_cast<int>(eb * gain));
                }
            }
        }
    } else if (emo == PetEmotion::kSurprised) {
        // Wide glowing concentric O O startled eyes!
        for (int side = 0; side < 2; ++side) {
            const float ex = (side == 0) ? left_x : right_x;
            for (int ring = 0; ring < 2; ++ring) {
                const float rr = (ring == 0) ? 44.0f : 34.0f;
                for (int i = 0; i < 36; ++i) {
                    const float a = static_cast<float>(i) * (kTwoPi / 36.0f) + t_sec * 0.8f;
                    AddGlow3(static_cast<int>(ex + std::cos(a) * rr),
                             static_cast<int>(base_y + std::sin(a) * rr * blink_open),
                             static_cast<int>(er * gain), static_cast<int>(eg * gain),
                             static_cast<int>(eb * gain));
                }
            }
            DrawDiamondGlint(static_cast<int>(ex), static_cast<int>(base_y),
                             static_cast<int>(255 * gain), static_cast<int>(255 * gain),
                             static_cast<int>(255 * gain), 5);
        }
    } else if (emo == PetEmotion::kThinking) {
        // Asymmetric curious ElectronBot eyes + 3 orbiting golden thought stardust orbs!
        drawMatrixEye(left_x, base_y + 4.0f, 40.0f, 32.0f, 0.0f, 0.25f, true);
        drawMatrixEye(right_x, base_y - 6.0f, 44.0f, 50.0f, 0.0f, 0.0f, false);
        for (int k = 0; k < 3; ++k) {
            const float a = t_sec * 2.4f + static_cast<float>(k) * (kTwoPi / 3.0f);
            const float tx = right_x + 34.0f + std::cos(a) * 18.0f;
            const float ty = base_y - 70.0f + std::sin(a) * 9.0f;
            DrawDiamondGlint(static_cast<int>(tx), static_cast<int>(ty),
                             static_cast<int>(255 * gain), static_cast<int>(214 * gain),
                             static_cast<int>(96 * gain), 3);
        }
    } else if (emo == PetEmotion::kSad) {
        // Gentle drooping outer corners + animated glistening falling particle teardrops!
        drawMatrixEye(left_x, base_y + 4.0f, 42.0f, 42.0f, -0.58f, 0.0f, true);
        drawMatrixEye(right_x, base_y + 4.0f, 42.0f, 42.0f, -0.58f, 0.0f, false);
        for (int side = 0; side < 2; ++side) {
            const float drop_u = std::fmod(t_sec * 0.55f + static_cast<float>(side) * 0.5f, 1.0f);
            const float tx = (side == 0 ? left_x - 16.0f : right_x + 16.0f);
            const float ty = base_y + 42.0f + drop_u * 68.0f;
            const float tf = (1.0f - drop_u) * gain;
            DrawDiamondGlint(static_cast<int>(tx), static_cast<int>(ty),
                             static_cast<int>(150 * tf), static_cast<int>(232 * tf),
                             static_cast<int>(255 * tf), 3);
        }
    } else if (emo == PetEmotion::kAngry) {
        // Steep inward-slanted fierce crimson neon eyes!
        drawMatrixEye(left_x, base_y, 44.0f, 46.0f, 0.72f, 0.0f, true);
        drawMatrixEye(right_x, base_y, 44.0f, 46.0f, 0.72f, 0.0f, false);
    } else if (emo == PetEmotion::kSleepy) {
        // Warm half-lidded drowsy amber eyes
        drawMatrixEye(left_x, base_y + 6.0f, 44.0f, 24.0f, 0.0f, 0.0f, true);
        drawMatrixEye(right_x, base_y + 6.0f, 44.0f, 24.0f, 0.0f, 0.0f, false);
    } else if (emo == PetEmotion::kListening) {
        // Attentive widened aqua eyes + animated listening sonar wave below!
        const float pulse_sz = 1.0f + 0.04f * FastSin(t_sec * 6.0f);
        drawMatrixEye(left_x, base_y - 4.0f, 44.0f * pulse_sz, 52.0f * pulse_sz, 0.0f, 0.0f, true);
        drawMatrixEye(right_x, base_y - 4.0f, 44.0f * pulse_sz, 52.0f * pulse_sz, 0.0f, 0.0f, false);
    } else if (emo == PetEmotion::kSpeaking) {
        // Cheerful slightly smiling speaking eyes + animated cyber soundwave mouth!
        drawMatrixEye(left_x, base_y - 4.0f, 44.0f, 46.0f, 0.0f, 0.24f, true);
        drawMatrixEye(right_x, base_y - 4.0f, 44.0f, 46.0f, 0.0f, 0.24f, false);
    } else {
        // Neutral iconic ElectronBot large glowing squircle particle eyes!
        drawMatrixEye(left_x, base_y, 43.0f, 49.0f, 0.0f, 0.0f, true);
        drawMatrixEye(right_x, base_y, 43.0f, 49.0f, 0.0f, 0.0f, false);
    }

    // Expressive holographic mouth for EVERY SINGLE ONE of the 10 ElectronBot emotions!
    const float mouth_x = static_cast<float>(cx) + pet_gaze_x_ * 0.45f;
    const float mouth_y = base_y + 82.0f;
    const int mr = static_cast<int>(er * gain * 0.90f);
    const int mg = static_cast<int>(eg * gain * 0.90f);
    const int mb = static_cast<int>(eb * gain * 0.90f);

    if (emo == PetEmotion::kSpeaking || pet_speaking_mouth_) {
        const float amp = 8.0f + 12.0f * std::fabs(FastSin(t_sec * 11.5f) * FastCos(t_sec * 4.3f));
        float prev_x = mouth_x - 56.0f, prev_y = mouth_y;
        for (int i = 0; i <= 24; ++i) {
            const float u = static_cast<float>(i) / 24.0f;
            const float env = std::sin(u * kPi);
            const float mx = mouth_x - 56.0f + u * 112.0f;
            const float my = mouth_y + std::sin(u * kTwoPi * 2.5f + t_sec * 14.0f) * amp * env;
            if (i > 0) {
                DrawGlowLine(prev_x, prev_y, mx, my, static_cast<int>(105 * gain),
                             static_cast<int>(236 * gain), static_cast<int>(255 * gain), true);
            }
            prev_x = mx;
            prev_y = my;
        }
    } else if (emo == PetEmotion::kListening) {
        for (int i = -4; i <= 4; ++i) {
            const float bx = mouth_x + static_cast<float>(i * 14);
            const float w = 0.5f + 0.5f * FastSin(t_sec * 7.5f + static_cast<float>(i) * 0.7f);
            const float bh = (4.0f + 14.0f * w) * (1.0f - std::fabs(static_cast<float>(i)) * 0.14f);
            DrawGlowLine(bx, mouth_y - bh, bx, mouth_y + bh, static_cast<int>(48 * gain),
                         static_cast<int>(242 * gain), static_cast<int>(224 * gain), true);
        }
    } else if (emo == PetEmotion::kHappy || emo == PetEmotion::kLoving) {
        // Cute joyful twin-arc kitty smile 'ω' (bright & unmistakably affectionate!)
        for (int side = -1; side <= 1; side += 2) {
            const float arc_cx = mouth_x + static_cast<float>(side) * 14.0f;
            float px = 0.0f, py = 0.0f;
            for (int i = 0; i <= 12; ++i) {
                const float u = static_cast<float>(i) / 12.0f;
                const float a = kPi * (0.12f + u * 0.76f);
                const float mx = arc_cx - std::cos(a) * 15.0f;
                const float my = mouth_y - 4.0f + std::sin(a) * 12.0f;
                if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
                px = mx;
                py = my;
            }
        }
    } else if (emo == PetEmotion::kSurprised) {
        // Cute glowing open surprised 'O' mouth
        const float rx = 13.0f, ry = 16.0f;
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= 20; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 20.0f);
            const float mx = mouth_x + std::cos(a) * rx;
            const float my = mouth_y + 2.0f + std::sin(a) * ry;
            if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
            px = mx;
            py = my;
        }
    } else if (emo == PetEmotion::kThinking) {
        // Cute curious tilted wavy pondering mouth '~'
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= 14; ++i) {
            const float u = static_cast<float>(i) / 14.0f;
            const float mx = mouth_x - 16.0f + u * 36.0f;
            const float my = mouth_y + 2.0f - u * 4.0f + std::sin(u * kTwoPi) * 4.5f;
            if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
            px = mx;
            py = my;
        }
    } else if (emo == PetEmotion::kSad) {
        // Gentle downturned pout/frown arc '◠'
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= 14; ++i) {
            const float u = static_cast<float>(i) / 14.0f;
            const float a = kPi * (0.18f + u * 0.64f);
            const float mx = mouth_x - std::cos(a) * 26.0f;
            const float my = mouth_y + 14.0f - std::sin(a) * 14.0f;
            if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
            px = mx;
            py = my;
        }
    } else if (emo == PetEmotion::kAngry) {
        // Fierce crisp angular scowl '∧' with sharp cheek kinks
        const float pts_x[5] = {mouth_x - 28.0f, mouth_x - 12.0f, mouth_x, mouth_x + 12.0f, mouth_x + 28.0f};
        const float pts_y[5] = {mouth_y + 9.0f,  mouth_y - 2.0f,  mouth_y + 4.0f, mouth_y - 2.0f, mouth_y + 9.0f};
        for (int i = 0; i < 4; ++i) {
            DrawGlowLine(pts_x[i], pts_y[i], pts_x[i + 1], pts_y[i + 1], mr, mg, mb, true);
        }
    } else if (emo == PetEmotion::kSleepy) {
        // Peaceful softly breathing small sleepy 'o' mouth
        const float br = 0.80f + 0.28f * (0.5f + 0.5f * FastSin(t_sec * 1.8f));
        const float rx = 9.0f * br, ry = 10.5f * br;
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= 16; ++i) {
            const float a = static_cast<float>(i) * (kTwoPi / 16.0f);
            const float mx = mouth_x + std::cos(a) * rx;
            const float my = mouth_y + 2.0f + std::sin(a) * ry;
            if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
            px = mx;
            py = my;
        }
    } else {
        // Neutral: clean gentle glowing smile arc '◡'
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= 14; ++i) {
            const float u = static_cast<float>(i) / 14.0f;
            const float a = kPi * (0.18f + u * 0.64f);
            const float mx = mouth_x - std::cos(a) * 24.0f;
            const float my = mouth_y - 6.0f + std::sin(a) * 12.0f;
            if (i > 0) DrawGlowLine(px, py, mx, my, mr, mg, mb, true);
            px = mx;
            py = my;
        }
    }
}

void HoloRenderer::RenderFrame(float dt_sec, float t_sec, int64_t now_ms, int burn_dx, int burn_dy,
                               float fade_gain) {
    if (!IsReady()) return;

    const float dt = std::clamp(dt_sec, 0.012f, 0.085f);
    const float total_gain = glow_gain_ * std::clamp(fade_gain, 0.0f, 1.0f);

    // Advance 4.0-second cinematic ascending spiral intro animation
    if (intro_t_ < 4.0f) {
        intro_t_ = std::min(4.0f, intro_t_ + dt);
        if (!intro_finale_fired_ && intro_t_ >= 3.55f) {
            intro_finale_fired_ = true;
            SpawnRipple(0.0f, 0.0f, 2, 0.90f);
            if (recipe_.motif_mode == MotifMode::kBuiltinTemplate &&
                recipe_.builtin_template == VisualTemplate::kChristmas) {
                SpawnFirework(282.0f, 74.0f, false, 0x7DD3FC, 0xFEF3C7);
            } else if (recipe_.motif_mode == MotifMode::kBuiltinTemplate &&
                       recipe_.builtin_template == VisualTemplate::kSpringFestival) {
                SpawnFirework(264.0f, 76.0f, false, 0xFFBD4A, 0xFF2442);
            }
        }
    }
    const float intro_u = intro_t_ * 0.25f;

    const float spin_rad_s = 0.22f + (static_cast<float>(recipe_.spin_speed) / 100.0f) * 0.72f;
    yaw_ += spin_rad_s * dt * (intro_t_ < 3.6f ? 1.55f : 1.0f);
    if (yaw_ > kTwoPi) yaw_ -= kTwoPi;

    const float eff_yaw = oscillate_yaw_ ? (FastSin(yaw_ * 1.4f) * 0.45f) : yaw_;
    const float cosY = FastCos(eff_yaw);
    const float sinY = FastSin(eff_yaw);

    if (blow_timer_ > 0.0f) blow_timer_ = std::max(0.0f, blow_timer_ - dt);
    if (sparkle_wave_ > 0.0f) sparkle_wave_ = std::max(0.0f, sparkle_wave_ - dt * 1.3f);

    for (int i = 0; i < kMaxRipples; ++i) {
        if (!ripples_[i].active) continue;
        ripples_[i].life += dt;
        if (ripples_[i].life >= ripples_[i].max_life) ripples_[i].active = 0;
        else {
            const float u = ripples_[i].life / ripples_[i].max_life;
            ripples_[i].radius = 0.05f + (ripples_[i].max_radius - 0.05f) * (1.0f - (1.0f - u) * (1.0f - u));
        }
    }

    ambient_fx_cooldown_ -= dt;
    if (ambient_fx_cooldown_ <= 0.0f) {
        if (weather_mode_) {
            if (weather_cond_ == WeatherCondition::kThunderstorm) {
                SpawnLightning();
                ambient_fx_cooldown_ = RandRange(2.8f, 5.0f);
            } else if (weather_cond_ == WeatherCondition::kRain) {
                SpawnRipple(RandRange(-0.35f, 0.35f), RandRange(-0.35f, 0.35f), 0, 0.44f);
                ambient_fx_cooldown_ = RandRange(0.9f, 1.8f);
            } else {
                ambient_fx_cooldown_ = 8.0f;
            }
        } else if (scene_mode_ == SceneMode::kFestival &&
                   recipe_.motif_mode == MotifMode::kBuiltinTemplate) {
            if (recipe_.builtin_template == VisualTemplate::kChristmas) {
                SpawnFirework(RandRange(256.0f, 304.0f), RandRange(54.0f, 96.0f), false, 0x7DD3FC,
                              0xFEF3C7);
                ambient_fx_cooldown_ = RandRange(6.5f, 9.0f);
            } else if (recipe_.builtin_template == VisualTemplate::kSpringFestival) {
                SpawnFirework(RandRange(78.0f, 282.0f), RandRange(54.0f, 108.0f), true, 0xFFBD4A,
                              0xFF2442);
                ambient_fx_cooldown_ = RandRange(4.8f, 7.0f);
            } else if (recipe_.builtin_template == VisualTemplate::kTermSpringRain &&
                       recipe_.template_variant == 2) {
                SpawnLightning();
                ambient_fx_cooldown_ = RandRange(3.8f, 6.0f);
            } else if (recipe_.builtin_template == VisualTemplate::kTermSummerSun &&
                       recipe_.template_variant == 2) {
                SpawnFirework(RandRange(78.0f, 282.0f), RandRange(54.0f, 108.0f), false, 0x38BDF8,
                              0xFEF08A);
                ambient_fx_cooldown_ = RandRange(3.4f, 5.0f);
            } else {
                ambient_fx_cooldown_ = 10.0f;
            }
        }
    }

    bool any_burst = (blow_timer_ > 0.0f || intro_t_ < 3.9f || now_ms < snowstorm_until_ms_);
    for (int i = 0; i < kMaxBursts && !any_burst; ++i)
        if (bursts_[i].active) any_burst = true;

    // ---- Unified Native 384x456 Full-Prism HD Render Pipeline ----
    DecayFrameBuffer(any_burst);

    const int cx = (kWidth / 2) + burn_dx;
    const int center_cy = (kHeight / 2) + burn_dy;
    const int cy = center_cy + 10;

    if (scene_mode_ == SceneMode::kClock) {
        // Pure distraction-free luxury chronometer: zero pedestal rings, zero floating dust!
        RenderClockScene(t_sec, cx, center_cy, total_gain);
    } else if (scene_mode_ == SceneMode::kPet) {
        // Pure ElectronBot particle pet: zero pedestal rings, zero floating dust!
        RenderPetScene(dt, t_sec, cx, center_cy, total_gain, now_ms);
    } else {
        RenderBaseRings(t_sec, cx, cy, total_gain, intro_u);
        if (!weather_mode_ && recipe_.motif_mode == MotifMode::kNeonDoodle) {
            RenderDoodleMotif(t_sec, cx, cy, total_gain * std::min(1.0f, intro_u * 2.5f));
        } else if (!weather_mode_ && recipe_.motif_mode == MotifMode::kPixelArt) {
            RenderPixelArtMotif(t_sec, cx, cy, total_gain * std::min(1.0f, intro_u * 2.5f));
        } else {
            RenderEdges3D(t_sec, cosY, sinY, cx, cy, total_gain, now_ms);
            RenderPointCloud(dt, t_sec, cosY, sinY, cx, cy, total_gain, now_ms);
            RenderIntroSpiralRing(t_sec, cx, cy, total_gain);
        }

        RenderHeroOverlays(t_sec, cosY, sinY, cx, cy, total_gain, now_ms);
        UpdateAndRenderAmbient(dt, t_sec, total_gain, now_ms);
        UpdateAndRenderFireworks(dt, total_gain);
        UpdateAndRenderLightning(dt, total_gain);
        UpdateAndRenderGhostPop(dt, cx, center_cy + 16, total_gain);
    }
}

}  // namespace holofest
