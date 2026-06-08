#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include "config.h"
#include "flights.h"
#include "radar.h"

// ── Peripherals ───────────────────────────────────────────────────────────────
TFT_eSPI tft;
SPIClass touchSPI(HSPI);
XPT2046_Touchscreen touch(PIN_TOUCH_CS, PIN_TOUCH_IRQ);
Preferences prefs;

// ── State ─────────────────────────────────────────────────────────────────────
float gLat       = 51.5074f;   // default: London
float gLon       = -0.1278f;
int   gRadiusIdx = 1;          // default: 100km
int   gSelected  = -1;

// Tracks whether the portal was submitted so we know to save new lat/lon.
static volatile bool sParamsSaved = false;

// ── Helpers ───────────────────────────────────────────────────────────────────
static void loadPrefs() {
    prefs.begin("radar", true);
    gLat       = prefs.getFloat("lat",  gLat);
    gLon       = prefs.getFloat("lon",  gLon);
    gRadiusIdx = prefs.getInt("ridx", gRadiusIdx);
    prefs.end();
}

static void savePrefs() {
    prefs.begin("radar", false);
    prefs.putFloat("lat",  gLat);
    prefs.putFloat("lon",  gLon);
    prefs.putInt("ridx", gRadiusIdx);
    prefs.end();
}

static void drawSplash(const char* msg1, const char* msg2 = nullptr) {
    tft.fillScreen(C_BG);
    tft.setTextColor(C_SWEEP_0, C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("* FLIGHT RADAR *", SCREEN_W / 2, 80, 4);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    if (msg1)  tft.drawString(msg1,  SCREEN_W / 2, 140, 2);
    if (msg2)  tft.drawString(msg2,  SCREEN_W / 2, 162, 2);
}

// ── Setup ─────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);

    // Backlight via LEDC PWM
    ledcSetup(0, 5000, 8);
    ledcAttachPin(PIN_BL, 0);
    ledcWrite(0, 200);   // ~80% brightness

    // Display
    tft.init();
    tft.setRotation(1);   // landscape, USB-C on right
    tft.fillScreen(C_BG);

    // Touch — separate HSPI bus so it never fights with display
    touchSPI.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, PIN_TOUCH_CS);
    touch.begin(touchSPI);

    // ── Factory reset: hold BOOT button while powering on ────────────────────
    pinMode(0, INPUT_PULLUP);
    if (!digitalRead(0)) {
        prefs.begin("radar", false);
        prefs.clear();
        prefs.end();
        tft.setTextColor(C_WARN, C_BG);
        tft.setTextDatum(MC_DATUM);
        tft.drawString("Settings cleared!", SCREEN_W / 2, SCREEN_H / 2 - 10, 2);
        tft.drawString("Release BOOT button", SCREEN_W / 2, SCREEN_H / 2 + 10, 2);
        while (!digitalRead(0)) delay(100);
        delay(500);
    }

    // ── Load saved values (used as defaults in the portal) ───────────────────
    loadPrefs();

    // ── WiFiManager with custom lat/lon parameters ────────────────────────────
    char latBuf[16], lonBuf[16];
    snprintf(latBuf, sizeof(latBuf), "%.5f", gLat);
    snprintf(lonBuf, sizeof(lonBuf), "%.5f", gLon);

    WiFiManagerParameter pLat("lat", "Your Latitude",  latBuf, 15);
    WiFiManagerParameter pLon("lon", "Your Longitude", lonBuf, 15);

    WiFiManager wm;
    wm.addParameter(&pLat);
    wm.addParameter(&pLon);
    wm.setSaveParamsCallback([]() { sParamsSaved = true; });
    wm.setAPName("FlightRadar-Setup");
    wm.setAPStaticIPConfig(IPAddress(192,168,4,1),
                            IPAddress(192,168,4,1),
                            IPAddress(255,255,255,0));

    drawSplash("Connect to: FlightRadar-Setup", "then open 192.168.4.1");

    wm.autoConnect("FlightRadar-Setup");  // blocks until connected

    // If user submitted the portal form, save the new coordinates
    if (sParamsSaved) {
        gLat = atof(pLat.getValue());
        gLon = atof(pLon.getValue());
        savePrefs();
    }

    // ── Radar ready ───────────────────────────────────────────────────────────
    radarInit(tft);
    radarDrawBars(tft, 0, RADIUS_KM[gRadiusIdx],
                  true, false, 0);

    // Kick off first fetch immediately
    fetchFlights(gLat, gLon, RADIUS_KM[gRadiusIdx]);
    radarDrawBars(tft, aircraftCount, RADIUS_KM[gRadiusIdx],
                  true, lastFetchOk, lastFetchMs);
}

// ── Loop ──────────────────────────────────────────────────────────────────────
void loop() {
    static uint32_t tFrame   = 0;
    static uint32_t tFetch   = 0;
    static uint32_t tBars    = 0;
    static bool     barsNeedRedraw = false;

    uint32_t now = millis();

    // ── Frame tick (~20fps) ───────────────────────────────────────────────────
    if (now - tFrame >= FRAME_MS) {
        tFrame = now;

        float fraction   = (float)(now % SWEEP_PERIOD_MS) / SWEEP_PERIOD_MS;
        float sweepAngle = fraction * 360.0f;

        radarPing(sweepAngle, gLat, gLon, RADIUS_KM[gRadiusIdx]);
        radarDecay();
        radarDrawFrame(tft, gLat, gLon, RADIUS_KM[gRadiusIdx],
                       sweepAngle, gSelected);

        // Redraw bars only when stale (avoids constant flicker)
        if (barsNeedRedraw || (now - tBars >= 2000)) {
            tBars = now;
            barsNeedRedraw = false;
            bool wifi = (WiFi.status() == WL_CONNECTED);
            if (gSelected >= 0) {
                radarDrawInfo(tft, gSelected);
            } else {
                radarDrawBars(tft, aircraftCount, RADIUS_KM[gRadiusIdx],
                              wifi, lastFetchOk, lastFetchMs);
            }
        }
    }

    // ── Periodic fetch ────────────────────────────────────────────────────────
    if (now - tFetch >= FETCH_INTERVAL) {
        tFetch = now;
        // Show a brief "scanning" pulse in header
        tft.setTextColor(C_SWEEP_0, C_HDR_BG);
        tft.setTextDatum(MC_DATUM);
        tft.drawString("scanning...", SCREEN_W / 2, HEADER_H / 2, 1);

        fetchFlights(gLat, gLon, RADIUS_KM[gRadiusIdx]);
        barsNeedRedraw = true;
    }

    // ── Touch handling ────────────────────────────────────────────────────────
    if (touch.tirqTouched() && touch.touched()) {
        TS_Point p = touch.getPoint();

        // Map raw XPT2046 output to screen coordinates (landscape rotation 1)
        int tx = map(p.y, TCH_Y_MIN, TCH_Y_MAX, 0,          SCREEN_W - 1);
        int ty = map(p.x, TCH_X_MIN, TCH_X_MAX, SCREEN_H - 1, 0);

        tx = constrain(tx, 0, SCREEN_W - 1);
        ty = constrain(ty, 0, SCREEN_H - 1);

        if (ty >= (int)FOOTER_Y) {
            // Footer tap → cycle radius
            gRadiusIdx     = (gRadiusIdx + 1) % NUM_RADII;
            gSelected      = -1;
            barsNeedRedraw = true;
            savePrefs();
            // Force immediate re-fetch for new radius
            fetchFlights(gLat, gLon, RADIUS_KM[gRadiusIdx]);
            tFetch = millis();
        } else if (ty < (int)HEADER_H) {
            // Header tap → dismiss selection
            gSelected      = -1;
            barsNeedRedraw = true;
        } else {
            // Radar area tap → hit test aircraft
            int hit = radarHitTest(tx, ty, gLat, gLon, RADIUS_KM[gRadiusIdx]);
            if (hit == gSelected) {
                gSelected = -1;      // second tap deselects
            } else {
                gSelected = hit;
            }
            barsNeedRedraw = true;
        }

        delay(180);   // debounce
    }
}
