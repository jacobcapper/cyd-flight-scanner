#pragma once
#include <Arduino.h>
#include "config.h"

struct Aircraft {
    char    icao[8];
    char    callsign[10];
    float   lat, lon;
    int32_t altFt;     // barometric altitude in feet
    int16_t speedKt;   // ground speed in knots
    int16_t heading;   // track 0-359 degrees
    int16_t vrate;     // vertical rate ft/min
    uint8_t brightness;
    bool    valid;
};

extern Aircraft aircraft[MAX_AIRCRAFT];
extern int      aircraftCount;
extern uint32_t lastFetchMs;
extern bool     lastFetchOk;

bool fetchFlights(float lat, float lon, int radiusKm);
