# One inset base for six keyboard shells

**R09** hides the removable base inside the sculpted shell. The shell curves all the way down to the desk. Its shape can change without changing the part that carries the PCB.

[Download the two-part 3MF](inset.3mf) · [Upper STL](upper.stl) · [Common base STL](base.stl) · [CAD cutter](cavity.stl) · [Builder](build_inset.py)

![Underside and center section of the example. The amber upper surrounds the teal base and both touch the desk.](interface.svg)

## Which parts fit?

The six R09 print plates use identical base geometry. We compared the base and flush lettering separately after removing plate placement and rounding coordinates to 0.0001 mm. The material assignments can vary. This kit merges the lettering into the base to give a plain underside with the same fit. We checked this base against all six R09 uppers in software.

Use **one R09 base** to try multiple R09 shells. Print one base per assembled keyboard. Keep earlier bases with their own shells, including R07, R08 and the [D39 square and compact frames](../). They share the electronics, but their outer edges and parting surfaces differ.

## Try the blank first

1. Open the 3MF at 100% in millimetres. It contains two separate parts and no printer profile. Alternatively, place the upper and base STLs separately on the bed. **Never print cavity.stl.** It removes material from the shell.
2. Print both parts with their flat undersides down. Check the sliced USB bridge and internal ledges for support. Clean the rim, ribs, solder pockets and pressure pads. Dry-fit the empty pair before installing electronics.
3. Unplug the board and pull the caps. Place the R3.2 PCB on the tilted supports with USB-C facing the rear notch. Approach perpendicular to the PCB. Check that no solder joint props it up.
4. Lower the shell vertically over the board. Stop if it rocks or a gap remains. Inspect support residue, first-layer spread and the two friction ribs before pressing harder.
5. Install the caps along the switch axes. Test center and edge presses, spring return, board movement and full cable insertion. Use the actual cable and caps intended for the build.

## Make a rounded shell

Use the STLs in their shared assembly coordinates. Disable auto-centering and individual bed placement in CAD. The 3MF separates the pieces for printing.

| Feature | Millimetres unless noted |
| --- | --- |
| Orientation | +X right from typing position, +Y toward USB, +Z up |
| Common base envelope | 72.88 × 35.05 × 9.29, including raised features |
| Desk and internal seat | Both parts reach Z = 0. The internal shoulder sits at Z = 3.45. |
| Fit | About 0.21 clearance per side along the perimeter, with about 0.06 intentional interference at each end rib |
| R3.2 board | Checked with a 60.3 × 20.5 × 1.6 body plus USB tab |
| Switch row | 14° rising toward the rear, centers at X = 10.95, 30.00 and 49.05 |
| Cable | Off-center at X = 20.475. Preserve the straight path toward +Y through the entire back wall. |

1. **Start with a closed solid.** Model the whole exterior down to Z = 0. Bring the front close to the keys and wrap the lower corners around the hidden base. Check the underside and sections near both front corners. A rectangular skirt usually comes from extending the tray to the outside. Keep the shoulder inside the shell.
2. **Shape before cutting.** Join decorations, remove floating pieces and repair or remesh the exterior. Preserve enough material around every support and retention surface. Keep tall features behind the finger path. A low front lip must still leave a continuous wall around the opening.
3. **Subtract the aligned [R09 cavity](cavity.stl) from the solid once.** Leave the [base](base.stl) unchanged. Do not split the entire exterior at the shoulder height. Avoid scaling or remeshing the cut interior. For larger bodies check that the cutter actually exits the top and rear. Extend the key passage along the switch axis and the cable passage toward +Y as needed.
4. **Inspect before printing.** Check wall sections and first layers, all four PCB pressure pads, solder clearance, both end ribs, full base insertion, key travel and cable access. Test fingers vertically and along the switches. A cap can clear while the user's fingertip still hits a decoration.

### Rebuild or supply an exterior

From a checkout of the repository, run these commands in this directory with Python 3.11. The builder imports [shared helpers](../build.py).

```sh
python3 -m pip install numpy==1.26.4 manifold3d==3.5.5
python3 build_inset.py --out trial
python3 build_inset.py --body my-aligned-solid.stl --out custom
```

The second build expects your closed binary STL in assembled millimetres. Each build writes a shell, the unchanged base and a two-object 3MF. The script checks for the two expected rib contacts and samples the final 10 mm of base travel at 101 positions. It cannot certify wall thickness, board support, key travel or cable clearance for a new sculpture.

### Checklist for a CAD agent

> Use only the R09 masters in this folder. Preserve the base, board pose, contact pads, solder reliefs, ribs and USB offset. Keep the exterior continuous down to the desk. Cut the cavity after exterior cleanup. Return aligned STLs, a separated print plate, underside and section views, and an interference report. Separate intended rib contact from all other overlaps. Identify what was simulated, sliced and physically tested.

## Validation limits

For this blank and six R09 shells, the simulated 18.08 mm MOA caps had at least 0.59 mm clearance through 4.4 mm travel. A straight 16.3 × 7.9 mm plug housing had at least 0.57 mm clearance. A 17.5 mm finger probe cleared each key vertically and along the switch axis. The four hold-down pads each retained about 6.82 mm² of contact. The example 3MF was imported and saved in Bambu Studio. Physical fit remains unverified. Print shrinkage, taller solder joints, different caps and cable overmolds can change these results.

Copyright © 2026 CyberBrain. Designs, scripts and documentation are licensed under [CERN-OHL-S-2.0](../../LICENSE) without warranty. Retain notices and document changes. No trademark rights are granted.

[Source location](https://github.com/Cyberbrain-Embodied-AI/cyberbrain-souvenir-keyboard-firmware/tree/main/hardware/enclosure/inset) · [PCB and schematic](../../)
