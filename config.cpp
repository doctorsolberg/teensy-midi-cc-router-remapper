#include "config.h"
#include <SD.h>
#include <ArduinoJson.h>

// Parse a single route field. Returns true on success.
// If the JSON value is "*", stores WILDCARD. Otherwise stores the integer value.
static bool parseField(JsonVariant v, uint8_t& out, bool allowWildcard) {
    if (v.is<const char*>()) {
        const char* s = v.as<const char*>();
        if (allowWildcard && s[0] == '*' && s[1] == '\0') {
            out = WILDCARD;
            return true;
        }
        return false; // non-"*" string is invalid
    }
    if (v.is<int>()) {
        out = (uint8_t)v.as<int>();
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

    for (JsonVariant routeVar : routes) {
        if (table.route_count >= MAX_ROUTES_PER_TABLE) break;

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
            uint8_t ch   = cableObj["switch_ch"].as<int>();
            uint8_t prev = cableObj["switch_prev_cc"].as<int>();
            uint8_t next = cableObj["switch_next_cc"].as<int>();

            if (ch < 1 || ch > 16) return CONFIG_VALIDATION_ERROR;
            if (prev > 127)        return CONFIG_VALIDATION_ERROR;
            if (next > 127)        return CONFIG_VALIDATION_ERROR;
            if (prev == next)      return CONFIG_VALIDATION_ERROR;

            cable.switch_cfg.enabled       = true;
            cable.switch_cfg.switch_ch     = ch;
            cable.switch_cfg.switch_prev_cc = prev;
            cable.switch_cfg.switch_next_cc = next;
        } else if (has_ch || has_prev || has_next) {
            // Partial specification is an error
            return CONFIG_VALIDATION_ERROR;
        }

        // --- Tables: try table_0, table_1, ... then fall back to "routes" ---
        uint8_t tbl_count = 0;
        char tbl_key[12]; // "table_NNN\0"

        for (uint8_t t = 0; t < MAX_TABLES_PER_CABLE; t++) {
            snprintf(tbl_key, sizeof(tbl_key), "table_%u", t);
            if (!cableObj[tbl_key].is<JsonArray>()) break;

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
