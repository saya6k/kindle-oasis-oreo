// SPDX-License-Identifier: Apache-2.0
#include <healthd/healthd.h>
#include <batteryservice/BatteryService.h>
#include "LowBattery.h"
#include <cstdio>
#include <time.h>
namespace {
// One integer from a sysfs file, or -1.
long readNumber(const char* path) {
    FILE* f = fopen(path, "re");
    if (!f) return -1;
    long value = -1;
    if (fscanf(f, "%ld", &value) != 1) value = -1;
    fclose(f);
    return value;
}
// The Oasis 1's battery cover ("soda"): the level Android shows is the charge
// of both batteries over the capacity of both, as the stock system's aggr_batt
// is, so that 97 % does not stand for a device whose cover is nearly empty.
// The cover gauge reports mAh and -1 while the cover is off or not yet
// authenticated (kernel patch 1060); the main gauge's charge counter is uAh.
// The main battery's capacity is derived from its charge and level, which an
// empty main battery cannot give, so the last one derived is kept for then: a
// full cover still counts when the main battery is at 0 %.
void addCover(android::BatteryProperties* props) {
    static long mainFull = 0;
    const long coverNow = readNumber("/sys/class/power_supply/soda_fg/charge_now");
    const long coverFull = readNumber("/sys/class/power_supply/soda_fg/charge_full");
    const long coverLevel = readNumber("/sys/class/power_supply/soda_fg/capacity");
    if (coverNow < 0 || coverFull <= 0 || coverLevel < 0) return;
    const long mainNow = props->batteryChargeCounter / 1000;
    if (mainNow < 0 || props->batteryLevel < 0) return;
    if (mainNow > 0 && props->batteryLevel > 0) mainFull = mainNow * 100 / props->batteryLevel;
    if (mainFull <= 0) return;
    const long level = (mainNow + coverNow) * 100 / (mainFull + coverFull);
    props->batteryLevel = level < 0 ? 0 : level > 100 ? 100 : int(level);
}
}  // namespace
void healthd_board_init(healthd_config* config) {
    // Requires LAB126_ANDROID_POWER_SUPPLY_ABI: both polling and Binder
    // getProperty now observe micro-units at the single kernel boundary.
    config->batteryChargeCounterPath = "/sys/class/power_supply/max77696-battery/charge_now";
    // On battery, wake the system once an hour instead of every ten minutes:
    // each wake-up from sleep costs about 1.3 s of resume work, and while the
    // system is awake the gauge driver reports every change itself.
    config->periodic_chores_interval_slow = 60 * 60;
}
int healthd_board_battery_update(android::BatteryProperties* props) {
    static duet::LowBattery low;
    // The cover's charger is a "Mains" supply to healthd (soda_chg), so with the
    // cover on and no cable the device read as on AC power and charging. The
    // cover does fill the main battery, but the two together are running down,
    // as the stock system shows it: only a cable is a charger.
    // The PMIC's charger reports online for the cover too (the cover supplies
    // it), so with the cover on the cable is what the cover's driver says.
    if (readNumber("/sys/devices/platform/soda/soda_dock_sts") == 1
            && readNumber("/sys/devices/platform/soda/soda_usb_charger_conn") == 0) {
        props->chargerAcOnline = false;
        props->chargerUsbOnline = false;
        props->chargerWirelessOnline = false;
        if (props->batteryStatus == android::BATTERY_STATUS_CHARGING ||
            props->batteryStatus == android::BATTERY_STATUS_FULL)
            props->batteryStatus = android::BATTERY_STATUS_DISCHARGING;
    }
    addCover(props);
    // After the cover's charger is taken out above, so that the cover alone does
    // not keep LowBattery from seeing a main battery that is running out.
    const bool powered = props->chargerAcOnline || props->chargerUsbOnline ||
                         props->chargerWirelessOnline;
    timespec now = {};
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (low.empty(powered, props->batteryVoltage, now.tv_sec)) props->batteryLevel = 0;
    return 0;
}
