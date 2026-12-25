# Heat pump + electric backup heat

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. Your backup heat would never turn on.

![Wires: R, C, Y, G, O/B, AUX](../../images/wires/heat-pump-aux.svg)

## Is this your system?

- A heat pump heats and cools, and electric heaters help on very cold days.
- The old thermostat has wires in **Y, G and O/B**, plus **AUX, W2 or E**. Sometimes the backup wire is in W or W1.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes, with one backup wire.** It uses all four relays. If AUX and E are two separate wires, the board is one relay short.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| O/B | W/O/B | RLY1 | Reversing valve |
| Y | Y | RLY2 | Compressor |
| G | G | RLY3 | Fan |
| AUX, W2 or W | S (spare) | RLY4 | Backup heat |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | Y, G |
| Heating, very cold | Y, G, AUX |
| Cooling | Y, G, O/B |
| Emergency heat | AUX, G |
| Fan only | G |

This is for an O-type valve. A B-type valve is on in heating instead of cooling.

**What the code has to get right**

- Everything the [heat pump version](../heat-pump/) already does.
- Backup heat costs much more to run, so it only joins when the heat pump can’t keep up.
- An emergency setting that heats without the compressor.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
