#include "router.h"
#include "led.h"
#include <usb_midi.h>

void handleCC(CableConfig& cableConfig, uint8_t srcChannel,
              uint8_t srcCC, uint8_t ccValue, uint8_t srcCable) {

    // --- Switch CC interception ---
    const SwitchConfig& sw = cableConfig.switch_cfg;
    if (sw.enabled && srcChannel == sw.switch_ch) {
        if (srcCC == sw.switch_next_cc || srcCC == sw.switch_prev_cc) {
            // Always consume switch CCs (both press value>0 and release value=0).
            // Only actually change the table on value > 0.
            if (ccValue > 0 && cableConfig.table_count > 1) {
                if (srcCC == sw.switch_next_cc) {
                    cableConfig.active_table++;
                    if (cableConfig.active_table >= cableConfig.table_count) {
                        cableConfig.active_table = 0;
                    }
                } else {
                    if (cableConfig.active_table == 0) {
                        cableConfig.active_table = cableConfig.table_count - 1;
                    } else {
                        cableConfig.active_table--;
                    }
                }
                pulseTable(cableConfig.active_table);
            }
            return; // consumed
        }
    }

    // --- Normal routing through the active table ---
    if (cableConfig.table_count == 0) {
        if (cableConfig.pass_unmatched) {
            usbMIDI.sendControlChange(srcCC, ccValue, srcChannel, srcCable);
        }
        return;
    }

    routeCC(cableConfig.tables[cableConfig.active_table], cableConfig.pass_unmatched,
            srcChannel, srcCC, ccValue, srcCable);
}

void routeCC(const RouteTable& table, bool pass_unmatched,
             uint8_t srcChannel, uint8_t srcCC, uint8_t ccValue,
             uint8_t srcCable) {
    bool matched = false;

    for (uint16_t i = 0; i < table.route_count; i++) {
        const Route& r = table.routes[i];

        if (r.src_ch != WILDCARD && r.src_ch != srcChannel) continue;
        if (r.src_cc != WILDCARD && r.src_cc != srcCC)      continue;

        uint8_t outChannel = (r.dst_ch == WILDCARD) ? srcChannel : r.dst_ch;
        uint8_t outCC      = (r.dst_cc == WILDCARD) ? srcCC      : r.dst_cc;

        usbMIDI.sendControlChange(outCC, ccValue, outChannel, r.dst_cable);
        matched = true;
        // Continue — fan-out: all matching routes fire
    }

    if (!matched && pass_unmatched) {
        usbMIDI.sendControlChange(srcCC, ccValue, srcChannel, srcCable);
    }
}

void passthrough(uint8_t type, uint8_t data1, uint8_t data2,
                 uint8_t channel, uint8_t cable) {
    usbMIDI.send(type, data1, data2, channel, cable);
}
