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

// Smooth variometer: filtered climb rate, stable beep cadence and a
// click-free sine tone generator. Hardware independent so that it can be
// unit tested; audio.cpp mixes its output into the vario slot.
//
// Telemetry side (any task):  VarioSynth::publish()
// Audio side (audio task):    VarioSynth::render() once per audio buffer

#include <stdint.h>

struct VarioSynthParams {
  float tau = 0.1f;            // s, EMA time constant
  bool dema = false;           // lag compensation: 2*e1 - e2
  bool earlyStart = true;      // pull next beep in when climb increases
  float climbOn = 0.1f;        // m/s
  float sinkOn = -0.3f;        // m/s
  float hyst = 0.05f;          // m/s
  float f0 = 650.0f;           // Hz at 0 m/s
  float fSlope = 130.0f;       // Hz per m/s
  float fMax = 2000.0f;        // Hz
  float periodAt0 = 650.0f;    // ms
  float periodAtMax = 160.0f;  // ms
  float vMax = 2.0f;           // m/s
  float duty = 0.5f;
  bool sinkPulsed = false;     // false: continuous sink tone
  float sinkFreqHi = 450.0f;   // Hz at sinkOn
  float sinkFreqLo = 250.0f;   // Hz at sinkMax
  float sinkMax = -2.0f;       // m/s
  float sinkPeriodHi = 600.0f; // ms
  float sinkPeriodLo = 250.0f; // ms
  float sinkDuty = 0.7f;
  float telemetryTimeout = 1.0f; // s
  uint8_t fadeMs = 10;         // attack / release ramp
  bool pureSine = true;
  // Output gain. The stock tone peaks at half scale at the loudest vario
  // volume and its harmonics make it sound louder than a pure sine on the
  // small radio speakers, so the pure tone needs more level: 4 = +12 dB,
  // full scale at the loudest volume (clipped, never wrapped).
  float gain = 4.0f;
};

class VarioSynth
{
 public:
  enum State : uint8_t { QUIET, CLIMB, SINK };

  explicit VarioSynth(uint32_t sampleRate = 32000) : sampleRate(sampleRate) {}

  VarioSynthParams params;

  // Latest climb rate in cm/s with the sensor's frame counter (changes on
  // every received frame, also when the value stays the same), or no value
  // (sensor lost / vario off). Safe to call from another task.
  void publish(int32_t climbCms, uint8_t frame)
  {
    pubValue = climbCms;
    pubFrame = frame;
  }
  void publishNone() { pubValue = NO_VALUE; }

  void reset();

  // Renders n samples (one audio buffer) into out[] as signed samples with
  // full scale 16000, scaled by volume (-2..2 like the other tone contexts).
  // Returns false when the vario is off (nothing published): out[] is left
  // untouched and time does not advance. While it returns true the caller
  // must push the buffer even if it is silent, so that the synth runs in
  // step with the audio clock.
  bool render(int16_t* out, uint32_t n, int volume);

  // First-quadrant sine tables (257 entries, full scale 16000), set by
  // audio.cpp: EdgeTX sineValues[] and the distortion-free pureSineValues[].
  const int16_t* sineQuarter = nullptr;
  const int16_t* pureSineQuarter = nullptr;

  // Introspection for tests and UI
  State state() const { return st; }
  float filtered() const { return vs; }
  uint32_t nowMs() const { return clockMs; }

  // Called for every beep start / continuous sink retune (tests)
  void (*onBeep)(uint32_t ms, int freq, int durMs) = nullptr;

 private:
  static constexpr int32_t NO_VALUE = INT32_MIN;
  volatile int32_t pubValue = NO_VALUE;
  volatile uint8_t pubFrame = 0;
  uint32_t sampleRate;

  // algorithm
  bool haveSample = false;
  uint8_t lastFrame = 0;
  uint32_t lastSampleMs = 0;
  float e1 = 0, e2 = 0, vs = 0;
  State st = QUIET;

  // generator (time in samples)
  uint32_t clockMs = 0;
  uint32_t sample = 0;
  uint32_t nextBeep = 0;
  bool haveLast = false;
  uint32_t lastStart = 0;
  int lastDurMs = 0;
  uint32_t left = 0;
  int freq = 0;
  float env = 0;
  float phase = 0;

  void update(int32_t raw, uint8_t frame);
  bool active = false;
  void beepParams(State s, int& f, int& durMs, float& periodMs) const;
  int sinkFreq() const;
  float sinkK() const;
  bool pulsed() const { return st == CLIMB || (st == SINK && params.sinkPulsed); }
};
