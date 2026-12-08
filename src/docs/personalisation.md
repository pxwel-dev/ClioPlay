# Personalisation

Open **Settings → Personalisation** on the Carminat. Pick **Glacier** for
cool blue glass, **Amber** for a warmer tint or **Amethyst** for violet.
**Factory default** restores the original ClioPlay colours. Your last **Custom**
palette remains available when you switch presets. **Top pill order** and
**Bottom pill order** are on the same screen.

## Edit colours on the Carminat

1. While parked, open **Edit colours** and choose the **Day** or **Night** palette.
   The sample shows a clock and route controls in that palette.
2. Choose a colour role, then adjust red, green or blue with **Left / Right**.
   The preview shows the RGB565 colours the Carminat can display.
3. Choose **Keep colours** to apply the changes. Press **BACK** to leave the
   editor with your previous palette. **Reset this palette** restores the
   starting colours for the Day or Night palette you are editing.

The editor keeps text readable on both glass surfaces. If a selection fill
is close to the surrounding glass, a short side mark shows where your focus
is. Maps, warning colours and motorway sign text use their own palettes.

## Edit and sync from ClioPlay Link

In **Settings → Car → Personalisation**, choose a preset or open **Edit
colours** to adjust individual colours. Try **Driving** and **Route preview**
in both Day and Night. The driving preview also shows your HUD pill order.
If colours are too close together, the editor identifies the palette and
the colour pair to adjust.

Select **Save on phone** to keep the colours in Link. Then use **Apply to car**
while parked. The first time you send a palette, use **Sync from Car** to scan
the head unit’s QR code. If both devices have edits, choose **Use car
appearance** or **Keep phone appearance** before applying.

A Link JSON backup includes the active palette and the last custom palette
saved on the phone. After restoring a backup, scan the car again before
applying its colours.

## Compatibility

The standard ClioPlay settings packet `CLP3:P` is unchanged. A separate
`CLP3:A` packet carries the 42-byte appearance profile as 84 hexadecimal
characters. The fields are the schema byte, enabled byte, little-endian
32-bit revision and nine little-endian RGB565 colours for each of Day and
Night. The car includes the same profile in the optional CS1 QR field
`0x06`. Older clients can ignore that field. Link sends appearance only
after receiving a valid profile from the car.

The car validates the profile and its revision before saving it to
`prefs.ini`. Link marks the profile as applied when the car confirms the
write. Retrying the same profile can safely return the same acknowledgement.
