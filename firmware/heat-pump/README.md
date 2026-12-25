# Heat pump

> [!NOTE]
> **Available, version 1.0.** Tested in PC simulations and on the real board at a desk. The fan and the heating worked in the first test on a real heat pump. Cooling and long-term use haven't been tested on one yet.

![Wires: R, C, Y, G, O/B](../../images/wires/heat-pump.svg)

## Is this your system?

- One machine both heats and cools, and warm or cold air comes out of vents.
- The old thermostat has wires in **Y, G and O/B** (or O, or B), and nothing in AUX, E, W2 or Y2.
- Y is on while **heating**. If it isn’t, you have an air conditioner and not a heat pump.

Not a match? [Find your system](../../README.md#find-your-system).

## Where the wires go

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| R | R | - | 24 V power |
| C | C | - | 24 V power, return |
| O/B | W/O/B | RLY1 | Reversing valve |
| Y | Y | RLY2 | Compressor |
| G | G | RLY3 | Fan |
| - | S (spare) | RLY4 | Leave empty |

## What is on in each mode

| Mode | On |
|---|---|
| Heating | Y, G |
| Cooling | Y, G, O/B |
| Fan only | G |

This is for an **O-type** valve, which is on in cooling. If yours is **B-type**, on in heating, set `VALVE_ON_IN_COOL false` in [`config.h`](smart_thermostat/config.h). That option hasn’t been tested on real equipment yet.

## Install it

1. [Upload the software and test it at your desk](../README.md#installing-the-software)
2. [Check your wires and valve type](../README.md#before-you-install)
3. Follow the [installation checklist](install-checklist.md)
4. [Set up Wi-Fi and the room sensor](../README.md#using-it)

The code is in [`smart_thermostat/`](smart_thermostat/).
