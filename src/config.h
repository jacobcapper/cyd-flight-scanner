#pragma once
#include <stdint.h>

// ── CYD Hardware ─────────────────────────────────────────────────────────────
#define PIN_BL           21

// Touch uses the HSPI bus (separate from display VSPI)
#define PIN_TOUCH_CS     33
#define PIN_TOUCH_CLK    25
#define PIN_TOUCH_MOSI   32
#define PIN_TOUCH_MISO   39
#define PIN_TOUCH_IRQ    36

// ── Screen ───────────────────────────────────────────────────────────────────
#define SCREEN_W  320
#define SCREEN_H  240

// ── Radar geometry (landscape 320×240) ───────────────────────────────────────
// Header: y 0-13  |  Radar circle  |  Footer: y 224-239
#define RADAR_CX  160
#define RADAR_CY  119
#define RADAR_R   104

#define HEADER_H  14   // pixels reserved at top
#define FOOTER_Y  224  // footer starts here (16px tall)

// ── Touch calibration ────────────────────────────────────────────────────────
// CYD landscape rotation-1 mapping: raw p.y → screenX, raw p.x → screenY
// Adjust MIN/MAX if taps feel offset — swap min/max to flip an axis.
#define TCH_X_MIN   280
#define TCH_X_MAX   3800
#define TCH_Y_MIN   330
#define TCH_Y_MAX   3900

// ── Timing ───────────────────────────────────────────────────────────────────
#define SWEEP_PERIOD_MS  4000UL   // full revolution (ms)
#define FRAME_MS         50UL     // ~20 fps
#define FETCH_INTERVAL   20000UL  // API poll interval (ms)

// ── Data limits ───────────────────────────────────────────────────────────────
#define MAX_AIRCRAFT  60
#define NUM_RADII     3
static const int RADIUS_KM[NUM_RADII] = {50, 100, 200};

// ── Phosphor effect ───────────────────────────────────────────────────────────
#define PHOSPHOR_PING    255  // brightness when sweep hits
#define PHOSPHOR_DECAY   7   // subtract per frame  (255→0 in ~36 frames = ~1.8s)
#define PING_WIDTH_DEG   5   // degrees either side of sweep that trigger ping

// ── Colors (RGB565) ──────────────────────────────────────────────────────────
#define C_BG          (uint16_t)0x0000   // black
#define C_RADAR_BG    (uint16_t)0x0021   // near-black with green tint
#define C_RING_DIM    (uint16_t)0x0220   // dim range ring
#define C_RING        (uint16_t)0x0440   // normal range ring
#define C_RING_OUTER  (uint16_t)0x0660   // outer border ring
#define C_CROSS       (uint16_t)0x0110   // very dim crosshair

// Sweep line + trailing wedge (front → back)
#define C_SWEEP_0     (uint16_t)0x07E0   // full bright green
#define C_SWEEP_1     (uint16_t)0x05C0
#define C_SWEEP_2     (uint16_t)0x03A0
#define C_SWEEP_3     (uint16_t)0x0200
#define C_SWEEP_4     (uint16_t)0x00C0

// Aircraft blips mapped from brightness 255→0
#define C_BLIP_A      (uint16_t)0x07E0   // 192-255 (fresh ping)
#define C_BLIP_B      (uint16_t)0x05E0   // 128-191
#define C_BLIP_C      (uint16_t)0x03A0   // 64-127
#define C_BLIP_D      (uint16_t)0x01C0   // 1-63  (almost gone)

#define C_SELECTED    (uint16_t)0xFFE0   // yellow highlight
#define C_TEXT        (uint16_t)0x07E0   // bright green text
#define C_TEXT_DIM    (uint16_t)0x0380   // dim green text
#define C_WARN        (uint16_t)0xFD20   // orange warning
#define C_HDR_BG      (uint16_t)0x0010   // header/footer fill
