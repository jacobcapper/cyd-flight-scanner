#include "flights.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFi.h>

Aircraft aircraft[MAX_AIRCRAFT];
int      aircraftCount = 0;
uint32_t lastFetchMs   = 0;
bool     lastFetchOk   = false;

// adsb.lol free community API — no key required
// Returns aircraft within dist nautical miles of lat/lon
bool fetchFlights(float lat, float lon, int radiusKm) {
    if (WiFi.status() != WL_CONNECTED) return false;

    int distNm = max(1, (int)(radiusKm / 1.852f) + 1);

    char url[128];
    snprintf(url, sizeof(url),
        "https://api.adsb.lol/v2/lat/%.5f/lon/%.5f/dist/%d",
        lat, lon, distNm);

    WiFiClientSecure client;
    client.setInsecure();          // no cert pinning for hobby use
    client.setBufferSizes(4096, 512);

    HTTPClient http;
    http.begin(client, url);
    http.setTimeout(12000);
    http.addHeader("User-Agent", "CYD-FlightRadar/1.0");

    int code = http.GET();
    if (code != 200) {
        http.end();
        lastFetchOk = false;
        return false;
    }

    // Filter: keep only the 8 fields we need from each aircraft object
    StaticJsonDocument<256> filter;
    filter["ac"][0]["hex"]       = true;
    filter["ac"][0]["flight"]    = true;
    filter["ac"][0]["lat"]       = true;
    filter["ac"][0]["lon"]       = true;
    filter["ac"][0]["alt_baro"]  = true;
    filter["ac"][0]["gs"]        = true;
    filter["ac"][0]["track"]     = true;
    filter["ac"][0]["baro_rate"] = true;

    DynamicJsonDocument doc(20480);   // 20KB — enough for ~80 filtered aircraft
    WiFiClient* stream = http.getStreamPtr();
    DeserializationError err = deserializeJson(doc, *stream,
        DeserializationOption::Filter(filter));
    http.end();

    if (err || !doc.containsKey("ac")) {
        lastFetchOk = false;
        return false;
    }

    int count = 0;
    for (JsonObject a : doc["ac"].as<JsonArray>()) {
        if (count >= MAX_AIRCRAFT) break;

        // Skip if no position
        if (!a.containsKey("lat") || !a.containsKey("lon")) continue;

        // Skip ground traffic ("ground" string or < 500ft)
        JsonVariant altv = a["alt_baro"];
        if (altv.is<const char*>()) continue;   // "ground"
        int alt = altv.as<int>();
        if (alt < 500) continue;

        Aircraft& ac = aircraft[count];

        strlcpy(ac.icao, a["hex"] | "??????", sizeof(ac.icao));

        const char* cs = a["flight"];
        if (cs && cs[0]) {
            strlcpy(ac.callsign, cs, sizeof(ac.callsign));
            // trim trailing spaces
            for (int i = (int)strlen(ac.callsign) - 1;
                 i >= 0 && ac.callsign[i] == ' '; --i)
                ac.callsign[i] = '\0';
        } else {
            strlcpy(ac.callsign, ac.icao, sizeof(ac.callsign));
        }

        ac.lat     = a["lat"].as<float>();
        ac.lon     = a["lon"].as<float>();
        ac.altFt   = alt;
        ac.speedKt = a["gs"]        | 0;
        ac.heading = a["track"]     | 0;
        ac.vrate   = a["baro_rate"] | 0;
        ac.valid   = true;

        // Preserve existing brightness so the sweep re-lights them naturally
        if (ac.brightness == 0) ac.brightness = 30;

        count++;
    }

    aircraftCount = count;
    lastFetchMs   = millis();
    lastFetchOk   = true;
    return true;
}
