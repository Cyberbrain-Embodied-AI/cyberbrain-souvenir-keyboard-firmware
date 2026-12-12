# Enclosure design instructions

Read README.md here before editing. Choose one interface family before making changes.

For R09 inset cases, follow inset/README.md. Use only inset/base.stl and inset/cavity.stl. Keep the outer perimeter on the upper down to Z = 0. Never split the exterior at Z = 3.45. Check both vertical and tilted finger access alongside the closure and clearance checks below.

## D39 square and compact cases

The R3.2 electronics and the D39 fruit crate interior are fixed interfaces. Keep base.stl and cavity.stl as the unscaled, aligned masters. Work in a new output directory.

1. Start from the compact assembled STLs. Choose the square pair for a larger front surface. Do not import the spread-out print plate as an assembly.
2. Change the exterior only. Split added material at Z = 3.45 mm. Preserve the raised tray, pin reliefs, ribs and four pressure pads. Subtract cavity.stl from the upper only.
3. Keep the off-center USB-C approach open to +Y, including the plug housing. Preserve the 14-degree key axis and clearance around the entire key stroke.
4. Check mesh integrity, insertion without keycaps, vertical closure, cap installation, key travel and USB access. Report unintended overlaps separately from the two designed friction ribs.
5. Return aligned upper and base STLs, a separate two-object plate and a rear assembly view. State which checks were simulated, sliced and physically tested. Do not include private machine profiles, credentials or local paths.

Copyright 2026 CyberBrain. SPDX-License-Identifier: CERN-OHL-S-2.0
