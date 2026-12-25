# adb-pico: a Raspberry Pi Pico as an ADB keyboard

Lets a computer with USB type on an old Mac with an ADB port. We use it to control a PowerBook 1400 from another room: choosing a
system in the boot menu, logging in, restarting Mac OS.

    computer --USB--> Pico (RP2040) --> level shifter (BSS138, 3.3 V / 5 V) --> ADB port

## Wiring

| Pico | Shifter, low side | Shifter, high side | ADB (mini-DIN 4) |
|---|---|---|---|
| pin 4, GP2 | LV1 | HV1 | 1 data |
| pin 5, GP3 | LV2 | HV2 | 2 power-on |
| pin 36, 3V3 | LV | HV | 3 +5 V |
| pin 3, GND | GND | GND | 4 ground |

**Never connect the +5 V of the ADB port to the Pico.** Plug and unplug only while the Mac is off. The Pico has to be connected
when the Mac is switched on. Do not confuse the ADB port (4 pins) with the serial port (8 pins).

<p>
<img src="photos/adb-plug.jpg" width="430" alt="Home-made plug in the ADB port with orange, black, red and white wires; the 8-pin serial port next to it is empty">
<img src="photos/level-shifter.jpg" width="230" alt="The level shifter board with its wires in front of the PowerBook 1400">
</p>

Left: our plug in the ADB port (orange data, white power-on, red +5 V, black ground), the serial port next to it. Right: the level
shifter before it was connected.

## Building and using

```sh
podman build -t localhost/pico-sdk .
./build.sh            # runs the test on the PC, then makes build/adbpico.uf2
```

Hold BOOTSEL while connecting the Pico and copy `build/adbpico.uf2` to the drive that appears. The LED blinks without ADB traffic
and stays on with it. Then, on the computer (Linux, Python 3, no extra packages):

```sh
./adbkey state
./adbkey key:right key:enter
./adbkey 'text:root' key:enter
./adbkey --help
```

## Status, 25 December 2026

Tested on one PowerBook 1400cs/133. It works in our boot menu, in Mac OS and in NetBSD. The internal keyboard keeps address 2, so
the Pico is moved to another address (15 there).

- **BeOS did not accept it.** Drivers that listen only to address 2 cannot see it.
- **A hard reset over ADB does not work on the PowerBook 1400.** Ctrl+Command+power had no effect, with and without the power-on
  line; the machine has a reset button at the back.
- `test.c` runs the protocol against a simulated host with 95, 100 and 105 % of the nominal clock.
- This is the English version of the firmware that ran on the machine. The logic is the same, only texts and command names differ;
  it has passed the simulated test, but has not been on a Pico itself.

Written by its owner together with AI coding assistants (mainly Anthropic Claude). License: BSD-2-Clause, see [LICENSE](LICENSE).

## The PowerBook 1400 projects

| Repository | What it is |
|---|---|
| [bootmenu-pb1400](https://github.com/huppiflupp/bootmenu-pb1400) | graphical boot menu that starts all of them |
| [netbsd-pb1400](https://github.com/huppiflupp/netbsd-pb1400) | NetBSD, and the MAME driver for the PowerBook 1400 |
| [beos-pb1400](https://github.com/huppiflupp/beos-pb1400) | BeOS R5 |
| [rhapsody-pb1400](https://github.com/huppiflupp/rhapsody-pb1400) | Apple Rhapsody DR2 |
| [winnt-pb1400](https://github.com/huppiflupp/winnt-pb1400) | Windows NT 4.0 |
| [aros-pb1400](https://github.com/huppiflupp/aros-pb1400) | AROS |
| [os2-pb1400](https://github.com/huppiflupp/os2-pb1400) | OS/2 Warp (PowerPC Edition) |
| **adb-pico** (this one) | Raspberry Pi Pico as an ADB keyboard, for remote control |
