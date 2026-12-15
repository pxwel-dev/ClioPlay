# Personalisation

Open **Settings → Personalisation** on the Carminat to choose an appearance,
edit Day and Night colours, change HUD pill order or manage saved themes.
Link has the corresponding controls under **Settings → Car → Personalisation**.
Route geometry, warning colours and motorway sign text stay the same.

From v5.1.2, Day and Night HUD colours also apply to POI badges on the map and in menus, the compass, weather symbols and the speed limit inset. The red border still marks a confirmed speed limit.

## Map colours

Open **Map colours** directly below **HUD Colours**. Choose one of three modes.

- **Match theme** follows the active appearance. Each built-in theme has its own
  Day and Night map. Factory default keeps the original map.
- **Original** keeps the factory map with any HUD.
- **Custom** lets you choose the background, minor roads, major roads,
  motorways, road outlines, water, green spaces, navigation route and vehicle marker.

While parked, choose Day or Night, select a colour and adjust Red, Green and
Blue with Left / Right. The miniature map previews your changes. Choose
**Keep colours** to apply both palettes or **Back** to discard the draft.
**Reset this palette** copies the matching theme into the selected period only.
Switching modes keeps your last custom pair. Loading a saved theme restores
its own map settings.

In Link, select Day or Night above the preview, open **Map colours** and
choose **Custom** to edit the swatches. Both editors check background brightness
and contrast. If a colour fails, adjust it or reset that palette before saving.
Choose **Save on phone** then **Sync to Car**. Use Carminat v5.1.0 or later
for map overrides.

On **v5.1.0**, a parked map could keep its previous colours even after the HUD changed (opening **Trips Preview** and returning to the map refreshed it). From **v5.1.1**, applying a preset, loading a saved theme or syncing an appearance from Link redraws the parked map automatically. **Original** deliberately keeps the factory map.

## Calibrate the display

Open **Settings → Display**. The first four rows are **Day brightness**,
**Night brightness**, **Day contrast**, and **Night contrast**, in that order.
Left / Right adjust the selected mode by 10 percentage points. Brightness is
the physical backlight (10–100%). Contrast is software shadow correction
(0–100%, with 0% original output); while parked, press OK on either contrast
row to reset only that mode to 0%. You can configure either mode without
switching themes. The active mode changes immediately; inactive calibration
is applied on the next theme switch. To see the inactive mode on the LCD,
select it using Theme while parked, then restore Auto if desired. All four
settings persist independently and apply
on manual, scheduled and headlight-driven theme switches, independently of
recording driving history. Start with Night contrast around 40–60% and adjust
for your LCD and viewing angle.

On upgrade, a previous single brightness value initialises both modes;
subsequent changes affect only the selected mode. Existing 0–5 contrast levels
convert to percentages (for example, +3 becomes 60%). The cold splash uses the
saved backlight level for its resolved theme. Older Link settings packets
still contain one brightness field: a changed value applies to the mode
resolved after the packet, while an unchanged value preserves the stored
level on theme switches. Scan from the car before applying Link settings to
avoid reapplying a stale brightness value. Contrast is local to the Carminat.

The contrast percentage is correction strength, not a physical contrast
ratio. Black, white and upper channel values are unchanged; the shadow curve
is applied only at LCD output, including the displayed map. Saved palettes,
route geometry, warnings, sync bytes and raw gallery captures are unchanged.
The early splash retains its original colours.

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

## HUD Colours on the Carminat

1. While parked, open **HUD Colours** and choose **Day** or **Night**.
2. Choose a colour role, then adjust red, green or blue with **Left / Right**.
   The preview uses the RGB565 colours the Carminat can display.
3. Choose **Keep colours** to apply the changes, or press **BACK** to discard
   the draft. **Reset this palette** restores the editable starting colours
   for the selected Day or Night palette.

The editor protects text contrast on both glass surfaces. Selection uses the
chosen fill and text colours without an inset side marker. Choose a selection
box colour that stands apart from the glass so focused items are easy to find.

## Top pill order and soft keys

On the driving map, each soft key controls the top HUD pill on its side.
Choose **Settings → Personalisation → Top pill order** on the Carminat.
In Link, use **Settings → Car → Personalisation → Swap top pills** and
then **Sync to Car**.

| Top pill order | Left soft key | Right soft key |
| --- | --- | --- |
| Status left (default) | BT CTRL | Weather / GPS / optional Phone |
| Clock left (swapped) | Weather / GPS / optional Phone | BT CTRL |

This applies to the remote and the physical console. Swapping the bottom
pills has no effect on the keys. In Explore, left still zooms out and
right zooms in. Keyboard and menu controls stay the same.

## Save multiple themes on the Carminat

While parked, select or edit the appearance you want to keep, then open
**Personalisation → Saved themes**.

1. Highlight **Saved theme** and use **Left / Right** to select one of eight
   numbered slots. The value indicates whether the slot is saved or empty.
2. Select **Save palette** to copy the active appearance with HUD or map changes into an
   empty slot. It stores both Day and Night colours together.
3. Select **Load theme** to activate the palette in the selected slot.
4. To remove a snapshot, select **Delete** and confirm. This does not change
   the active appearance. To replace an occupied slot, delete it first, then
   save the desired palette.

Changing the active preset or editing colours does not overwrite a saved
snapshot. On upgrade from earlier releases, an existing last Custom palette is migrated
into slot 1 if the collection has not already been initialised. The original
Custom shortcut remains available.

## Edit and save themes in ClioPlay Link

In **Settings → Car → Personalisation**, choose a preset or open **HUD Colours**.
Preview **Driving** and **Route preview** in both Day and Night. Link identifies
colour pairs that need more contrast. Its driving preview also shows the
selected HUD pill order.

Open **Saved themes** to give the previewed HUD or map palette a
name and choose **Save as new theme**. You can save up to eight themes, each
with its own unique name and both Day and Night palettes. Tap a saved theme to
preview it, or use **Rename** or **Delete** to organise the collection. Saving
it to the collection does not change the active phone or car appearance.

Choose **Save on phone** to activate the previewed palette in Link, then
**Sync to Car** while parked. Before the first application, use **Sync from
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

The standard settings packet `CLP3:P` is unchanged. With Match theme and no stored custom map, `CLP3:A` carries the
42-byte active appearance profile as 84 hexadecimal characters: schema byte,
enabled byte, little-endian 32-bit revision and nine little-endian RGB565
colours for each of Day and Night. Older profiles use Match theme. Map overrides use schema 2 (79 bytes) with a mode byte (bit 7 indicates a stored custom pair) and 18 little-endian RGB565 values in Day then Night order. The same active profile is included in
optional CS1 QR field `0x06`. Older clients can ignore that field. Link sends
appearance only after receiving a valid profile from the car.

Carminat validates the active palette and revision before writing it to
`prefs.ini`. The eight saved slots are also persisted there, independently of
the active revision. Link marks the active profile applied when the car
confirms the write; retrying the same profile can safely return the same
acknowledgement. No new map data is needed for Personalisation.

## Phone settings (beta)

Calls and automatic contact sync are both off by default. On Bluetooth-equipped units, open **Settings → Phone** directly below **Bluetooth**. Units with `hw_bluetooth=0` hide both sections and the Phone widget. The menus resize to fit whole rows and stay centred between the HUD pills.

1. While parked, connect your paired music phone. Enable **Auto-sync contacts** and grant contact sharing on the phone if prompted. ClioPlay remembers one approved Bluetooth address and fetches a fresh phonebook each time that phone reconnects. Selecting another phone for automatic sync replaces that permission. Calls can stay off.
2. Use **Refresh contacts** after editing your phonebook or changing sharing permissions. Your phone must accept Bluetooth Phone Book Access Profile (PBAP) requests over RFCOMM.
3. Open **Contacts**. Up, Down and the dial scroll one number at a time. Left and Right jump five entries. Choose a number and press **OK → Add to favourites**. A contact with two numbers can appear twice. ClioPlay accepts up to 1,024 numbers from a maximum of 2,048 cards, with up to eight numbers per card.
4. **Recent calls** requests up to 40 combined call log entries when opened. Missed, received and dialled calls show the type and time if the phone provides them. Select an entry to save its number or call it.
5. **Favourites** lists the numbers available in the widget. Select a row and press **Left / Right** to move it. Choose **OK → Remove favourite** to remove the shortcut. Changes are saved immediately.

The synced contacts and call log are temporary. Disconnecting or switching phones clears them. Disabling sync also forgets the automatic sync permission. Selected favourites are shared across phones and stay on the SD card until removed. Remove them before sharing the card. The contact list and recent calls both require contact sharing. Calls additionally require the separate **Calls (beta)** switch.

### After restarting

Your favourites and their order are saved in `clio843/phone.txt`. When the approved phone reconnects, ClioPlay requests a fresh contact list if **Auto-sync contacts** is on. Open **Recent calls** to fetch the latest log. Before sync finishes, an incoming call can show a saved favourite’s name or the caller’s number.

### Troubleshooting phone sync

- **Allow contacts on phone** — Check contact sharing for the paired device in your phone’s Bluetooth settings, then choose **Refresh contacts**.
- **Sync failed** — Check that the approved phone is connected. On **v5.1.0**, the receiver could fail before the phone received a contacts request even while music worked (repeated pairing would not resolve it); update Carminat to **v5.1.1** over Bluetooth from Link or with the desktop SD updater.
- **Calls unavailable** — Check **Calls (beta)** and whether the phone supports Bluetooth hands-free controls. Contact sharing and call controls connect separately.

The **v5.1.1** receiver fix was confirmed on one Carminat with an iPhone. Other phone and head unit combinations still need testing. Updating Link alone does not change the receiver on the SD card—apply the v5.1.1 Carminat update via **Car → Update over Bluetooth** or the desktop SD updater.

If the problem persists, turn on **Settings → System → Debug log**, reproduce it once while parked, then turn logging off. After a full shutdown, check `clio843/bt.log` for `PBAP` (phonebook), `HFP` (calls) and `RFCOMM` (connection) entries. Remove device names, addresses and personal information before sharing any log excerpts.

## Phone widget (beta)

While parked, connect your usual paired music phone. Turn on **Settings → Phone → Calls (beta)**. This is a global setting for the connected phone. Keep it off if another hands-free system handles calls. It requires working Bluetooth and a phone that accepts a Hands-Free Profile control connection.

Open the clock-side pill and press **Up** to cycle through Weather, GPS and Phone. The soft keys follow the clock and BT CTRL even when swapped. The phone panel stays full size. Guidance and menus take priority.

- For manual favourites without contact sync, create a plain UTF-8 file named `clio843/phone.txt` on the SD card. Use one number and name per line, for example `+442079460123|Office`. Use 5–15 digits with an optional leading +, no spaces or punctuation, and short names (55 UTF-8 bytes maximum). The first 20 valid entries in a file up to 2 KiB are shown in order. Restart or toggle Calls off and on to reload. Anyone using the card can read and dial these numbers. The editor refuses to overwrite a malformed or oversized file.
- **Down** or the dial scrolls. **OK immediately calls** the selected favourite. If BT CTRL is open, Phone takes priority for OK. Close Phone to return to music controls.
- On an incoming call the panel opens on the map. **Answer** is above **Decline**. Press Down to change selection, then OK. An exact number match shows the favourite name first, then the synced contact name. Use the phone for additional or held calls.
- Continue the conversation on your handset. ClioPlay has no voice audio path. If audio is silent, select iPhone, handset or speaker on the phone. Automatic routing depends on your phone. From v5.1.2, **OK → Phone only** asks Bluetooth to release the call audio link and returns to the live call display. You can still end the call from the widget. When the call ends, favourites and incoming calls work as usual. This is a one-way action. Choose the audio output on the phone if you want to switch again.
- During a call, OK opens actions. Choose **End call** to hang up. Back exits actions. From the main call screen (outside **OK: Actions**), press **Down** or close the widget to compact it into a single-line **In call** and elapsed-time strip directly underneath the clock; press **Down** or the clock-side soft key to expand back to full size. When the clock widget is switched to Weather or GPS, or while a menu is open, **In call** stays visible in the status corner alongside ETA, BT CTRL and temporary notices. Signal and battery appear when reported.

Calls are an opt-in beta. Test with a consenting caller while parked before relying on it. Switch Calls off if your phone routes calls incorrectly.
