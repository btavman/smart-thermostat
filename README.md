# Smart Thermostat

An open source thermostat for **24 V** heating and cooling systems, built around an ESP32. It has a knob and a round screen, a page you open on your phone, and an optional wireless sensor for another room. Everything runs on your own Wi-Fi, with no cloud and no account.

![The finished thermostat on a wall](images/thermostat.jpg)

**[Find your system](#find-your-system)** · **[Install it](firmware/README.md#installing-the-software)** · **[How it works](firmware/README.md#how-the-system-works)** · **[Build it](hardware/)** · **[Safety](firmware/README.md#safety-features)**

## Find your system

Different systems need different code, so start here. **Only the heat pump version is available today.** The others are planned.

### 1. Check that it’s a 24 V system

Take the cover off your old thermostat, but leave the wires connected.

- **Thin wires in small terminals with letters** (R, C, W, Y, G...): probably 24 V. Go on to step 2.
- **Thick wires joined with wire nuts:** this is 120 or 240 V. **Stop. This project can never be used there.**

### 2. Look at which terminals have a wire

Go by the **letters**, not the wire colours. Ignore wires that aren’t connected to anything.

> [!IMPORTANT]
> **Is one terminal labelled `W/O/B`?** Then the letters alone can’t tell you which system you have. Set the old thermostat to Heat, wait until the heat is running, and measure AC volts from **Y** to **C**. About 24 V means it’s a heat pump, so read that wire as O/B. About 0 V means it isn’t, so read it as W.

In the pictures, a filled terminal has a wire, and a dashed one has a wire in some homes.

#### There is a wire in O/B, O or B: you have a heat pump

| Your wires | Your system | Status |
|---|---|---|
| <img src="images/wires/heat-pump.svg" alt="Wires: R, C, Y, G, O/B" width="348"> | **[Heat pump](firmware/heat-pump/)** | ✅ **Available** |
| <img src="images/wires/heat-pump-aux.svg" alt="Wires: R, C, Y, G, O/B, AUX" width="348"> | [Heat pump + electric backup heat](firmware/heat-pump-aux/) | 🕓 Planned |
| <img src="images/wires/heat-pump-dual-fuel.svg" alt="Wires: R, C, Y, G, O/B, AUX" width="348"> | [Heat pump + furnace (dual fuel)](firmware/heat-pump-dual-fuel/) | 🕓 Planned |
| <img src="images/wires/heat-pump-two-stage.svg" alt="Wires: R, C, Y, G, O/B, Y2, sometimes AUX" width="348"> | [Two-stage heat pump](firmware/heat-pump-two-stage/) | 🕓 Planned |

The backup heat wire can be called AUX, W2 or E. If a furnace that burns gas, oil or propane provides that heat, you have dual fuel.

#### There is no wire in O/B, O or B: you have a furnace, boiler or air conditioner

| Your wires | Your system | Status |
|---|---|---|
| <img src="images/wires/furnace-ac.svg" alt="Wires: R, C, W, Y, G" width="348"> | [Furnace + air conditioning](firmware/furnace-ac/) | 🕓 Planned |
| <img src="images/wires/furnace.svg" alt="Wires: R, C, W, sometimes G" width="348"> | [Furnace only](firmware/furnace/) | 🕓 Planned |
| <img src="images/wires/boiler.svg" alt="Wires: R, C, W" width="348"> | [Boiler (radiators or floor heating)](firmware/boiler/) | 🕓 Planned |
| <img src="images/wires/ac-only.svg" alt="Wires: R, C, Y, G" width="348"> | [Central air conditioning only](firmware/ac-only/) | 🕓 Planned |
| <img src="images/wires/furnace-ac-two-stage.svg" alt="Wires: R, C, W, Y, G, W2, sometimes Y2" width="348"> | [Two-stage furnace + air conditioning](firmware/furnace-ac-two-stage/) | 🕓 Planned |
| <img src="images/wires/boiler-ac.svg" alt="Wires: Rh, Rc, C, W, Y, G" width="348"> | [Boiler + separate air conditioning](firmware/boiler-ac/) | 🕓 Planned |
| <img src="images/wires/fan-coil.svg" alt="Wires: R, C, W, Y and three fan speeds" width="348"> | [Fan coil (condos and apartments)](firmware/fan-coil/) | 🕓 Planned |

### 3. Open the folder

Each folder tells you how to recognise the system, where every wire goes, and whether the current board fits it.

> [!WARNING]
> **Don’t install the version for another system.** On a furnace with air conditioning, the heat pump version would start the air conditioner when you ask for heat.

<details>
<summary><b>I don’t see my system</b></summary>

<br>

| What you have | Why it isn’t here |
|---|---|
| Electric baseboards or other thick-wire heaters | They run on 120 or 240 V |
| Ductless mini-split with a remote control | It doesn’t use thermostat wires |
| Gas fireplace or wall heater with two wires (TH, TP) | Many make their own tiny voltage and have no 24 V supply |
| Only data wires (A, B or 1, 2, 3, 4) | The manufacturer’s own language. Some of these units also have normal 24 V terminals |

</details>

## How common is each system?

**About 83 in 100 US homes have a type of system that normally uses a 24 V thermostat.** A furnace with central air conditioning is the most common one.

![100 houses. 70 have a 24 V furnace, boiler or air conditioner, 13 have a heat pump, 10 have a system that isn’t 24 V and 7 have no thermostat to replace.](images/homes.png)

<details>
<summary><b>The same numbers, with a folder for each system</b></summary>

<br>

| System | US homes | Folder |
|---|---|---|
| Gas or oil furnace + central AC | 37.6% | [`furnace-ac`](firmware/furnace-ac/) or [`furnace-ac-two-stage`](firmware/furnace-ac-two-stage/) |
| Furnace, no central AC | 13.4% | [`furnace`](firmware/furnace/) |
| Air-source heat pump | 12.0% | [`heat-pump`](firmware/heat-pump/), [`heat-pump-aux`](firmware/heat-pump-aux/), [`heat-pump-dual-fuel`](firmware/heat-pump-dual-fuel/) or [`heat-pump-two-stage`](firmware/heat-pump-two-stage/) |
| Electric furnace + central AC | 9.2% | [`furnace-ac`](firmware/furnace-ac/) or [`furnace-ac-two-stage`](firmware/furnace-ac-two-stage/) |
| Boiler with radiators or floor heating | 5.8% | [`boiler`](firmware/boiler/) |
| Central AC only | 2.6% | [`ac-only`](firmware/ac-only/) |
| Boiler + separate central AC | 1.7% | [`boiler-ac`](firmware/boiler-ac/) |
| Ground-source heat pump | 1.0% | Not planned yet |
| Not 24 V, or no thermostat | 16.6% | Not covered |

</details>

The numbers were worked out from the public data of the [EIA Residential Energy Consumption Survey 2020](https://www.eia.gov/consumption/residential/data/2020/index.php?view=microdata). The survey records equipment, not wiring, so some of these homes may use a brand’s own data wires instead of 24 V. It doesn’t count fan coils separately.

## What’s in this repository

| Folder | What it is |
|---|---|
| [`hardware/`](hardware/) | Circuit boards, parts lists and 3D printed parts |
| [`firmware/`](firmware/) | The full guide: installing, wiring, settings and safety |
| [`firmware/heat-pump/`](firmware/heat-pump/) | The thermostat code that is available now |
| [`firmware/room_sensor/`](firmware/room_sensor/) | Code for the optional wireless room sensor. It works with every system |
| [`firmware/relay_test/`](firmware/relay_test/) | A small test program, to check the relays before you connect any wires |
| Other folders in `firmware/` | One page for each planned system, without code yet |

## Before you build one

This controls real heating and cooling equipment, so a mistake can damage it. Version 1.0 has been tested in simulations and at a desk. The fan and the heating worked in the first test on a real heat pump. Cooling and long-term use haven’t been tested on one yet. Read [Before you install](firmware/README.md#before-you-install), keep your old thermostat, and use it at your own risk.

The parts for one thermostat with a room sensor cost [about 157 Canadian dollars](hardware/README.md#what-it-costs), or about 62 each if you build five.

## Help add a system

If you have one of the planned systems and know some C++, its folder lists what the code has to do. Almost all of it goes in one small file, [`control.cpp`](firmware/heat-pump/smart_thermostat/control.cpp), which can be tested on a PC without any hardware.

## License

The firmware is released under the [MIT License](firmware/LICENSE). The circuit boards, 3D parts and everything else in `hardware/` are released under [CERN-OHL-P v2](hardware/LICENSE). Both let you use, change, share and sell your own version, as long as you keep the license and copyright notices.
