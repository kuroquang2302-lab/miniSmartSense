#ifndef LUNOX_EYES_H
#define LUNOX_EYES_H

#ifndef HW_TEST_MODE

#include <Arduino.h>
#include <U8g2lib.h>

void lunoxInit();
void lunoxUpdateEnv(float roomTempC, float roomHum, int outWmoCode, int ldrAvg, int nightWakeTh,
                    int hour24, int minute, int second);
void lunoxNotifyLdr(int ldrRaw, int ldrAvg, uint32_t nowMs);
void lunoxNotifyDht(float tempC, float hum, uint32_t nowMs);
void lunoxNotifyNightWake(uint32_t nowMs);
const char* lunoxCycleManual();
bool lunoxIsReactionActive();
void lunoxRender(U8G2& u8g2, uint32_t nowMs, int ox, int oy);

#endif // HW_TEST_MODE
#endif // LUNOX_EYES_H
