# Central air conditioning only

> [!IMPORTANT]
> **Planned. There is no code here yet.** Please don’t install the heat pump version instead. On this system it would start the air conditioner when you ask for heat.

![Wires: R, C, Y, G](../../images/wires/ac-only.svg)

## Is this your system?

- Cold air comes out of vents, but this thermostat doesn’t control any heating.
- The old thermostat has wires in **Y and G**, and nothing in W or O/B.

Not a match? [Find your system](../../README.md#find-your-system).

## Does the Rev 1 board fit?

**Yes.** It uses two of the four relays.

## The plan

**Where the wires will go**, with R and C on their own terminals

| Your wire | Board terminal | Relay | What it does |
|---|---|---|---|
| Y | Y | RLY2 | Air conditioner |
| G | G | RLY3 | Fan |

**What is on in each mode**

| Mode | On |
|---|---|
| Cooling | Y, G |
| Fan only | G |

**What the code has to get right**

- Hide the Heat page.
- Compressor protection as in the [heat pump version](../heat-pump/): 5 minutes of rest after every stop and after power-up.

Only the switching rules in [`control.cpp`](../heat-pump/smart_thermostat/control.cpp) and the pages that don’t apply need to change. The screen, phone page, Wi-Fi and [room sensor](../room_sensor/) can stay the same.
