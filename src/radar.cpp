#include "radar.h"
#include "config.h"
#include "flights.h"
#include <math.h>

// ── Internal helpers ──────────────────────────────────────────────────────────

// Convert a bearing from north (clockwise, degrees) to screen-angle radians.
// Screen: right = 0°, up = -90°, so screen_angle = bearing - 90.
static inline float bearingToScreenRad(float bearing) {
    return (bearing - 90.0f) * DEG_TO_RAD;
}

// Convert lat/lon offset from user position to screen pixel coordinates.
// Returns false if the aircraft is outside the radar circle.
static bool toScreen(float acLat, float acLon,
                     float userLat, float userLon,
                     int   radiusKm,
                     int16_t& sx, int16_t& sy) {
    float dxKm = (acLon - userLon) * 111.0f * cosf(userLat * DEG_TO_RAD);
    float dyKm = (acLat - userLat) * 111.0f;

    float normX =  dxKm / radiusKm;
    float normY = -dyKm / radiusKm;   // Y inverted: north = up

    if (normX * normX + normY * normY > 1.0f) return false;

    sx = (int16_t)(RADAR_CX + normX * RADAR_R);
    sy = (int16_t)(RADAR_CY + normY * RADAR_R);
    return true;
}

// Bearing from user to aircraft (degrees from north, clockwise).
static float aircraftBearing(float acLat, float acLon,
                              float userLat, float userLon) {
    float dxKm = (acLon - userLon) * 111.0f * cosf(userLat * DEG_TO_RAD);
    float dyKm = (acLat - userLat) * 111.0f;
    float a = atan2f(dxKm, dyKm) * RAD_TO_DEG;
    if (a < 0) a += 360.0f;
    return a;
}

// Pick a blip color from a brightness value 0-255.
static uint16_t blipColor(uint8_t b, bool selected) {
    if (selected) return C_SELECTED;
    if (b >= 192) return C_BLIP_A;
    if (b >= 128) return C_BLIP_B;
    if (b >= 64)  return C_BLIP_C;
    return C_BLIP_D;
}

// Draw a small heading arrow from (cx,cy) in the direction of headDeg.
static void drawArrow(TFT_eSPI& tft, int16_t cx, int16_t cy,
                      int headDeg, uint16_t color) {
    float rad = bearingToScreenRad((float)headDeg);
    int16_t ax = cx + (int16_t)(cosf(rad) * 9.0f);
    int16_t ay = cy + (int16_t)(sinf(rad) * 9.0f);
    tft.drawLine(cx, cy, ax, ay, color);
    // small arrowhead dots
    tft.drawPixel(ax, ay, color);
    tft.drawPixel(ax + (int16_t)(cosf(rad + 0.5f) * 2),
                  ay + (int16_t)(sinf(rad + 0.5f) * 2), color);
    tft.drawPixel(ax + (int16_t)(cosf(rad - 0.5f) * 2),
                  ay + (int16_t)(sinf(rad - 0.5f) * 2), color);
}

// Draw a filled sector (approximated by a triangle) for the sweep trail.
static void drawSector(TFT_eSPI& tft, float a1Deg, float a2Deg,
                        float r, uint16_t color) {
    float r1 = bearingToScreenRad(a1Deg);
    float r2 = bearingToScreenRad(a2Deg);
    tft.fillTriangle(
        RADAR_CX, RADAR_CY,
        RADAR_CX + (int16_t)(cosf(r1) * r), RADAR_CY + (int16_t)(sinf(r1) * r),
        RADAR_CX + (int16_t)(cosf(r2) * r), RADAR_CY + (int16_t)(sinf(r2) * r),
        color);
}

// ── Public API ────────────────────────────────────────────────────────────────

void radarInit(TFT_eSPI& tft) {
    tft.fillScreen(C_BG);
}

void radarDecay() {
    for (int i = 0; i < aircraftCount; i++) {
        if (aircraft[i].brightness > PHOSPHOR_DECAY)
            aircraft[i].brightness -= PHOSPHOR_DECAY;
        else
            aircraft[i].brightness = 0;
    }
}

void radarPing(float sweepAngle, float userLat, float userLon, int radiusKm) {
    for (int i = 0; i < aircraftCount; i++) {
        float bearing = aircraftBearing(aircraft[i].lat, aircraft[i].lon,
                                        userLat, userLon);
        float diff = fabsf(fmodf(sweepAngle - bearing + 540.0f, 360.0f) - 180.0f);
        if (diff <= PING_WIDTH_DEG) {
            aircraft[i].brightness = PHOSPHOR_PING;
        }
    }
}

void radarDrawFrame(TFT_eSPI& tft,
                    float userLat, float userLon,
                    int radiusKm, float sweepAngle, int selectedIdx) {

    // ── Background ────────────────────────────────────────────────────────────
    tft.fillCircle(RADAR_CX, RADAR_CY, RADAR_R, C_RADAR_BG);

    // ── Range rings ───────────────────────────────────────────────────────────
    tft.drawCircle(RADAR_CX, RADAR_CY, RADAR_R / 4,     C_RING_DIM);
    tft.drawCircle(RADAR_CX, RADAR_CY, RADAR_R / 2,     C_RING);
    tft.drawCircle(RADAR_CX, RADAR_CY, (RADAR_R * 3)/4, C_RING);
    tft.drawCircle(RADAR_CX, RADAR_CY, RADAR_R,         C_RING_OUTER);

    // ── Crosshairs ────────────────────────────────────────────────────────────
    tft.drawLine(RADAR_CX - RADAR_R, RADAR_CY,
                 RADAR_CX + RADAR_R, RADAR_CY, C_CROSS);
    tft.drawLine(RADAR_CX, RADAR_CY - RADAR_R,
                 RADAR_CX, RADAR_CY + RADAR_R, C_CROSS);

    // ── Compass labels ────────────────────────────────────────────────────────
    tft.setTextColor(C_TEXT_DIM, C_RADAR_BG);
    tft.setTextDatum(TC_DATUM);
    tft.drawString("N", RADAR_CX,        RADAR_CY - RADAR_R + 3,  1);
    tft.setTextDatum(BC_DATUM);
    tft.drawString("S", RADAR_CX,        RADAR_CY + RADAR_R - 2,  1);
    tft.setTextDatum(ML_DATUM);
    tft.drawString("E", RADAR_CX + RADAR_R - 6, RADAR_CY,         1);
    tft.setTextDatum(MR_DATUM);
    tft.drawString("W", RADAR_CX - RADAR_R + 6, RADAR_CY,         1);

    // ── Sweep wedge (back to front so tip is brightest) ───────────────────────
    drawSector(tft, sweepAngle - 25, sweepAngle - 20, RADAR_R, C_SWEEP_4);
    drawSector(tft, sweepAngle - 20, sweepAngle - 14, RADAR_R, C_SWEEP_3);
    drawSector(tft, sweepAngle - 14, sweepAngle -  8, RADAR_R, C_SWEEP_2);
    drawSector(tft, sweepAngle -  8, sweepAngle -  3, RADAR_R, C_SWEEP_1);
    drawSector(tft, sweepAngle -  3, sweepAngle +  1, RADAR_R, C_SWEEP_0);

    // Bright tip line
    float tipRad = bearingToScreenRad(sweepAngle);
    tft.drawLine(RADAR_CX, RADAR_CY,
                 RADAR_CX + (int16_t)(cosf(tipRad) * RADAR_R),
                 RADAR_CY + (int16_t)(sinf(tipRad) * RADAR_R),
                 C_SWEEP_0);

    // ── Centre pip ────────────────────────────────────────────────────────────
    tft.fillCircle(RADAR_CX, RADAR_CY, 3, C_SWEEP_0);

    // ── Aircraft blips ────────────────────────────────────────────────────────
    for (int i = 0; i < aircraftCount; i++) {
        if (!aircraft[i].valid || aircraft[i].brightness == 0) continue;
        if (selectedIdx == i && aircraft[i].brightness < 20) continue; // keep selected visible

        int16_t sx, sy;
        if (!toScreen(aircraft[i].lat, aircraft[i].lon,
                      userLat, userLon, radiusKm, sx, sy)) continue;

        bool sel = (i == selectedIdx);
        uint16_t col = blipColor(aircraft[i].brightness, sel);

        // 3×3 blip
        tft.fillRect(sx - 1, sy - 1, 3, 3, col);

        // Heading arrow (only when bright enough to be meaningful)
        if (aircraft[i].brightness > 60) {
            drawArrow(tft, sx, sy, aircraft[i].heading, col);
        }

        // Callsign tag for selected aircraft
        if (sel) {
            tft.setTextColor(C_SELECTED, C_RADAR_BG);
            tft.setTextDatum(BL_DATUM);
            int16_t lx = sx + 5;
            int16_t ly = sy - 3;
            // nudge label inside circle if near edge
            if (lx + 50 > RADAR_CX + RADAR_R) lx = sx - 55;
            if (ly < RADAR_CY - RADAR_R + HEADER_H) ly = sy + 14;
            tft.drawString(aircraft[i].callsign, lx, ly, 1);
        }
    }

    // Re-draw outer ring on top (sweep can bleed outside)
    tft.drawCircle(RADAR_CX, RADAR_CY, RADAR_R,     C_RING_OUTER);
    tft.drawCircle(RADAR_CX, RADAR_CY, RADAR_R + 1, C_BG);  // clean border
}

void radarDrawBars(TFT_eSPI& tft, int count, int radiusKm,
                   bool wifiOk, bool fetchOk, uint32_t lastFetchMs) {

    // ── Header ────────────────────────────────────────────────────────────────
    tft.fillRect(0, 0, SCREEN_W, HEADER_H, C_HDR_BG);
    tft.setTextColor(C_TEXT, C_HDR_BG);
    tft.setTextDatum(ML_DATUM);
    tft.drawString("* FLIGHT RADAR", 4, HEADER_H / 2, 1);

    // WiFi indicator
    uint16_t wCol = wifiOk ? C_TEXT : C_WARN;
    tft.setTextColor(wCol, C_HDR_BG);
    tft.setTextDatum(MR_DATUM);
    tft.drawString(wifiOk ? "WiFi OK" : "No WiFi", SCREEN_W - 4, HEADER_H / 2, 1);

    // ── Footer ────────────────────────────────────────────────────────────────
    tft.fillRect(0, FOOTER_Y, SCREEN_W, SCREEN_H - FOOTER_Y, C_HDR_BG);

    // Aircraft count
    char buf[40];
    snprintf(buf, sizeof(buf), "%d aircraft", count);
    tft.setTextColor(C_TEXT, C_HDR_BG);
    tft.setTextDatum(ML_DATUM);
    tft.drawString(buf, 4, FOOTER_Y + (SCREEN_H - FOOTER_Y) / 2, 1);

    // Radius (tappable hint)
    snprintf(buf, sizeof(buf), "< %dkm >", radiusKm);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(buf, SCREEN_W / 2, FOOTER_Y + (SCREEN_H - FOOTER_Y) / 2, 1);

    // Last fetch age
    uint32_t ageSec = (millis() - lastFetchMs) / 1000;
    if (lastFetchMs == 0) {
        snprintf(buf, sizeof(buf), "fetching...");
    } else if (!fetchOk) {
        snprintf(buf, sizeof(buf), "fetch err");
        tft.setTextColor(C_WARN, C_HDR_BG);
    } else {
        snprintf(buf, sizeof(buf), "%lus ago", (unsigned long)ageSec);
    }
    tft.setTextColor(fetchOk ? C_TEXT_DIM : C_WARN, C_HDR_BG);
    tft.setTextDatum(MR_DATUM);
    tft.drawString(buf, SCREEN_W - 4, FOOTER_Y + (SCREEN_H - FOOTER_Y) / 2, 1);
}

void radarDrawInfo(TFT_eSPI& tft, int idx) {
    if (idx < 0 || idx >= aircraftCount) return;
    const Aircraft& ac = aircraft[idx];

    // Overlay a small info box in the footer area (replaces bar content)
    tft.fillRect(0, FOOTER_Y, SCREEN_W, SCREEN_H - FOOTER_Y, C_HDR_BG);

    char buf[64];
    // Line: CALLSIGN  ALTft  SPDkt  HDG°  vrate
    const char* vrSign = ac.vrate > 50 ? "+" : (ac.vrate < -50 ? "-" : "=");
    snprintf(buf, sizeof(buf), "%s  %dft  %dkt  %d\xb0  %s%dfpm",
        ac.callsign, ac.altFt, ac.speedKt, ac.heading,
        vrSign, abs(ac.vrate));

    tft.setTextColor(C_SELECTED, C_HDR_BG);
    tft.setTextDatum(ML_DATUM);
    tft.drawString(buf, 4, FOOTER_Y + (SCREEN_H - FOOTER_Y) / 2, 1);

    // ICAO hex on right
    tft.setTextColor(C_TEXT_DIM, C_HDR_BG);
    tft.setTextDatum(MR_DATUM);
    tft.drawString(ac.icao, SCREEN_W - 4, FOOTER_Y + (SCREEN_H - FOOTER_Y) / 2, 1);
}

int radarHitTest(int tx, int ty, float userLat, float userLon, int radiusKm) {
    int bestIdx  = -1;
    int bestDist = 12 * 12;   // max tap radius in pixels²

    for (int i = 0; i < aircraftCount; i++) {
        if (!aircraft[i].valid) continue;
        int16_t sx, sy;
        if (!toScreen(aircraft[i].lat, aircraft[i].lon,
                      userLat, userLon, radiusKm, sx, sy)) continue;
        int dx = tx - sx, dy = ty - sy;
        int d2 = dx * dx + dy * dy;
        if (d2 < bestDist) {
            bestDist = d2;
            bestIdx  = i;
        }
    }
    return bestIdx;
}
