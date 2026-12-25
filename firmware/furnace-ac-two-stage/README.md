# Two-stage furnace + air conditioning

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it would start the air conditioner when you ask for heat, and the furnace when you ask for cooling.

![Wires: R, C, W, Y, G, W2, sometimes Y2](../../images/wires/furnace-ac-two-stage.svg)

## Is this your system?

- The furnace has a low and a high setting, and sometimes the air conditioner does too.
- The old thermostat has a wire in **W2**, in **Y2**, or in both, and nothing in O/B.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Partly.** Four wires fit: W1, W2, Y1 and G. With Y2 as well, the board is one relay short.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| W1 (or W) | W/O/B | RLY1 | Low heat |
| W2 | S (spare) | RLY4 | High heat, together with W1 |
| Y1 (or Y) | Y | RLY2 | Low cooling |
| G | G | RLY3 | Fan |
| Y2, if there is one | none left | - | High cooling, together with Y1 |

**What is on in each mode**

| Mode | On |
|---|---|
| Heating, low | W1 |
| Heating, high | W1, W2 |
| Cooling, low | Y1, G |
| Cooling, high | Y1, Y2, G |
| Fan only | G |

**What the code has to get right**

- Start on low. Add the second stage only when the room is far from the target or isn’t warming up.
- Heating and cooling can never be on together.
- Compressor protection as in the [heat pump version](../heat-pump/): 5 minutes of rest after every stop and after power-up.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
