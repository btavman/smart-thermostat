# Boiler (radiators or floor heating)

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it wouldn’t heat when you ask for heat, and it would start the boiler when you select cooling.

![Wires: R, C, W](../../images/wires/boiler.svg)

## Is this your system?

- Hot water or steam heats the rooms through radiators or the floor. No air comes out of vents.
- The old thermostat has a wire in **W**, and nothing in Y, G or O/B.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes, if there is a C wire.** Many boilers have only two wires, R and W. The board gets its power from R and C, so without C it can’t run.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| W | W/O/B | RLY1 | Boiler, pump or zone valve |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | W |

**What the code has to get right**

- Radiators and floors react slowly and stay warm after the boiler stops, so the code needs longer cycles than for a furnace.
- Hide the Cool and Fan pages.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
