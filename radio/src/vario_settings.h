/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

// Smooth vario settings: the int8 offsets stored in VarioData, their units
// and limits, shared by the vario and the setup screens.

#include <stdint.h>

struct VarioData;
struct VarioSynthParams;

struct VarioSetting {
  int8_t VarioData::*field;
  int16_t def;     // default in display units (value * 10^prec)
  int16_t step;    // stored step in display units
  int16_t vmin;    // limits in display units
  int16_t vmax;
  uint8_t prec;    // decimals shown
  const char* unit;
};

enum VarioSettingIdx {
  VS_TAU,
  VS_CLIMB_ON,
  VS_SINK_ON,
  VS_HYST,
  VS_F0,
  VS_F_SLOPE,
  VS_F_MAX,
  VS_PERIOD_0,
  VS_PERIOD_MAX,
  VS_V_MAX,
  VS_DUTY,
  VS_SINK_F_HI,
  VS_SINK_F_LO,
  VS_SINK_MAX,
  VS_SINK_PERIOD_HI,
  VS_SINK_PERIOD_LO,
  VS_SINK_DUTY,
  VS_TIMEOUT,
  VS_FADE,
  VS_GAIN,
  VS_COUNT
};

extern const VarioSetting varioSettings[VS_COUNT];

// value in display units (e.g. 10 for 0.10 m/s with prec 2)
int varioSettingGet(const VarioData& d, int idx);
void varioSettingSet(VarioData& d, int idx, int value);
float varioSettingFloat(const VarioData& d, int idx);

void varioSettingsToParams(const VarioData& d, VarioSynthParams& p);
