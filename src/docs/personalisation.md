# Personalisation (ClioPlay 4.3)

Settings → Personalisation replaces HUD layout in the same settings category position. The existing top/bottom HUD order controls stay there. Appearance profiles provide Factory default, Glacier, Amber and Amethyst, plus custom colour editing for Day and Night. On the car, choose the palette and role, then adjust red, green and blue with the existing left/right controls. The footer swatch shows the edited colour. Custom colours are quantised to the display's native RGB565. Editing is restricted to a stationary or very slow vehicle. Factory default restores the exact original appearance.

The nine roles are HUD glass, menu glass, primary text, secondary text, selection box, selected text, accent, selection line and border. Day and Night map data, road strokes, route colours and traffic semantics are not configurable. Custom glass retains its blur and is sufficiently frosted for text contrast. The editable Day glass must remain light and Night glass dark; text and focus combinations are checked for minimum contrast. This is a conservative guard, not a certification of display readability in every driving condition.

## Link

Settings → Car → Personalisation contains the same HUD options and appearance controls. Choose a Day or Night palette, use the colour inputs or a preset, inspect the sample HUD/dock and save the palette. Link adopts the saved palette using its existing light/dark/system mode. The map style remains fixed. Use Sync from Car before applying appearance, and send while parked. Link keeps the last car-confirmed revision and the local draft. If both devices were changed, choose the car palette or keep the phone palette explicitly before sending. JSON backup includes the saved appearance, but a restored backup must scan the car again before applying it.

## Wire compatibility

The 12-byte CLP3:P settings profile is unchanged. CLP3:A uses an 84-character hexadecimal body (42 bytes): schema byte 1, enable byte, little-endian u32 revision, then nine little-endian RGB565 colours each for Day and Night. Existing CRC, sequence, ACK and NACK handling applies. The car accepts a full profile only after validation and a revision comparison; a repeated identical packet is idempotent. A CS1 TLV 0x06 carries the same record in the optical car-to-phone snapshot. Older applications ignore this optional tag; Link does not send it to a car that has not advertised support by providing a valid record. The complete record is stored in the existing prefs.ini, so the standard update preservation path applies.

The car remains the revision authority. Phone edits are staged until ACK; concurrent edits are never silently replaced. An ACK confirms that the car accepted the record. Car-side local rotary changes use the existing deferred preference persistence. If writing a phone profile fails, the previous profile stays active and the car replies NACK.
