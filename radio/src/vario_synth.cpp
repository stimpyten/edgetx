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

#include "vario_synth.h"

#include <math.h>

static inline float clampf(float x, float lo, float hi)
{
  return x < lo ? lo : (x > hi ? hi : x);
}

static inline int roundi(float x) { return (int)floorf(x + 0.5f); }

static constexpr uint32_t SINK_RETUNE_MS = 10;  // continuous tone follows per block

void VarioSynth::reset()
{
  haveSample = false;
  e1 = e2 = vs = 0;
  st = QUIET;
  nextBeep = sample;
  haveLast = false;
  left = 0;
  env = 0;
}

float VarioSynth::sinkK() const
{
  return clampf((vs - params.sinkOn) / (params.sinkMax - params.sinkOn), 0, 1);
}

int VarioSynth::sinkFreq() const
{
  return roundi(params.sinkFreqHi +
                (params.sinkFreqLo - params.sinkFreqHi) * sinkK());
}

void VarioSynth::beepParams(State s, int& f, int& durMs, float& periodMs) const
{
  if (s == SINK) {
    periodMs = roundi((params.sinkPeriodHi +
                       (params.sinkPeriodLo - params.sinkPeriodHi) * sinkK()) /
                      10.0f) * 10.0f;
    f = sinkFreq();
    durMs = roundi(periodMs * params.sinkDuty);
    return;
  }
  float fr = params.f0 + params.fSlope * vs;
  if (fr > params.fMax) fr = params.fMax;
  periodMs = params.periodAt0 + (params.periodAtMax - params.periodAt0) *
                                    clampf(vs / params.vMax, 0, 1);
  f = roundi(fr);
  durMs = roundi(periodMs * params.duty);
}

// Steps 1 and 2 of the spec: filter and state with hysteresis
void VarioSynth::update(int32_t raw, uint8_t frame)
{
  {
    // one filter step per received telemetry frame
    if (!haveSample || frame != lastFrame) {
      float v = raw / 100.0f;
      if (!haveSample) {
        e1 = e2 = vs = v;
      } else {
        float dt = (clockMs - lastSampleMs) / 1000.0f;
        float al = params.tau > 0 ? 1.0f - expf(-dt / params.tau) : 1.0f;
        e1 += al * (v - e1);
        e2 += al * (e1 - e2);
        vs = params.dema ? 2 * e1 - e2 : e1;
      }
      haveSample = true;
      lastFrame = frame;
      lastSampleMs = clockMs;
    }
  }

  State prev = st;
  bool timeout = !haveSample || (clockMs - lastSampleMs) >
                                    (uint32_t)(params.telemetryTimeout * 1000);
  if (timeout)
    st = QUIET;
  else if (vs >= params.climbOn)
    st = CLIMB;
  else if (vs <= params.sinkOn)
    st = SINK;
  else if (prev == CLIMB && vs < params.climbOn - params.hyst)
    st = QUIET;
  else if (prev == SINK && vs > params.sinkOn + params.hyst)
    st = QUIET;

  if ((st == CLIMB && prev == SINK) || (st == SINK && prev == CLIMB))
    nextBeep = sample;
}

bool VarioSynth::render(int16_t* out, uint32_t n, int volume)
{
  // value and frame are written by another task: re-read on a race
  int32_t raw;
  uint8_t frame;
  do {
    frame = pubFrame;
    raw = pubValue;
  } while (frame != pubFrame);

  if (raw == NO_VALUE) {
    if (active) reset();
    active = false;
    return false;
  }
  active = true;
  update(raw, frame);

  const bool isPulsed = pulsed();
  const float spm = sampleRate / 1000.0f;  // samples per ms
  const int16_t* q = (params.pureSine && pureSineQuarter) ? pureSineQuarter
                                                          : sineQuarter;
  const float fadeStep =
      1.0f / (params.fadeMs > 0 ? params.fadeMs * spm : 1.0f);
  static const uint8_t toneVolumes[] = {10, 8, 6, 4, 2};
  const float volRatio =
      toneVolumes[2 + (volume < -2 ? -2 : (volume > 2 ? 2 : volume))];

  for (uint32_t i = 0; i < n; i++, sample++) {
    if (isPulsed && haveLast && i == 0 && params.earlyStart) {
      int f, d;
      float per;
      beepParams(st, f, d, per);
      float a = lastStart + per * spm, b = lastStart + lastDurMs * spm;
      uint32_t cand = (uint32_t)roundi(a > b ? a : b);
      if ((int32_t)(cand - nextBeep) < 0) nextBeep = cand;
    }
    if (isPulsed && (int32_t)(sample - nextBeep) >= 0) {
      int d;
      float per;
      beepParams(st, freq, d, per);
      haveLast = true;
      lastStart = sample;
      lastDurMs = d;
      left = (uint32_t)roundi(d * spm);
      nextBeep = sample + (uint32_t)roundi(per * spm);
      if (env == 0) phase = 0;
      if (onBeep) onBeep(clockMs, freq, d);
    }
    if (st == SINK && !isPulsed) {
      if (i == 0) {
        freq = sinkFreq();
        if (onBeep) onBeep(clockMs, freq, SINK_RETUNE_MS);
      }
      left = 1;
      nextBeep = sample;
    }

    float target = left > 0 ? 1.0f : 0.0f;
    if (left > 0) left--;
    if (params.fadeMs == 0)
      env = target;
    else if (env < target)
      env = env + fadeStep > 1 ? 1 : env + fadeStep;
    else if (env > target)
      env = env - fadeStep < 0 ? 0 : env - fadeStep;

    int16_t s = 0;
    if (env > 0 && q && freq > 0) {
      phase += freq * 1024.0f / sampleRate;
      if (phase >= 1024.0f) phase -= 1024.0f;
      int idx = (int)phase;
      int16_t sv;
      if (idx <= 256) sv = q[idx];
      else if (idx <= 512) sv = q[512 - idx];
      else if (idx <= 768) sv = -q[idx - 512];
      else sv = -q[1024 - idx];
      float ratio = volRatio;
      if (freq < 330) ratio = ratio * freq * freq / (330.0f * 330.0f);
      float x = sv * env * params.gain / ratio;
      if (x > 32767.0f) x = 32767.0f;
      if (x < -32767.0f) x = -32767.0f;
      s = (int16_t)x;
    }
    out[i] = s;
  }

  clockMs += (uint32_t)roundi(n / spm);
  return true;
}
