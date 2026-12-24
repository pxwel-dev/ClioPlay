#!/usr/bin/env python3
"""Render the README's short GIFs from ClioPlay's native framebuffer."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from preview_parallel import job_option, process_map

from PIL import Image, ImageChops, ImageDraw, ImageFont
from render_gallery import (ANIMATION_SAMPLE_MS, BLUETOOTH_SAMPLES, BOOT_PRESETS, BOOT_SWEEP_SAMPLES,
                            PHONE_CALC_SAMPLES, ROUNDABOUT_ETA_SAMPLES,
                            SPEED_WARNING_SAMPLES, EXPLORE_SAMPLES, TWEEN_STEPS, ZOOM_MODE_SAMPLES, ROUTE_READY_SAMPLES,
                            TRIPS_EMPTY_SAMPLES,
                            V216_HUD_SETTINGS_SAMPLES, PERSONALISATION_SAMPLES, HANDS_FREE_SAMPLES,
                            V216_BLUETOOTH_HIDDEN_SAMPLES,
                            V220_DESTINATION_SAMPLES, V220_FREQUENT_PLACE_SAMPLES,
                            V223_SECONDARY_MANOEUVRE_SAMPLES,
                            V224_ML_ETA_HABITS_SAMPLES, V224_ML_SLOWDOWNS_SAMPLES,
                            V225_GPS_PANEL_SAMPLES, V227_CAMERA_ALERTS_SAMPLES,
                            V300_QR_SYNC_SAMPLES, V300_PHONE_LINK_SAMPLES,
                            V400_NAV_LANES_SAMPLES, V400_ROUTE_PREVIEW_SAMPLES,
                            V450_DEST_SAMPLES, V450_TRAFFIC_SAMPLES, V450_USUAL_SAMPLES, V450_STOPS_SAMPLES,
                            V400_TRIP_SUMMARY_SAMPLES,
                            ROOT, sha)



def timeline(theme, scenes):
    return [(f'{theme}/{scene}.png', ms) for scene, ms in scenes]


def timed_scenes(prefix, samples, end):
    return [(f'{prefix}-{start:04d}', stop - start)
            for start, stop in zip(samples, [*samples[1:], end])]


def previews():
    road_frames = sorted({0,5300}|{at+step for at in (100,1100,4100) for step in TWEEN_STEPS})
    status_samples = sorted({at+step for at in (0,900,1800,2800,5100,8300,10700,11900,12800) for step in TWEEN_STEPS} | {11100,11500,14000})
    metadata_samples = sorted({at+step for at in (0,900,1700,2900,4300,8500) for step in TWEEN_STEPS} | {700,2600,3900,7200,9200})
    boot = []
    for _, slug, _ in BOOT_PRESETS:
        boot += [(f'boot-{slug}-sweep-{ms:04d}', ANIMATION_SAMPLE_MS) for ms in BOOT_SWEEP_SAMPLES[:-1]]
        boot.append((f'boot-{slug}-sweep-0600', 550))
        boot += [(f'boot-{slug}-fade-{ms:04d}', ANIMATION_SAMPLE_MS) for ms in range(0, 300, ANIMATION_SAMPLE_MS)]
        boot += [(f'boot-{slug}-fade-0500', 400), (f'boot-{slug}-fade-0900', 950)]
    plans = {
        'hands-free.gif': timeline('night', timed_scenes('preview-hands-free', HANDS_FREE_SAMPLES, 29500)),
        'personalisation.gif': timeline('night', timed_scenes('preview-personalisation', PERSONALISATION_SAMPLES, 14900)),
        'v223-secondary-manoeuvre.gif': timeline('night', timed_scenes('preview-v223-secondary-manoeuvre', V223_SECONDARY_MANOEUVRE_SAMPLES, 7800)),
        'v224-ml-eta-and-habits.gif': timeline('night', timed_scenes('preview-v224-ml-eta-and-habits', V224_ML_ETA_HABITS_SAMPLES, 7600)),
        'v224-ml-slowdowns.gif': timeline('night', timed_scenes('preview-v224-ml-slowdowns', V224_ML_SLOWDOWNS_SAMPLES, 10800)),
        'v225-gps-panel.gif': timeline('night', timed_scenes('preview-v225-gps-panel', V225_GPS_PANEL_SAMPLES, 12000)),
        'v227-camera-alerts.gif': timeline('night', timed_scenes('preview-v227-camera-alerts', V227_CAMERA_ALERTS_SAMPLES, 8600)),
        'v300-qr-sync-and-connect.gif': timeline('night', timed_scenes('preview-v300-qr-sync', V300_QR_SYNC_SAMPLES, 14300)),
        'v400-navigation-lanes.gif': timeline('night', timed_scenes('preview-v400-nav-lanes', V400_NAV_LANES_SAMPLES, 11000)),
        'v400-route-preview.gif': timeline('night', timed_scenes('preview-v400-route-preview', V400_ROUTE_PREVIEW_SAMPLES, 11000)),
        'v450-automatic-destination.gif': timeline('night', timed_scenes('preview-v450-automatic-destination', V450_DEST_SAMPLES, 11500)),
        'v450-traffic-passive.gif': timeline('night', timed_scenes('preview-v450-traffic-passive', V450_TRAFFIC_SAMPLES, 14500)),
        'v450-usual-passive.gif': timeline('night', timed_scenes('preview-v450-usual-passive', V450_USUAL_SAMPLES, 14500)),
        'v450-timed-stops-and-fuel.gif': timeline('night', timed_scenes('preview-v450-timed-stops-and-fuel', V450_STOPS_SAMPLES, 14900)),
        'v400-trip-summary.gif': timeline('night', timed_scenes('preview-v400-trip-summary', V400_TRIP_SUMMARY_SAMPLES, 8800)),
        'v220-frequent-place.gif': timeline('night', timed_scenes('preview-v220-frequent-place', V220_FREQUENT_PLACE_SAMPLES, 5900)),
        'v220-destination-prediction.gif': timeline('night', timed_scenes('preview-v220-destination-prediction', V220_DESTINATION_SAMPLES, 6500)),
        'v216-hud-settings.gif': timeline('night', timed_scenes('preview-v216-hud-settings', V216_HUD_SETTINGS_SAMPLES, 10000)),
        'v216-bluetooth-hidden.gif': timeline('night', timed_scenes('preview-v216-bluetooth-hidden', V216_BLUETOOTH_HIDDEN_SAMPLES, 9600)),
        'trips-empty-layout.gif': timeline('night', timed_scenes('preview-trips-empty', TRIPS_EMPTY_SAMPLES, 10500)),
        'boot-night.gif': timeline('night', boot),
        'metadata-updates.gif': timeline('night', timed_scenes('preview-metadata', metadata_samples, 9600)),
        'status-notifications.gif': timeline('night', timed_scenes('preview-status', status_samples, 14900)),
        'driving.gif': timeline('night', [
            (f'hud-road-then-camera-{start:04d}', end - start)
            for start, end in zip(road_frames, road_frames[1:])
        ]),
        'menus.gif': timeline('night', timed_scenes('preview-menu-tour', sorted(
            {at+step for at in (0,700,1500,2300,3100,3800,4600,5400,6200,7000,7800,8600,9400) for step in TWEEN_STEPS}|{9800}), 9900)),
        'bluetooth.gif': timeline('night', timed_scenes('hud-bluetooth', BLUETOOTH_SAMPLES, 4750)),
        'v300-clioplay-link.gif': timeline('night', timed_scenes('preview-v300-phone-link', V300_PHONE_LINK_SAMPLES, 10700)),
        'speed-warning.gif': timeline('night', timed_scenes('hud-speed-warning', SPEED_WARNING_SAMPLES, 3650)),
        'map-browsing.gif': timeline('night', timed_scenes('preview-zoom-modes', ZOOM_MODE_SAMPLES, 6500)),
        'roundabout-eta.gif': timeline('night', timed_scenes('preview-roundabout-eta', ROUNDABOUT_ETA_SAMPLES, 5600)),
        'coordinate-route.gif': timeline('night', [
            ('coordinate-route-source',800), ('preview-coordinates-latitude',900),
            ('preview-coordinates-longitude',900), ('preview-coordinates-name',800),
            ('preview-coordinates-review',1100),
            *timed_scenes('coordinate-route-calculating', list(PHONE_CALC_SAMPLES), 1300),
            ('coordinate-route-preview',1400),
            *timed_scenes('coordinate-route-ready', list(ROUTE_READY_SAMPLES), 1700),
        ]),
        'map-point-route.gif': timeline('night', [
            ('map-point-driving',600),
            *timed_scenes('map-point-explore', list(EXPLORE_SAMPLES), 1000),
            ('map-point-selected',1000), ('map-point-confirm',1400),
            *timed_scenes('map-point-calculating', list(PHONE_CALC_SAMPLES), 1300),
            ('map-point-framed',1200),
            *timed_scenes('map-point-ready', list(ROUTE_READY_SAMPLES), 1700),
        ]),
    }

    return {name: gif_clock(sequence) for name, sequence in plans.items()}


def gif_clock(sequence):
    """Drop samples that have no display time at GIF's 10 ms resolution."""
    result = []
    elapsed = encoded = 0
    for frame, ms in sequence:
        elapsed += ms
        target = round(elapsed / 10) * 10
        if target > encoded:
            result.append((frame, target - encoded))
            encoded = target
    return result


# RGB565-expanded body/facet colours from the Day/Night vehicle palette.
# Keep these small but important details out of whole-scene colour averaging.
POINTER_COLOURS = ((239,113,24), (247,138,49), (247,158,66), (247,174,90))


def quantize_preview(image, palette):
    indexed = image.quantize(palette=palette, dither=Image.Dither.NONE)
    # Pillow's nearest-colour cache can merge nearby RGB buckets even with
    # reserved palette entries. Restore exact native core pixels explicitly.
    for index, colour in enumerate(POINTER_COLOURS):
        delta = ImageChops.difference(image, Image.new('RGB', image.size, colour))
        red, green, blue = delta.split()
        mask = ImageChops.lighter(ImageChops.lighter(red, green), blue).point([255]+[0]*255)
        indexed.paste(index, mask=mask)
    return indexed


def encode_gif(captures, destination, sequence):
    images = []
    for relative, _ in sequence:
        with Image.open(captures / relative) as image:
            images.append(image.convert('RGB'))
    # Share a palette across the loop so stationary map pixels stay steady.
    w, h = images[0].size
    palette_input = Image.new('RGB', (w, h * len(images)))
    for i, image in enumerate(images):
        palette_input.paste(image, (0, i * h))
    learned = palette_input.quantize(colors=256-len(POINTER_COLOURS))
    palette = Image.new('P', (1, 1))
    reserved = [channel for colour in POINTER_COLOURS for channel in colour]
    palette.putpalette(reserved + learned.getpalette()[:(256-len(POINTER_COLOURS))*3])
    indexed = [quantize_preview(image, palette) for image in images]
    durations = [ms for _, ms in sequence]
    indexed[0].save(destination, save_all=True, append_images=indexed[1:],
                    duration=durations, loop=0, optimize=True)
    with Image.open(destination) as image:
        if image.size != (480, 272) or image.n_frames < 2 or image.info.get('loop') != 0:
            raise ValueError(f'Invalid preview: {destination.name}')
        duration = 0
        for index in range(image.n_frames):
            image.seek(index)
            image.load()
            duration += image.info['duration']
        if duration != sum(durations):
            raise ValueError(f'Preview duration changed during encoding: {destination.name}')
        return {'sha256': sha(destination), 'frames': image.n_frames, 'duration_ms': duration,
                'reserved_pointer_colours': POINTER_COLOURS}


# Match the other README previews at their natural size. Each panel keeps
# its aspect ratio so the phone screenshot and native UI stay legible.
PHONE_COMPOSITE_SIZE = (480, 272)
PHONE_PANEL_BOX = (10, 24, 116, 254)
PHONE_HEAD_WIDTH = 340
PHONE_LAYOUT = 'portrait-osm-v1'
PHONE_PANEL_BOXES = {
    PHONE_COMPOSITE_SIZE: PHONE_PANEL_BOX,
    (936, 530): (96, 40, 308, 499),  # Previous published portrait composite.
}


def compose_phone(captures, output, sequence, supplied, previous):
    """Combine real portrait Link screenshots with native ClioPlay frames."""
    output.mkdir()
    frames=[]
    if supplied:
        shots=json.loads((supplied/'frames.json').read_text())
        meta=json.loads((supplied/'scenario.json').read_text())
        if meta.get('scenario')!='v43-airport-trip' or meta.get('layout')!=PHONE_LAYOUT:
            raise ValueError('Provide a new portrait capture using tools/capture_phone_demo.py')
        tiles=meta.get('osm_tiles',{})
        if not tiles.get('total') or tiles.get('loaded')!=tiles['total']:
            raise ValueError('Phone capture did not verify all visible OSM tiles')
        if meta.get('viewport')!={'width':390,'height':844} or not shots or not all(s.get('direct_panel') for s in shots):
            raise ValueError('Expected complete portrait browser screenshots')
        provenance={'kind':'local browser capture','transport':'simulated','scenario':'v43-airport-trip',
                    'website':'https://pxwel-dev.github.io/ClioPlay-Link/',
                    'layout':PHONE_LAYOUT,'viewport':meta['viewport'],'device_scale_factor':meta['device_scale_factor'],
                    'osm_tiles':tiles,'panel_box':list(PHONE_PANEL_BOX),
                    'screenshots':{Path(s['file']).name:sha(supplied/Path(s['file']).name) for s in shots},
                    'ready_sha256':sha(supplied/'ready.jpg')}
        for shot in shots:
            with Image.open(supplied/Path(shot['file']).name) as image:
                if image.size!=(780,1688):raise ValueError('Expected unscaled Retina portrait capture: '+shot['file'])
    else:
        if not previous.is_file():raise ValueError('Provide --phone-capture for the portrait composite')
        prior=json.loads((ROOT/'docs/demo/manifest.json').read_text())['previews']['v300-clioplay-link.gif'].get('browser_capture',{})
        if (prior.get('scenario')!='v43-airport-trip' or prior.get('layout')!=PHONE_LAYOUT
                or not prior.get('osm_tiles',{}).get('total')
                or prior['osm_tiles'].get('loaded')!=prior['osm_tiles']['total']):
            raise ValueError('Previous phone panel is not a verified portrait OSM capture; supply --phone-capture')
        with Image.open(previous) as image:
            panel_box=PHONE_PANEL_BOXES.get(image.size)
            if panel_box is None or prior.get('panel_box')!=list(panel_box):
                raise ValueError('Previous portrait panel dimensions changed; supply --phone-capture')
            at=0
            for i in range(image.n_frames):
                image.seek(i)
                frames.append((at,image.convert('RGB').crop(panel_box)))
                at+=image.info['duration']
        provenance={**prior,'kind':'browser panel retained from published composite','previous_gif_sha256':sha(previous),
                    'panel_box':list(PHONE_PANEL_BOX),
                    'website':'https://pxwel-dev.github.io/ClioPlay-Link/','transport':'simulated'}
    font=ImageFont.truetype(str(ROOT/'fonts/Vera.ttf'),12)
    timeline_out=[];at=0
    for index,(native,ms) in enumerate(sequence):
        if supplied:
            picked=max((s for s in shots if s['ms']<=at),key=lambda s:s['ms'],default=shots[0])
            with Image.open(supplied/Path(picked['file']).name) as image:
                panel=image.convert('RGB')
        else:
            panel=max((f for f in frames if f[0]<=at),key=lambda f:f[0])[1].copy()
        x0,y0,x1,y1=PHONE_PANEL_BOX
        panel.thumbnail((x1-x0,y1-y0),Image.Resampling.LANCZOS)
        image=Image.new('RGB',PHONE_COMPOSITE_SIZE,(12,18,26))
        draw=ImageDraw.Draw(image)
        draw.text((x0,7),'ClioPlay Link',font=font,fill='white')
        draw.text((130,7),'ClioPlay',font=font,fill='white')
        image.paste(panel,(x0,y0))
        with Image.open(captures/native) as head:
            if head.size!=(480,272):raise ValueError('Unexpected native framebuffer size')
            native_panel=head.convert('RGB')
            native_panel.thumbnail((PHONE_HEAD_WIDTH,272),Image.Resampling.LANCZOS)
            image.paste(native_panel,(130,24))
        caption=(
            '1. Plan a three-stop trip in ClioPlay Link' if at<1600
            else '2. Send destinations or scenic drives over Bluetooth' if at<3600
            else '3. Review route alternatives, stops and car settings' if at<7400
            else '4. Scan car QR to sync places & driving insights'
        )
        # Wrap to the head-unit width rather than clipping the longer captions.
        lines=[];line=''
        for word in caption.split():
            candidate=(line+' '+word).strip()
            if line and draw.textlength(candidate,font=font)>PHONE_HEAD_WIDTH:
                lines.append(line);line=word
            else:line=candidate
        if line:lines.append(line)
        draw.multiline_text((130,229),'\n'.join(lines),font=font,fill='white',spacing=3)
        name=f'{index:03d}.png';image.save(output/name);timeline_out.append((name,ms));at+=ms
    return timeline_out,provenance


def select_plans(all_plans, requested):
    if not requested:
        return all_plans
    chosen = {}
    unknown = []
    for item in requested:
        name = item if item.endswith('.gif') else f'{item}.gif'
        if name in all_plans:
            chosen[name] = all_plans[name]
        else:
            unknown.append(item)
    if unknown:
        valid = ', '.join(sorted(all_plans))
        raise SystemExit(f"Unknown GIF(s): {', '.join(unknown)}\nAvailable: {valid}")
    return chosen


def encode_preview_task(task):
    name, sequence, captures, work, supplied, previous = task
    encoded_sequence=sequence;image_root=captures;browser_report=None
    if name=='v300-clioplay-link.gif':
        image_root=work/'phone-composite'
        encoded_sequence,browser_report=compose_phone(captures,image_root,sequence,supplied,previous)
    result=encode_gif(image_root,work/name,encoded_sequence)
    if browser_report:result['browser_capture']=browser_report
    return name,result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--maps', type=Path, default=ROOT / 'navigation-output',
                        help='existing UK map bundle covering Newcastle')
    parser.add_argument('--phone-capture',type=Path,help='private external browser screenshots; otherwise reuse the published browser panel')
    parser.add_argument('--only', '--gif', dest='only', nargs='+', metavar='GIF',
                        help='regenerate only the named GIF(s), with or without .gif suffix')
    parser.add_argument('--list', action='store_true',
                        help='list all available GIF preview names and exit')
    job_option(parser)
    parser.add_argument('--verify-parallel',action='store_true',help='compare native parallel and serial RGB565 frames')
    args = parser.parse_args()
    all_plans = previews()
    if args.list:
        for name in sorted(all_plans):
            print(name)
        return
    plans = select_plans(all_plans, args.only)
    output = ROOT / 'docs/demo'
    frames = sorted({relative for sequence in plans.values() for relative, _ in sequence})
    themes = sorted({Path(relative).parts[0] for sequence in plans.values() for relative, _ in sequence})
    if themes != ['night']:
        raise ValueError('Published previews must use Night frames only')
    with tempfile.TemporaryDirectory(prefix='clioplay-readme-previews-') as temp:
        work = Path(temp)
        captures = work / 'captures'
        selection = work / 'frames.json'
        selection.write_text(json.dumps(frames))
        command = [sys.executable, str(ROOT / 'tools/render_gallery.py'),
                   '--maps', str(args.maps.resolve()), '--output', str(captures),
                   '--frame-pairs', str(selection), '--themes', *themes, '--frames-only', '--night-only',
                   '--jobs', str(args.jobs)]
        if args.verify_parallel:
            command.append('--verify-parallel')
        subprocess.run(command,check=True)
        capture=json.loads((captures/'manifest.json').read_text())
        tasks=[(name,sequence,captures,work,args.phone_capture,output/name)
               for name,sequence in plans.items()]
        encoded=dict(process_map(encode_preview_task,tasks,args.jobs,'GIF encoding'))
        reports={name:{**encoded[name], 'source_frames': [
                {'frame': relative, 'rgb565_sha256': capture['frames'][relative]['rgb565_sha256']}
                for relative, _ in sequence
            ]} for name,sequence in plans.items()}
        provenance = {
            'boot-night.gif': (
                'All five built-in Night startup themes in order (Factory default, Clio Orange, Megane Ivory, '
                'Scenic Aqua and Laguna Silver). Each theme sweeps its native instrument indicator over 600 ms, '
                'holds the completed splash, and fades into its matching Night driving map.'),
            'personalisation.gif': (
                'Parked Greater Manchester trip. Production keys cycle cabin themes (Clio Orange, Megane Ivory, '
                'Scenic Aqua and Laguna Silver), show Standard frosted glass, change the HUD accent and '
                'future route colour, save the combined theme and open three calculated routes.'),
            'hands-free.gif': (
                'Native Phone settings and widget over a parked Greater Manchester trip. '
                'RCA levels, contacts, the Recent calls widget, calls and message preview are simulated. The host capture '
                'checks outgoing dial, hang-up, answer and Phone only requests without a radio.'),
            'coordinate-route.gif': (
                'Production remote handlers open Coordinates from MAP / More, frame the '
                'calculated route and start guidance on the local map bundle. Target coordinates and nonempty '
                'route geometry are asserted. GPS is held stationary. The 1.3-second '
                'calculation display is a controlled preview interval, not a timing benchmark.'),
            'map-point-route.gif': (
                'Production remote handlers create the destination and production routing '
                'runs to R_READY on the local map bundle; target coordinates and nonempty '
                'route geometry are asserted. GPS is held stationary. The 1.3-second '
                'calculation display is a controlled preview interval, not a timing benchmark.'),
            'v223-secondary-manoeuvre.gif': (
                'Real Milton Keynes (Central Milton Keynes to Bletchley) route calculated '
                'by current production routing from the installed CPR2 routing graph '
                'with zero U-turn spurs. Vehicle movement along route vertices is '
                'simulated; production nav_maneuver_find() and nav_next_maneuver_find() '
                'drive both Turn cards across chained normal turns and roundabouts.'),
            'v224-ml-eta-and-habits.gif': (
                'Real Central London (Westminster to Paddington via Mayfair) spur-free '
                'route and a dynamically discovered legal usual-route alternative from the installed '
                'CPR2 routing graph with zero historical traffic congestion, driven by '
                'production unguided ml_pref_arcs search and calibrated '
                'ETA variance (active route stays normal route colour with no yellow bypass).'),
            'v224-ml-slowdowns.gif': (
                'Real Liverpool (Lime Street to Sefton Park) route from the installed '
                'CPR2 routing graph with zero U-turn spurs and production '
                'ml_observe_decel() / ml_hazard_level() / traffic_scan_ex() '
                'demonstrating warm repeat slowdown alerts, deduplication, cold-only '
                'silence at 18C, cold-weather slowdown alerts at 1C and winter-calibrated ETA.'),
            'v225-gps-panel.gif': (
                'Real Liverpool Waterfront (Liver Street to Lime Street) driving map '
                'demonstrating the expandable right-hand Weather and GPS panel: Right Soft '
                'opens Weather at Full (126 px: precipitation, wind, visibility and +1h to +6h '
                'hourly forecast), Down resizes Weather through Medium (88 px: +1h to +3h) '
                'and Compact (50 px: telemetry strip) and back to Full, Up switches to the '
                'GPS widget at Full (126 px: compass, heading, accuracy, satellites, altitude '
                'and coordinates) sitting cleanly above lane guidance and secondary manoeuvres, '
                'Down resizes GPS through Medium (88 px) and Compact (50 px), and Up returns '
                'to Weather at its independently saved Full size.'),
            'v227-camera-alerts.gif': (
                'Real Central London route (A3211 Victoria Embankment to Blackfriars) '
                'calculated against the UK CPR2 graph, demonstrating v2.2.7 camera '
                'warnings: matching supersampled on-map upcoming-camera badges placed '
                'on the real carriageway, flush 43 px frosted-glass camera card with '
                'BT-CTRL-style capsule progress bar, synced red overspeed rim and red '
                'map badge, clean centred red-light alert, and active average-speed '
                'zone progress with twin-camera exit marker.'),
            'v300-qr-sync-and-connect.gif': (
                'Real Manchester map and production qr_encode.h / qr_sync.h optical '
                'pipeline: Bluetooth -> Pair new phone with built-in Connect QR staying '
                'open upon pairing (Connected + Done button) until CLP3:H Link Ping '
                'auto-closes it. CLP3:Q:S folds the point confirmation in Explore '
                'and the expanded GPS clock in driving mode. CLP3:Q:A steps the '
                'CS1 frames and CLP3:Q:D flashes Synced.'),
            'v300-clioplay-link.gif': (
                'Local ClioPlay Link browser captures with simulated transport, paired with '
                'native Manchester Airport / Stockport / MediaCityUK CLP3:T delivery and real CPR2 routing. '
                'Three active-leg route alternatives are asserted before capture; the demo '
                'also shows the Trip drawer, a settings packet and optical QR sync.'),
            'v400-navigation-lanes.gif': (
                'Fenham to Metrocentre via A1 junction 71. Accelerated approach using the calculated UK CPR2 route and its matching CPG1 lane and sign records.'),
            'v400-route-preview.gif': (
                'Real Manchester 3-stop motorway route demonstrating the v4.0 Unified Live-Map Hub: '
                'smooth MAP transition from 3D driving with nav-pill fade and HC_STATUS-to-combined '
                '27 px top-left pill morph, full-width 440x162 route framing, switching 3 route '
                'alternatives, rising Trip drawer with per-leg ETAs and pinned Add stop / New / Cancel '
                'footer framing Stockport in magenta while Leg 0 stays purple, rising Options drawer '
                'recalculating Avoid motorways live, and smooth return to 3D driving. Alternative '
                'geometry on the first leg is illustrative.'),
            'v450-automatic-destination.gif': (
                'Native stationary first-use notice, acknowledged using the console, followed by a Manchester route from controlled history and calibration. '
                'Simulated RMC observations trigger the real departure gate and predictor; the confidence '
                'policy starts inferred guidance, actual CPR2 routing finishes, and physical console BACK '
                'cancels the inferred trip. Calibration data are illustrative, not measured accuracy.'),
            'v450-traffic-passive.gif': (
                'Real Central London CPR2 geometry with a legal alternative found by the production '
                'traffic search from controlled historical congestion. The same approach is replayed twice; '
                'route-relative interpolated positions reduce the numeric distance to the fork. Three injected fresh '
                'directed-road matches resolve each branch through the production passive tracker and splice. '
                'No confirmation keys; original congestion remains when the original is followed.'),
            'v450-usual-passive.gif': (
                'Real Central London CPR2 geometry and a legal familiar alternative found by the production '
                'usual-route search with controlled preference history. The signed comparison and remaining-distance '
                'label precede both branch outcomes, using simulated directed-road observations; the '
                'unselected overlay disappears and the alternative becomes active guidance when chosen.'),
            'v450-timed-stops-and-fuel.gif': (
                'Real Leeds routing and offline POI tiles with controlled parking, stop and fuel-affinity '
                'records. Parking is reviewed, then left unattended; simulated clock advances compress its '
                '30-second invitation for playback. BT CTRL and physical console BACK open a familiar stop, '
                'which is accepted before opening Nearby Fuel. No optional stop is inserted automatically.'),
            'v400-trip-summary.gif': (
                'Real Manchester route demonstrating v4.0 ignition-off Trip Summary: single '
                '30-second Shut down countdown (instant on press), immediate countdown pause into '
                'cyan sync progress once optical QR scanning starts, and automatic power-down '
                '1 second after Synced confirmation.'),
            'status-notifications.gif': (
                'Manchester map showing a simulated message and shared status pill notifications in '
                'one loop: Acquiring GPS, Volume, Phone connected, GPS active, live Weather hazard '
                '(inline weather glyph + clock pill temperature), Action confirmation, '
                'Calculating route progress, and No active route.'),
        }
        for name, note in provenance.items():
            if name in reports:
                reports[name]['routing_provenance'] = note
        generator_paths = ('tools/render_previews.py', 'tools/render_gallery.py', 'tools/preview_parallel.py', 'tools/text_engine.py', 'tools/mobility_stories.py',
                           'tests/native.c', 'tests/splash.c', 'tests/fixtures/route.h', 'clio843/font.bin')
        merged_previews = {}
        manifest_path = output / 'manifest.json'
        if args.only and manifest_path.is_file():
            prior_previews = json.loads(manifest_path.read_text()).get('previews', {})
            merged_previews = {k: v for k, v in prior_previews.items() if k in all_plans}
        merged_previews.update(reports)
        manifest = {
            'schema': 'clioplay-readme-previews-1',
            'framebuffer': '480x272 RGB565 from production C draw() and key_handle()',
            'example': (
                'Manchester baseline (Deansgate to Salford Quays) plus Central London, '
                'Milton Keynes, Liverpool, Leeds, Bristol, Edinburgh and Newcastle '
                'routes with simulated car and phone inputs; all routes and diversions '
                'are calculated by current production routing against the UK CPR2 graph; learned records and GPS/matcher inputs are controlled'
            ),
            'native_sources': capture['native_sources'],
            'executables': capture['executables'],
            'generator_inputs': {path: sha(ROOT / path) for path in generator_paths},
            'previews': merged_previews,
        }
        (work / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        for name in (*reports, 'manifest.json'):
            shutil.copyfile(work / name, output / name)
        if not args.only:
            for obsolete in ('v400-navigation-diversions.gif', 'v224-ml-parking-and-pois.gif', 'v224-ml-adaptive-hud.gif', 'boot-day.gif'):
                (output / obsolete).unlink(missing_ok=True)
    for name, report in reports.items():
        print(f'{name}: {report["duration_ms"] / 1000:g}s, {report["frames"]} frames')


if __name__ == '__main__':
    main()
