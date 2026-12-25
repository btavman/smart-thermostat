# Fan coil (condos and apartments)

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it would open the wrong water valves.

![Wires: R, C, W, Y, GL, GM, GH](../../images/wires/fan-coil.svg)

## Is this your system?

- The building sends hot or cold water to a unit in your home, and a fan blows air over it.
- The old thermostat usually has a switch for **low, medium and high** fan speed.
- **Check the voltage first.** Many fan coils run the thermostat on 120 V. Thick wires joined with wire nuts mean this board can never be used.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Partly.** It fits with one or two fan speeds, or with a single valve. Two valves and three fan speeds need five relays.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| W | W/O/B | RLY1 | Hot water valve |
| Y | Y | RLY2 | Cold water valve |
| GL | G | RLY3 | Fan, low |
| GM | S (spare) | RLY4 | Fan, medium |
| GH | none left | - | Fan, high |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating | W and one fan speed |
| Cooling | Y and one fan speed |

**What the code has to get right**

- Only one fan speed at a time.
- Some buildings have a single valve and switch the whole building between hot and cold water. The code then needs to know the season.
- Heating and cooling can never be on together.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
