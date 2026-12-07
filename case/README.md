# Memento case

Printed parts for the Memento frame, based on [Soldered's official Inkplate 6COLOR case](https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design/tree/main/OUTPUTS/V1.2.1/3D%20printable%20files). They add:

- a **light line** in the bottom border of the bezel: a short, softly glowing line lit by one RGB LED that shows the frame's status,
- a **desk stand** that hooks into the keyhole slots on the back,
- a **cleaned-up back shell**: printed text removed, room for the LED, a short engraved text and an outline for a QR sticker (`guide_qr.svg` links to the user guide).

The STEP files in this folder are the printed versions, ready to print and editable in any CAD program. They were made with two FreeCAD scripts that kept every dimension as a parameter and checked the parts for collisions; the bezel and the back shell were then refined by hand in FreeCAD. The scripts are not maintained any more; they are in the git history at commit `bc6277e` (`hardware/case/memento_case.py` and `memento_case_stand.py`).

## Parts

| File | Suggested material | On the bed | What it is |
|---|---|---|---|
| `part_bezel.step` | any opaque filament | front face | official bezel with a 25 × 1.6 mm slot for the light line, a recess for the lens flange and 2 bosses for the LED holder |
| `part_lens.step` | translucent (natural or tinted) PETG/PLA | front face | fills the slot flush with the front; the face is 1.0 mm thick over the LED and 0.5 mm at the ends, to even out the glow |
| `part_led_holder.step` | white or light opaque | back face | light chamber (its walls reflect the light) + LED socket with a stop + 2 pins |
| `part_back_shell.step` | as the official case | floor | official back shell with the changes listed below |
| `part_stand.step` | any | one side face | desk stand: landscape, leaning back 15° |

None of the parts need supports. The lens flange overhangs by 1.1 mm on its hidden side.

## Hardware

- **LED:** 1× 5 mm diffused RGB LED, common cathode (5.8 mm flange, 8.6 mm long). It's wired to the GPIO pads on the bottom edge of the Inkplate board.
- **Stand screws:** 2× M3×6 button-head screws (ISO 7380). Their heads must be no taller than 1.65 mm.
- **Glue:** a drop of CA glue for each holder pin.

## Assembly

1. Put the lens into the bezel slot from the back. Its flange sits in the recess.
2. Put the LED holder over the two bosses, with glue on the pins. It clamps the lens flange.
3. Push the LED into the holder from the back until its dome rests on the stop.
4. Solder wires from the LED legs to the GPIO pads. The socket is open toward the board, so the legs come out underneath.
5. **Stand:** screw the M3 screws into the stand until there's a 1.2 mm gap under each head (a 1.2 mm drill bit works as a gauge). Put the screw heads into the Ø10 keyhole entries on the back and let the frame drop 11 mm: it hangs on the stand.

## Changes to Soldered's case

**Bezel** (`Soldered Inkplate 6Color v1.2.0. Top v1.1.2`):
- **Light slot:** a 25 × 1.6 mm through slot, centred on the display window, with a 0.3 mm chamfer on the front edge.
- **Lens recess:** 0.7 mm deep, in the back of the front plate.
- **Bosses:** two Ø4.6 mm bosses with Ø2.2 × 3 mm holes, for the LED holder.
- **USB port:** refined around the USB opening.

**Back shell** (`Soldered Inkplate 6Color v1.2.0. Bottom v1.1.4`):
- **LED pocket:** a round pocket in the ledge inside the bottom wall for the LED flange.
- **Bottom wall:** thicker.
- **Inside corners:** rounded.
- **USB port:** refined around the USB opening.
- **Text removed:** the Soldered logo, the Soldered URL inside, the USB logo and "OPEN HERE" are filled flush. The "I/O" and "WAKE" labels are kept.
- **New text:** engraved 0.4 mm deep on the back, in Noto Sans Bold.
- **QR outline:** a 0.6 mm rounded outline for a 33.8 × 33.8 mm sticker with 2.5 mm corners, above the text. `guide_qr.svg` is that sticker at its exact size: print it at 100 %.

## Licence

The STEP files in this folder are derived from Soldered Electronics' [Inkplate 6COLOR hardware design](https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design). They're distributed under the TAPR Open Hardware License v1.0 (`LICENSE-Soldered-TAPR-OHL.md`), with the changes listed above.
