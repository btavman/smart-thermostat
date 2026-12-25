# Boiler + separate air conditioning

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. It has only one power input, and joining two power supplies can damage them.

![Wires: Rh, Rc, C, W, Y, G](../../images/wires/boiler-ac.svg)

## Is this your system?

- Radiators or floor heating in winter, cold air from vents in summer.
- The old thermostat has **separate wires in Rh and Rc**, with **no** metal jumper between those two terminals.
- If there is a jumper, or only one R wire, both parts share one power supply. Then the wiring is the same as [furnace + air conditioning](../furnace-ac/).

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**No.** All four relays share a single R. This needs a new board revision with separate Rh and Rc terminals.

## The plan

**Wires**

| Your wire | What it does |
|---|---|
| Rh | Power from the boiler |
| Rc | Power from the air conditioner |
| W | Boiler |
| Y | Air conditioner |
| G | Fan |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | Rh to W |
| Cooling | Rc to Y and G |
| Fan only | Rc to G |

**What the code has to get right**

- Rh and Rc must stay separate.
- Heating and cooling can never be on together.
- Compressor protection as in the [heat pump version](../heat-pump/): 5 minutes of rest after every stop and after power-up.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
