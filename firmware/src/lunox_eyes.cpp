#ifndef HW_TEST_MODE

#include "lunox_eyes.h"
#include <math.h>

namespace {

// Co ti le tu man tron 240x240 xuong OLED 128x64
constexpr int16_t DISP_W        = 128;
constexpr int16_t DISP_H        = 64;
constexpr int16_t FACE_CX       = 64;
constexpr int16_t EYE_Y         = 32;
constexpr int16_t EYE_SPACING   = 24;
constexpr int16_t CLOSED_STROKE = 5;

static inline int16_t clampCoord(int16_t v, int16_t lo, int16_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void safeDrawBox(U8G2& u8g2, int16_t x, int16_t y, int16_t w, int16_t h) {
    int16_t x1 = clampCoord(x, 0, DISP_W - 1);
    int16_t y1 = clampCoord(y, 0, DISP_H - 1);
    int16_t x2 = clampCoord(x + w, 0, DISP_W);
    int16_t y2 = clampCoord(y + h, 0, DISP_H);
    if (x2 > x1 && y2 > y1) {
        u8g2.drawBox(x1, y1, x2 - x1, y2 - y1);
    }
}

static void safeDrawTriangle(U8G2& u8g2, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
    u8g2.drawTriangle(clampCoord(x0, 0, DISP_W - 1), clampCoord(y0, 0, DISP_H - 1),
                      clampCoord(x1, 0, DISP_W - 1), clampCoord(y1, 0, DISP_H - 1),
                      clampCoord(x2, 0, DISP_W - 1), clampCoord(y2, 0, DISP_H - 1));
}

static void safeDrawLine(U8G2& u8g2, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    u8g2.drawLine(clampCoord(x0, 0, DISP_W - 1), clampCoord(y0, 0, DISP_H - 1),
                  clampCoord(x1, 0, DISP_W - 1), clampCoord(y1, 0, DISP_H - 1));
}

// Dung double fmod de khong troi pha sau nhieu ngay chay lien tuc
static float waveSin(uint32_t nowMs, double radPerMs, double phaseRad = 0.0) {
    double a = fmod(static_cast<double>(nowMs) * radPerMs + phaseRad, 2.0 * PI);
    return sinf(static_cast<float>(a));
}

static float cycle01(uint32_t nowMs, double cyclesPerMs) {
    return static_cast<float>(fmod(static_cast<double>(nowMs) * cyclesPerMs, 1.0));
}

enum class EyeExpr : uint8_t {
    Neutral = 0,
    Happy,
    Love,
    Enjoying,
    Winking,
    Curious,
    Surprised,
    Angry,
    Sad,
    Dance,
    Cool,
    Sleepy,
    Sleeping
};

enum class ReactionSeq : uint8_t {
    None = 0,
    FlashToCool,
    LightsOut,
    PeekABoo,
    BreathLove,
    HourlyDance,
    NightWake
};

struct EyeTarget {
    float w;
    float h;
    float r;
    float topLid;    // 0..1 fraction covered by upper eyelid
    float topSlope;  // upper-lid slant in degrees (+ = angry inner down, - = sad outer down)
    float botArc;    // 0..1 upward black crescent carve for smiling eyes
    float offY;      // vertical offset from EYE_Y
    float open;      // 1 = open rounded eye, 0 = closed curved stroke
    float bend;      // closed arc curve: negative = ^ ^, positive = U U
    float kink;      // closed inward chevron half-height (> <)
    float heart;     // >= 0.5 draws plump heart eye
};

struct EyeState {
    float w = 34.0f;
    float h = 34.0f;
    float r = 16.0f;
    float topLid = 0.0f;
    float topSlope = 0.0f;
    float botArc = 0.0f;
    float offY = 0.0f;
    float open = 1.0f;
    float bend = 0.0f;
    float kink = 0.0f;
    float heart = 0.0f;
};

enum class ParticleKind : uint8_t {
    None = 0,
    Tear,
    Zzz
};

struct Particle {
    ParticleKind kind = ParticleKind::None;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    int16_t size = 2;
    uint32_t bornMs = 0;
    uint32_t lifeMs = 1000;
    bool active = false;
};

constexpr uint8_t MAX_PARTICLES = 6;

static EyeExpr sExpr = EyeExpr::Neutral;
static EyeExpr sEnvExpr = EyeExpr::Neutral;
static bool sManualMode = false;
static uint8_t sManualIdx = 0;

static ReactionSeq sReaction = ReactionSeq::None;
static uint32_t sReactionStartMs = 0;

// LDR event detector state (called every 200ms)
static int sLdrHist[5] = {512, 512, 512, 512, 512};
static uint8_t sLdrHistIdx = 0;
static bool sLdrHistInit = false;
static bool sWasLit = true;
static bool sInDarkDip = false;
static bool sLightsOutFired = false;
static bool sEnvDark = false;
static uint32_t sEnvDarkSinceMs = 0;
static uint32_t sDarkDipStartMs = 0;
static uint32_t sLastFlashMs = 0;
static uint32_t sLastPeekMs = 0;

// DHT11 breath detector state (2-step history for slow DHT11 response)
static float sPrevHum1 = NAN;
static float sPrevHum2 = NAN;
static uint32_t sLastBreathMs = 0;

// Hourly chime state
static int sLastDanceHour = -1;

static EyeState sEyeL;
static EyeState sEyeR;

static bool sBlinking = false;
static uint32_t sBlinkStartMs = 0;
static uint32_t sNextBlinkMs = 0;
static uint32_t sExprStartMs = 0;
static bool sTransDipActive = false;
static uint32_t sLastFrameMs = 0;
static uint32_t sLastSpawnMs = 0;

static float sGazeX = 0.0f;
static float sGazeY = 0.0f;
static float sTargetGazeX = 0.0f;
static float sTargetGazeY = 0.0f;
static uint32_t sNextGazeMs = 0;

static Particle sParticles[MAX_PARTICLES];

static void clearParticles() {
    for (uint8_t i = 0; i < MAX_PARTICLES; ++i) {
        sParticles[i].active = false;
    }
}

static void spawnParticle(ParticleKind kind,
                          float x, float y,
                          float vx, float vy,
                          int16_t size,
                          uint32_t nowMs,
                          uint32_t lifeMs) {
    for (uint8_t i = 0; i < MAX_PARTICLES; ++i) {
        if (!sParticles[i].active) {
            Particle& p = sParticles[i];
            p.kind = kind;
            p.x = x;
            p.y = y;
            p.vx = vx;
            p.vy = vy;
            p.size = size;
            p.bornMs = nowMs;
            p.lifeMs = lifeMs;
            p.active = true;
            return;
        }
    }
}

static void setExprInternal(EyeExpr next, uint32_t nowMs) {
    if (next == sExpr) return;
    sTransDipActive = (next != EyeExpr::Cool &&
                       next != EyeExpr::Love &&
                       next != EyeExpr::Enjoying &&
                       next != EyeExpr::Dance &&
                       next != EyeExpr::Sleeping);
    sExpr = next;
    sExprStartMs = nowMs;
    sLastSpawnMs = nowMs;
    sBlinking = false;
    clearParticles();
}

static void startReaction(ReactionSeq seq, uint32_t nowMs) {
    sReaction = seq;
    sReactionStartMs = nowMs;
    sManualMode = false;
    sBlinking = false;
    switch (seq) {
        case ReactionSeq::FlashToCool:
            Serial.println(F("[RX] FlashToCool"));
            setExprInternal(EyeExpr::Dance, nowMs);
            break;
        case ReactionSeq::LightsOut:
            Serial.println(F("[RX] LightsOut"));
            setExprInternal(EyeExpr::Curious, nowMs);
            break;
        case ReactionSeq::PeekABoo:
            Serial.println(F("[RX] PeekABoo"));
            setExprInternal(EyeExpr::Surprised, nowMs);
            break;
        case ReactionSeq::BreathLove:
            Serial.println(F("[RX] BreathLove"));
            setExprInternal(EyeExpr::Surprised, nowMs);
            break;
        case ReactionSeq::HourlyDance:
            Serial.println(F("[RX] HourlyDance"));
            setExprInternal(EyeExpr::Dance, nowMs);
            break;
        case ReactionSeq::NightWake:
            Serial.println(F("[RX] NightWake"));
            setExprInternal(EyeExpr::Sleepy, nowMs);
            break;
        default:
            break;
    }
}

static void updateReactionSequence(uint32_t nowMs) {
    if (sReaction == ReactionSeq::None) return;
    uint32_t e = nowMs - sReactionStartMs;

    switch (sReaction) {
        case ReactionSeq::FlashToCool:
            if (e < 700) {
                setExprInternal(EyeExpr::Dance, nowMs);
            } else if (e < 4700) {
                setExprInternal(EyeExpr::Cool, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        case ReactionSeq::LightsOut:
            if (e < 3200) {
                setExprInternal(EyeExpr::Curious, nowMs);
            } else if (e < 7000) {
                setExprInternal(EyeExpr::Sleepy, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        case ReactionSeq::PeekABoo:
            if (e < 1400) {
                setExprInternal(EyeExpr::Surprised, nowMs);
            } else if (e < 3600) {
                setExprInternal(EyeExpr::Winking, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        case ReactionSeq::BreathLove:
            if (e < 900) {
                setExprInternal(EyeExpr::Surprised, nowMs);
            } else if (e < 3900) {
                setExprInternal(EyeExpr::Love, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        case ReactionSeq::HourlyDance:
            if (e < 3500) {
                setExprInternal(EyeExpr::Dance, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        case ReactionSeq::NightWake:
            if (e < 1500) {
                setExprInternal(EyeExpr::Sleepy, nowMs);
            } else {
                sReaction = ReactionSeq::None;
                setExprInternal(sEnvExpr, nowMs);
            }
            break;

        default:
            sReaction = ReactionSeq::None;
            break;
    }
}

static void getTargets(EyeExpr expr, EyeTarget& left, EyeTarget& right) {
    // Otto plump round white eye (~0.44x of 76x76 -> 34x34)
    left  = {34.0f, 34.0f, 16.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
    right = left;

    switch (expr) {
        case EyeExpr::Neutral:
            break;
        case EyeExpr::Happy:
            left  = {36.0f, 35.0f, 17.0f, 0.0f, 0.0f, 0.54f, -3.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Love:
            left  = {34.0f, 34.0f, 16.0f, 0.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f};
            right = left;
            break;
        case EyeExpr::Enjoying:
            left  = {28.0f, 28.0f, 11.0f, 0.0f, 0.0f, 0.0f, -2.0f, 0.0f, -6.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Winking:
            left  = {35.0f, 35.0f, 17.0f, 0.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = {28.0f, 28.0f, 11.0f, 0.0f, 0.0f, 0.0f, -3.0f, 0.0f, -5.5f, 0.0f, 0.0f};
            break;
        case EyeExpr::Curious:
            left  = {32.0f, 38.0f, 15.0f, 0.0f, 0.0f, 0.0f, -3.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = {33.0f, 26.0f, 11.0f, 0.34f, -16.0f, 0.0f, 4.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            break;
        case EyeExpr::Surprised:
            left  = {29.0f, 42.0f, 14.0f, 0.0f, 0.0f, 0.0f, -2.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Angry:
            left  = {36.0f, 32.0f, 11.0f, 0.42f, 26.0f, 0.0f, 3.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Sad:
            left  = {31.0f, 31.0f, 15.0f, 0.30f, -16.0f, 0.0f, 5.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Dance:
            left  = {26.0f, 26.0f, 11.0f, 0.0f, 0.0f, 0.0f, -2.0f, 0.0f, 0.0f, 8.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Cool:
            left  = {35.0f, 22.0f, 5.0f, 0.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Sleepy:
            left  = {31.0f, 29.0f, 14.0f, 0.56f, 0.0f, 0.0f, 4.0f, 1.0f, 0.0f, 0.0f, 0.0f};
            right = left;
            break;
        case EyeExpr::Sleeping:
            left  = {30.0f, 28.0f, 11.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 4.5f, 0.0f, 0.0f};
            right = left;
            break;
    }
}

static void lerpEye(EyeState& cur, const EyeTarget& tgt, float alpha) {
    cur.w        += (tgt.w - cur.w) * alpha;
    cur.h        += (tgt.h - cur.h) * alpha;
    cur.r        += (tgt.r - cur.r) * alpha;
    cur.topLid   += (tgt.topLid - cur.topLid) * alpha;
    cur.topSlope += (tgt.topSlope - cur.topSlope) * alpha;
    cur.botArc   += (tgt.botArc - cur.botArc) * alpha;
    cur.offY     += (tgt.offY - cur.offY) * alpha;
    cur.open     += (tgt.open - cur.open) * alpha;
    cur.bend     += (tgt.bend - cur.bend) * alpha;
    cur.kink     += (tgt.kink - cur.kink) * alpha;
    cur.heart    += (tgt.heart - cur.heart) * alpha;
}

static void drawClosedStrokeEye(U8G2& u8g2, int16_t cx, int16_t cy, int16_t w, float bend, float kink, bool isRight) {
    const int16_t rad = max<int16_t>(1, CLOSED_STROKE / 2);
    const int16_t halfW = max<int16_t>(4, w / 2 - rad);
    if (fabsf(kink) > 0.5f) {
        const int16_t dir = isRight ? -1 : 1;
        const int16_t outerX = cx - dir * halfW;
        const int16_t innerX = cx + dir * halfW;
        const int16_t k = static_cast<int16_t>(roundf(kink));
        constexpr int steps = 8;
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const int16_t px = clampCoord(outerX + static_cast<int16_t>(roundf((innerX - outerX) * t)), rad, DISP_W - 1 - rad);
            const int16_t pyTop = clampCoord((cy - k) + static_cast<int16_t>(roundf(k * t)), rad, DISP_H - 1 - rad);
            const int16_t pyBot = clampCoord((cy + k) - static_cast<int16_t>(roundf(k * t)), rad, DISP_H - 1 - rad);
            u8g2.drawDisc(px, pyTop, rad);
            u8g2.drawDisc(px, pyBot, rad);
        }
    } else {
        constexpr int steps = 12;
        for (int i = 0; i <= steps; ++i) {
            const float u = (static_cast<float>(i) / static_cast<float>(steps)) * 2.0f - 1.0f;
            const int16_t px = clampCoord(cx + static_cast<int16_t>(roundf(halfW * u)), rad, DISP_W - 1 - rad);
            const int16_t py = clampCoord(cy + static_cast<int16_t>(roundf(bend * (1.0f - u * u))), rad, DISP_H - 1 - rad);
            u8g2.drawDisc(px, py, rad);
        }
    }
}

static void drawFullHeartEye(U8G2& u8g2, int16_t cx, int16_t cy, int16_t w, int16_t h) {
    const int16_t r = max<int16_t>(4, w / 4);
    const int16_t lobeY = clampCoord(cy - h / 5, r, DISP_H - 1 - r);
    u8g2.drawDisc(clampCoord(cx - r + 1, r, DISP_W - 1 - r), lobeY, r);
    u8g2.drawDisc(clampCoord(cx + r - 1, r, DISP_W - 1 - r), lobeY, r);
    safeDrawTriangle(u8g2, cx - (2 * r - 1), lobeY + 1,
                     cx + (2 * r - 1), lobeY + 1,
                     cx, cy + h / 2);
}

static void cutLid(U8G2& u8g2, int16_t cx, int16_t top, int16_t w, int16_t h, float lid, float deg, bool isRight) {
    const float s = tanf(deg * (static_cast<float>(PI) / 180.0f)) * (isRight ? -1.0f : 1.0f);
    const int16_t reach = w / 2 + 2;
    const int16_t y = top + static_cast<int16_t>(lroundf(lid * h));
    const int16_t yl = y - static_cast<int16_t>(lroundf(s * reach));
    const int16_t yr = y + static_cast<int16_t>(lroundf(s * reach));
    const int16_t up = min<int16_t>(top - 2, min<int16_t>(yl, yr));
    safeDrawTriangle(u8g2, cx - reach, up, cx + reach, up, cx - reach, yl);
    safeDrawTriangle(u8g2, cx + reach, up, cx + reach, yr, cx - reach, yl);
}

static void drawBoldZ(U8G2& u8g2, int16_t cx, int16_t cy, int16_t s) {
    safeDrawLine(u8g2, cx - s, cy - s, cx + s, cy - s);
    safeDrawLine(u8g2, cx + s, cy - s, cx - s, cy + s);
    safeDrawLine(u8g2, cx - s, cy + s, cx + s, cy + s);
    safeDrawLine(u8g2, cx - s, cy - s + 1, cx + s, cy - s + 1);
    safeDrawLine(u8g2, cx - s, cy + s - 1, cx + s, cy + s - 1);
}

static void drawSparkle(U8G2& u8g2, int16_t cx, int16_t cy, int16_t s) {
    safeDrawLine(u8g2, cx - s, cy, cx + s, cy);
    safeDrawLine(u8g2, cx, cy - s, cx, cy + s);
    if (s >= 4) {
        safeDrawLine(u8g2, cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2);
        safeDrawLine(u8g2, cx + s / 2, cy - s / 2, cx - s / 2, cy + s / 2);
    }
}

static void drawPlumpEye(U8G2& u8g2, int16_t cx, int16_t cy, const EyeState& st, bool isRight, uint32_t nowMs) {
    int16_t w = static_cast<int16_t>(roundf(st.w));
    float openClamped = constrain(st.open, 0.0f, 1.0f);
    int16_t h = static_cast<int16_t>(roundf(CLOSED_STROKE + (st.h - CLOSED_STROKE) * openClamped));
    int16_t r = static_cast<int16_t>(roundf(st.r));
    int16_t y = cy + static_cast<int16_t>(roundf(st.offY));

    const bool exprUsesClosed = (sExpr == EyeExpr::Enjoying || sExpr == EyeExpr::Dance ||
                                 sExpr == EyeExpr::Sleeping ||
                                 (sExpr == EyeExpr::Winking && isRight));

    if (st.open <= 0.22f && !sBlinking) {
        const float k = 1.0f - (st.open / 0.22f);
        float bend = st.bend * k;
        float kink = st.kink * k;
        if (sExpr == EyeExpr::Dance && sReaction != ReactionSeq::FlashToCool) {
            kink *= (1.0f + 0.18f * waveSin(nowMs, 0.015));
        }
        if (sExpr == EyeExpr::Sleeping) {
            w = static_cast<int16_t>(roundf(w * (1.0f + 0.04f * waveSin(nowMs, 0.004))));
        }
        u8g2.setDrawColor(1);
        drawClosedStrokeEye(u8g2, cx, y, w, bend, kink, isRight);
        return;
    }

    const uint32_t exprAge = nowMs - sExprStartMs;
    if (sBlinking && !exprUsesClosed && sExpr != EyeExpr::Happy) {
        y += static_cast<int16_t>(roundf(h * st.topLid * 0.5f));
        w += 3;
        h = 5;
        r = 1;
    } else if (sTransDipActive && exprAge < 130) {
        if (exprAge < 55) {
            float dip = static_cast<float>(exprAge) / 55.0f;
            h = max<int16_t>(CLOSED_STROKE,
                             static_cast<int16_t>(roundf(h * (1.0f - 0.55f * sinf(static_cast<float>(PI) * dip)))));
            w += static_cast<int16_t>(roundf(2.0f * sinf(static_cast<float>(PI) * dip)));
        } else {
            float popT = static_cast<float>(exprAge - 55) / 75.0f;
            float pop = 1.0f + 0.07f * sinf(static_cast<float>(PI) * popT);
            w = static_cast<int16_t>(roundf(w * pop));
            h = static_cast<int16_t>(roundf(h * pop));
        }
    } else if (sExpr == EyeExpr::Neutral && !sBlinking) {
        float breath = 1.0f + 0.015f * waveSin(nowMs, 0.0045);
        float persp = isRight ? (1.0f + 0.004f * sGazeX) : (1.0f - 0.004f * sGazeX);
        w = static_cast<int16_t>(roundf(w * breath * persp));
        h = static_cast<int16_t>(roundf(h * breath * persp));
    }

    u8g2.setDrawColor(1);

    if (st.heart >= 0.5f && !sBlinking) {
        float bp = cycle01(nowMs, 0.0014);
        float beat = 1.0f;
        if (bp < 0.16f) beat = 1.0f + 0.10f * sinf(static_cast<float>(PI) * (bp / 0.16f));
        else if (bp >= 0.22f && bp < 0.36f) beat = 1.0f + 0.06f * sinf(static_cast<float>(PI) * ((bp - 0.22f) / 0.14f));
        drawFullHeartEye(u8g2, cx, y,
                         static_cast<int16_t>(roundf(w * beat)),
                         static_cast<int16_t>(roundf(h * beat)));
        return;
    }

    // U8g2 drawRBox can 2*(r+1) <= min(w, h)
    if (w < 4) w = 4;
    if (h < 4) h = 4;
    int16_t maxR = (min<int16_t>(w, h) - 2) / 2;
    if (maxR < 0) maxR = 0;
    if (r < 0) r = 0;
    if (r > maxR) r = maxR;

    const int16_t x0 = clampCoord(cx - w / 2, 0, DISP_W - w);
    const int16_t y0 = clampCoord(y - h / 2, 0, DISP_H - h);
    if (h <= 6 || r <= 0) {
        safeDrawBox(u8g2, x0, y0, w, h);
    } else {
        u8g2.drawRBox(x0, y0, w, h, r);
    }

    if (!sBlinking) {
        u8g2.setDrawColor(0);

        if (st.topLid > 0.02f || fabsf(st.topSlope) > 0.5f) {
            cutLid(u8g2, x0 + w / 2, y0, w, h, st.topLid, st.topSlope, isRight);
        }

        if (st.botArc > 0.04f) {
            int16_t rx = max<int16_t>(1, static_cast<int16_t>(w * 0.62f));
            int16_t ry = max<int16_t>(1, static_cast<int16_t>(h * 0.60f * st.botArc) + 3);
            u8g2.drawFilledEllipse(clampCoord(x0 + w / 2, 0, DISP_W - 1),
                                   clampCoord(y0 + h + 2, 0, DISP_H - 1), rx, ry);
        }

        u8g2.setDrawColor(1);
    }
}

static void drawCoolGlassesDecor(U8G2& u8g2, int16_t lx, int16_t rx, int16_t cy, int16_t w, int16_t h, uint32_t nowMs) {
    const int16_t topY = cy - h / 2 + 2;
    u8g2.setDrawColor(1);
    int16_t bridgeX = lx + w / 2 - 2;
    int16_t bridgeW = (rx - w / 2) - bridgeX + 2;
    if (bridgeW > 0) {
        safeDrawBox(u8g2, bridgeX, topY, bridgeW, 3);
    }
    for (int16_t o = 0; o < 3; ++o) {
        safeDrawLine(u8g2, lx - w / 2 + 1, topY + o, lx - w / 2 - 6, topY - 4 + o);
        safeDrawLine(u8g2, rx + w / 2 - 1, topY + o, rx + w / 2 + 6, topY - 4 + o);
    }

    const float phase = cycle01(nowMs, 0.00050);
    const int16_t hh = h / 2;
    u8g2.setDrawColor(0);
    for (int side = 0; side < 2; ++side) {
        const float pStart = (side == 0) ? 0.12f : 0.18f;
        const float pEnd   = (side == 0) ? 0.36f : 0.42f;
        if (phase < pStart || phase > pEnd) continue;
        const float t = (phase - pStart) / (pEnd - pStart);
        const int16_t ecx = (side == 0) ? lx : rx;
        const int16_t x0 = clampCoord(ecx - w / 2, 0, DISP_W - 1);
        const int16_t y0 = clampCoord(cy - hh, 0, DISP_H - 1);
        const int16_t x1 = clampCoord(ecx + w / 2, x0 + 1, DISP_W);
        const int16_t y1 = clampCoord(cy + hh, y0 + 1, DISP_H);
        const float span = static_cast<float>(w) + 22.0f;
        const int16_t bx = x0 - 11 + static_cast<int16_t>(roundf(span * t));

        u8g2.setClipWindow(x0, y0, x1, y1);
        for (int16_t o = -1; o <= 1; ++o) {
            safeDrawLine(u8g2, bx - 7 + o, cy + hh + 1, bx + 7 + o, cy - hh - 1);
        }
        safeDrawLine(u8g2, bx - 1, cy + hh + 1, bx + 13, cy - hh - 1);
        u8g2.setMaxClipWindow();
    }
    u8g2.setDrawColor(1);
}

static void drawStaticDecor(U8G2& u8g2, int16_t lx, int16_t rx, int16_t cy, uint32_t nowMs) {
    u8g2.setDrawColor(1);
    u8g2.setFont(u8g2_font_6x12_tr);

    if (sExpr == EyeExpr::Curious) {
        int16_t bob = static_cast<int16_t>(roundf(waveSin(nowMs, 0.008) * 2.0f));
        u8g2.drawStr(clampCoord(rx + 20, 0, DISP_W - 8), clampCoord(cy - 14 + bob, 10, DISP_H - 2), "?");
    } else if (sExpr == EyeExpr::Surprised) {
        int16_t bob = (((nowMs / 120) % 2) == 0) ? -1 : 0;
        u8g2.drawStr(clampCoord(rx + 20, 0, DISP_W - 8), clampCoord(cy - 14 + bob, 10, DISP_H - 2), "!");
        u8g2.drawStr(clampCoord(lx - 24, 0, DISP_W - 8), clampCoord(cy - 14 + bob, 10, DISP_H - 2), "!");
    } else if (sExpr == EyeExpr::Winking) {
        int16_t sz = 3 + (((nowMs / 200) % 2) == 0 ? 1 : 0);
        drawSparkle(u8g2, rx + 20, cy - 14, sz);
    } else if (sExpr == EyeExpr::Angry) {
        int16_t pulse = (((nowMs / 180) % 2) == 0) ? 1 : 0;
        int16_t vx = rx + 20;
        int16_t vy = cy - 18;
        safeDrawLine(u8g2, vx - 3 - pulse, vy - 1, vx - 1, vy - 3 - pulse);
        safeDrawLine(u8g2, vx + 3 + pulse, vy - 1, vx + 1, vy - 3 - pulse);
        safeDrawLine(u8g2, vx - 3 - pulse, vy + 1, vx - 1, vy + 3 + pulse);
        safeDrawLine(u8g2, vx + 3 + pulse, vy + 1, vx + 1, vy + 3 + pulse);
    }
}

static void spawnEffectsForExpr(uint32_t nowMs) {
    if (sExpr == EyeExpr::Sad) {
        if (nowMs - sLastSpawnMs >= 750) {
            sLastSpawnMs = nowMs;
            float tx = (random(0, 2) == 0) ? (FACE_CX - EYE_SPACING - 10) : (FACE_CX + EYE_SPACING + 10);
            spawnParticle(ParticleKind::Tear, tx, EYE_Y + 18, 0.0f, 0.028f, 2, nowMs, 750);
        }
    } else if (sExpr == EyeExpr::Sleeping) {
        if (nowMs - sLastSpawnMs >= 800) {
            sLastSpawnMs = nowMs;
            spawnParticle(ParticleKind::Zzz, FACE_CX + 28, EYE_Y - 2, 0.010f, -0.014f, 2, nowMs, 1650);
        }
    }
}

static void updateAndDrawParticles(U8G2& u8g2, uint32_t nowMs, float dtMs) {
    u8g2.setDrawColor(1);
    for (uint8_t i = 0; i < MAX_PARTICLES; ++i) {
        Particle& p = sParticles[i];
        if (!p.active) continue;
        uint32_t age = nowMs - p.bornMs;
        if (age >= p.lifeMs) {
            p.active = false;
            continue;
        }
        p.x += p.vx * dtMs;
        p.y += p.vy * dtMs;
        int16_t ix = static_cast<int16_t>(roundf(p.x));
        int16_t iy = static_cast<int16_t>(roundf(p.y));

        if (p.kind == ParticleKind::Tear) {
            int16_t r = max<int16_t>(1, p.size);
            u8g2.drawDisc(clampCoord(ix, r, DISP_W - 1 - r), clampCoord(iy, r, DISP_H - 1 - r), r);
            safeDrawTriangle(u8g2, ix - p.size, iy, ix + p.size, iy, ix, iy - p.size * 2);
        } else if (p.kind == ParticleKind::Zzz) {
            int16_t zSz = p.size + static_cast<int16_t>((age * 3U) / p.lifeMs);
            drawBoldZ(u8g2, ix, iy, max<int16_t>(2, zSz));
        }
    }
}

} // namespace

void lunoxInit() {
    uint32_t now = millis();
    sExpr = EyeExpr::Neutral;
    sEnvExpr = EyeExpr::Neutral;
    sManualMode = false;
    sManualIdx = 0;
    sReaction = ReactionSeq::None;
    sReactionStartMs = now;
    sLdrHistInit = false;
    sLdrHistIdx = 0;
    sWasLit = true;
    sInDarkDip = false;
    sLightsOutFired = false;
    sEnvDark = false;
    sEnvDarkSinceMs = 0;
    sDarkDipStartMs = 0;
    sLastFlashMs = 0;
    sLastPeekMs = 0;
    sPrevHum1 = NAN;
    sPrevHum2 = NAN;
    sLastBreathMs = 0;
    sLastDanceHour = -1;
    sExprStartMs = now;
    sNextBlinkMs = now + 2200;
    sNextGazeMs = now + 1400;
    sLastFrameMs = now;
    sLastSpawnMs = now;
    clearParticles();
}

void lunoxNotifyLdr(int ldrRaw, int ldrAvg, uint32_t nowMs) {
    if (!sLdrHistInit) {
        for (uint8_t i = 0; i < 5; ++i) sLdrHist[i] = ldrRaw;
        sLdrHistInit = true;
        sWasLit = (ldrRaw >= 210);
        return;
    }

    int prevRaw1s = sLdrHist[sLdrHistIdx];
    sLdrHist[sLdrHistIdx] = ldrRaw;
    sLdrHistIdx = (uint8_t)((sLdrHistIdx + 1) % 5);

    // Clear LightsOut once room light returns
    if (ldrAvg >= 210) {
        sLightsOutFired = false;
        if (sReaction == ReactionSeq::LightsOut) {
            sReaction = ReactionSeq::None;
            if (!sManualMode) {
                setExprInternal(sEnvExpr, nowMs);
            }
        }
    } else if (sReaction == ReactionSeq::LightsOut && ldrAvg > 180) {
        sReaction = ReactionSeq::None;
        if (!sManualMode) {
            setExprInternal(sEnvExpr, nowMs);
        }
    }

    // Track fast dark dip using raw LDR (no 2s moving-average lag)
    if (!sInDarkDip && sWasLit && ldrRaw < 150) {
        sInDarkDip = true;
        sDarkDipStartMs = nowMs;
    } else if (sInDarkDip) {
        uint32_t darkDur = nowMs - sDarkDipStartMs;
        if (ldrRaw >= 210) {
            sInDarkDip = false;
            if (!sManualMode && darkDur >= 250 && darkDur <= 1600 &&
                (sLastPeekMs == 0 || (nowMs - sLastPeekMs >= 5000))) {
                sLastPeekMs = nowMs;
                startReaction(ReactionSeq::PeekABoo, nowMs);
                sWasLit = true;
                return;
            } else if (!sManualMode && darkDur > 1600 && ldrRaw >= 320 &&
                       (sLastFlashMs == 0 || (nowMs - sLastFlashMs >= 8000))) {
                sLastFlashMs = nowMs;
                startReaction(ReactionSeq::FlashToCool, nowMs);
                sWasLit = true;
                return;
            }
        } else if (!sManualMode && !sLightsOutFired &&
                   darkDur >= 1500 && sReaction == ReactionSeq::None && ldrAvg < 145) {
            // Fire LightsOut at most once per dark episode
            sLightsOutFired = true;
            startReaction(ReactionSeq::LightsOut, nowMs);
        }
    }

    // Sudden bright flash jump using raw LDR (+220 ADC in ~1s to >= 350)
    if (!sManualMode && (ldrRaw - prevRaw1s >= 220) && ldrRaw >= 350 &&
        sReaction != ReactionSeq::PeekABoo &&
        (sLastFlashMs == 0 || (nowMs - sLastFlashMs >= 8000))) {
        sLastFlashMs = nowMs;
        sInDarkDip = false;
        startReaction(ReactionSeq::FlashToCool, nowMs);
    }

    if (ldrRaw >= 210) {
        sWasLit = true;
    } else if (ldrRaw < 145 && !sInDarkDip) {
        sWasLit = false;
    }
}

void lunoxNotifyDht(float tempC, float hum, uint32_t nowMs) {
    (void)tempC;
    if (isnan(hum)) return;
    float baseHum = sPrevHum1;
    if (!isnan(sPrevHum2) && (isnan(baseHum) || sPrevHum2 < baseHum)) {
        baseHum = sPrevHum2;
    }
    if (!sManualMode && !isnan(baseHum) && (hum - baseHum >= 5.0f) &&
        (sLastBreathMs == 0 || (nowMs - sLastBreathMs >= 15000))) {
        sLastBreathMs = nowMs;
        if (sReaction == ReactionSeq::None) {
            startReaction(ReactionSeq::BreathLove, nowMs);
        }
    }
    sPrevHum2 = sPrevHum1;
    sPrevHum1 = hum;
}

void lunoxNotifyNightWake(uint32_t nowMs) {
    startReaction(ReactionSeq::NightWake, nowMs);
}

bool lunoxIsReactionActive() {
    return (sReaction != ReactionSeq::None);
}

void lunoxUpdateEnv(float roomTempC, float roomHum, int outWmoCode, int ldrAvg, int nightWakeTh,
                    int hour24, int minute, int second) {
    (void)roomHum;
    uint32_t now = millis();

    // Hourly silent dance at XX:00:00..03 (never overrides manual eye mode)
    if (hour24 >= 0 && minute == 0 && second <= 3 && hour24 != sLastDanceHour) {
        sLastDanceHour = hour24;
        if (!sManualMode && sReaction == ReactionSeq::None && ldrAvg >= nightWakeTh) {
            startReaction(ReactionSeq::HourlyDance, now);
        }
    }

    updateReactionSequence(now);

    if (ldrAvg < nightWakeTh) {
        if (!sEnvDark) {
            sEnvDark = true;
            sEnvDarkSinceMs = now;
        }
        sEnvExpr = (now - sEnvDarkSinceMs >= 18000UL) ? EyeExpr::Sleeping : EyeExpr::Sleepy;
    } else {
        sEnvDark = false;
        if (hour24 >= 23 || (hour24 >= 0 && hour24 < 5)) {
            sEnvExpr = EyeExpr::Sleepy;
        } else if (!isnan(roomTempC) && roomTempC >= 35.0f) {
            sEnvExpr = EyeExpr::Angry;
        } else if ((outWmoCode >= 51 && outWmoCode <= 67) ||
                   (outWmoCode >= 80 && outWmoCode <= 82) ||
                   outWmoCode >= 95) {
            sEnvExpr = EyeExpr::Sad;
        } else if (hour24 >= 6 && hour24 <= 8) {
            sEnvExpr = EyeExpr::Happy;
        } else {
            sEnvExpr = EyeExpr::Neutral;
        }
    }

    if (sReaction == ReactionSeq::None && !sManualMode) {
        setExprInternal(sEnvExpr, now);
    }
}

const char* lunoxCycleManual() {
    static const EyeExpr ORDER[] = {
        EyeExpr::Happy,
        EyeExpr::Love,
        EyeExpr::Enjoying,
        EyeExpr::Winking,
        EyeExpr::Curious,
        EyeExpr::Surprised,
        EyeExpr::Dance,
        EyeExpr::Cool,
        EyeExpr::Angry,
        EyeExpr::Sad,
        EyeExpr::Sleepy,
        EyeExpr::Sleeping
    };
    static const char* LABELS[] = {
        "MAT: HAPPY",
        "MAT: LOVE",
        "MAT: ENJOY",
        "MAT: WINK",
        "MAT: CURIOUS",
        "MAT: WOW",
        "MAT: DANCE",
        "MAT: COOL",
        "MAT: ANGRY",
        "MAT: SAD",
        "MAT: SLEEPY",
        "MAT: ZZZ"
    };
    constexpr uint8_t COUNT = sizeof(ORDER) / sizeof(ORDER[0]);

    uint32_t now = millis();
    sReaction = ReactionSeq::None;
    if (!sManualMode) {
        sManualMode = true;
        sManualIdx = 0;
        setExprInternal(ORDER[0], now);
        return LABELS[0];
    }

    sManualIdx++;
    if (sManualIdx >= COUNT) {
        sManualMode = false;
        sManualIdx = 0;
        setExprInternal(sEnvExpr, now);
        return "MAT: AUTO";
    }

    setExprInternal(ORDER[sManualIdx], now);
    return LABELS[sManualIdx];
}

void lunoxRender(U8G2& u8g2, uint32_t nowMs, int ox, int oy) {
    float dtMs = static_cast<float>(min<uint32_t>(60, nowMs - sLastFrameMs));
    sLastFrameMs = nowMs;

    uint32_t exprElapsed = nowMs - sExprStartMs;
    const bool inDoubleBlinkWindow =
        (sExpr == EyeExpr::Surprised) &&
        ((exprElapsed >= 1050 && exprElapsed < 1120) ||
         (exprElapsed >= 1240 && exprElapsed < 1310));
    if (inDoubleBlinkWindow) {
        sBlinking = true;
    } else if (sExpr == EyeExpr::Neutral || sExpr == EyeExpr::Curious || sExpr == EyeExpr::Sleepy) {
        if (sReaction == ReactionSeq::LightsOut && sExpr == EyeExpr::Curious) {
            sBlinking = false;
        } else if (!sBlinking && static_cast<int32_t>(nowMs - sNextBlinkMs) >= 0) {
            sBlinking = true;
            sBlinkStartMs = nowMs;
        } else if (sBlinking && (nowMs - sBlinkStartMs >= 110)) {
            sBlinking = false;
            sNextBlinkMs = nowMs + 2200 + static_cast<uint32_t>(random(0, 2800));
        }
    } else {
        sBlinking = false;
    }

    if (sTransDipActive && exprElapsed >= 130) {
        sTransDipActive = false;
    }

    // Active left-right scanning during LightsOut Curious ("who turned off the lights?")
    if (sReaction == ReactionSeq::LightsOut && sExpr == EyeExpr::Curious) {
        uint32_t phase = (nowMs - sReactionStartMs) / 650;
        sTargetGazeX = ((phase % 2) == 0) ? -7.0f : 7.0f;
        sTargetGazeY = 0.0f;
    } else if (sExpr == EyeExpr::Neutral || sExpr == EyeExpr::Sleepy) {
        if (static_cast<int32_t>(nowMs - sNextGazeMs) >= 0) {
            static const int8_t gxChoices[6] = {-6, -3, 0, 0, 3, 6};
            static const int8_t gyChoices[4] = {-2, 0, 0, 2};
            sTargetGazeX = static_cast<float>(gxChoices[random(0, 6)]);
            sTargetGazeY = static_cast<float>(gyChoices[random(0, 4)]);
            sNextGazeMs = nowMs + 1400 + static_cast<uint32_t>(random(0, 2000));
        }
    } else if (sExpr == EyeExpr::Curious) {
        sTargetGazeX = 4.0f;
        sTargetGazeY = -1.5f;
    } else {
        sTargetGazeX = 0.0f;
        sTargetGazeY = 0.0f;
    }
    sGazeX += (sTargetGazeX - sGazeX) * 0.28f;
    sGazeY += (sTargetGazeY - sGazeY) * 0.22f;

    EyeTarget tgtL, tgtR;
    getTargets(sExpr, tgtL, tgtR);
    float alpha = (sExpr == EyeExpr::Surprised) ? 0.38f : 0.26f;
    lerpEye(sEyeL, tgtL, alpha);
    lerpEye(sEyeR, tgtR, alpha);

    int16_t gx = static_cast<int16_t>(roundf(sGazeX)) + static_cast<int16_t>(ox);
    int16_t gy = static_cast<int16_t>(roundf(sGazeY)) +
                 static_cast<int16_t>(roundf(waveSin(nowMs, 0.0045) * 1.2f)) +
                 static_cast<int16_t>(oy);
    if (sExpr == EyeExpr::Angry) {
        gx += static_cast<int16_t>(roundf(waveSin(nowMs, 0.065) * 1.2f));
    } else if (sExpr == EyeExpr::Dance && sReaction != ReactionSeq::FlashToCool) {
        gy -= static_cast<int16_t>(roundf(fabsf(waveSin(nowMs, 0.014)) * 2.5f));
    }

    int16_t lx = FACE_CX - EYE_SPACING + gx;
    int16_t rx = FACE_CX + EYE_SPACING + gx;
    int16_t cy = EYE_Y + gy;

    drawPlumpEye(u8g2, lx, cy, sEyeL, false, nowMs);
    drawPlumpEye(u8g2, rx, cy, sEyeR, true, nowMs);
    if (sExpr == EyeExpr::Cool && !sBlinking) {
        drawCoolGlassesDecor(u8g2, lx, rx, cy + static_cast<int16_t>(roundf(sEyeL.offY)),
                             static_cast<int16_t>(roundf(sEyeL.w)),
                             static_cast<int16_t>(roundf(sEyeL.h)), nowMs);
    }
    // Ve icon phu sau mat de cutLid khong cat mat ky hieu
    drawStaticDecor(u8g2, lx, rx, cy, nowMs);

    spawnEffectsForExpr(nowMs);
    updateAndDrawParticles(u8g2, nowMs, dtMs);
    u8g2.setDrawColor(1);
}

#endif // HW_TEST_MODE
