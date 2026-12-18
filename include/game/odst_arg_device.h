#ifndef GAME_ODST_ARG_DEVICE_H
#define GAME_ODST_ARG_DEVICE_H

#include "devices/device_datum.h"

struct s_odst_arg_device : device_datum
{
    unsigned short arg_flags;
    short tap_script, hold_script, padding;
    long last_unit, last_tick;
};
static_assert(offsetof(s_odst_arg_device, arg_flags) == 0x228 &&
    offsetof(s_odst_arg_device, tap_script) == 0x22a && offsetof(s_odst_arg_device, hold_script) == 0x22c &&
    offsetof(s_odst_arg_device, last_unit) == 0x230 && offsetof(s_odst_arg_device, last_tick) == 0x234 &&
    sizeof(s_odst_arg_device) == 0x238, "ODST ARG device touch 0x822d9fe8");

// Whether a player can use the device now: not disabled, and powered if it has a power group.
inline bool device_arg_is_available(const device_datum &device)
{
    return !(device.device_flags & 2) && (device.power_group_index == NONE || device.power > 0.0f);
}

void device_arg_touched(long device_index, long unit_index, bool held);
#endif
