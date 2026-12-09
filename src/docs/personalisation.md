# Personalisation

Open **Settings → Personalisation** on the Carminat to choose an appearance,
edit Day and Night colours, change HUD pill order or manage saved themes.
Link has the corresponding controls under **Settings → Car → Personalisation**.
Map palettes, route geometry, warning colours and motorway sign text remain
independent of appearance profiles.

## Choose a built-in appearance

| Appearance | Character |
| --- | --- |
| Factory default | Original ClioPlay interface |
| Glacier | Cool blue glass and icy accents |
| Amber | Warm amber instrumentation |
| Amethyst | Violet glass and purple accents |
| Graphite | Charcoal, titanium and silver |
| Apex | Motorsport crimson and deep burgundy |
| Viridian | Racing green and botanical highlights |
| Petrol | Petroleum blue and turquoise |
| Voltage | Acid lime and olive-black glass |
| Rally | Cobalt blue with contrasting orange |

All nine non-factory presets have separate Day and Night palettes. Their nine
colour roles cover HUD glass, menu glass, primary and secondary text, selection
box, selected text, accent, selection line and border. The original presets
are unchanged. **Custom** is the shortcut to your most recently edited palette,
not an additional built-in preset.

## Edit colours on the Carminat

1. While parked, open **Edit colours** and choose **Day** or **Night**.
2. Choose a colour role, then adjust red, green or blue with **Left / Right**.
   The preview uses the RGB565 colours the Carminat can display.
3. Choose **Keep colours** to apply the changes, or press **BACK** to discard
   the draft. **Reset this palette** restores the editable starting colours
   for the selected Day or Night palette.

The editor protects text contrast on both glass surfaces. A side mark keeps
focus visible if a selection fill is close to the surrounding glass. **Top pill
order** and **Bottom pill order** remain in Personalisation.

## Save multiple themes on the Carminat

While parked, select or edit the appearance you want to keep, then open
**Personalisation → Saved themes**.

1. Highlight **Saved theme** and use **Left / Right** to select one of eight
   numbered slots. The value indicates whether the slot is saved or empty.
2. Select **Save palette** to copy the active non-factory appearance into an
   empty slot. It stores both Day and Night colours together.
3. Select **Load theme** to activate the palette in the selected slot.
4. To remove a snapshot, select **Delete** and confirm. This does not change
   the active appearance. To replace an occupied slot, delete it first, then
   save the desired palette.

Changing the active preset or editing colours does not overwrite a saved
snapshot. On upgrade from 4.3.0, an existing last Custom palette is migrated
into slot 1 if the collection has not already been initialised. The original
Custom shortcut remains available.

## Edit and save themes in ClioPlay Link

In **Settings → Car → Personalisation**, choose a preset or open **Edit colours**.
Preview **Driving** and **Route preview** in both Day and Night. Link identifies
colour pairs that need more contrast. Its driving preview also shows the
selected HUD pill order.

Open **Saved themes** to give the currently previewed non-factory palette a
name and choose **Save as new theme**. You can save up to eight themes, each
with its own unique name and both Day and Night palettes. Tap a saved theme to
preview it, or use **Rename** or **Delete** to organise the collection. Saving
it to the collection does not change the active phone or car appearance.

Choose **Save on phone** to activate the previewed palette in Link, then
**Apply to car** while parked. Before the first application, use **Sync from
Car** to scan the head unit's QR code. If both devices have pending edits,
choose **Use car appearance** or **Keep phone appearance** before applying.

Link's JSON backup includes the active palette, the last Custom palette and
its named saved collection. After restoring a backup, scan the car again
before applying colours. Older backups with a last Custom palette can migrate
that palette into the collection.

## What syncs between devices?

The active appearance syncs in both directions using the existing Bluetooth
and optical QR workflow. The saved collections are independent local libraries:
numbered slots on Carminat and named themes on Link. To transfer one theme,
load it, sync the active appearance to the other device, and save it there.
Theme names, unused slots and deletions do not automatically mirror between
libraries.

## Compatibility

The standard settings packet `CLP3:P` is unchanged. `CLP3:A` carries the
42-byte active appearance profile as 84 hexadecimal characters: schema byte,
enabled byte, little-endian 32-bit revision and nine little-endian RGB565
colours for each of Day and Night. The same active profile is included in
optional CS1 QR field `0x06`. Older clients can ignore that field. Link sends
appearance only after receiving a valid profile from the car.

Carminat validates the active palette and revision before writing it to
`prefs.ini`. The eight saved slots are also persisted there, independently of
the active revision. Link marks the active profile applied when the car
confirms the write; retrying the same profile can safely return the same
acknowledgement. No new map data is needed for Personalisation.
