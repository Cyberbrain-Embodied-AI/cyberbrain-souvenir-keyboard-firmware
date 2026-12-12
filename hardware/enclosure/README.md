# Make a case for the CyberBrain three-key keyboard

**Rounded cases** · The [R09 inset kit](inset/) keeps the entire perimeter on the shell and lets you reuse one base across different shapes. Use its own cutter and assembly instructions.

## D39 square and compact frames

Keep the inside of the D39 fruit crate case and design your own outside. Start with the **square** if you want space for a sculpture, or print the **compact** pair first to check your printer’s fit.

| Model | Footprint | Both parts on one plate | Separate parts in assembly coordinates |
| --- | --- | --- | --- |
| Square | 76 × 76 mm | [Square 3MF](square.3mf) | [Upper](square-upper.stl) · [Base](square-base.stl) |
| Compact | 76 × 38 mm | [Compact 3MF](compact.3mf) | [Upper](compact-upper.stl) · [Base](base.stl) |

![Rear view of the compact case. The left render shows the assembled USB-C port. The right separates the keycaps, upper shell, switch board and base.](assembly.png)

*Rear view, rendered from the compact meshes. The gold shell closes over the green PCB on the blue base. The switch, keycap and connector models illustrate placement. Only the shell and base are printable parts.*

## Print and assemble

1. Use one matched pair at 100% in millimetres. The 3MF files contain geometry only. Choose your own printer, material and supports. If your slicer groups the two parts, load the two STLs instead and place each on the bed independently. **Never print [cavity.stl](cavity.stl)**. It is a subtraction tool.
2. Put the flat underside of the base and the flat rim of the upper on the bed. Preview support under the inner ledges and USB-C bridge. Clear the pin pockets, pressure pads and seam of support residue. Dry-fit the empty shell first.
3. Unplug the keyboard and remove the keycaps. Lay the board on the tilted base with the connector pointing out of the rear notch. Approach perpendicular to the tilted PCB. Check that the solder joints clear the pockets and the board rests on its supports.
4. Lower the upper **straight down** onto the loaded base. The end ribs hold it by friction. If the seam stays open, check for debris or a tight rib before applying more force. Never use the PCB or connector to force the halves together.
5. Fit the caps along the switch axes. Check each key at the edges and center for full travel and spring return. Plug in your cable and verify that the plug seats fully without pressing on the case. Check for board movement.

## Build around the interior

All STL files share one assembled coordinate system. Disable automatic centering, scaling and dropping to the bed when importing them into CAD. The 3MF plate layout moves the parts apart for printing.

| Reference | Value in mm |
| --- | --- |
| Axes | +X to the right from the typing position, +Y toward USB, +Z up |
| Compact outer limits | X −8 to 68, Y −9.5 to 28.5, Z 0 to 21.84 |
| Square outer limits | Same, except the front extends to Y −47.5 |
| Split | Horizontal Z 3.45. Retain all raised features of the base above this plane. |
| Board | R3.2 nominal body 60.0 × 20.5 × 1.6, fit checked at 60.3 wide. The USB tab adds 6.5 in depth. |
| Key row | 14° rising toward the back. Switch X centers at 10.95, 30.00 and 49.05. Pitch 19.05. |
| USB-C | Connector center X 20.475, offset from the middle key. Rear wall Y 28.5. Leave X 10 to 31 clear beyond that wall. |

**The simplest edit** is to import the two compact STLs together and add material outside each half. Keep the top open over the keys and leave room for fingers. For a deeper case, extend toward the user as the square example does. A thick rear wall can stop the cable housing before the plug makes contact.

**For a new solid body**, align it around the compact frame. Split the added material at Z 3.45. Union the top portion with the upper and subtract the aligned cavity from the upper only. Extend the base around its perimeter, keeping its original center, ribs and recesses. Never cut through the raised tray features at the split. Keep the cable approach open all the way to free space. Do not remesh or scale the finished interior.

### Rebuild or try a custom exterior

[build.py](build.py) reads two editable mesh masters, [base.stl](base.stl) and [cavity.stl](cavity.stl). The cavity includes the board, switch and cable clearances from D39, with the key and cable openings extended through the new walls. The script works offline. Run from this directory with Python 3.11.

```sh
python3 -m venv .venv
# Activate the environment for your shell first.
# macOS or Linux: source .venv/bin/activate
# Windows PowerShell: .venv\Scripts\Activate.ps1
python -m pip install numpy==1.26.4 manifold3d==3.5.5
python build.py
python build.py --body my-exterior.stl --out my-case
```

The first build writes both pairs to `out/`. The second takes a single closed binary STL with its foot at Z 0. Try a solid box spanning X −11 to 71, Y −15 to 31, Z 0 to 11. The script keeps the compact frame and adds the outside of your box to the correct half. It reserves the cable exit. Your additions must overlap the frame and stay connected after splitting. This additive method cannot shrink the frame or automatically guarantee wall thickness, finger access or printability.

## Prompt for a CAD agent

```text
Create a two-part case for the CyberBrain R3.2 three-key PCB.
Read hardware/enclosure/README.md and build.py. Use the supplied D39
base.stl and cavity.stl in assembled millimetres, with no recentering.
Change only the outside. Keep the 14-degree seat, four hold-down pads,
pin reliefs, end ribs and switch window. Split new exterior material at
world Z=3.45 mm. Add the lower material around the base perimeter only.
Cut the upper with cavity.stl. Do not cut the tray or fuse the two parts.
Keep USB-C at X=20.475 mm and clear a path to the rear, +Y, including
the plug housing. Leave room above and around the full key travel.
Check an empty fit, PCB insertion without caps, vertical shell closure,
cap installation, full travel, spring return clearance and plug insertion.
Compare against the original template. Reject new internal collisions,
disconnected pieces, self-intersections and unsupported thin details.
Deliver aligned upper and base STLs, a separate two-object print plate,
a rear assembly view and a report distinguishing simulation from test prints.
```

## Fit checks and limits

Both templates retain the D39 locating surfaces. Each of the four upper pads covers about 6.82 mm² at the check section. The two short end ribs intentionally overlap the shell by about 0.06 mm per side. A rigid model will show these two interference zones. Test your material before using a brittle resin or adjusting the ribs.

| Digital check | Result for both pairs |
| --- | --- |
| 18.08 mm MOA cap sweep over 4.4 mm | 0.59 mm or more to the case at each key |
| Expanded sweep with extra travel to 5.53 mm and lateral offsets | 0.25 mm or more |
| 16.3 × 7.9 mm plug envelope along the tilted connector | 0.69 mm minimum clearance |
| Closure over 10 mm in 0.1 mm steps | Only the two intended rib fits |
| Mesh audit | Closed solids with no detected self-intersections or degenerate triangles |

These are model checks. The new blank cases have not been physically test-printed. Print tolerances, keycap profiles, solder height and cable overmolds vary. Dry-fit before committing to a detailed exterior.

## License

Copyright © 2026 CyberBrain. The enclosure designs, generation script and accompanying documentation are provided under [CERN-OHL-S-2.0](../LICENSE) without warranty. Retain notices and document changes. No trademark rights are granted.

[Source location](https://github.com/Cyberbrain-Embodied-AI/cyberbrain-souvenir-keyboard-firmware/tree/main/hardware/enclosure) · [PCB and schematic](../)
