# Furnace + air conditioning

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it would start the air conditioner when you ask for heat, and the furnace when you ask for cooling.

![Wires: R, C, W, Y, G](../../images/wires/furnace-ac.svg)

## Is this your system?

- Warm air comes out of vents, from a furnace that burns gas, oil or propane, or uses electricity.
- The same vents blow cold air in summer.
- The old thermostat has wires in **W, Y and G**, and nothing in O/B.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes.** It uses three of the four relays.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| W | W/O/B | RLY1 | Heat |
| Y | Y | RLY2 | Air conditioner |
| G | G | RLY3 | Fan |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | W, plus G for an electric furnace |
| Cooling | Y, G |
| Fan only | G |

**What the code has to get right**

- A gas, oil or propane furnace runs its own fan while heating, so G stays off. An electric furnace often needs G on together with W. This has to be a setting.
- Heating and cooling can never be on together.
- Compressor protection as in the [heat pump version](../heat-pump/): 5 minutes of rest after every stop and after power-up.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
