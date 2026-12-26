#ifndef HOLOFEST_HOLO_RENDERER_H
#define HOLOFEST_HOLO_RENDERER_H

#include <cstdint>

#include "festival_registry.h"
#include "scene_recipe.h"
#include "weather_service.h"

namespace holofest {

// Native 384x456 Full-Prism HD 3D Holographic Jewel-Dust Renderer (1:1 LVGL unscaled):
// - Stretches across 95% of the 480x480 AMOLED vertical height (y = 12..468) with boosted 576
//   focal projection, flanked cleanly by 48px left/right vertical Chinese scroll HUD margins
// - Single native 384x456 PSRAM frame buffer (350.2KB) + up to 1600 diamond-crisp additive 3D
//   particles + 8-slot jewel palette + faceted 5-point golden apex star + 3D tumbling crystal snow!
class HoloRenderer {
public:
    enum class SceneMode : uint8_t {
        kFestival = 0,
        kWeather = 1,
        kClock = 2,
        kPet = 3,
    };

    enum class PetEmotion : uint8_t {
        kNeutral = 0,
        kListening,
        kSpeaking,
        kHappy,
        kLoving,
        kSurprised,
        kThinking,
        kSad,
        kAngry,
        kSleepy,
    };

    static constexpr int kWidth = 384;   // Native 1:1 horizontal span (x = 48..432 on 480x480)
    static constexpr int kHeight = 456;  // Full-prism vertical span (y = 12..468 on 480x480)
    static constexpr int kSize = kWidth;
    static constexpr int kCloudSize = kWidth;
    static constexpr int kPixelCount = kWidth * kHeight;
    static constexpr int kMaxCloud = 1600;
    static constexpr int kMaxEdges = 220;
    static constexpr int kMaxAmbient = 36;
    static constexpr int kMaxRipples = 12;
    static constexpr int kMaxBursts = 3;
    static constexpr int kRaysPerBurst = 56;
    static constexpr int kTrigN = 512;

    ~HoloRenderer();

    bool Initialize();
    void Shutdown();

    uint16_t* FrameBuffer() { return fb_; }
    const uint16_t* FrameBuffer() const { return fb_; }
    bool IsReady() const {
        return fb_ != nullptr && cloud_ != nullptr && edges_ != nullptr && bursts_ != nullptr;
    }

    void Configure(const SceneRecipe& recipe);
    void ConfigureWeather(WeatherCondition cond, bool reset_intro = true);
    void ConfigureClock(bool reset_intro = true);
    void ConfigurePet(PetEmotion emotion, bool reset_intro = true);
    void SetPetEmotion(PetEmotion emotion, bool voice_speaking = false);
    SceneMode ActiveSceneMode() const { return scene_mode_; }
    PetEmotion ActivePetEmotion() const { return pet_emotion_; }

    static PetEmotion ParsePetEmotion(const char* emotion_str);
    static const char* PetEmotionNameZh(PetEmotion emo);
    static PetEmotion NextPetEmotion(PetEmotion cur, int delta);

    void ClearBuffer();
    void TriggerEffect(EffectType effect, int64_t now_ms);
    void TriggerEffectAt(EffectType effect, int64_t now_ms, float fx, float fy, bool has_pos);

    void RenderFrame(float dt_sec, float t_sec, int64_t now_ms, int burn_dx, int burn_dy,
                     float fade_gain);

    int ActiveCloudCount() const { return cloud_count_; }

private:
    enum CloudFlags : uint8_t {
        kFlagTwinkle = 1u << 0,
        kFlagLarge = 1u << 1,     // 3x3 soft glow
        kFlagBright = 1u << 2,    // Radiant core highlight
        kFlagSway = 1u << 3,      // Gentle sine sway (tassel/flame/branch)
        kFlagBreath = 1u << 4,    // Gentle breathing expand (lotus)
        kFlagCandle = 1u << 5,    // Extinguished when birthday candles are blown out
        kFlagNoRotate = 1u << 6,  // Fixed facing viewer
        kFlagRingB = 1u << 7,     // Counter-rotating secondary axis
    };

    enum class SpriteKind : uint8_t {
        kDot = 0,
        kSnowflake15,
        kSnowflake9,
        kPetal11,
        kMaple13,
        kGinkgo13,
        kStar13,
        kHeart11,
        kCoin11,
        kGhost15,
        kLantern,
        kRainStreak,
        kFirefly,
        kSmoke,
        kBubble,
    };

    struct CloudPoint {
        float hx, hy, hz;
        float ox, oy, oz;
        float vx, vy, vz;
        uint8_t color_slot;
        uint8_t flags;
        uint8_t phase;
        uint8_t weight;
    };

    // 3D glowing wireframe / contour segment for crystal-clear iconic silhouettes
    struct Edge3D {
        float x0, y0, z0;
        float x1, y1, z1;
        uint8_t color_slot;
        uint8_t flags;   // kFlagBright, kFlagSway, kFlagBreath, kFlagNoRotate, kFlagCandle
        uint8_t weight;  // 0..255
        uint8_t thick;   // 0=crisp 1px glow, 1=bold 2px neon core
    };

    struct AmbientItem {
        float x, y, z;
        float vx, vy;
        float phase;
        float scale;
        float spin_speed;
        float life;
        float max_life;
        SpriteKind kind;
        uint8_t color_slot;
        uint8_t active;
    };

    struct BaseRipple {
        float radius;
        float max_radius;
        float life;
        float max_life;
        float cx, cz;
        uint8_t color_slot;
        uint8_t active;
    };

    struct FireworkRay {
        float x, y;
        float vx, vy;
        uint8_t color_slot;
        uint8_t twinkle;
    };

    struct FireworkBurst {
        bool active = false;
        bool rising = false;
        float rx = 0.0f, ry = 0.0f;
        float target_y = 0.0f;
        float age = 0.0f;
        float duration = 1.5f;
        uint32_t col_a = 0x22D3EE;
        uint32_t col_b = 0xFFFFFF;
        FireworkRay rays[kRaysPerBurst];
    };

    struct LightningState {
        bool active = false;
        float timer = 0.0f;
        float duration = 0.42f;
        int16_t pts_x[10];
        int16_t pts_y[10];
        int16_t fork_x[5];
        int16_t fork_y[5];
    };

    uint32_t NextRand();
    float Rand01();
    float RandRange(float lo, float hi);
    float FastSin(float rad) const;
    float FastCos(float rad) const;

    void DecayFrameBuffer(bool strong_trail);
    // Unified Native 360x360 Additive Blending & Vivid Jewel-Dust Primitives
    void AddPixel(int x, int y, int r, int g, int b);
    void AddDot2x2(int x, int y, int r, int g, int b);
    void AddGlow3(int x, int y, int r, int g, int b);
    void AddGlow5(int x, int y, int r, int g, int b);
    void DrawDiamondGlint(int x, int y, int r, int g, int b, int arm);
    void DrawGlowLine(float x0, float y0, float x1, float y1, int r, int g, int b, bool thick);
    void DrawSprite(int cx, int cy, const uint8_t* mask, int w, int h, int r, int g, int b,
                    float gain);
    void AddHiPixel(int x, int y, int r, int g, int b);
    void AddHiGlow3(int x, int y, int r, int g, int b);
    void DrawHiLine(float x0, float y0, float x1, float y1, int r, int g, int b, bool thick);
    void DrawHiCrystalSnowflake(float cx, float cy, float radius, float rot, float tilt_x,
                                float tilt_y, int r, int g, int b, float gain);
    void DrawHiStarburst(float cx, float cy, float radius, int r, int g, int b, float gain);
    void DrawFivePointGoldStar(float cx, float cy, float radius, float t_sec, float gain);
    void DrawHiSprite2x(int cx, int cy, const uint8_t* mask, int w, int h, int r, int g, int b,
                        float gain);
    void ResolveColor(uint8_t slot, uint8_t& r, uint8_t& g, uint8_t& b) const;

    bool Project3D(float x, float y, float z, float cosY, float sinY, int cx, int cy, float& out_x,
                   float& out_y, float& out_z) const;

    void AddCloudPt(float x, float y, float z, uint8_t col_slot, uint8_t flags, uint8_t weight);
    void AddEdge3D(float x0, float y0, float z0, float x1, float y1, float z1, uint8_t col_slot,
                   uint8_t flags, uint8_t weight, uint8_t thick = 0);
    void AddPoly3D(const float* xs, const float* ys, const float* zs, int n, bool closed,
                   uint8_t col_slot, uint8_t flags, uint8_t weight, uint8_t thick = 0);

    void RebuildScene();
    void BuildChristmas();
    void BuildSpringLantern();
    void BuildHalloween();
    void BuildMidAutumn();
    void BuildBirthday();
    void BuildSpringRain(uint8_t variant);
    void BuildSpringBlossom(uint8_t variant);
    void BuildSummerLotus(uint8_t variant);
    void BuildSummerSun(uint8_t variant);
    void BuildAutumnMoon(uint8_t variant);
    void BuildAutumnLeaves(uint8_t variant);
    void BuildWinterFrost(uint8_t variant);
    void BuildWinterLantern(uint8_t variant);
    void BuildWeatherScene(WeatherCondition cond);
    void BuildClockScene();
    void BuildPetScene();

    void DrawNeonStroke(float x0, float y0, float x1, float y1, int r, int g, int b, float radius);
    void DrawBevelNeonDigit(float ox, float oy, float w, float h, int digit, int r, int g, int b,
                            bool thick);
    void RenderClockScene(float t_sec, int cx, int cy, float gain);
    void RenderPetScene(float dt_sec, float t_sec, int cx, int cy, float gain, int64_t now_ms);

    void InitAmbientPool();
    void RespawnAmbient(AmbientItem& it, bool initial_scatter);
    void SpawnRipple(float cx, float cz, uint8_t color_slot, float max_r);
    void SpawnFirework(float cx, float cy, bool launch_from_bottom, uint32_t col_a, uint32_t col_b);
    void SpawnLightning(float start_x = -1.0f);
    void TriggerBlowScatter(float strength);

    void RenderBaseRings(float t_sec, int cx, int cy, float gain, float intro_u);
    void RenderIntroSpiralRing(float t_sec, int cx, int cy, float gain);
    void RenderEdges3D(float t_sec, float cosY, float sinY, int cx, int cy, float gain,
                       int64_t now_ms);
    void RenderPointCloud(float dt_sec, float t_sec, float cosY, float sinY, int cx, int cy,
                          float gain, int64_t now_ms);
    void RenderDoodleMotif(float t_sec, int cx, int cy, float gain);
    void RenderPixelArtMotif(float t_sec, int cx, int cy, float gain);
    void RenderHeroOverlays(float t_sec, float cosY, float sinY, int cx, int cy, float gain,
                            int64_t now_ms);
    void UpdateAndRenderAmbient(float dt_sec, float t_sec, float gain, int64_t now_ms);
    void UpdateAndRenderFireworks(float dt_sec, float gain);
    void UpdateAndRenderLightning(float dt_sec, float gain);
    void UpdateAndRenderGhostPop(float dt_sec, int cx, int cy, float gain);

    uint16_t* fb_ = nullptr;        // Native 360x360 1:1 LVGL output buffer (PSRAM, 259.2KB)
    CloudPoint* cloud_ = nullptr;
    Edge3D* edges_ = nullptr;
    FireworkBurst* bursts_ = nullptr;

    float sin_lut_[kTrigN] = {};
    AmbientItem ambient_[kMaxAmbient] = {};
    BaseRipple ripples_[kMaxRipples] = {};
    LightningState lightning_{};

    SceneRecipe recipe_{};
    SceneMode scene_mode_ = SceneMode::kFestival;
    bool weather_mode_ = false;
    WeatherCondition weather_cond_ = WeatherCondition::kSunnyDay;
    PetEmotion pet_emotion_ = PetEmotion::kNeutral;
    PetEmotion pet_override_emo_ = PetEmotion::kNeutral;
    int64_t pet_override_until_ms_ = 0;
    bool pet_speaking_mouth_ = false;
    float pet_blink_timer_ = 2.6f;
    float pet_blink_phase_ = 0.0f;
    float pet_gaze_x_ = 0.0f;
    float pet_gaze_y_ = 0.0f;
    float pet_gaze_tx_ = 0.0f;
    float pet_gaze_ty_ = 0.0f;
    float pet_gaze_timer_ = 2.0f;
    int cloud_count_ = 0;
    int edge_count_ = 0;
    int ambient_count_ = 12;
    bool oscillate_yaw_ = false;  // True for front-facing 3D icons (±26 deg stereoscopic sway!)
    float yaw_ = 0.0f;
    float glow_gain_ = 0.95f;
    uint32_t rng_state_ = 0x5A3C91E7u;

    float blow_timer_ = 0.0f;
    float intro_t_ = 0.0f;
    bool intro_finale_fired_ = false;
    float sparkle_wave_ = 0.0f;
    int64_t snowstorm_until_ms_ = 0;
    int64_t candle_blown_until_ms_ = 0;
    float ghost_pop_timer_ = 0.0f;
    float ambient_fx_cooldown_ = 2.0f;
    float smoke_emit_accum_ = 0.0f;
};

}  // namespace holofest

#endif  // HOLOFEST_HOLO_RENDERER_H
