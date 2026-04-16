#include "config.h"
#include <SD.h>
#include <ArduinoJson.h>

// Parse a single route field. Returns true on success.
// If the JSON value is "*", stores WILDCARD. Otherwise stores the integer value.
// Integers outside [0, 254] are rejected so out-of-range values can't silently
// wrap into a valid uint8_t that slips past validateRoute.
static bool parseField(JsonVariantConst v, uint8_t& out, bool allowWildcard) {
    if (v.is<const char*>()) {
        const char* s = v.as<const char*>();
        if (allowWildcard && s[0] == '*' && s[1] == '\0') {
            out = WILDCARD;
            return true;
        }
        return false; // non-"*" string is invalid
    }
    if (v.is<int>()) {
        int n = v.as<int>();
        if (n < 0 || n >= WILDCARD) return false;
        out = (uint8_t)n;
        return true;
    }
    return false;
}

// Validate a parsed route's field ranges.
static bool validateRoute(const Route& r) {
    if (r.src_ch != WILDCARD && (r.src_ch < 1 || r.src_ch > 16)) return false;
    if (r.src_cc != WILDCARD && r.src_cc > 127)                   return false;
    if (r.dst_cable >= NUM_CABLES)                                 return false;
    if (r.dst_ch != WILDCARD && (r.dst_ch < 1 || r.dst_ch > 16)) return false;
    if (r.dst_cc != WILDCARD && r.dst_cc > 127)                   return false;
    return true;
}

// Parse a JSON array of route arrays into a RouteTable.
static ConfigStatus parseRouteArray(JsonArray routes, RouteTable& table) {
    table.route_count = 0;

    if (routes.size() > MAX_ROUTES_PER_TABLE) return CONFIG_VALIDATION_ERROR;

    for (JsonVariant routeVar : routes) {
        if (!routeVar.is<JsonArray>()) return CONFIG_VALIDATION_ERROR;

        JsonArray routeArr = routeVar.as<JsonArray>();
        if (routeArr.size() != 5) return CONFIG_VALIDATION_ERROR;

        Route r;
        if (!parseField(routeArr[0], r.src_ch,    true))  return CONFIG_PARSE_ERROR;
        if (!parseField(routeArr[1], r.src_cc,    true))  return CONFIG_PARSE_ERROR;
        if (!parseField(routeArr[2], r.dst_cable, false)) return CONFIG_PARSE_ERROR;
        if (!parseField(routeArr[3], r.dst_ch,    true))  return CONFIG_PARSE_ERROR;
        if (!parseField(routeArr[4], r.dst_cc,    true))  return CONFIG_PARSE_ERROR;

        if (!validateRoute(r)) return CONFIG_VALIDATION_ERROR;

        table.routes[table.route_count] = r;
        table.route_count++;
    }

    return CONFIG_OK;
}

ConfigStatus loadConfig(RouterConfig& config) {
    // Initialize to safe defaults
    config.valid = false;
    for (uint8_t c = 0; c < NUM_CABLES; c++) {
        config.cables[c].pass_unmatched  = true;
        config.cables[c].table_count     = 0;
        config.cables[c].active_table    = 0;
        config.cables[c].switch_cfg.enabled = false;
    }

    if (!SD.begin(BUILTIN_SDCARD)) {
        return CONFIG_NO_CARD;
    }

    File file = SD.open(CONFIG_FILENAME, FILE_READ);
    if (!file) {
        return CONFIG_FILE_NOT_FOUND;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, file);
    file.close();

    if (err) {
        return CONFIG_PARSE_ERROR;
    }

    char key[10];
    for (uint8_t c = 0; c < NUM_CABLES; c++) {
        snprintf(key, sizeof(key), "cable_%u", c);

        if (!doc[key].is<JsonObject>()) continue;

        JsonObject cableObj = doc[key];
        CableConfig& cable  = config.cables[c];

        // pass_unmatched (optional, default true)
        if (cableObj["pass_unmatched"].is<bool>()) {
            cable.pass_unmatched = cableObj["pass_unmatched"].as<bool>();
        }

        // --- Switch config ---
        bool has_ch   = cableObj["switch_ch"].is<int>();
        bool has_prev = cableObj["switch_prev_cc"].is<int>();
        bool has_next = cableObj["switch_next_cc"].is<int>();

        if (has_ch && has_prev && has_next) {
            int ch   = cableObj["switch_ch"].as<int>();
            int prev = cableObj["switch_prev_cc"].as<int>();
            int next = cableObj["switch_next_cc"].as<int>();

            if (ch < 1 || ch > 16)       return CONFIG_VALIDATION_ERROR;
            if (prev < 0 || prev > 127)  return CONFIG_VALIDATION_ERROR;
            if (next < 0 || next > 127)  return CONFIG_VALIDATION_ERROR;
            if (prev == next)            return CONFIG_VALIDATION_ERROR;

            cable.switch_cfg.enabled        = true;
            cable.switch_cfg.switch_ch      = (uint8_t)ch;
            cable.switch_cfg.switch_prev_cc = (uint8_t)prev;
            cable.switch_cfg.switch_next_cc = (uint8_t)next;
        } else if (has_ch || has_prev || has_next) {
            // Partial specification is an error
            return CONFIG_VALIDATION_ERROR;
        }

        // --- Tables: parse table_0..table_7, reject any gap ---
        uint8_t tbl_count = 0;
        bool    gap_seen  = false;
        char    tbl_key[12]; // "table_NNN\0"

        for (uint8_t t = 0; t < MAX_TABLES_PER_CABLE; t++) {
            snprintf(tbl_key, sizeof(tbl_key), "table_%u", t);
            bool present = cableObj[tbl_key].is<JsonArray>();

            if (!present) {
                gap_seen = true;
                continue;
            }
            if (gap_seen) return CONFIG_VALIDATION_ERROR; // non-contiguous

            ConfigStatus s = parseRouteArray(
                cableObj[tbl_key].as<JsonArray>(),
                cable.tables[tbl_count]
            );
            if (s != CONFIG_OK) return s;
            tbl_count++;
        }

        cable.table_count  = tbl_count;
        cable.active_table = 0; // always reset on load
    }

    config.valid = true;
    return CONFIG_OK;
}
