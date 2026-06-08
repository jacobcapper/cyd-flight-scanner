#pragma once
#include <TFT_eSPI.h>

// Call once after tft.init()
void radarInit(TFT_eSPI& tft);

// Draw the full radar frame (background + rings + blips + sweep).
// Call at ~20fps.
void radarDrawFrame(TFT_eSPI& tft,
                    float     userLat,
                    float     userLon,
                    int       radiusKm,
                    float     sweepAngle,   // degrees from north, clockwise
                    int       selectedIdx); // -1 = none

// Draw the header and footer bars (call when content changes).
void radarDrawBars(TFT_eSPI& tft,
                   int    count,
                   int    radiusKm,
                   bool   wifiOk,
                   bool   fetchOk,
                   uint32_t lastFetchMs);

// Draw selected aircraft info in the footer area.
void radarDrawInfo(TFT_eSPI& tft, int idx);

// Ping aircraft whose bearing is within PING_WIDTH_DEG of sweepAngle.
// Must be called before radarDrawFrame each tick.
void radarPing(float sweepAngle, float userLat, float userLon, int radiusKm);

// Decay brightness of all aircraft by PHOSPHOR_DECAY. Call every frame.
void radarDecay();

// Return index of aircraft closest to screen tap (tx, ty), or -1.
int radarHitTest(int tx, int ty, float userLat, float userLon, int radiusKm);
