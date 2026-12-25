# Heat pump + furnace (dual fuel)

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. The furnace would never start, even when it’s too cold for the heat pump.

![Wires: R, C, Y, G, O/B, AUX](../../images/wires/heat-pump-dual-fuel.svg)

## Is this your system?

- A heat pump works in mild weather, and a gas, oil or propane furnace takes over when it gets cold.
- The wires look the same as for [electric backup heat](../heat-pump-aux/): **Y, G and O/B**, plus **W2 or AUX**. The difference is that you have a furnace that burns fuel.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes.** It uses all four relays. It also needs an outdoor temperature, from a sensor or the internet.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| O/B | W/O/B | RLY1 | Reversing valve |
| Y | Y | RLY2 | Compressor |
| G | G | RLY3 | Fan |
| W2 or AUX | S (spare) | RLY4 | Furnace |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating, mild weather | Y, G |
| Heating, cold weather | W2 |
| Cooling | Y, G, O/B |
| Fan only | G |

This is for an O-type valve. A B-type valve is on in heating instead of cooling.

**What the code has to get right**

- Everything the [heat pump version](../heat-pump/) already does.
- The heat pump and the furnace must not heat at the same time.
- It has to know the outdoor temperature to choose between them.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
