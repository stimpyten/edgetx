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

#include "vario_settings.h"

#include "datastructs.h"
#include "vario_synth.h"

// clang-format off
const VarioSetting varioSettings[VS_COUNT] = {
  // field                     def   step  min    max   prec unit
  { &VarioData::tau,            10,    5,    0,   200,  2, "s"    },
  { &VarioData::climbOn,        10,    5,  -50,   300,  2, "m/s"  },
  { &VarioData::sinkOn,         -3,    1,  -80,     0,  1, "m/s"  },
  { &VarioData::hyst,            5,    1,    0,    50,  2, "m/s"  },
  { &VarioData::f0,            650,   10,  200,  1900,  0, "Hz"   },
  { &VarioData::fSlope,        130,   10,    0,   600,  0, "Hz"   },
  { &VarioData::fMax,         2000,   50,  500,  4000,  0, "Hz"   },
  { &VarioData::periodAt0,     650,   10,  100,  1500,  0, "ms"   },
  { &VarioData::periodAtMax,   160,   10,   50,  1000,  0, "ms"   },
  { &VarioData::vMax,           20,    1,    5,   100,  1, "m/s"  },
  { &VarioData::duty,           50,    5,   10,    90,  0, "%"    },
  { &VarioData::sinkFreqHi,    450,   10,  150,  1000,  0, "Hz"   },
  { &VarioData::sinkFreqLo,    250,   10,  150,  1000,  0, "Hz"   },
  { &VarioData::sinkMax,       -20,    1, -100,    -5,  1, "m/s"  },
  { &VarioData::sinkPeriodHi,  600,   10,  100,  1500,  0, "ms"   },
  { &VarioData::sinkPeriodLo,  250,   10,   50,  1500,  0, "ms"   },
  { &VarioData::sinkDuty,       70,    5,   10,    95,  0, "%"    },
  { &VarioData::timeout,        10,    1,    2,    50,  1, "s"    },
  { &VarioData::fadeMs,         10,    1,    0,    50,  0, "ms"   },
  { &VarioData::gain,           40,    5,   10,    80,  1, "x"    },
};
// clang-format on

static const float pow10f_[] = {1.0f, 10.0f, 100.0f};

int varioSettingGet(const VarioData& d, int idx)
{
  const VarioSetting& s = varioSettings[idx];
  int v = s.def + (int)(d.*(s.field)) * s.step;
  if (v < s.vmin) v = s.vmin;
  if (v > s.vmax) v = s.vmax;
  return v;
}

void varioSettingSet(VarioData& d, int idx, int value)
{
  const VarioSetting& s = varioSettings[idx];
  if (value < s.vmin) value = s.vmin;
  if (value > s.vmax) value = s.vmax;
  int raw = (value - s.def) / s.step;
  if (raw < -128) raw = -128;
  if (raw > 127) raw = 127;
  d.*(s.field) = (int8_t)raw;
}

float varioSettingFloat(const VarioData& d, int idx)
{
  return varioSettingGet(d, idx) / pow10f_[varioSettings[idx].prec];
}

void varioSettingsToParams(const VarioData& d, VarioSynthParams& p)
{
  p.tau = varioSettingFloat(d, VS_TAU);
  p.dema = d.dema;
  p.earlyStart = !d.noEarlyStart;
  p.climbOn = varioSettingFloat(d, VS_CLIMB_ON);
  p.sinkOn = varioSettingFloat(d, VS_SINK_ON);
  p.hyst = varioSettingFloat(d, VS_HYST);
  p.f0 = varioSettingFloat(d, VS_F0);
  p.fSlope = varioSettingFloat(d, VS_F_SLOPE);
  p.fMax = varioSettingFloat(d, VS_F_MAX);
  p.periodAt0 = varioSettingFloat(d, VS_PERIOD_0);
  p.periodAtMax = varioSettingFloat(d, VS_PERIOD_MAX);
  p.vMax = varioSettingFloat(d, VS_V_MAX);
  p.duty = varioSettingFloat(d, VS_DUTY) / 100.0f;
  p.sinkPulsed = d.sinkPulsed;
  p.sinkFreqHi = varioSettingFloat(d, VS_SINK_F_HI);
  p.sinkFreqLo = varioSettingFloat(d, VS_SINK_F_LO);
  p.sinkMax = varioSettingFloat(d, VS_SINK_MAX);
  p.sinkPeriodHi = varioSettingFloat(d, VS_SINK_PERIOD_HI);
  p.sinkPeriodLo = varioSettingFloat(d, VS_SINK_PERIOD_LO);
  p.sinkDuty = varioSettingFloat(d, VS_SINK_DUTY) / 100.0f;
  p.telemetryTimeout = varioSettingFloat(d, VS_TIMEOUT);
  p.fadeMs = (uint8_t)varioSettingGet(d, VS_FADE);
  p.pureSine = !d.harmonicTone;
  p.gain = varioSettingFloat(d, VS_GAIN);
  // keep the sink range valid
  if (p.sinkMax >= p.sinkOn) p.sinkMax = p.sinkOn - 0.1f;
}
