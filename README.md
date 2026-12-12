# CyberBrain 3-Key Souvenir Keyboard

**Company souvenir · Not for sale**

CyberBrain gives away this three-key USB keyboard with a 3D-printed case as a keepsake. The physical keyboard is not offered for sale. No third-party sponsorship or endorsement is implied.

The firmware is open source under the [MIT license](LICENSE). The giveaway status applies to the hardware and does not restrict commercial use of the code. The license grants no rights to third-party logos or keycap artwork.

[![CyberBrain R3.2 PCB with the switch side on the left and the component side on the right](hardware/board.png)](hardware/board.png)

[PCB layout](hardware/CyberBrain-3K-R3.2.kicad_pcb) · [Schematic PDF](hardware/schematic.pdf) · [Editable schematic](hardware/CyberBrain-3K-R3.2.kicad_sch) · [KiCad project and hardware license](hardware/)

## Print a custom case

For a rounded case, use the **[R09 inset base and shell kit](hardware/enclosure/inset/)**. Six shell designs share one base. The kit includes a printable blank, a cavity cutter and a step-by-step fit check.

For a flat-sided case, start with the [square frame](hardware/enclosure/square.3mf) or the [compact frame](hardware/enclosure/compact.3mf). Each has a removable base and a shell with the R3.2 board supports, key opening and USB-C exit. The [case guide and CAD agent prompt](hardware/enclosure/) show how to change the outside while preserving the fit.

## Firmware 1.3

This firmware targets the R3.2 board with a WCH CH552G microcontroller. Existing boards appear as **CyberBrain 3K** over USB. “3K” means three keys. The repository includes the circuit design, firmware, build script and host tests. The web configurator is separate.

## How it works

The keyboard starts with F13, F14 and F15 on its left, middle and right switches. Each switch sends a single chord of up to six ordinary keys plus modifiers, followed by an all-keys-up report after acknowledgement. The host application determines what those keys do. Launching an app or visiting a URL requires a matching shortcut on the host.

The keyboard stores mappings in DataFlash. Everyday changes use HID feature reports. Flash the application only for initial programming, recovery or a deliberate version update. Save a copy of your assignments before changing firmware.

### Test status
v1.3 has passed host simulations. USB timing, persistence on physical hardware and macOS and Windows interoperability still require testing on an R3.2 board. This is a development build. The default USB identifiers 1209:0001 are for internal testing only. Use your assigned identifiers for distribution and update the matching configurator filters.

## Build and test

Install Python 3, SDCC with the mcs51 backend (tested with 4.6.0) and a C11 compiler. No Python packages are required.

```sh
cc -std=c11 -Wall -Wextra test_keyboard.c -o test_keyboard
./test_keyboard
python3 build.py --out CB3K-1.3.hex
```

The tests emulate registers and flash. They check input debouncing, queueing, USB reports, stale writes, interrupted saves, legacy migration, CRC recovery and rollover. The build script validates Intel HEX checksums, memory bounds and descriptors. It accepts optional `--vid` and `--pid` arguments.

The reference HEX for the default build has SHA-256 `c8891519d8bcbbeb79d12fad33e16f20a3af4147c0e8ef6610d8356ef84d31f6`. Different compiler versions or USB identifiers may change the output.

## Device protocol

Interface 0 sends eight-byte keyboard reports. Interface 1 uses vendor usage page 0xFF43, usage 1. Lengths below include the report ID. WebHID passes the ID separately on writes.

| ID | Direction | Bytes | Purpose |
| --- | --- | ---: | --- |
| 0x21 | Feature read/write | 9 | Legacy mapping, available only when all chords have one ordinary key |
| 0x22 | Input | 2 | Physical selection mask, left 4, middle 2, right 1 |
| 0x23 | Feature read/write | 2 | Enable or disable physical selection, with a 12-second timeout |
| 0x24 | Feature read | 5 | ASCII 3K and two version bytes |
| 0x25 | Feature read/write | 24 | Version 2 mapping for multi-key chords |

For 0x25, send the format byte 2, the revision read from the device, three modifier/first-key pairs in left-to-right order, then five additional usage bytes per switch. Pack ordinary keys from the start of each group and pad with zeros. Duplicates and holes are rejected. A changed mapping advances the revision modulo 256. Read it back to verify the save.

## Hardware

The switch inputs are P1.6, P1.5 and P1.4, from left to right. Only use this build on the matching board. A matching CH552 chip alone is insufficient to establish compatibility.

## Licenses

- Firmware, firmware build script and tests · [MIT](LICENSE)
- R3.2 board, schematic and enclosure kit · [CERN-OHL-S-2.0](hardware/LICENSE)

CyberBrain retains its trademark rights. The licenses do not grant permission to present a derivative as an official CyberBrain product.
