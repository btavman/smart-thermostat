# Installation checklist

For the [heat pump version](README.md). Work through it from top to bottom. You need a multimeter, a small screwdriver and tape.

> [!CAUTION]
> - Never connect USB and the 24 VAC wires at the same time.
> - Switch off the HVAC breaker before you touch a wire. If R touches C, it can blow the unit's fuse or transformer.
> - If a measurement doesn't match, stop and put the old thermostat back.

## 1. At your desk, with nothing on the terminals

- [ ] [The relay test](../../hardware/README.md#test-the-relays) passes on all four relays.
- [ ] `config.h` has `BENCH_MODE 0` and `RELAYS_ENABLED 1`, and the thermostat program is uploaded.
- [ ] The screen counts down from **5:00** and doesn't show "BENCH".
- [ ] After the countdown, set Heat well above the room temperature. The relays click and the screen says Heating.

## 2. Measure with the old thermostat still working

Take its cover off, but leave the wires connected. Measure **AC volts** from each terminal to **C**. Around 22 V is normal.

| Old thermostat set to | R | Y | G | O/B |
|---|---|---|---|---|
| Heat, running | 20-28 V | 20-28 V | 20-28 V | O-type: about 0 V. B-type: 20-28 V |
| Cool, running | 20-28 V | 20-28 V | 20-28 V | O-type: 20-28 V. B-type: about 0 V |

- [ ] The readings match one of the two valve types, and `VALVE_ON_IN_COOL` in `config.h` is set to match: `true` for O-type, `false` for B-type.
- [ ] Every wire is one of R, C, Y, G and O/B. If there is also AUX, E, W2 or Y2, or separate wires in RC and RH, this version isn't for your system.
- [ ] The wires are thin. Thick wires with wire nuts mean 120 or 240 V. Stop.

**Is it too cold outside to run the cooling?** Set the old thermostat to Cool, with the target **above** the room temperature. On many thermostats the O/B wire switches on without starting the compressor.

## 3. First power, without the ESP32

- [ ] Breaker off. R to C reads 0 V.
- [ ] Take a photo of the old wiring and label each wire with its letter. Remove the old thermostat and keep it as a backup.
- [ ] The ESP32 is **out** of its sockets. Connect only **R** and **C**.
- [ ] Breaker on. Measure **DC volts** between VIN and GND on the empty socket: **4.9 to 5.2 V**. Anything else can destroy the ESP32.
- [ ] Nothing gets hot, smells or buzzes.
- [ ] Breaker off again.

## 4. Install

- [ ] Plug in the ESP32, the right way round, with no USB cable.
- [ ] Connect the wires by the names printed on the board. S (spare) stays empty.
- [ ] Pull gently on each wire. No loose strands touch the next terminal.
- [ ] Breaker on. The screen counts down from 5:00. Nothing can start during this time.

## 5. First run: stay next to it

- [ ] Set Heat 1 or 2 degrees above the room temperature. The fan and the compressor start.
- [ ] After about 5 minutes the air is **warm**. If it's cold, switch to Off, turn off the breaker and check the valve type.
- [ ] Switch to Off. The compressor and the fan stop at once.
- [ ] Switch back to Heat. It waits about 5 minutes before it starts again. This protects the compressor.
- [ ] Wait for warmer weather before you test cooling. Many heat pumps shouldn't cool when it's cold outside.
- [ ] Look at it a few times during the first day.

## If something goes wrong

Turn off the breaker and put the old thermostat back, using your photo.

To change the software later: breaker off, pull the ESP32 out of its sockets, and only then connect USB.
