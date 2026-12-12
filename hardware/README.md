# CyberBrain three-key keyboard · R3.2

[![R3.2 board, switch side and component side](board.png)](board.png)

[View the schematic (PDF)](schematic.pdf) · [Edit the schematic](CyberBrain-3K-R3.2.kicad_sch) · [Edit the PCB](CyberBrain-3K-R3.2.kicad_pcb)

## Open the design

1. Clone or download the repository. Keep the whole hardware directory together.
2. Open [CyberBrain-3K-R3.2.kicad_pro](CyberBrain-3K-R3.2.kicad_pro) in KiCad 10 with the standard footprint libraries installed. The project includes its custom symbols and footprints.
3. Check the schematic and PCB together before generating fabrication outputs. Run ERC and DRC again after changes.

The nominal board body is 60.0 × 20.5 mm with a 6.5 mm USB extension. Board thickness is 1.6 mm. The three MX switches are on 19.05 mm centers. The connector, controller and other surface-mount parts sit on the underside. The image shows both sides with the USB extension at the top. The head icon appears in the illustration header only. The actual silkscreen reads **cyberbrain.us**, **CyberBrain** and **CB-3K R3.2**.

The [firmware](../README.md) uses P1.6, P1.5 and P1.4 from left to right. The default USB identifiers are reserved for internal testing. Obtain appropriate identifiers for distribution.

## Hardware notice

Copyright © 2026 CyberBrain. SPDX-License-Identifier: CERN-OHL-S-2.0

CyberBrain licenses its R3.2 PCB design, schematic, project libraries and associated design documentation under the [CERN Open Hardware Licence Version 2 – Strongly Reciprocal](LICENSE). This design is distributed without warranty, to the extent permitted by applicable law. When conveying products, provide recipients with the complete corresponding source or its location as required by the license. Retain applicable notices and document modifications.

Source location: https://github.com/Cyberbrain-Embodied-AI/cyberbrain-souvenir-keyboard-firmware/tree/main/hardware

The firmware is separately licensed under [MIT](../LICENSE). Third-party components retain their applicable licenses. The CyberBrain name, wordmark and head logo are trademarks. No trademark rights are granted.
