#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

static const uint8_t  WILDCARD            = 0xFF;
static const uint8_t  NUM_CABLES          = 4;
static const uint8_t  MAX_TABLES_PER_CABLE = 8;
static const uint16_t MAX_ROUTES_PER_TABLE = 64;
static const char CONFIG_FILENAME[]       = "/config.json";

enum ConfigStatus {
    CONFIG_OK,
    CONFIG_NO_CARD,
    CONFIG_FILE_NOT_FOUND,
    CONFIG_PARSE_ERROR,
    CONFIG_VALIDATION_ERROR
};

struct Route {
    uint8_t src_ch;    // 1-16 or WILDCARD
    uint8_t src_cc;    // 0-127 or WILDCARD
    uint8_t dst_cable; // 0-3 (no wildcard)
    uint8_t dst_ch;    // 1-16 or WILDCARD (keep source)
    uint8_t dst_cc;    // 0-127 or WILDCARD (keep source)
};

struct RouteTable {
    uint16_t route_count;
    Route routes[MAX_ROUTES_PER_TABLE];
};

struct SwitchConfig {
    bool    enabled;
    uint8_t switch_ch;       // 1-16: channel switch CCs must arrive on
    uint8_t switch_prev_cc;  // 0-127: CC number for "previous table"
    uint8_t switch_next_cc;  // 0-127: CC number for "next table"
};

struct CableConfig {
    bool         pass_unmatched;
    uint8_t      table_count;   // 0..MAX_TABLES_PER_CABLE
    uint8_t      active_table;  // runtime state — resets to 0 on config load
    SwitchConfig switch_cfg;
    RouteTable   tables[MAX_TABLES_PER_CABLE];
};

struct RouterConfig {
    bool valid;
    CableConfig cables[NUM_CABLES];
};

ConfigStatus loadConfig(RouterConfig& config);

#endif
