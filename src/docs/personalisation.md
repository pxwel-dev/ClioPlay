# Personalisation

In Settings, chevrons around a value mean **Left / Right** changes it. This also works for Bluetooth and Phone settings. **OK** still toggles switches, cycles options or opens an editor. Actions such as Refresh contacts and Reset this palette require **OK**.

If the armrest knob scrolls backwards, as reported on the Renault Laguna III, turn on **Settings → System → Reverse knob** with Left, Right or OK. This swaps the two rotation directions immediately and remembers the setting after restart. Leave it off if the knob already works or you have corrected it in `cswmap.ini`. Both SD and Bluetooth updates preserve custom mappings.

Select Day and Night presets under **Settings → Display**. Open **Display → Personalisation** for HUD colours, map colours and saved themes. Change the layout in **Settings → Dashboard**. In Link, use **Settings → Car** to preview changes before sending them.

Clear skies show a sun by day and a crescent moon from solar dusk until dawn, independent of headlights and theme. Hourly forecasts and trip stops use the forecast hour or arrival time at that location.

Day and Night HUD colours also apply to POI badges on the map and in menus, the compass, weather symbols and the speed limit inset. The red border still marks a confirmed speed limit.

## Startup screen

The solid-colour icon and name sit directly on the Day or Night background. Each instrument lights around them. Scenic Aqua keeps the same tick spacing and shape throughout its sweep.

| Cabin | Startup animation |
| --- | --- |
| Factory default | Blue index and illuminated scale |
| Clio Orange | Red pointer over warm amber graduations |
| Megane Ivory | Segmented yellow tachometer |
| Scenic Aqua | Cyan arch with curved horizontal light guides |
| Laguna Silver | Red pointer inside a double silver bezel |

The sweep takes up to 600 ms and ends early if the launcher needs the screen. The map fades in over 250 ms. Fast wake prepares the same sweep before suspend. Custom palettes and legacy launchers show the completed image. [Watch all five sweeps fade into their dashboards](demo/startup-cabins.gif)

## Frosted glass

Open **Settings → Dashboard → Frosted glass** on Carminat. Press **Left**, **Right** or **OK** to see the change immediately.

- **Off** makes the panels opaque.
- **Subtle** shows less of the map behind the panels.
- **Standard** uses the original Factory day and night settings. This is the default, including after an update.
- **Strong** shows more of the blurred map.

The setting applies to the HUD, menus, keyboard and pop-ups. It stays on the unit when changing themes or restarting. Loading a saved palette or sending colours from Link leaves it unchanged. Road signs keep their own styling. If text is hard to read over a busy map, try Subtle or Off.

## Map colours

Use **Left / Right** on **Map colours** below **HUD Colours** to switch modes immediately. Press **OK** to open the editor, where changes stay in preview until you choose **Keep colours**.

- **Match theme** follows the active appearance. Each built-in theme has its own
  Day and Night map, with a white Day background and theme-matched roads and accents.
- **Custom** lets you choose the background, minor roads, major roads,
  motorways, road outlines, water, green spaces, navigation route, vehicle marker and three route overlays. **Alternate route** marks the dashed alternative, including a familiar route. **Heavy traffic** marks the affected stretch of the current route. Choose colours that stand apart from the map, navigation line, future legs and each other. Both colours have independent Day and Night settings. Use ClioPlay and Link 6.1 or later to sync these two new colours.

**Future route** colours the legs after the current stop. Set it separately for Day and Night. Match theme applies a distinct secondary colour for each built-in theme. Older saved custom maps keep their purple future legs until edited. Use v5.2.0 on both devices before syncing a custom future colour.

While parked, choose Day or Night, select a colour and adjust Red, Green and
Blue with Left / Right. The miniature map previews your changes. Choose
**Keep colours** to apply both palettes or **Back** to discard the draft.
**Reset this palette** copies the matching theme into the selected period only.
Switching modes keeps your last custom pair. Loading a saved theme restores
its own map settings.

In Link, select Day or Night above the preview, open **Map colours** and
choose **Custom** to edit the swatches. Both editors check background brightness
and contrast. If a colour fails, adjust it or reset that palette before saving.
Choose **Save on phone** then **Sync to Car**.

Applying a preset, loading a saved theme or syncing colours refreshes the parked map immediately.

## Calibrate the display

Open **Settings → Display → Brightness & contrast**. The four rows are **Day brightness**,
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
| Clio Orange | Warm copper-espresso glass, pearl text and fiery amber-orange accents |
| Megane Ivory | Matte carbon surround, champagne-ivory text and Renault Sport yellow marks |
| Scenic Aqua | Serene glacier-aqua glass, crisp white TFT text and luminous cyan accents |
| Laguna Silver | Brushed silver, deep graphite glass and crimson needles |

While parked, use **Left / Right** or **OK** on **Day** and **Night** independently.
For example, choose **Megane Ivory** for Day and **Clio Orange** for Night.
**Settings → Display → Theme** still controls which period is active.
Switch periods there to preview the other choice. Restoring **Auto** keeps both choices.

**Match theme** follows each period, using a white map background by day and theme-matched roads and Night colours. **Original** and **Custom** map overrides
remain in effect when changing a HUD preset. The startup artwork follows the HUD, using a matching white canvas in Day mode across all five built-in themes.
Retired presets from earlier releases reset automatically to **Factory default** on upgrade. User-edited custom palettes and saved theme slots remain readable.
Save any pair you want to keep in **Saved themes** before editing. The Custom
shortcut remembers the latest custom colours for that period.

## R.S. Sport numerals

Open **Settings → Display → Numerals** to switch between **Standard** and **R.S. Sport**. The setting applies across every built-in and custom Day or Night cabin theme without changing your chosen colours, and persists across restarts.

- **Numeric readouts**—speedometer, clock (with accent seconds), `ETA+` time, trip figures, weather temperature, compass heading and Driving dynamics (both the live G readout and Page 2 sprint times)—switch to slanted motorsport numerals while keeping prose labels, `ETA+`, road names, `--` placeholders and speed-limit roundels upright.
- **Theme adaptation:** accent highlights follow your active cabin palette (using Laguna Silver’s crimson needle role for clock seconds rather than pale silver-on-white), and full-dash speedometer graduation ticks step up to a bolder motorsport weight. [Watch R.S. Sport numerals across Laguna Silver, Megane Ivory and Clio Orange](demo/sport-numerals.gif)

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

## Dashboard

Choose map side and width, arrival time or time left, frost, motion, visible widgets and Now Playing. **Reduced** shortens large transitions while keeping playback and focus feedback. The map side also determines where speed appears in Full Map. [Controls and widgets](../README.md#driving-and-map-browsing)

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

Link uses a 24-byte settings profile for v6, including dashboard, guidance and system preferences. It retains the shorter profiles for older cars. With Match theme and no stored custom map, `CLP3:A` carries the
42-byte active appearance profile as 84 hexadecimal characters: schema byte,
enabled byte, little-endian 32-bit revision and nine little-endian RGB565
colours for each of Day and Night. Older profiles use Match theme. Map overrides use schema 2 (79 bytes) with a mode byte (bit 7 indicates a stored custom pair) and 18 little-endian RGB565 values in Day then Night order. The same active profile is included in
optional CS1 QR field `0x06`. Older clients can ignore that field. Link sends
appearance only after receiving a valid profile from the car.

Schema 3 adds the two future-leg colours (83 bytes). Schema 4 adds alternate and heavy-traffic colours for Day followed by Night (91 bytes). Link sends schema 4 as 122 unpadded base64url characters in one Bluetooth title. The car uses the existing binary QR field. Older palettes derive distinct overlay colours automatically. Widget order is local to the car and survives a Link settings sync.

Carminat validates the active palette and revision before writing it to
`prefs.ini`. The eight saved slots are also persisted there, independently of
the active revision. Link marks the active profile applied when the car
confirms the write; retrying the same profile can safely return the same
acknowledgement. No new map data is needed for Personalisation.

## Phone settings

Phone features start off. Two additional options remember the paired phone selected when you enable them.

### Hands-free calling with an external microphone

Choose **Settings → Phone → Car call audio** while parked. Both modes let you dial, answer and end calls from Carminat with **Calls** enabled. Contact sharing is optional.

#### Phone only (default)

No external microphone is required. The phone handles both the caller’s voice and your microphone. ClioPlay leaves the choice of earpiece or loudspeaker to the phone. During a car audio call, **OK → Phone only** requests a switch back to the phone for that call and keeps the widget available. If needed, select the handset or Speaker in the phone’s audio menu.

For smoother hands-free use, try setting **Speaker** as the default call route if your phone supports it. On iPhone, open **Settings → Accessibility → Touch → Call Audio Routing → Speaker**. This also affects calls outside the car. Choose **Automatic** to undo it. On Android, check your phone app’s call settings. If there is no speakerphone default, tap **Speaker** during the call.

#### RCA / AUX mic

The caller plays through the car speakers and an external microphone picks up your voice. **The AUX input does not supply microphone power.** Use a microphone with its own power source or a compatible powered microphone preamp. A cable adapter only changes the connection.

**Choose the cable for the car’s analogue AUX input.** Both connector types use the same **RCA / AUX mic** setting.

- **Red and white RCA sockets (tested).** For a microphone with a compatible 3.5 mm plug, use a 3.5 mm female to dual RCA male adapter. Either channel works. ClioPlay mixes both to mono.
- **3.5 mm AUX socket (untested).** A compatible 3.5 mm stereo line output can connect directly. Check the plug wiring if the microphone has a four-contact headset plug. The socket must feed Carminat’s recording circuit. A jack wired only to the radio cannot send microphone audio to ClioPlay.

- **Tested battery-powered microphone.** The original **BOYA BY-M1** takes an LR44 battery. Fit the battery and set the switch to **Camera / ON**. Switch back to **OFF / Smartphone** after use to save the battery. The BY-M1 was tested successfully in the car using a 3.5 mm female to dual RCA male adapter. Other microphones may need amplification.
- **Powered preamp.** For a quiet mic or one that needs external power, use a battery- or USB-powered microphone preamp with a line output. Check that its input provides the power your mic requires, such as plug-in power for a compatible lavalier. Connect the preamp’s line output to the car’s AUX input. Increasing **Mic gain** in ClioPlay cannot power a microphone.
- **Powered line-level microphone.** A microphone with a built-in preamp and its own battery or USB power can connect directly if it has an analogue line output.

See the [BOYA BY-M1 manual](https://oss.boyamic.com/uploads/files/20241212/20241212095112586.pdf) and [Apple’s call routing guide](https://support.apple.com/en-gb/guide/iphone/iph29145acf1/ios).

The BY-M1 worked in the car through the RCA inputs. The original bench test used a model 29 Carminat with the WM8971 codec, a paired iPhone and a MacBook. The MacBook’s headphone output supplied microphone audio to the RCA inputs. Other combinations may behave differently. Calls use narrowband Bluetooth audio. Brief glitches or echo may remain.

1. While parked, connect the microphone or preamp output to the car’s AUX input.
2. Connect the paired phone and select the **Bluetooth music** source. Leave AUX monitoring off. In **Settings → Phone**, enable **Calls** and select **Car call audio → RCA / AUX mic** for this phone.
3. Start with **Mic gain → Auto**, **Echo cancellation → On** and **Noise suppression → On**. Place a test call. Select ClioPlay as the phone’s call route if necessary. Confirm that both people can hear each other.
4. The open Phone widget shows **RCA** and level bars when microphone samples are being sent. The label also reads **RCA** when using a 3.5 mm jack. The bars show local activity only. Mute the external source briefly during a parked call and ask the other person to confirm that your voice disappears. If you see **RCA mic off** or either direction is silent, choose **OK → Phone only** and select the handset or speaker on the phone if needed. Change **Car call audio** back to **Phone only** to disable RCA for future calls.

**Call privacy.** Anything fed into AUX during an active car call can reach the caller, including notifications from a connected computer. Use a dedicated microphone or silence other audio sources. Closing the widget keeps the call running.

Use Left, Right or OK to adjust the microphone during a call. The hardware automatically adjusts analogue gain. **Mic gain** controls additional digital gain from 0 to +24 dB or Auto. Reduce the source level if speech sounds distorted. **Echo cancellation** reduces the caller’s voice returning through the microphone. **Noise suppression** reduces background sound between phrases. These adjustments persist across phones. External microphone permission is specific to the selected phone.

#### Why RCA was used

The test car had Bluetooth but no factory hands-free system (`hw_handsfree=0`). Selecting Carminat for call playback on the iPhone also switched the microphone input back to Carminat. The head unit successfully recorded audio from the MacBook through RCA. The same connection then worked for a two-way call without any vehicle modifications.

Two other possible microphone connections remain unverified.

- **Driver-side A-pillar.** An unused connector behind the trim in the test car may be intended for a factory microphone. Its pinout and wiring destination are unknown. Wiring can vary by vehicle and trim.
- **Carminat circuit board.** The WM8971 audio chip has microphone input circuitry that the RCA setup leaves unused. A specialist might be able to solder a microphone connection directly to the board if the relevant inputs are accessible. The connection points, power requirements and software routing for this approach remain unverified.

Neither modification is required. Use **Phone only** or **RCA / AUX mic**. There is no setting for a factory or board-mounted microphone.

### Message alerts and contacts

- **Message alerts** works independently of contacts and calls. Enable notification sharing for ClioPlay in the phone’s Bluetooth settings if prompted. A speech bubble marks the message. The sender uses the theme accent and the short preview uses the main text colour. Alongside navigation or music they share a single row. Passengers can see this text. ClioPlay uses Bluetooth Message Access Profile (MAP) and may request the individual incoming message without attachments. It does not browse the inbox or save messages on the SD card. If details are unavailable, the pill shows the available name or number, or **New message**. Availability depends on the phone and messaging app. If Connecting persists, check permissions and toggle Message alerts off and on. The setting applies to one paired phone at a time. On Bluetooth-equipped units, open **Settings → Phone** directly below **Bluetooth**. Units with `hw_bluetooth=0` hide both sections and the Phone widget. The menus resize to fit whole rows and stay centred between the HUD pills.

1. While parked, connect your paired music phone. Enable **Auto-sync contacts** and grant contact sharing on the phone if prompted. ClioPlay remembers one approved Bluetooth address and fetches a fresh phonebook each time that phone reconnects. Selecting another phone for automatic sync replaces that permission. Calls can stay off.
2. Use **Refresh contacts** after editing your phonebook or changing sharing permissions. Your phone must accept Bluetooth Phone Book Access Profile (PBAP) requests over RFCOMM.
3. Open **Contacts**. Up, Down and the dial scroll one number at a time. Left and Right jump five entries. Choose a number and press **OK → Add to favourites**. A contact with two numbers can appear twice. ClioPlay accepts up to 1,024 numbers from a maximum of 2,048 cards, with up to eight numbers per card.
4. **Recent calls** loads up to 40 combined call log entries the first time you open it on an approved connection. Settings and the dashboard share this list. After a call, ClioPlay reads four entries at a time until it recognises the saved sequence. If call events are unavailable, reopening the list after 30 seconds checks for changes. Missed, received and dialled calls show the type and time if the phone provides them. Select an entry to save its number or call it.
5. **Favourites** lists the numbers available in the widget. Select a row and press **Left / Right** to move it. Choose **OK → Remove favourite** to remove the shortcut. Changes are saved immediately.

The synced contacts and call log are temporary. Disconnecting or switching phones clears them. Disabling sync also forgets the automatic sync permission. Selected favourites are shared across phones and stay on the SD card until removed. Remove them before sharing the card. The contact list and recent calls both require contact sharing. Calls additionally require the separate **Calls** switch.

### After restarting

Your favourites and their order are saved in `clio843/phone.txt`. When the approved phone reconnects, ClioPlay requests a fresh contact list if **Auto-sync contacts** is on. Open **Recent calls** to see the shared call log. Before sync finishes, an incoming call can show a saved favourite’s name or the caller’s number.

### Troubleshooting phone sync

- **Allow contacts on phone** — Check contact sharing for the paired device in your phone’s Bluetooth settings, then choose **Refresh contacts**.
- **Sync failed** — Check contact sharing on the phone, reconnect it, then choose **Refresh contacts**. If the problem persists, check that Carminat is up to date.
- **Calls unavailable** — Check **Calls** and whether the phone supports Bluetooth hands-free controls. Contact sharing and call controls connect separately.

Update Carminat itself to install receiver fixes. Updating Link alone leaves the software on the SD card unchanged.

If the problem persists, turn on **Settings → System → Debug log**, reproduce it once while parked, then turn logging off. After a full shutdown, check `clio843/bt.log` for `PBAP` (phonebook), `HFP` (calls) and `RFCOMM` (connection) entries. Remove device names, addresses and personal information before sharing any log excerpts.

## Phone widget

While parked, connect your usual paired music phone. Turn on **Settings → Phone → Calls**. This is a global setting for the connected phone. Keep it off if another hands-free system handles calls. It requires working Bluetooth and a phone that accepts a Hands-Free Profile control connection.

When ClioPlay Link sends data to the car, the music card stays hidden until the phone sends normal track information again. While the receiver acquires a GPS fix, **Waiting for GPS** appears opposite the clock. Other notifications temporarily take priority.

Use either soft key to select Favourites or Recents. Recents uses the connected phone’s contact permission and keeps the current list visible while checking for changes after a call. Both widgets disappear on disconnect.

- For manual favourites without contact sync, create a plain UTF-8 file named `clio843/phone.txt` on the SD card. Use one number and name per line, for example `+442079460123|Office`. Use 5–15 digits with an optional leading +, no spaces or punctuation, and short names (55 UTF-8 bytes maximum). The first 20 valid entries in a file up to 2 KiB are shown in order. Restart or toggle Calls off and on to reload. Anyone using the card can read and dial these numbers. The editor refuses to overwrite a malformed or oversized file.
- Move through the list with Up, Down or the knob. **OK calls the selected number immediately.**
- On an incoming call the panel opens on the map. **Answer** is above **Decline**. Press Down to change selection, then OK. An exact number match shows the favourite name first, then the synced contact name. Use the phone for additional or held calls.
- **OK → Phone only** asks Bluetooth to release the call audio link and returns to the live call display. You can still end the call from the widget. When the call ends, favourites and incoming calls work as usual. This is a one-way action. Choose the audio output on the phone if you want to switch again.
- During a call, OK opens actions. Select **End call** to hang up. Press **BACK** to keep the call available in Full Map with an elapsed-time indicator. Press it again to return. A soft key lets you browse other widgets during an active call.

Calls are off by default. Test with a consenting caller while parked before relying on it. Switch Calls off if your phone routes calls incorrectly.
