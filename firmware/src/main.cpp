#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include <time.h>
#include <U8g2lib.h>
#include <DHT.h>

#ifndef HW_TEST_MODE
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <EEPROM.h>
#include <stdlib.h>
#include <string.h>
#include "lunox_eyes.h"
#endif

// Cau hinh Wi-Fi, mui gio va Open-Meteo (TP.HCM)
#ifndef HW_TEST_MODE
#include "secrets.h"
static const char* TZ_INFO   = "ICT-7";
static const char* NTP_1     = "pool.ntp.org";
static const char* NTP_2     = "time.nist.gov";

static const char* WEATHER_URL =
    "http://api.open-meteo.com/v1/forecast?"
    "latitude=10.8231&longitude=106.6297"
    "&current=temperature_2m,relative_humidity_2m,weather_code"
    "&daily=precipitation_probability_max&forecast_days=1"
    "&timezone=Asia%2FHo_Chi_Minh";
#endif

// So do chan Wemos D1 Mini
#define OLED_SCL    D1
#define OLED_SDA    D2
#define OLED_I2C_HZ 400000UL

#define DHT_PIN  D5
#define DHT_TYPE DHT11

#define LDR_PIN  A0 // 3V3 -> LDR -> A0 -> 10K -> GND
#define BTN_K1   D6 // Ngan: chuyen man hinh | Giu 2s: ghim man hien tai
#define BTN_K2   D7 // Doi do sang
#define BTN_K3   D3 // Ngan: doi mat hoac C/F | Giu 2s: 24h/12h (khong giu khi cam dien)
#define BTN_K4   D4 // Ngan: tat/mo OLED | Giu 2s: dong bo NTP va thoi tiet

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
DHT dht(DHT_PIN, DHT_TYPE);

// Icon 8x8 luu Flash
static const uint8_t ICON_THERMO_8X8[] U8X8_PROGMEM = {
    0x18, 0x24, 0x24, 0x24, 0x3C, 0x7E, 0x7E, 0x3C
};

static const uint8_t ICON_DROP_8X8[] U8X8_PROGMEM = {
    0x18, 0x18, 0x3C, 0x3C, 0x7E, 0x7E, 0x7E, 0x3C
};

static const uint8_t ICON_WIFI_ON_8X8[] U8X8_PROGMEM = {
    0x00, 0x3C, 0x42, 0x99, 0x24, 0x00, 0x18, 0x18
};

static const uint8_t ICON_WIFI_OFF_8X8[] U8X8_PROGMEM = {
    0x01, 0x3E, 0x44, 0x88, 0x30, 0x20, 0x58, 0x98
};
static const uint8_t LDR_SAMPLES = 10;
static const unsigned long LDR_INTERVAL_MS = 200;
static const unsigned long DEBOUNCE_MS     = 35;

static int ldrBuf[LDR_SAMPLES];
static uint8_t ldrIdx = 0;
static int ldrRaw = 0;
static int ldrAvg = 512;
static unsigned long lastLdrMs = 0;

static float lastTempC = NAN;
static float lastHum   = NAN;
static bool  dhtFirstRead = true;
static unsigned long lastDhtMs = 0;
static unsigned long lastDrawMs = 0;

struct DebouncedBtn {
    uint8_t pin;
    bool lastRaw;
    bool stable;
    unsigned long changedAt;
    unsigned long pressedAt;
    bool longHandled;
};

static DebouncedBtn buttons[4] = {
    {BTN_K1, HIGH, HIGH, 0, 0, false},
    {BTN_K2, HIGH, HIGH, 0, 0, false},
    {BTN_K3, HIGH, HIGH, 0, 0, false},
    {BTN_K4, HIGH, HIGH, 0, 0, false}
};

static void initLdrFilter() {
    long sum = 0;
    for (uint8_t i = 0; i < LDR_SAMPLES; i++) {
        ldrRaw = analogRead(LDR_PIN);
        ldrBuf[i] = ldrRaw;
        sum += ldrRaw;
    }
    ldrAvg = (int)(sum / LDR_SAMPLES);
}

static void updateLdrFilter() {
    ldrRaw = analogRead(LDR_PIN);
    ldrBuf[ldrIdx] = ldrRaw;
    ldrIdx = (uint8_t)((ldrIdx + 1) % LDR_SAMPLES);
    long sum = 0;
    for (uint8_t i = 0; i < LDR_SAMPLES; i++) {
        sum += ldrBuf[i];
    }
    ldrAvg = (int)(sum / LDR_SAMPLES);
}

// Che do test phan cung (env: hw_test)
#ifdef HW_TEST_MODE

static const unsigned long DHT_INTERVAL_MS = 2500;
static const unsigned long LOG_INTERVAL_MS = 1000;

static uint8_t foundI2cAddr = 0;
static uint8_t i2cCount = 0;
static uint32_t dhtOkCount = 0;
static uint32_t dhtErrCount = 0;
static unsigned long lastLogMs = 0;

static void scanI2cBus() {
    foundI2cAddr = 0;
    i2cCount = 0;
    Serial.println(F("\n[HW_TEST] Quet bus I2C (SDA=D2, SCL=D1)..."));
    for (uint8_t addr = 0x01; addr < 0x7F; addr++) {
        Wire.beginTransmission(addr);
        uint8_t err = Wire.endTransmission();
        if (err == 0) {
            i2cCount++;
            if (foundI2cAddr == 0) foundI2cAddr = addr;
            Serial.printf("  -> Tim thay thiet bi I2C tai 0x%02X\n", addr);
        }
    }
    if (i2cCount == 0) {
        Serial.println(F("  -> KHONG tim thay thiet bi I2C nao!"));
    }
}

static void handleTestButtons() {
    unsigned long now = millis();
    for (uint8_t i = 0; i < 4; i++) {
        bool raw = digitalRead(buttons[i].pin);
        if (raw != buttons[i].lastRaw) {
            buttons[i].lastRaw = raw;
            buttons[i].changedAt = now;
        }
        if ((now - buttons[i].changedAt) > DEBOUNCE_MS && raw != buttons[i].stable) {
            buttons[i].stable = raw;
            Serial.printf("[BTN] K%u -> %s\n", (unsigned)(i + 1), (raw == LOW) ? "PRESSED (LOW)" : "RELEASED (HIGH)");
        }
    }
}

static void readTestSensors() {
    unsigned long now = millis();
    if (dhtFirstRead || (now - lastDhtMs >= DHT_INTERVAL_MS)) {
        dhtFirstRead = false;
        lastDhtMs = now;
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (!isnan(t) && !isnan(h)) {
            lastTempC = t;
            lastHum = h;
            dhtOkCount++;
        } else {
            dhtErrCount++;
        }
    }
    if (now - lastLdrMs >= LDR_INTERVAL_MS) {
        lastLdrMs = now;
        updateLdrFilter();
    }
}

static void drawTestUI() {
    char buf[40];
    u8g2.clearBuffer();

    // Khung vien 128x64 de kiem tra SSD1315 co bi lech cot 2px hay khong
    u8g2.drawFrame(0, 0, 128, 64);

    u8g2.setFont(u8g2_font_5x7_tf);
    if (foundI2cAddr != 0) {
        snprintf(buf, sizeof(buf), "HW TEST  I2C:0x%02X (%u)", foundI2cAddr, (unsigned)i2cCount);
    } else {
        snprintf(buf, sizeof(buf), "HW TEST  I2C:NONE");
    }
    u8g2.drawStr(4, 10, buf);
    u8g2.drawHLine(1, 13, 126);

    for (uint8_t i = 0; i < 4; i++) {
        int bx = 5 + i * 30;
        bool pressed = (buttons[i].stable == LOW);
        snprintf(buf, sizeof(buf), "K%u", (unsigned)(i + 1));
        if (pressed) {
            u8g2.drawBox(bx, 17, 26, 12);
            u8g2.setDrawColor(0);
            u8g2.drawStr(bx + 8, 26, buf);
            u8g2.setDrawColor(1);
        } else {
            u8g2.drawFrame(bx, 17, 26, 12);
            u8g2.drawStr(bx + 8, 26, buf);
        }
    }

    if (!isnan(lastTempC) && !isnan(lastHum)) {
        snprintf(buf, sizeof(buf), "DHT:%.0fC %.0f%% OK:%lu E:%lu",
                 lastTempC, lastHum, (unsigned long)dhtOkCount, (unsigned long)dhtErrCount);
    } else {
        snprintf(buf, sizeof(buf), "DHT:NAN  OK:%lu E:%lu",
                 (unsigned long)dhtOkCount, (unsigned long)dhtErrCount);
    }
    u8g2.drawStr(4, 40, buf);

    snprintf(buf, sizeof(buf), "LDR:%4d AVG:%4d", ldrRaw, ldrAvg);
    u8g2.drawStr(4, 51, buf);

    int barW = map(constrain(ldrAvg, 0, 1024), 0, 1024, 0, 118);
    u8g2.drawFrame(4, 54, 120, 7);
    if (barW > 0) {
        u8g2.drawBox(5, 55, barW, 5);
    }

    u8g2.sendBuffer();
}

void setup() {
    Serial.begin(115200);
    Wire.begin(OLED_SDA, OLED_SCL);

    for (uint8_t i = 0; i < 4; i++) {
        pinMode(buttons[i].pin, INPUT_PULLUP);
    }

    initLdrFilter();
    scanI2cBus();

    u8g2.begin();
    u8g2.setContrast(255);
    dht.begin();

    Serial.println(F("[HW_TEST] San sang! Bam K1..K4, che/chieu sang LDR, theo doi DHT11."));
}

void loop() {
    handleTestButtons();
    readTestSensors();

    unsigned long now = millis();
    if (now - lastLogMs >= LOG_INTERVAL_MS) {
        lastLogMs = now;
        Serial.printf("I2C:0x%02X | K:%d%d%d%d | T:%.1f H:%.1f (ok=%lu err=%lu) | LDR raw=%d avg=%d\n",
                      foundI2cAddr,
                      (buttons[0].stable == LOW),
                      (buttons[1].stable == LOW),
                      (buttons[2].stable == LOW),
                      (buttons[3].stable == LOW),
                      isnan(lastTempC) ? -1.0f : lastTempC,
                      isnan(lastHum) ? -1.0f : lastHum,
                      (unsigned long)dhtOkCount,
                      (unsigned long)dhtErrCount,
                      ldrRaw,
                      ldrAvg);
    }

    if (now - lastDrawMs >= 150) {
        lastDrawMs = now;
        drawTestUI();
    }
}

#else
// Firmware chinh (env: d1_mini)

static const unsigned long DHT_INTERVAL_MS     = 3000;
static const unsigned long LONG_PRESS_MS       = 2000;
static const unsigned long TOAST_DURATION_MS   = 1600;
static const unsigned long WEATHER_INTERVAL_MS = 900000UL;
static const unsigned long WEATHER_RETRY_MS    = 60000UL;
static const unsigned long PIXEL_SHIFT_MS      = 60000UL;
static const unsigned long NIGHT_DELAY_MS      = 45000UL;
static const unsigned long NIGHT_PEEK_MS       = 15000UL;
static const unsigned long AUTO_RETURN_MS      = 18000UL;

static const int NIGHT_DARK_TH = 130;
static const int NIGHT_WAKE_TH = 180;

static uint8_t screenMode      = 0;     // 0: mat (home), 1: dong ho, 2: thoi tiet, 3: system
static bool    autoBright      = true;
static uint8_t manualBright    = 1;
static uint8_t autoLevel       = 1;
static int16_t lastContrast    = -1;
static uint8_t currentContrast = 70;
static bool    useFahrenheit   = false;
static bool    use12Hour       = false;
static bool    forceRedraw     = false;
static bool    screenPinned    = false;
static unsigned long lastUiInputMs = 0;
static bool    poppedEyes      = false;
static uint8_t savedScreenMode = 1;

static bool          displaySleeping        = false;
static bool          manualSleep            = false;
static unsigned long darkSinceMs            = 0;
static bool          darkActive             = false;
static unsigned long nightPeekUntilMs       = 0;
static unsigned long nightSwitchToClockAtMs = 0;

static const int8_t SHIFT_OFFSETS[9][2] = {
    { 0,  0}, { 1,  0}, { 1,  1},
    { 0,  1}, {-1,  1}, {-1,  0},
    {-1, -1}, { 0, -1}, { 0,  0}
};
static uint8_t       shiftIdx    = 0;
static unsigned long lastShiftMs = 0;

static char          toastMsg[24] = "";
static unsigned long toastUntilMs = 0;

static float         outTempC       = NAN;
static int           outHum         = -1;
static int           outWmoCode     = -1;
static int           outRainPct     = -1;
static bool          weatherValid   = false;
static bool          weatherInitTry = false;
static bool          lastWeatherOk  = false;
static unsigned long lastWeatherMs  = 0;
static unsigned long lastWeatherTry = 0;

struct SavedCfg {
    uint8_t magic;
    uint8_t autoBright;
    uint8_t manualBright;
    uint8_t useFahrenheit;
    uint8_t use12Hour;
    uint8_t checksum;
};

static uint8_t calcCfgChecksum(const SavedCfg& c) {
    return (uint8_t)(c.magic ^ c.autoBright ^ c.manualBright ^ c.useFahrenheit ^ c.use12Hour ^ 0x5A);
}

static void loadSettings() {
    EEPROM.begin(sizeof(SavedCfg));
    SavedCfg c = {};
    EEPROM.get(0, c);
    if (c.magic == 0xA5 && c.checksum == calcCfgChecksum(c)) {
        autoBright    = (c.autoBright != 0);
        manualBright  = (c.manualBright <= 2) ? c.manualBright : 1;
        useFahrenheit = (c.useFahrenheit != 0);
        use12Hour     = (c.use12Hour != 0);
    }
}

static void saveSettings() {
    SavedCfg c;
    c.magic         = 0xA5;
    c.autoBright    = autoBright ? 1 : 0;
    c.manualBright  = manualBright;
    c.useFahrenheit = useFahrenheit ? 1 : 0;
    c.use12Hour     = use12Hour ? 1 : 0;
    c.checksum      = calcCfgChecksum(c);
    EEPROM.put(0, c);
    EEPROM.commit();
}

static void showToast(const char* msg) {
    snprintf(toastMsg, sizeof(toastMsg), "%s", msg);
    toastUntilMs = millis() + TOAST_DURATION_MS;
}

static void setOledContrast(uint8_t contrast) {
    currentContrast = contrast;
    if ((int16_t)contrast == lastContrast) return;
    lastContrast = contrast;
    u8g2.setContrast(contrast);
}

static void setDisplaySleep(bool sleep) {
    if (sleep) {
        nightSwitchToClockAtMs = 0;
    }
    if (displaySleeping == sleep) return;
    displaySleeping = sleep;
    u8g2.setPowerSave(sleep ? 1 : 0);
}

static const char* brightnessLabel() {
    if (autoBright) return "AUTO";
    if (manualBright == 0) return "LOW";
    if (manualBright == 1) return "MID";
    return "HIGH";
}

// Cap nhat do sang & Auto Night Sleep theo nguong phong 200+ ADC
static void updateBrightness() {
    // Ha tran AUTO xuong 195 de giam burn-in khi de mat lam man hinh chinh
    static const uint8_t AUTO_TABLE[4]   = {15, 70, 140, 195};
    static const uint8_t MANUAL_TABLE[3] = {15, 110, 255};
    static const int     UP_TH[3]        = {220, 450, 720};
    static const int     DN_TH[3]        = {180, 410, 680};

    unsigned long now = millis();
    bool peekingNight = false;
    if (nightPeekUntilMs != 0) {
        if ((long)(now - nightPeekUntilMs) < 0) {
            peekingNight = true;
        } else {
            nightPeekUntilMs = 0;
        }
    }

    if (manualSleep) {
        setDisplaySleep(true);
        return;
    }

    if (autoBright) {
        if (ldrAvg < NIGHT_DARK_TH) {
            if (!darkActive) {
                darkActive = true;
                darkSinceMs = now;
            }
            if (!peekingNight && (now - darkSinceMs >= NIGHT_DELAY_MS)) {
                setDisplaySleep(true);
                return;
            }
        } else {
            darkActive = false;
            if (ldrAvg > NIGHT_WAKE_TH) {
                nightPeekUntilMs = 0;
                nightSwitchToClockAtMs = 0;
                peekingNight = false;
                setDisplaySleep(false);
            }
        }

        if (peekingNight) {
            setOledContrast(AUTO_TABLE[0]);
            return;
        }

        while (autoLevel < 3 && ldrAvg > UP_TH[autoLevel]) autoLevel++;
        while (autoLevel > 0 && ldrAvg < DN_TH[autoLevel - 1]) autoLevel--;
        setOledContrast(AUTO_TABLE[autoLevel]);
    } else {
        darkActive = false;
        nightPeekUntilMs = 0;
        setDisplaySleep(false);
        setOledContrast(MANUAL_TABLE[manualBright]);
    }
}

static void syncNtp() {
    configTime(TZ_INFO, NTP_1, NTP_2);
}

// Helper parse so thuc / nguyen sau ten khoa JSON ben trong 1 block cu the
static bool parseJsonFloat(const char* section, const char* key, float* outVal) {
    const char* p = strstr(section, key);
    if (!p) return false;
    p += strlen(key);
    char* endPtr = nullptr;
    float v = strtof(p, &endPtr);
    if (endPtr == p) return false;
    *outVal = v;
    return true;
}

static bool parseJsonInt(const char* section, const char* key, int* outVal) {
    const char* p = strstr(section, key);
    if (!p) return false;
    p += strlen(key);
    char* endPtr = nullptr;
    long v = strtol(p, &endPtr, 10);
    if (endPtr == p) return false;
    *outVal = (int)v;
    return true;
}

static bool fetchWeather(bool force) {
    unsigned long now = millis();
    if (WiFi.status() != WL_CONNECTED) return false;

    if (!force && weatherInitTry) {
        unsigned long waitMs = lastWeatherOk ? WEATHER_INTERVAL_MS : WEATHER_RETRY_MS;
        if (now - lastWeatherTry < waitMs) return false;
    }

    weatherInitTry = true;
    lastWeatherTry = now;

    WiFiClient client;
    client.setTimeout(2500);
    HTTPClient http;
    http.setTimeout(2500);
    http.useHTTP10(true);

    if (!http.begin(client, WEATHER_URL)) {
        Serial.println(F("[WX] http.begin failed"));
        return false;
    }

    int code = http.GET();
    bool ok = false;
    if (code == HTTP_CODE_OK) {
        static char wxBuf[768];
        size_t total = 0;
        WiFiClient* stream = http.getStreamPtr();
        unsigned long deadline = millis() + 2500UL;
        while (total < sizeof(wxBuf) - 1 && (long)(millis() - deadline) < 0) {
            int avail = stream->available();
            if (avail > 0) {
                size_t space = sizeof(wxBuf) - 1 - total;
                size_t want = ((size_t)avail < space) ? (size_t)avail : space;
                int got = stream->readBytes(wxBuf + total, want);
                if (got > 0) total += (size_t)got;
            } else if (!stream->connected()) {
                break;
            } else {
                yield();
            }
        }
        wxBuf[total] = '\0';

        // Tim dung block "current" de tranh trung khoa trong "current_units"
        const char* cur = strstr(wxBuf, "\"current\":{");
        if (cur) {
            float t = NAN;
            int h = -1;
            int wmo = -1;
            bool gotT = parseJsonFloat(cur, "\"temperature_2m\":", &t);
            bool gotH = parseJsonInt(cur, "\"relative_humidity_2m\":", &h);
            bool gotW = parseJsonInt(cur, "\"weather_code\":", &wmo);
            if (gotT && gotW) {
                outTempC = t;
                outWmoCode = wmo;
                if (gotH) outHum = h;
                ok = true;
            }
        }
        const char* daily = strstr(wxBuf, "\"daily\":{");
        if (daily) {
            int rain = -1;
            if (parseJsonInt(daily, "\"precipitation_probability_max\":[", &rain)) {
                outRainPct = constrain(rain, 0, 100);
            }
        }
    }
    http.end();

    lastWeatherOk = ok;
    if (ok) {
        weatherValid = true;
        lastWeatherMs = now;
    }
    Serial.printf("[WX] GET -> code=%d ok=%d\n", code, ok ? 1 : 0);
    return ok;
}

static const char* weatherLabel(int wmo) {
    if (wmo == 0) return "Quang may";
    if (wmo == 1 || wmo == 2) return "Co may";
    if (wmo == 3) return "Nhieu may";
    if (wmo == 45 || wmo == 48) return "Suong mu";
    if ((wmo >= 51 && wmo <= 67) || (wmo >= 80 && wmo <= 82)) return "Co mua";
    if (wmo >= 95) return "Mua dong";
    return "On dinh";
}

static void drawWeatherIcon(int wmo, int cx, int cy) {
    u8g2.setDrawColor(1);
    if (wmo == 0 || wmo == 1) {
        // Sun: center disc + 8 symmetric rays
        u8g2.drawDisc(cx, cy, 4);
        u8g2.drawLine(cx, cy - 8, cx, cy - 6);
        u8g2.drawLine(cx, cy + 6, cx, cy + 8);
        u8g2.drawLine(cx - 8, cy, cx - 6, cy);
        u8g2.drawLine(cx + 6, cy, cx + 8, cy);
        u8g2.drawLine(cx - 6, cy - 6, cx - 4, cy - 4);
        u8g2.drawLine(cx + 4, cy - 4, cx + 6, cy - 6);
        u8g2.drawLine(cx - 6, cy + 6, cx - 4, cy + 4);
        u8g2.drawLine(cx + 4, cy + 4, cx + 6, cy + 6);
        return;
    }

    // Cloud base (used for cloud, rain, and storm)
    int baseY = (wmo >= 51) ? (cy - 1) : (cy + 2);
    u8g2.drawDisc(cx - 5, baseY, 4);
    u8g2.drawDisc(cx + 5, baseY, 3);
    u8g2.drawDisc(cx, baseY - 3, 5);
    u8g2.drawBox(cx - 5, baseY, 11, 4);

    if (wmo >= 95) {
        // Storm lightning bolt
        u8g2.drawLine(cx, baseY + 5, cx - 2, baseY + 8);
        u8g2.drawLine(cx - 2, baseY + 8, cx + 2, baseY + 8);
        u8g2.drawLine(cx + 2, baseY + 8, cx - 1, baseY + 12);
    } else if ((wmo >= 51 && wmo <= 67) || (wmo >= 80 && wmo <= 82)) {
        // 3 diagonal rain drops
        u8g2.drawLine(cx - 4, baseY + 6, cx - 5, baseY + 9);
        u8g2.drawLine(cx,     baseY + 6, cx - 1, baseY + 9);
        u8g2.drawLine(cx + 4, baseY + 6, cx + 3, baseY + 9);
    }
}

// Danh thuc man hinh khi dang ngu va nuot phim dau tien
static bool wakeFromSleepIfNeeded() {
    if (!displaySleeping) return false;

    setDisplaySleep(false);
    if (manualSleep) {
        manualSleep = false;
        darkActive = false;
        darkSinceMs = millis();
        updateBrightness();
    } else {
        // Ngu tu dong ban dem: mat ngai ngu 1.5s roi chuyen sang dong ho doc gio 13.5s
        unsigned long now = millis();
        nightPeekUntilMs = now + NIGHT_PEEK_MS;
        nightSwitchToClockAtMs = now + 1500UL;
        screenMode = 0;
        poppedEyes = false;
        screenPinned = false;
        setOledContrast(15);
        lunoxNotifyNightWake(now);
    }
    lastUiInputMs = millis();
    forceRedraw = true;
    return true;
}

static void handleShortPress(uint8_t idx) {
    lastUiInputMs = millis();
    if (idx == 0) {
        poppedEyes = false;
        screenPinned = false;
        screenMode = (uint8_t)((screenMode + 1) % 4);
        forceRedraw = true;
    } else if (idx == 1) {
        if (autoBright) {
            autoBright = false;
            manualBright = 0;
        } else if (manualBright < 2) {
            manualBright++;
        } else {
            autoBright = true;
        }
        updateBrightness();
        saveSettings();
        char buf[24];
        snprintf(buf, sizeof(buf), "SANG: %s", brightnessLabel());
        showToast(buf);
        forceRedraw = true;
    } else if (idx == 2) {
        if (screenMode == 0) {
            showToast(lunoxCycleManual());
        } else {
            useFahrenheit = !useFahrenheit;
            saveSettings();
            showToast(useFahrenheit ? "DON VI: F" : "DON VI: C");
        }
        forceRedraw = true;
    } else if (idx == 3) {
        manualSleep = true;
        setDisplaySleep(true);
    }
}

static void drawUI(); // forward decl de hien toast "Dong bo..." ngay truoc khi HTTP GET

static void handleLongPress(uint8_t idx) {
    lastUiInputMs = millis();
    if (idx == 0) {
        if (screenMode != 0) {
            screenPinned = !screenPinned;
            showToast(screenPinned ? "GHIM: BAT" : "GHIM: TAT");
            forceRedraw = true;
        }
    } else if (idx == 2) {
        use12Hour = !use12Hour;
        saveSettings();
        showToast(use12Hour ? "GIO: 12H" : "GIO: 24H");
        forceRedraw = true;
    } else if (idx == 3) {
        if (WiFi.status() != WL_CONNECTED) {
            showToast("Chua co WiFi!");
            forceRedraw = true;
            return;
        }
        showToast("Dong bo...");
        drawUI();
        syncNtp();
        bool wxOk = fetchWeather(true);
        showToast(wxOk ? "Da dong bo!" : "NTP OK, WX loi");
        forceRedraw = true;
    }
}

static void handleButtons() {
    unsigned long now = millis();
    for (uint8_t i = 0; i < 4; i++) {
        bool raw = digitalRead(buttons[i].pin);
        if (raw != buttons[i].lastRaw) {
            buttons[i].lastRaw = raw;
            buttons[i].changedAt = now;
        }
        if ((now - buttons[i].changedAt) > DEBOUNCE_MS && raw != buttons[i].stable) {
            buttons[i].stable = raw;
            Serial.printf("[BTN] K%u %s\n", (unsigned)(i + 1), (raw == LOW) ? "DOWN" : "UP");
            if (raw == LOW) {
                buttons[i].pressedAt = now;
                buttons[i].longHandled = false;
                if (wakeFromSleepIfNeeded()) {
                    buttons[i].longHandled = true;
                } else if (i == 1) {
                    // K2 khong co long press: kich ngay khi nhan
                    handleShortPress(i);
                    buttons[i].longHandled = true;
                }
            } else {
                if (!buttons[i].longHandled) {
                    handleShortPress(i);
                }
            }
        }
        if ((i == 0 || i == 2 || i == 3) &&
            buttons[i].stable == LOW &&
            !buttons[i].longHandled &&
            (now - buttons[i].pressedAt >= LONG_PRESS_MS)) {
            buttons[i].longHandled = true;
            handleLongPress(i);
        }
    }
}

static void readSensors() {
    unsigned long now = millis();
    if (dhtFirstRead || (now - lastDhtMs >= DHT_INTERVAL_MS)) {
        dhtFirstRead = false;
        lastDhtMs = now;
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (!isnan(t)) lastTempC = t;
        if (!isnan(h)) lastHum   = h;
        if (!isnan(t) && !isnan(h)) {
            lunoxNotifyDht(t, h, now);
        }
    }
    if (now - lastLdrMs >= LDR_INTERVAL_MS) {
        lastLdrMs = now;
        updateLdrFilter();
        lunoxNotifyLdr(ldrRaw, ldrAvg, now);
        updateBrightness();
    }
    if (now - lastShiftMs >= PIXEL_SHIFT_MS) {
        lastShiftMs = now;
        shiftIdx = (uint8_t)((shiftIdx + 1) % 9);
    }
}

static void drawDegreeUnit(int x, int yTop, const char* unit) {
    u8g2.drawCircle(x + 2, yTop + 2, 1);
    u8g2.drawStr(x + 6, yTop + 10, unit);
}

static bool isToastActive() {
    if (toastMsg[0] == '\0') return false;
    if ((long)(millis() - toastUntilMs) >= 0) {
        toastMsg[0] = '\0';
        return false;
    }
    return true;
}

static void drawScreenClock(const struct tm& ti, bool timeValid, float dispTemp, const char* unit, int ox, int oy) {
    char buf[40];
    bool wifiOk = (WiFi.status() == WL_CONNECTED);

    // Hang tren (nen den thoang, khong mang trang, khong ke ngang co dinh)
    if (isToastActive()) {
        u8g2.setFont(u8g2_font_5x7_tf);
        int tw = u8g2.getStrWidth(toastMsg);
        u8g2.drawStr((128 - tw) / 2 + ox, 9 + oy, toastMsg);
    } else {
        u8g2.setFont(u8g2_font_6x10_tr);
        if (timeValid) {
            snprintf(buf, sizeof(buf), "%02d/%02d", ti.tm_mday, ti.tm_mon + 1);
        } else {
            snprintf(buf, sizeof(buf), "Sync...");
        }
        u8g2.drawStr(3 + ox, 10 + oy, buf);
        if (screenPinned) {
            u8g2.setFont(u8g2_font_5x7_tf);
            u8g2.drawStr(107 + ox, 9 + oy, "P");
        }
        u8g2.drawXBMP(117 + ox, 2 + oy, 8, 8, wifiOk ? ICON_WIFI_ON_8X8 : ICON_WIFI_OFF_8X8);
    }

    // Dung toa do co dinh cho hh, :, mm de so khong nhay ngang moi giay
    bool showColon = !timeValid || ((ti.tm_sec % 2) == 0);
    if (!timeValid) {
        u8g2.setFont(u8g2_font_logisoso28_tn);
        int wPair = u8g2.getStrWidth("00");
        int wCol  = u8g2.getStrWidth(":");
        int totalW = wPair * 2 + wCol;
        int startX = (128 - totalW) / 2 + ox;
        u8g2.drawStr(startX, 43 + oy, "--");
        u8g2.drawStr(startX + wPair, 43 + oy, ":");
        u8g2.drawStr(startX + wPair + wCol, 43 + oy, "--");
    } else if (use12Hour) {
        int h12 = ti.tm_hour % 12;
        if (h12 == 0) h12 = 12;
        const char* ampm = (ti.tm_hour < 12) ? "AM" : "PM";
        char hhBuf[4], mmBuf[4];
        snprintf(hhBuf, sizeof(hhBuf), "%02d", h12);
        snprintf(mmBuf, sizeof(mmBuf), "%02d", ti.tm_min);

        u8g2.setFont(u8g2_font_logisoso24_tn);
        int wPair = u8g2.getStrWidth("00");
        int wCol  = u8g2.getStrWidth(":");
        int wTime = wPair * 2 + wCol;
        u8g2.setFont(u8g2_font_6x10_tr);
        int aw = u8g2.getStrWidth(ampm);
        int startX = (128 - (wTime + 3 + aw)) / 2 + ox;

        u8g2.setFont(u8g2_font_logisoso24_tn);
        u8g2.drawStr(startX, 42 + oy, hhBuf);
        if (showColon) u8g2.drawStr(startX + wPair, 42 + oy, ":");
        u8g2.drawStr(startX + wPair + wCol, 42 + oy, mmBuf);
        u8g2.setFont(u8g2_font_6x10_tr);
        u8g2.drawStr(startX + wTime + 3, 42 + oy, ampm);
    } else {
        char hhBuf[4], mmBuf[4];
        snprintf(hhBuf, sizeof(hhBuf), "%02d", ti.tm_hour);
        snprintf(mmBuf, sizeof(mmBuf), "%02d", ti.tm_min);

        u8g2.setFont(u8g2_font_logisoso28_tn);
        int wPair = u8g2.getStrWidth("00");
        int wCol  = u8g2.getStrWidth(":");
        int totalW = wPair * 2 + wCol;
        int startX = (128 - totalW) / 2 + ox;
        u8g2.drawStr(startX, 43 + oy, hhBuf);
        if (showColon) u8g2.drawStr(startX + wPair, 43 + oy, ":");
        u8g2.drawStr(startX + wPair + wCol, 43 + oy, mmBuf);
    }

    // Hang duoi: Icon nhiet ke + nhiet phong | Icon giot nuoc + do am phong
    u8g2.setFont(u8g2_font_6x12_tr);
    u8g2.drawXBMP(4 + ox, 52 + oy, 8, 8, ICON_THERMO_8X8);
    if (!isnan(lastTempC)) {
        snprintf(buf, sizeof(buf), "%.0f", dispTemp);
    } else {
        snprintf(buf, sizeof(buf), "--");
    }
    u8g2.drawStr(15 + ox, 60 + oy, buf);
    int degX = 15 + ox + u8g2.getStrWidth(buf) + 1;
    drawDegreeUnit(degX, 50 + oy, unit);

    u8g2.drawXBMP(78 + ox, 52 + oy, 8, 8, ICON_DROP_8X8);
    if (!isnan(lastHum)) {
        snprintf(buf, sizeof(buf), "%.0f%%", lastHum);
    } else {
        snprintf(buf, sizeof(buf), "--%%");
    }
    u8g2.drawStr(89 + ox, 60 + oy, buf);
}

static void drawScreenWeather(const char* unit, int ox, int oy) {
    char buf[40];

    if (isToastActive()) {
        u8g2.setFont(u8g2_font_5x7_tf);
        int tw = u8g2.getStrWidth(toastMsg);
        u8g2.drawStr((128 - tw) / 2 + ox, 9 + oy, toastMsg);
    } else {
        u8g2.setFont(u8g2_font_6x10_tr);
        u8g2.drawStr(3 + ox, 10 + oy, "TP.HCM");
        u8g2.setFont(u8g2_font_5x7_tf);
        bool wxStale = weatherValid && (millis() - lastWeatherMs > 3600000UL);
        const char* tag = screenPinned ? "PIN" : (wxStale ? "CU" : "NGOAI TROI");
        u8g2.drawStr(125 - u8g2.getStrWidth(tag) + ox, 9 + oy, tag);
    }

    if (!weatherValid) {
        u8g2.setFont(u8g2_font_6x10_tr);
        const char* msg = (WiFi.status() == WL_CONNECTED) ? "Dang tai..." : "Chua co WiFi";
        u8g2.drawStr((128 - u8g2.getStrWidth(msg)) / 2 + ox, 38 + oy, msg);
        return;
    }

    // Icon thoi tiet vector + nhiet do ngoai troi co lon
    drawWeatherIcon(outWmoCode, 16 + ox, 31 + oy);

    float dispOut = useFahrenheit ? (outTempC * 9.0f / 5.0f + 32.0f) : outTempC;
    snprintf(buf, sizeof(buf), "%.0f", dispOut);
    u8g2.setFont(u8g2_font_logisoso22_tn);
    u8g2.drawStr(34 + ox, 42 + oy, buf);
    int degX = 34 + ox + u8g2.getStrWidth(buf) + 2;
    u8g2.drawCircle(degX + 2, 24 + oy, 2);
    u8g2.setFont(u8g2_font_7x13B_tr);
    u8g2.drawStr(degX + 7, 35 + oy, unit);

    if (outHum >= 0) {
        u8g2.setFont(u8g2_font_5x7_tf);
        snprintf(buf, sizeof(buf), "Am:%d%%", outHum);
        u8g2.drawStr(125 - u8g2.getStrWidth(buf) + ox, 42 + oy, buf);
    }

    // Mo ta thoi tiet + xac suat mua trong ngay
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(4 + ox, 59 + oy, weatherLabel(outWmoCode));
    if (outRainPct >= 0) {
        snprintf(buf, sizeof(buf), "Mua:%d%%", outRainPct);
        u8g2.drawStr(125 - u8g2.getStrWidth(buf) + ox, 59 + oy, buf);
    }
}

static void drawScreenSystem(int ox, int oy) {
    char buf[40];
    bool wifiOk = (WiFi.status() == WL_CONNECTED);

    u8g2.setFont(u8g2_font_5x7_tf);
    if (isToastActive()) {
        int tw = u8g2.getStrWidth(toastMsg);
        u8g2.drawStr((128 - tw) / 2 + ox, 9 + oy, toastMsg);
    } else {
        u8g2.drawStr(3 + ox, 9 + oy, screenPinned ? "SYSTEM [P]" : "SYSTEM INFO");
        u8g2.drawXBMP(117 + ox, 2 + oy, 8, 8, wifiOk ? ICON_WIFI_ON_8X8 : ICON_WIFI_OFF_8X8);
    }

    u8g2.setFont(u8g2_font_6x10_tr);
    if (wifiOk) {
        snprintf(buf, sizeof(buf), "WiFi:OK (%ddBm)", WiFi.RSSI());
    } else {
        snprintf(buf, sizeof(buf), "WiFi:OFFLINE");
    }
    u8g2.drawStr(3 + ox, 21 + oy, buf);

    IPAddress ip = WiFi.localIP();
    snprintf(buf, sizeof(buf), "IP:%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    u8g2.drawStr(3 + ox, 31 + oy, buf);

    snprintf(buf, sizeof(buf), "Sang:%s (%u)", brightnessLabel(), (unsigned)currentContrast);
    u8g2.drawStr(3 + ox, 41 + oy, buf);

    snprintf(buf, sizeof(buf), "LDR:%4d", ldrAvg);
    u8g2.drawStr(3 + ox, 52 + oy, buf);

    u8g2.drawFrame(54 + ox, 45 + oy, 70, 7);
    int barW = map(constrain(ldrAvg, 0, 1024), 0, 1024, 0, 68);
    if (barW > 0) {
        u8g2.drawBox(55 + ox, 46 + oy, barW, 5);
    }

    u8g2.setFont(u8g2_font_5x7_tf);
    snprintf(buf, sizeof(buf), "Ngu dem:<%d | %s", NIGHT_DARK_TH, use12Hour ? "12H" : "24H");
    u8g2.drawStr(3 + ox, 61 + oy, buf);
}

static void drawUI() {
    if (displaySleeping) return;

    time_t now = time(nullptr);
    struct tm ti;
    localtime_r(&now, &ti);
    bool timeValid = (now > 1600000000);

    float dispTemp = useFahrenheit ? (lastTempC * 9.0f / 5.0f + 32.0f) : lastTempC;
    const char* unit = useFahrenheit ? "F" : "C";

    int ox = SHIFT_OFFSETS[shiftIdx][0];
    int oy = SHIFT_OFFSETS[shiftIdx][1];

    u8g2.clearBuffer();
    if (screenMode == 0) {
        lunoxRender(u8g2, millis(), ox, oy);
        if (isToastActive()) {
            u8g2.setDrawColor(1);
            u8g2.setFont(u8g2_font_5x7_tf);
            int tw = u8g2.getStrWidth(toastMsg);
            u8g2.drawStr((128 - tw) / 2 + ox, 8 + oy, toastMsg);
        }
    } else if (screenMode == 1) {
        drawScreenClock(ti, timeValid, dispTemp, unit, ox, oy);
    } else if (screenMode == 2) {
        drawScreenWeather(unit, ox, oy);
    } else {
        drawScreenSystem(ox, oy);
    }
    u8g2.sendBuffer();
}

void setup() {
    Serial.begin(115200);
    delay(50);
    Serial.println(F("\n[BOOT] start"));
    Wire.begin(OLED_SDA, OLED_SCL);

    for (uint8_t i = 0; i < 4; i++) {
        pinMode(buttons[i].pin, INPUT_PULLUP);
    }

    loadSettings();
    initLdrFilter();
    Serial.printf("[BOOT] ldr=%d\n", ldrAvg);
    lunoxInit();

    u8g2.setBusClock(OLED_I2C_HZ);
    u8g2.begin();
    updateBrightness();
    Serial.println(F("[BOOT] u8g2 ok"));

    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(6, 28, "Dang ket noi WiFi...");
    u8g2.drawStr(6, 42, WIFI_SSID);
    u8g2.sendBuffer();

    dht.begin();

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    if (WIFI_PASS[0] == '\0') {
        WiFi.begin(WIFI_SSID);
    } else {
        WiFi.begin(WIFI_SSID, WIFI_PASS);
    }

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 4000) {
        delay(200);
    }
    IPAddress ip = WiFi.localIP();
    Serial.printf("[BOOT] wifi status=%d ip=%u.%u.%u.%u\n",
                  (int)WiFi.status(), ip[0], ip[1], ip[2], ip[3]);
    syncNtp();
    forceRedraw = true;
    lastDrawMs = millis();
    lastUiInputMs = millis();
    Serial.println(F("[BOOT] setup done"));
}

void loop() {
    handleButtons();
    readSensors();

    unsigned long now = millis();
    if (nightSwitchToClockAtMs != 0 && (long)(now - nightSwitchToClockAtMs) >= 0) {
        nightSwitchToClockAtMs = 0;
        if (!displaySleeping && nightPeekUntilMs != 0) {
            screenMode = 1;
            lastUiInputMs = now;
            forceRedraw = true;
        }
    }

    if (!displaySleeping) {
        time_t nowSec = time(nullptr);
        bool timeValid = (nowSec > 1600000000);
        struct tm ti;
        if (timeValid) localtime_r(&nowSec, &ti);

        lunoxUpdateEnv(lastTempC, lastHum,
                       weatherValid ? outWmoCode : -1,
                       ldrAvg, NIGHT_WAKE_TH,
                       timeValid ? ti.tm_hour : -1,
                       timeValid ? ti.tm_min : -1,
                       timeValid ? ti.tm_sec : -1);

        if (lunoxIsReactionActive() && screenMode == 1 && !poppedEyes &&
            !screenPinned && nightPeekUntilMs == 0) {
            savedScreenMode = screenMode;
            screenMode = 0;
            poppedEyes = true;
            forceRedraw = true;
        } else if (poppedEyes && !lunoxIsReactionActive()) {
            screenMode = savedScreenMode;
            poppedEyes = false;
            lastUiInputMs = now;
            forceRedraw = true;
        } else if (screenMode != 0 && !screenPinned && nightPeekUntilMs == 0 && !poppedEyes &&
                   (now - lastUiInputMs >= AUTO_RETURN_MS)) {
            screenMode = 0;
            forceRedraw = true;
        }
    }

    static bool firstLoopDrawn = false;
    if (firstLoopDrawn && !lunoxIsReactionActive()) {
        fetchWeather(false);
    }

    unsigned long drawInterval = (screenMode == 0) ? 50UL : 250UL;
    if (forceRedraw || (now - lastDrawMs >= drawInterval)) {
        forceRedraw = false;
        lastDrawMs = now;
        drawUI();
        firstLoopDrawn = true;
    }

    static unsigned long lastHbMs = 0;
    if (now - lastHbMs >= 5000) {
        lastHbMs = now;
        Serial.printf("[HB] ms=%lu scr=%u pin=%d sleep=%d ldr=%d wifi=%d heap=%u\n",
                      now, (unsigned)screenMode, screenPinned ? 1 : 0,
                      displaySleeping ? 1 : 0, ldrAvg, (int)WiFi.status(),
                      (unsigned)ESP.getFreeHeap());
    }
}

#endif
