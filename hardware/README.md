# Hardware

Everything you need to make the thermostat: two circuit boards and the 3D printed parts.

![The thermostat on the wall without its cover](images/installed-open.jpg)

**[What it costs](#what-it-costs)** · **[Main board](#main-board)** · **[Room sensor board](#room-sensor-board)** · **[3D printed parts](#3d-printed-parts)** · **[Putting it together](#putting-it-together)**

> [!WARNING]
> The main board connects to your heating and cooling system. It's for **24 V systems only**. Check that [your system](../README.md#find-your-system) is supported before you order anything.

## What it costs

This is what the first one cost, in Canadian dollars. The boards came in packs of five.

| Part | Cost |
|---|---|
| Circuit boards, five of each | $18 |
| Components, enough for five thermostats | $57 |
| Shipping | $45 |
| ESP32 | $10 |
| Round screen | $13 |
| Temperature and humidity module | $3 |
| ESP32-C3 for the room sensor | $8 |
| 3D printed parts | $3 |
| **Total for one** | **about $157** |
| **Each, if you build five** | **about $62** |

## Main board

![Main board, top side](images/main-board.png)

115 × 77 mm, two layers.

| File | What it's for |
|---|---|
| [`main-board-schematic.pdf`](main-board/main-board-schematic.pdf) | The circuit diagram |
| [`main-board-gerber.zip`](main-board/main-board-gerber.zip) | Upload this to a circuit board manufacturer |
| [`main-board-bom.csv`](main-board/main-board-bom.csv) | Parts list, for ordering the components |
| [`main-board-pick-and-place.csv`](main-board/main-board-pick-and-place.csv) | Part positions, only needed if the manufacturer solders the parts |
| [`main-board-easyeda-schematic.json`](main-board/main-board-easyeda-schematic.json) and [`main-board-easyeda-layout.json`](main-board/main-board-easyeda-layout.json) | The source files, if you want to change the board. They open in [EasyEDA](https://easyeda.com) Standard, from the File menu |

<details>
<summary><b>Parts on the main board</b></summary>

<br>

| Label | What it is | Qty | Part number | LCSC |
|---|---|---|---|---|
| C1 | 220 µF | 1 | ERS1JM221G16OT | C106670 |
| C2, C3, C4 | 2.2 µF | 3 | CL31B225KCHSNNE | C170101 |
| C7, C8, C9 | 22 µF | 3 | CL31A226KOHNNNE | C90146 |
| CN1 | Terminal block, 6 wires | 1 | MX250-3.5-06P-A-GY01-Cu-A | C7467032 |
| D1 | Bridge rectifier | 1 | MB10S | C2892679 |
| D2 | Surge protection diode | 1 | SMBJ45A | C10223 |
| F1 | Resettable fuse | 1 | MF-R050 | C208476 |
| H1 | 4-pin header | 1 | PZ254V-11-04P | C2691448 |
| H2 | 10-pin header | 1 | PZ254V-11-10P | C492409 |
| L1 | 33 µH | 1 | SMDRI127-330MT | C9400 |
| RLY1, RLY2, RLY3, RLY4 | Relay, 5 V | 4 | G5NB-1A-E-DC5V | C48746 |
| SW1 | Rotary encoder with button | 1 | EC11E15244B2 | C470754 |
| U1 | 24 V to 5 V converter | 1 | LMR38010SDDAR | C5219310 |
| U2, U3 | 15-pin socket | 2 | ZX-PM2.54-1-15PY | C7499333 |
| U4 | Relay driver | 1 | ULN2003ADR | C7512 |
| C5, C10, C11, C12, C13, C6 | 100 nF | 6 | CL31B104KCFNNNE | C1945 |
| R1, R4 | 100 kΩ | 2 | 1206W4F1003T5E | C17900 |
| R2 | 8.2 kΩ | 1 | 1206W4F8201T5E | C18027 |
| R5 | 24.9 kΩ | 1 | 1206W4F2492T5E | C18000 |
| R6, R7 | 4.7 kΩ | 2 | 1206W4F4701T5E | C17936 |
| R8, R9, R10 | 10 kΩ | 3 | 1206W4F1002T5E | C17902 |
| R3 | 64.9 kΩ | 1 | 1206W4F6492T5E | C422494 |

</details>

**Parts that aren't in the parts list**

| Part | Notes |
|---|---|
| ESP32 DevKit V1 (WROOM, 30 pins) | Plugs into U2 and U3 |
| 2.1" round screen, 360 × 360, SPI, GC9B72 driver | Plugs onto H2. Needs a female header |
| AHT20 temperature and humidity module | Connects to H1. Match the pin names on the board (SCL, GND, SDA, 3V3), because modules differ. An AHT20 + BMP280 module works too |
| Extra long male pins, 10 in a row | For H2, instead of the short ones in the parts list. The screen sits on top and the ESP32 goes under it |

**Soldering tips**

- The resistors and most capacitors are size 1206, which is large enough to solder by hand.
- **U1** is the hard one, because it has a pad underneath. A hot air gun helps. By hand, you can feed solder through the four small holes under it.
- **C1** has a positive and a negative side. Match them to the marks on the board.
- Check for a steady 5 V from VIN to GND **before** you plug in the ESP32.

| The finished board | Checking for 5 V |
|---|---|
| ![The soldered main board with its ESP32](images/main-board-photo.jpg) | ![A multimeter reading 5 V on the board, without the ESP32](images/check-5v.jpg) |

### Test the relays

This small program switches one relay at a time, so you can find soldering mistakes before the board goes near your heating system.

1. Leave all six wire terminals **empty**.
2. With the ESP32 **outside** the board, upload [`relay_test`](../firmware/relay_test/) from the Arduino IDE. The board type is ESP32 Dev Module, and there is no library to install.
3. Unplug USB, put the ESP32 in its sockets, and plug USB in again.
4. Open the Serial Monitor at 115200 baud. Each relay should click on for 5 seconds, in this order: W/O/B, Y, G, S. The screen stays dark.
5. To check the contacts too, set a multimeter to continuity and measure from **R** to the terminal named in the Serial Monitor. It should beep only while that relay is on.

Then upload the thermostat program again.

## Room sensor board

![Room sensor board, top and bottom](images/room-sensor-board.png)

This one is optional. It's 15 × 15 mm and lets the thermostat follow the temperature of another room.

| File | What it's for |
|---|---|
| [`room-sensor-board-gerber.zip`](room-sensor-board/room-sensor-board-gerber.zip) | Upload this to a circuit board manufacturer |
| [`room-sensor-board-bom.csv`](room-sensor-board/room-sensor-board-bom.csv) | Parts list |
| [`room-sensor-board-pick-and-place.csv`](room-sensor-board/room-sensor-board-pick-and-place.csv) | Part positions |
| [`room-sensor-board-easyeda-schematic.json`](room-sensor-board/room-sensor-board-easyeda-schematic.json) and [`room-sensor-board-easyeda-layout.json`](room-sensor-board/room-sensor-board-easyeda-layout.json) | The source files, if you want to change the board. They open in [EasyEDA](https://easyeda.com) Standard, from the File menu |

<details>
<summary><b>Parts on the room sensor board</b></summary>

<br>

| Label | What it is | Qty | Part number | LCSC |
|---|---|---|---|---|
| C1 | 100 nF | 1 | CL31B104KCFNNNE | C1945 |
| H1 | 5-pin header | 1 | PZ254V-11-05P | C492404 |
| R1, R2 | 4.7 kΩ | 2 | 1206W4F4701T5E | C17936 |
| R3 | 10 kΩ | 1 | 1206W4F1002T5E | C17902 |
| U1 | Temperature sensor | 1 | TMP1075DGKR | C2864807 |

</details>

![The room sensor on a breadboard](images/room-sensor-photo.jpg)

It also needs an **ESP32-C3 Super Mini**, powered by USB:

| Sensor board | ESP32-C3 |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | GPIO6 |
| SCL | GPIO7 |
| Alert | Not connected |

## 3D printed parts

![The six 3D printed parts](images/3d-parts.png)

Print the **STL** files. Open the **STEP** files if you want to change a part. Click an STL to turn it around in your browser.

| Part | Size | Files |
|---|---|---|
| Base | 178 × 100 × 33 mm | [STL](3d-parts/Base.STL) · [STEP](3d-parts/Base.STEP) |
| Face plate | 178 × 100 × 7 mm | [STL](3d-parts/Face_plate.STL) · [STEP](3d-parts/Face_plate.STEP) |
| Retainer ring, holds the screen in the face plate | 77 × 70 × 6 mm | [STL](3d-parts/Retainer_ring.STL) · [STEP](3d-parts/Retainer_ring.STEP) |

Then pick one knob:

| Knob | Size | Files |
|---|---|---|
| Knob, with ridges | 63 × 63 × 28 mm | [STL](3d-parts/Knob.STL) · [STEP](3d-parts/Knob.STEP) |
| Donut | 61 × 61 × 28 mm | [STL](3d-parts/Knob_donut.STL) · [STEP](3d-parts/Knob_donut.STEP) |
| Flat | 61 × 61 × 21 mm | [STL](3d-parts/Knob_flat.STL) · [STEP](3d-parts/Knob_flat.STEP) |

**Print settings:** PLA, 0.12 mm layers and 20% infill. The infill isn't critical.

**To hold the board** you need three M3 brass inserts and three M3 × 6 mm screws. The holes for the inserts are 3.9 mm wide and 3.5 mm deep. The base has four of them, but the board only uses three, so the bottom one stays empty.

## Putting it together

1. Solder the main board and check for 5 V, as described above.
2. [Install the software](../firmware/README.md#installing-the-software) on the ESP32 while it's **outside** the board, then [test the relays](#test-the-relays) and the thermostat at your desk.
3. Press the brass inserts into the base with a hot soldering iron, and check that everything fits before you go to the wall.
4. Follow [Before you install](../firmware/README.md#before-you-install). It covers the measurements and **switching off the breaker**.
5. Screw the base to the wall. Cover the wall screws with foam, so they can't touch the pins of the board.
6. Screw in the board and connect the wires.
7. Put the screen and the retainer ring into the face plate, then attach the face plate and the knob. The pins on the board slide into the header on the screen.

| Brass inserts (step 3) | Base on the wall, with foam over the screws (step 5) | Screen in the face plate, before the ring goes on (step 7) |
|---|---|---|
| ![Pressing a brass insert into the base](images/inserts.jpg) | ![The base on the wall](images/wall-base.jpg) | ![The back of the face plate with the screen in it](images/screen-ring.jpg) |

## License

Copyright (c) 2026 The Smart Thermostat authors

Everything in this folder is released under the [CERN Open Hardware Licence Version 2 - Permissive](LICENSE) (CERN-OHL-P-2.0). You may make, change, share and sell it, as long as you keep the notices. It comes without any warranty.
