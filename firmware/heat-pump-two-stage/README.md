# Two-stage heat pump

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. It would only ever use the low speed, and never the backup heat.

![Wires: R, C, Y, G, O/B, Y2, sometimes AUX](../../images/wires/heat-pump-two-stage.svg)

## Is this your system?

- The heat pump has a low and a high speed. Ground-source (geothermal) heat pumps are often this type.
- The old thermostat has wires in **Y or Y1, Y2, G and O/B**, and often also **AUX**.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Partly.** Four wires fit: Y1, Y2, G and O/B. With AUX as well, the board is one relay short.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| O/B | W/O/B | RLY1 | Reversing valve |
| Y1 (or Y) | Y | RLY2 | Compressor, low |
| Y2 | S (spare) | RLY4 | Compressor, high, together with Y1 |
| G | G | RLY3 | Fan |
| AUX, if there is one | none left | - | Backup heat |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating, low | Y1, G |
| Heating, high | Y1, Y2, G |
| Heating, very cold | Y1, Y2, G, AUX |
| Cooling, low | Y1, G, O/B |
| Cooling, high | Y1, Y2, G, O/B |
| Fan only | G |

This is for an O-type valve. A B-type valve is on in heating instead of cooling.

**What the code has to get right**

- Everything the [heat pump version](../heat-pump/) already does.
- Start on low, then high, and use backup heat last.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
