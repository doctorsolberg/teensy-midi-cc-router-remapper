#ifndef ROUTER_H
#define ROUTER_H

#include "config.h"

// Top-level CC handler for a cable.
// Intercepts table-switch CCs (consumed, never forwarded), then routes
// remaining CCs through the currently active routing table.
void handleCC(CableConfig& cableConfig, uint8_t srcChannel,
              uint8_t srcCC, uint8_t ccValue, uint8_t srcCable);

// Route a CC message through a single routing table.
// Sends all matching routes (fan-out). If nothing matches and pass_unmatched
// is true, the message is passed through on the original cable.
void routeCC(const RouteTable& table, bool pass_unmatched,
             uint8_t srcChannel, uint8_t srcCC, uint8_t ccValue,
             uint8_t srcCable);

// Pass a non-CC message through unchanged on the same cable.
void passthrough(uint8_t type, uint8_t data1, uint8_t data2,
                 uint8_t channel, uint8_t cable);

#endif
