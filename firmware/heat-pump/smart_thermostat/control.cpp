#include "control.h"

static uint64_t remaining(uint64_t now, uint64_t since, uint32_t span) {
  uint64_t gone = now - since;
  return gone >= span ? 0 : span - gone;
}

void Controller::begin(uint64_t now) {
  out = Relays();
  heatCut = coolCut = false;
  runMode = Mode::Off;
  bootAt = compChangedAt = valveChangedAt = now;   // assume the compressor stopped just now
  st = Status::Startup;
}

void Controller::tick(uint64_t now, const ControlInput &in) {
  const uint64_t bootLeft = remaining(now, bootAt, cfg.bootDelayMs);
  // Written so that a NaN reading counts as unusable.
  const bool usable = in.tempValid && plausibleTemp(in.temp);

  // Safety cutoffs, released 1 °C later so the compressor does not restart right at the edge
  heatCut = in.hottest >= cfg.heatCutC || (heatCut && in.hottest > cfg.heatCutC - 1);
  coolCut = in.coldest <= cfg.coolCutC || (coolCut && in.coldest < cfg.coolCutC + 1);
  const bool cut = (in.mode == Mode::Heat && heatCut) || (in.mode == Mode::Cool && coolCut);

  bool need = false;
  if (usable && in.mode == Mode::Heat) need = in.temp <= in.target - cfg.swing;
  if (usable && in.mode == Mode::Cool) need = in.temp >= in.target + cfg.swing;

  uint64_t startLeft = 0;
  if (out.comp) {
    // Off, a mode change, a failed sensor or a safety cutoff stops the compressor at once.
    // Reaching the target only stops it after the minimum run time.
    const bool mustStop = !usable || cut || in.mode != runMode;
    const bool reached  = (runMode == Mode::Heat) ? in.temp >= in.target : in.temp <= in.target;
    const bool ranEnough = remaining(now, compChangedAt, cfg.minRunMs) == 0;
    if (mustStop || (reached && ranEnough)) {
      out.comp = false;
      compChangedAt = now;
    }
  }
  if (!out.comp) {
    const uint64_t offLeft = remaining(now, compChangedAt, cfg.minOffMs);
    startLeft = offLeft > bootLeft ? offLeft : bootLeft;

    const bool wantValve = (in.mode == Mode::Cool && cfg.valveOnInCool) ||
                           (in.mode == Mode::Heat && !cfg.valveOnInCool);
    if (startLeft == 0 && out.valve != wantValve) {   // only moves once the pressure has settled
      out.valve = wantValve;
      valveChangedAt = now;
    }
    if (startLeft == 0) startLeft = remaining(now, valveChangedAt, cfg.valveSettleMs);
    if (startLeft == 0 && need && !cut && !in.holdStart) {
      out.comp = true;
      runMode = in.mode;
      compChangedAt = now;
    }
  }
  out.fan = bootLeft == 0 && (out.comp || in.fan == FanMode::On);

  waitS = 0;
  if (bootLeft)                  { st = Status::Startup; waitS = (uint32_t)((bootLeft + 999) / 1000); }
  else if (out.comp)             st = (runMode == Mode::Heat) ? Status::Heating : Status::Cooling;
  else if (in.mode == Mode::Off) st = Status::Off;
  else if (!usable)              st = Status::SensorFault;
  else if (need && cut)          st = Status::LimitStop;
  else if (need) {
    st = (in.mode == Mode::Heat) ? Status::WaitHeat : Status::WaitCool;
    waitS = (uint32_t)((startLeft + 999) / 1000);
  } else                         st = Status::Idle;
}
