// control.h — heat pump control and compressor protection.
// Plain C++ with no Arduino calls, so the same file can be tested on a PC.
#pragma once
#include <math.h>
#include <stdint.h>

enum class Mode    : uint8_t { Off, Heat, Cool };
enum class FanMode : uint8_t { Auto, On };
enum class Status  : uint8_t { Startup, Off, Idle, WaitHeat, WaitCool, Heating, Cooling, SensorFault,
                               LimitStop };   // a safety cutoff is holding back the heating or cooling

// A reading outside this range (or NaN) can only be a broken sensor
inline bool plausibleTemp(float c) { return c > -10.0f && c < 60.0f; }

struct Relays { bool valve = false, comp = false, fan = false; };

struct ControlConfig {
  uint32_t bootDelayMs, minOffMs, minRunMs, valveSettleMs;
  float swing;
  bool valveOnInCool;
  float heatCutC = 32.0f, coolCutC = 14.0f;   // safety cutoffs
};

struct ControlInput {
  Mode mode;
  FanMode fan;
  float target;      // °C
  float temp;        // °C
  bool tempValid;
  bool holdStart;    // true while the user is still choosing a temperature: don't start a new run yet
  float hottest = NAN, coldest = NAN;   // of all sensors that count, for the safety cutoffs
};

class Controller {
public:
  explicit Controller(const ControlConfig &c) : cfg(c) {}
  void begin(uint64_t nowMs);
  void tick(uint64_t nowMs, const ControlInput &in);

  const Relays &relays() const { return out; }
  Status status() const { return st; }
  uint32_t waitSeconds() const { return waitS; }   // countdown for Startup / WaitHeat / WaitCool

private:
  ControlConfig cfg;
  Relays out;
  Status st = Status::Startup;
  Mode runMode = Mode::Off;
  bool heatCut = false, coolCut = false;
  uint64_t bootAt = 0, compChangedAt = 0, valveChangedAt = 0;
  uint32_t waitS = 0;
};
