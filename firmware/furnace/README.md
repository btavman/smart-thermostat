# Furnace only

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it wouldn’t heat when you ask for heat, and it would start the furnace when you ask for cooling.

![Wires: R, C, W, sometimes G](../../images/wires/furnace.svg)

## Is this your system?

- Warm air comes out of vents, but there is no central air conditioning.
- The old thermostat has a wire in **W**, sometimes also in **G**, and nothing in Y or O/B.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes, if there is a C wire.** Many older heat-only homes have just R and W. The board gets its power from R and C, so without C it can’t run.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| W | W/O/B | RLY1 | Heat |
| G, if there is one | G | RLY3 | Fan |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | W |
| Fan only | G |

**What the code has to get right**

- A gas, oil or propane furnace runs its own fan while heating. An electric furnace often needs G on together with W. This has to be a setting.
- Hide the Cool page.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
