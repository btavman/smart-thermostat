# Smart thermostat firmware

Software for an ESP32 thermostat that replaces the wall thermostat of a 24 VAC HVAC system. You control it with a knob and round screen, or from a phone on the same Wi-Fi. An optional wireless sensor can report the temperature of another room.

Everything runs locally. There is no cloud, no account and no app to install.

![Thermostat screens](images/screens.png)

**Version 1.0**, written for the Smart Thermostat Rev 1 mainboard. Tested with PC simulations and on the real board at a desk. The fan and the heating worked in the first test on a real heat pump. Cooling and long-term use haven't been tested on one yet.

> [!WARNING]
> This controls real heating and cooling equipment. A wrong setting or wrong wiring can damage it. Use it at your own risk, follow [Before you install](#before-you-install), and keep your old thermostat as a backup.

## Which HVAC systems does it work with?

Not sure what you have? [Find your system](../README.md#find-your-system) by looking at the wires on your old thermostat.

| Your system | Supported? | What to use |
|---|---|---|
| Heat pump, O-type valve (O/B wire on in **cooling**) | Yes. This is the system it was built for | [`heat-pump`](heat-pump/), no changes |
| Heat pump, B-type valve (O/B wire on in **heating**) | In the code and tested on a PC, not yet on real equipment | [`heat-pump`](heat-pump/), with `VALVE_ON_IN_COOL false` in `config.h` |
| Heat pump with backup heat (AUX, E or W2 wire) | Not yet | Planned: [`heat-pump-aux`](heat-pump-aux/), [`heat-pump-dual-fuel`](heat-pump-dual-fuel/) |
| Two-stage systems (Y2 or W2 wire) | Not yet | Planned: [`heat-pump-two-stage`](heat-pump-two-stage/), [`furnace-ac-two-stage`](furnace-ac-two-stage/) |
| Furnace or boiler, with or without air conditioning (W wire) | **Not yet. Do not use the heat pump version** | Planned: [`furnace-ac`](furnace-ac/), [`furnace`](furnace/), [`boiler`](boiler/), [`boiler-ac`](boiler-ac/) |
| Air conditioning only, or a 24 V fan coil | **Not yet. Do not use the heat pump version** | Planned: [`ac-only`](ac-only/), [`fan-coil`](fan-coil/) |
| Baseboard or other 120/240 V heating (thick wires) | **Never.** The board is for 24 VAC only | - |

Why the version matters: a heat pump heats by running its **compressor** (Y). On a system with a furnace and an air conditioner, Y is the air conditioner. The heat pump version would switch on the cooling when you ask for heat.

## What is in this folder

| Folder | Runs on | Purpose |
|---|---|---|
| `heat-pump/smart_thermostat/` | ESP32 DevKit V1 (WROOM, 30 pins) on the mainboard | The thermostat, for heat pumps |
| `room_sensor/` | ESP32-C3 Super Mini | Optional wireless room sensor. It only reports a temperature, so it's the same for every HVAC system |
| `relay_test/` | The same ESP32 as the thermostat | Switches the relays one at a time, to [check the board](../hardware/README.md#test-the-relays) before you connect any wires |
| All other folders | - | One page for each planned HVAC system, without code yet |

## How the system works

```mermaid
flowchart LR
  A[AHT20 sensor<br>temperature, humidity] -->|I2C| T
  R[Room sensor<br>ESP32-C3 + TMP1075] -->|ESP-NOW, every 2 min| T
  K[Knob and button] --> T
  P[Phone browser] <-->|home Wi-Fi| T
  T[ESP32 thermostat] --> S[Round screen]
  T --> D[ULN2003 driver] --> L[Relays] --> H[HVAC wires<br>Y, G, W/O/B]
```

The program repeats the same round many times per second:

1. Reads the knob, the phone's requests and the sensors.
2. Picks the temperature to use: the thermostat's own sensor, the room sensor, or the average of both.
3. Decides whether heating or cooling is needed, and whether it's **safe** to start or stop now.
4. Sets the relays, then updates the screen.

The web server runs separately, on the ESP32's other core. Heating and cooling keep working when Wi-Fi is down.

### What the relays do

| | W/O/B (valve) | Y (compressor) | G (fan) |
|---|---|---|---|
| Heating | off | **on** | **on** |
| Cooling | **on** | **on** | **on** |
| Heat mode, waiting | off | off | off |
| Cool mode, waiting | **on** | off | off |
| Off | off | off | off |

With the fan set to On instead of Auto, G is always on. After a stop or a mode change, the valve only moves once the compressor has rested for 5 minutes.

This is for an O-type valve. A B-type valve is on in Heat mode and off in Cool mode. The fourth relay (SPARE) is always off.

### When it starts and stops

With a target of 21 °C, heating starts at 20.5 °C and stops at 21 °C. Cooling works the same way in the other direction. The 0.5 °C gap prevents constant switching. Targets can be set from 16 to 30 °C, or the same range in °F.

## Safety features

| Protection | What it does |
|---|---|
| Relays off at start | The first thing the program does is switch every relay off |
| 5-minute wait after power-up | Nothing starts for 5 minutes, in case the compressor was running just before a power cut |
| 5 minutes off | After every stop, the compressor rests for at least 5 minutes |
| 5 minutes on | Once started, it runs for at least 5 minutes. Off, a mode change or a fault still stops it at once |
| Valve order | The valve only moves while the compressor is off and has rested. The compressor starts 5 seconds later |
| Heat **or** cool | There is one mode at a time, so the two can never run together |
| Temperature cutoffs | Heating stops at 32 °C and cooling stops at 14 °C, whatever the target is. The thermostat's own sensor always counts, even when the room sensor is in control |
| Sensor failure | Damaged or impossible readings are ignored. If the room sensor is silent for 10 minutes, the thermostat's own sensor takes over. With no usable temperature, heating and cooling stop |
| Watchdog | If the program freezes for 8 seconds, the ESP32 restarts, with the relays off and the 5-minute wait |
| Build check | The code doesn't compile for the wall if someone shortens the compressor waits |

These rules are in one small file, [`control.cpp`](heat-pump/smart_thermostat/control.cpp). They were tested on a PC with random inputs and a simulated 400 days, including power cuts and failing sensors.

Software can't protect against a relay contact that sticks closed. Your HVAC unit's own safety switches must stay in place.

## Using it

**Knob:** turn to move between pages, press to select. The pages are Home, Heat, Cool, Off, Fan and Settings. After 15 seconds without input it returns to Home.

**Settings:** Units, Brightness, Dimmed, Dim after, Correction, Knob, Temperature from, Room sensor, Wi-Fi, System info, Factory reset.

**Wi-Fi setup**
1. Choose **Settings > Wi-Fi > Set up**. The thermostat opens its own temporary network with a new password each time.
2. Scan the code on the screen with your phone and pick your home network (2.4 GHz only).
3. Then open `http://thermostat.local`, or scan the new code on the screen.

**Room sensor pairing**
1. On the thermostat, choose **Settings > Room sensor > Pair**.
2. Press RESET on the room sensor. A new sensor pairs by itself. To pair one that was already paired, press BOOT while its light blinks slowly.
3. In **Settings > Temperature from**, choose Thermostat, Room sensor or Average.

The room sensor sleeps between readings and is powered by USB.

## Installing the software

You need the [Arduino IDE](https://www.arduino.cc/en/software) with the **esp32** boards package by Espressif (tested with 3.3.11).

| | Thermostat | Room sensor |
|---|---|---|
| Open | `heat-pump/smart_thermostat/smart_thermostat.ino` | `room_sensor/room_sensor.ino` |
| Board | ESP32 Dev Module | Nologo ESP32C3 Super Mini |
| Library to install | **GFX Library for Arduino** (tested with 1.7.0) | none |
| Uploading | Program the ESP32 **outside** the mainboard | Hold BOOT, tap RESET, release BOOT, then upload |

**Test at your desk first.** Set `BENCH_MODE 1` in `config.h` and leave the HVAC terminals **empty**. The 5-minute waits become 10 seconds and the screen shows "BENCH". Set it back to `0` and upload again before installing. The screen must then count down from 5:00.

`config.h` holds all the options: valve type, temperature limits, waits and screen direction. Pins are in `pins.h`.

## Before you install

These are the main steps. For a heat pump, there is also a [checklist](heat-pump/install-checklist.md) you can follow on the day.

> [!CAUTION]
> Never connect USB while the 24 VAC wires are connected. The board isn't isolated from the HVAC wiring, and this can destroy your computer and the ESP32. To update the software, switch off the breaker, pull the ESP32 out of its sockets and program it on its own.

1. **Check the wires.** You need R, C, Y, G and O/B. Without a **C** wire the board gets no power. If there are other wires (AUX, E, W2, Y2), this version isn't for your system.
2. **Measure with the old thermostat still connected.** Use AC volts, from each terminal to C. "24 V" systems normally read 20-28 V.

   | Old thermostat set to | Y | G | O/B |
   |---|---|---|---|
   | Heat, running | 20-28 V | 20-28 V | O-type: about 0 V. B-type: 20-28 V |
   | Cool, running | 20-28 V | 20-28 V | O-type: 20-28 V. B-type: about 0 V |

   Set `VALVE_ON_IN_COOL` to match. If your readings fit neither type, don't install.
3. **Switch off the HVAC breaker** and check that R to C reads 0 V. Take a photo of the old wiring.
4. **Connect** R, W/O/B, Y, G and C. Leave SPARE empty.
5. **Switch on and stay nearby.** After the 5-minute countdown, try heating. If the air is cold, switch to Off, turn off the breaker and check the valve type.

## Privacy and security

- Nothing is sent to the internet. The phone page works only on your home network.
- The page has **no password**. Anyone on your Wi-Fi can change the temperature, so don't forward it to the internet.
- The page uses plain HTTP, which is not encrypted beyond your Wi-Fi's own encryption.
- Your Wi-Fi name and password are stored unencrypted on the ESP32. Use **Factory reset** before giving the board away.
- Room sensor readings are signed, so other devices can't fake a temperature. The key is sent once, unprotected, during pairing.

## For developers

| File | Contents |
|---|---|
| `smart_thermostat.ino` | Start-up, main loop, relay outputs, saved settings |
| `config.h`, `pins.h` | Options, limits and pins |
| `control.h/.cpp` | Heating, cooling and compressor protection |
| `ui.h/.cpp`, `canvas.h`, `assets.h` | Screens, knob, drawing, fonts and icons |
| `wifi_link.h/.cpp`, `web_api.h/.cpp` | Wi-Fi setup, web server, and what the phone may read and change |
| `room_link.h/.cpp`, `room_info.h`, `room_proto.h` | Room sensor. `room_proto.h` must be identical in both sketches |
| `aht20.h`, `encoder.h`, `Arduino_GC9B72.h/.cpp` | Sensor, knob and screen drivers |
| `tools/` | Python scripts that generate `web_pages.h` (from `tools/web/`) and `assets.h` |

`control.cpp`, `ui.cpp` and `web_api.cpp` don't use any Arduino code, so they can be tested on a PC.

**Adding another HVAC system.** The rules for *when* to switch each wire are all in `control.cpp`. A furnace with air conditioning would need W for heat, Y and G for cooling, and its own waits. The screen, phone page, Wi-Fi and room sensor can stay the same.

**Phone page API.** `GET /api/state` returns everything as JSON. `POST /api/set` changes settings, for example `mode=heat&heat=21.5` (always °C). Changes need the header `X-Thermostat: 1`.

## License

The firmware is released under the [MIT License](LICENSE): you may use, change and share it, and it comes without any warranty. The parts below keep their own licenses.

### Third-party code

| Part | Author | License |
|---|---|---|
| `Arduino_GC9B72.h/.cpp` (screen driver) | [MaliosDark](https://github.com/MaliosDark/Arduino_GC9B72) | MIT, included |
| GFX Library for Arduino (installed separately) | Moon On Our Nation | BSD |
| Aileron font (in `assets.h`) | Sora Sagano | CC0 |
