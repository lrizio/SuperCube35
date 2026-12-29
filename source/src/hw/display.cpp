#include "display.h"

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>

// Waveshare ESP32-S3-Touch-LCD-3.5: ST7796 320x480 IPS SPI TFT (shown landscape 480x320), FT6336 capacitive touch on I2C 8/7 (0x38).
// Backlight GPIO6. LCD reset is TCA9554 (I2C 0x20) EXIO1, not a GPIO. Pins from Waveshare's Arduino demos (08_gfx_helloworld).
#include <Wire.h>
#ifndef TOUCH_Y_OFFSET
#define TOUCH_Y_OFFSET 0   // pixels the registered touch sits below the finger (7 on the Freenove board)
#endif
#include <esp_task_wdt.h>
#define T_SDA 8
#define T_SCL 7
#define TCA_ADDR 0x20      // TCA9554 I/O expander: EXIO1 = LCD (and touch) reset
#define FT_ADDR 0x38
#define TFT_BL_PIN 6
#ifndef TFT_ROT
#define TFT_ROT 1
#endif
#ifndef TOUCH_FLIP_X
#define TOUCH_FLIP_X 0
#endif
#ifndef TOUCH_FLIP_Y
#define TOUCH_FLIP_Y 1
#endif
#include "logtee.h"            // LAST include: from here on Serial is the logging tee (browser log viewer)

namespace {
int rawX = 0, rawY = 0, rawZ = 0;
TFT_eSPI tft = TFT_eSPI();
SemaphoreHandle_t lvMux;
bool touchOk = false;
volatile uint32_t injectUntil = 0;
volatile int16_t injX = 0, injY = 0;
lv_display_t* lvDisp = nullptr;

// FT6336U: portrait coordinates (x 0..319, y 0..479). Landscape (TFT rotation 1): screen x = native y, screen y = native x.
bool ftRead(int& tx, int& ty) {
    Wire.beginTransmission(FT_ADDR); Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(FT_ADDR, 5) != 5) return false;
    const uint8_t n = Wire.read() & 0x0F; const uint8_t xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
    if (n == 0 || n > 2) return false;
#ifdef TOUCH_CAL_PROBE
    { static int mnx = 9999, mxx = -1, mny = 9999, mxy = -1; static uint32_t ll = 0;   // TEMP diagnostic: raw extent seen so far
      const int rx = ((xh & 0x0F) << 8) | xl, ry = ((yh & 0x0F) << 8) | yl;
      if (rx < mnx) mnx = rx; if (rx > mxx) mxx = rx; if (ry < mny) mny = ry; if (ry > mxy) mxy = ry;
      if (millis() - ll > 250) { ll = millis(); Serial.printf("[touch] now x=%d y=%d | extent x %d..%d y %d..%d\n", rx, ry, mnx, mxx, mny, mxy); } }
#endif
    rawX = ((xh & 0x0F) << 8) | xl; rawY = ((yh & 0x0F) << 8) | yl;
#if TOUCH_FLIP_X
    tx = LCD_W - 1 - rawY;
#else
    tx = rawY;
#endif
#if TOUCH_FLIP_Y
    ty = LCD_H - 1 - rawX;
#else
    ty = rawX;
#endif
    // Measured with the calibration probe (2026-12-22, five crosses): taps registered 6 px low on average (y +6 +7 +13 -3 +10, x within 3 px).
    ty -= TOUCH_Y_OFFSET;
    tx = constrain(tx, 0, LCD_W - 1); ty = constrain(ty, 0, LCD_H - 1);
    return true;
}

void touchRead(lv_indev_t*, lv_indev_data_t* d) {
    static bool down = false;
    static int16_t lx = 0, ly = 0;
    if ((int32_t)(injectUntil - millis()) > 0) {            // injected test tap (serial 'T x y')
        lx = injX; ly = injY; down = true;
        d->state = LV_INDEV_STATE_PRESSED; d->point.x = lx; d->point.y = ly;
        return;
    }
    if (down && injectUntil) {                              // the injected tap just ended: release it where it was pressed
        down = false; injectUntil = 0;
        d->state = LV_INDEV_STATE_RELEASED; d->point.x = lx; d->point.y = ly;
        return;
    }
    int x, y;
    const bool was = down;
    bool hit = ftRead(x, y);
    if (hit && was && (abs(x - lx) > 100 || abs(y - ly) > 100)) {
        hit = false;                                        // a single wild jump while held is a glitch: release is decided next cycle
        x = lx; y = ly;
        d->state = LV_INDEV_STATE_PRESSED; d->point.x = lx; d->point.y = ly;
        return;
    }
    if (hit) { down = true; lx = x; ly = y; if (!was) Serial.printf("[touch] raw x=%d y=%d z=%d -> screen %d,%d\n", rawX, rawY, rawZ, x, y); } else down = false;
    d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    d->point.x = lx; d->point.y = ly;
}

void flushCb(lv_display_t* disp, const lv_area_t* a, uint8_t* px) {
    const uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
    tft.startWrite();
    tft.setAddrWindow(a->x1, a->y1, w, h);
    tft.pushPixels((uint16_t*)px, w * h);                   // lv_conf: LV_COLOR_16_SWAP is not used, TFT_eSPI swaps bytes below
    tft.endWrite();
    lv_display_flush_ready(disp);
}

void lvTask(void*) {
    for (;;) {
        xSemaphoreTakeRecursive(lvMux, portMAX_DELAY);
        uint32_t wait = lv_timer_handler();
        xSemaphoreGiveRecursive(lvMux);
        if (wait > 20) wait = 20;
        if (wait < 3) wait = 3;
        vTaskDelay(pdMS_TO_TICKS(wait));
    }
}
}  // namespace

void displayLock() { xSemaphoreTakeRecursive(lvMux, portMAX_DELAY); }
void displayUnlock() { xSemaphoreGiveRecursive(lvMux); }
static bool blPwm = false;
static void blSet(uint32_t duty) {                  // 255 = plain digital HIGH (full brightness), else PWM
    if (duty >= 255) { if (blPwm) { ledcDetach(TFT_BL_PIN); blPwm = false; } pinMode(TFT_BL_PIN, OUTPUT); digitalWrite(TFT_BL_PIN, HIGH); return; }
    if (!blPwm) { ledcAttach(TFT_BL_PIN, 5000, 8); blPwm = true; }
    ledcWrite(TFT_BL_PIN, duty);
}
void displayBacklight(bool on) { if (TFT_BL_PIN >= 0) blSet(on ? 255 : 0); }
void displayBrightness(int pct) {
    if (TFT_BL_PIN < 0) return;
    if (pct < 1) pct = 1; if (pct > 100) pct = 100;
    const float f = pct / 100.0f;
    uint32_t d = (uint32_t)(255.0f * f * f + 0.5f); if (d < 2) d = 2;
    Serial.printf("[screen] backlight %d%% duty %u\n", pct, (unsigned)d);
    blSet(d);
}
uint32_t displayInactiveMs() { displayLock(); const uint32_t t = lv_display_get_inactive_time(nullptr); displayUnlock(); return t; }
bool displayTouchOk() { return touchOk; }
int displayBatteryRawMv() { return 0; }
void displayI2cScan() {
    displayLock();
    char line[160]; int n = snprintf(line, sizeof line, "[i2c] answering on SDA8/SCL7:");
    int found = 0;
    for (uint8_t a = 1; a < 127; a++) { Wire.beginTransmission(a); if (Wire.endTransmission() == 0) { n += snprintf(line + n, sizeof line - n, " 0x%02X", a); found++; } }
    displayUnlock();
    if (!found) snprintf(line + n, sizeof line - n, " nothing");
    Serial.println(line);
}
static bool inaRead16(uint8_t reg, uint16_t& v) {
    Wire.beginTransmission(0x40); Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)0x40, (uint8_t)2) < 2) return false;
    v = (uint16_t)(Wire.read() << 8); v |= (uint8_t)Wire.read();
    return true;
}
bool displayPowerMeter(int& mv, float& ma) {
    static const uint16_t CFG = 0x1FFF;       // 16 V range, +-320 mV shunt, 128-sample averaging on both, continuous
    static bool ready = false, seen = false;
    bool ok = false;
    static bool present = false; static uint32_t lastProbe = 0;
    if (!present) {                           // no INA219 is fitted as standard on this board: probe quietly every 30 s instead of logging I2C errors
        if (lastProbe && millis() - lastProbe < 30000) return false;
        lastProbe = millis();
        displayLock(); Wire.beginTransmission(0x40); present = (Wire.endTransmission() == 0); displayUnlock();
        if (!present) return false;
    }
    displayLock();                            // the touch controller shares this bus
    uint16_t c = 0, shunt = 0, bus = 0;
    if (!ready || !inaRead16(0x00, c) || c != CFG) {         // first time, or it lost power: set it up, read it next time
        Wire.beginTransmission(0x40); Wire.write(0x00); Wire.write(CFG >> 8); Wire.write(CFG & 0xFF);
        const int wr = Wire.endTransmission(true);
        const bool rd = inaRead16(0x00, c);
        ready = wr == 0 && rd && c == CFG;
        static uint32_t lastDiag = 0;
        if (!ready && millis() - lastDiag > 10000) {          // say why: write result, read-back, and the TI id register (0x5449 = an INA226 style chip)
            lastDiag = millis(); uint16_t id = 0, sh = 0, bu = 0; const bool okId = inaRead16(0xFE, id); inaRead16(0x01, sh); inaRead16(0x02, bu);
            Serial.printf("[power] INA at 0x40 not accepted: write=%d read=%d config=0x%04X id=%s0x%04X reg1=0x%04X reg2=0x%04X\n", wr, rd, c, okId ? "" : "(none) ", id, sh, bu);
        }
        if (ready && !seen) { seen = true; Serial.println("[power] INA219 found at 0x40"); }
    } else if (inaRead16(0x01, shunt) && inaRead16(0x02, bus)) {
        mv = (bus >> 3) * 4;
        ma = (int16_t)shunt * 0.1f;                          // 10 uV per step across 0.1 ohm
        ok = true;
    }
    displayUnlock();
    return ok;
}
void displayInjectTap(int x, int y, int ms) { injX = x; injY = y; injectUntil = millis() + (uint32_t)(ms < 50 ? 50 : ms > 5000 ? 5000 : ms); }

void displayInit() {
    lvMux = xSemaphoreCreateRecursiveMutex();
    if (TFT_BL_PIN >= 0) displayBacklight(true);

    Wire.begin(T_SDA, T_SCL, 400000);                      // shared bus: TCA9554, FT6336, AXP2101, RTC, IMU
    {   // LCD reset through TCA9554 EXIO1: output register 0x01, config register 0x03 (1 = input)
        auto tcaW = [](uint8_t reg, uint8_t v) { Wire.beginTransmission(TCA_ADDR); Wire.write(reg); Wire.write(v); return Wire.endTransmission(); };
        auto tcaR = [](uint8_t reg, uint8_t& v) { Wire.beginTransmission(TCA_ADDR); Wire.write(reg);
            if (Wire.endTransmission(false) != 0 || Wire.requestFrom((uint8_t)TCA_ADDR, (uint8_t)1) != 1) return false; v = Wire.read(); return true; };
        uint8_t out = 0xFF, cfg = 0xFF;
        const bool ok = tcaR(0x01, out) && tcaR(0x03, cfg);
        tcaW(0x01, out | 0x02); tcaW(0x03, cfg & ~0x02); delay(10);
        tcaW(0x01, out & ~0x02); delay(20);
        tcaW(0x01, out | 0x02); delay(120);
        Serial.printf("[lcd] TCA9554 reset %s\n", ok ? "done" : "FAILED (expander not answering)");
    }
    tft.init();
    tft.setRotation(TFT_ROT);                              // landscape 480x320
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);
    Wire.beginTransmission(FT_ADDR); touchOk = (Wire.endTransmission() == 0);
    Serial.printf("[touch] FT6336 %s\n", touchOk ? "found" : "NOT found");

#ifdef TOUCH_CAL_PROBE
    // TEMP touch calibration probe: tap each cross (centre) in turn; logs where the tap registered.
    {
        const int cx[5] = {40, 440, 440, 40, 240}, cy[5] = {40, 40, 280, 280, 160};
        tft.fillScreen(TFT_BLACK);
        for (int i = 0; i < 5; i++) {
            tft.fillScreen(TFT_BLACK);
            tft.drawFastHLine(cx[i] - 20, cy[i], 41, TFT_WHITE); tft.drawFastVLine(cx[i], cy[i] - 20, 41, TFT_WHITE); tft.drawCircle(cx[i], cy[i], 10, TFT_GREEN);
            Serial.printf("[cal] tap cross %d at (%d,%d)\n", i, cx[i], cy[i]);
            int tx, ty; uint32_t t0 = millis();
            while (millis() - t0 < 20000) { esp_task_wdt_reset(); if (ftRead(tx, ty)) { delay(60); ftRead(tx, ty); Serial.printf("[cal] cross %d at (%d,%d): registered raw x=%d y=%d -> (%d,%d)\n", i, cx[i], cy[i], rawX, rawY, tx, ty); break; } delay(10); }
            while (ftRead(tx, ty)) { esp_task_wdt_reset(); delay(20); }
            delay(400);
        }
    }
#endif
    lv_init();
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lvDisp = lv_display_create(LCD_W, LCD_H);
    lv_display_set_flush_cb(lvDisp, flushCb);
    const size_t bytes = (size_t)LCD_W * 32 * 2;
    void* b1 = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    void* b2 = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    lv_display_set_buffers(lvDisp, b1, b2, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, touchRead);

    xTaskCreatePinnedToCore(lvTask, "lvgl", 12288, nullptr, 2, nullptr, 1);
}

// The SPI TFT has no frame buffer to copy, so render the active screen again into PSRAM with lv_snapshot.
uint16_t* displayGrabFrame() {
    displayLock();
    lv_draw_buf_t* buf = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    uint16_t* copy = nullptr;
    if (buf) {
        const size_t n = (size_t)LCD_W * LCD_H;
        copy = (uint16_t*)ps_malloc(n * 2);
        if (copy) {
            const uint8_t* src = (const uint8_t*)buf->data;
            for (int y = 0; y < LCD_H; y++) memcpy(copy + (size_t)y * LCD_W, src + (size_t)y * buf->header.stride, LCD_W * 2);
        }
        lv_draw_buf_destroy(buf);
    }
    displayUnlock();
    return copy;
}
