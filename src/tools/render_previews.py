#!/usr/bin/env python3
"""Render the README's short GIFs from ClioPlay's native framebuffer."""

import argparse
import json
from pathlib import Path
import shutil
import sys
import subprocess
import tempfile
from PIL import Image, ImageChops
from render_gallery import CHAPTERS, ROOT, SCENES, sha

# Shared palette encoder for the companion update walkthrough.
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

def capture(folder, maps):
    """Use a disposable SD tree. The driver never touches simulator saves."""
    card = folder/'state/clio843'
    card.mkdir(parents=True)
    for name in ('clio843/font.bin', 'card-template/clio843/prefs.ini'):
        shutil.copyfile(ROOT/name, card/Path(name).name)
    (card/'maps').symlink_to(maps.resolve(), target_is_directory=True)
    subprocess.run([sys.executable, 'tools/text_engine.py', '--target', 'host'], cwd=ROOT, check=True)
    exe = folder/'showcase'
    subprocess.run(['clang', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                    '-fno-strict-aliasing', '-DCLIO_UNICODE=1', '-Iclio843/src', 'prototype/showcase.c',
                    'build/text-host/libtext.a', '-lc++', '-o', exe], cwd=ROOT, check=True)
    subprocess.run([exe], cwd=folder, check=True)


def encode_native(source, path):
    """One stable RGB565 colour mapping per cabin. Encode only changed rectangles."""
    frames, delays = [], []
    size = (480, 272)
    tick_bytes = 2 * size[0] * size[1]
    previous = None
    with source.open('rb') as stream:
        while raw := stream.read(tick_bytes):
            if len(raw) != tick_bytes:
                raise ValueError('Truncated native frame in ' + source.name)
            if raw == previous:
                delays[-1] += 40
                continue
            frames.append(Image.frombytes('RGB', size, raw, 'raw', 'BGR;16'))
            delays.append(40)
            previous = raw
    if len(frames) < 2 or sum(delays) > 15000:
        raise ValueError('Invalid frame count or duration in ' + source.name)

    # Each cabin starts a new shot of equal length. Give its gradients the
    # entire palette, then keep that palette fixed throughout the sweep and
    # map fade. Sample real pixels to retain fine ticks and type.
    shots = {'startup': 5, 'themes': 4, 'sport-numerals': 3}.get(source.stem, 1)
    indexed = []
    elapsed = 0
    for shot in range(shots):
        start = end = len(indexed)
        while elapsed * shots < (shot+1) * sum(delays):
            elapsed += delays[end]
            end += 1
        if elapsed * shots != (shot+1) * sum(delays):
            raise ValueError('Cabin cut not aligned in ' + path.name)
        samples = Image.new('RGB', (240, 136 * (end-start)))
        for i, frame in enumerate(frames[start:end]):
            samples.paste(frame.resize((240, 136), Image.Resampling.NEAREST), (0, 136*i))
        palette = samples.quantize(colors=256-len(POINTER_COLOURS))
        reserved = [c for rgb in POINTER_COLOURS for c in rgb]
        palette.putpalette(reserved + palette.getpalette()[:768-len(reserved)])
        indexed.extend(f.quantize(palette=palette, dither=Image.Dither.NONE) for f in frames[start:end])
    options = {'palette': palette.getpalette()} if shots == 1 else {}
    indexed[0].save(path, save_all=True, append_images=indexed[1:], duration=delays,
                    loop=0, disposal=1, optimize=False, **options)

    # Reconstruct every presentation tick after GIF delta compression. Identical
    # quantized neighbours may coalesce, but no stale pixels or dropped holds.
    with Image.open(path) as result:
        if result.size != size or result.info.get('loop') != 0 or result.n_frames < 2:
            raise ValueError('Invalid recording ' + path.name)
        pos = 0
        for i in range(result.n_frames):
            result.seek(i)
            rgb = result.convert('RGB')
            # Check the flat tile beside the arrow during every sweep. The
            # brand colour must also survive quantisation without a top stripe.
            tick = sum(delays[:pos]) // 40
            if source.stem == 'startup' and tick % 62 < 28:
                if rgb.crop((221, 95, 225, 134)).getcolors(1) is None:
                    raise ValueError(f'Uneven logo fill in startup frame {i}')
            decoded = rgb.tobytes()
            remaining = result.info['duration']
            while remaining > 0:
                if pos >= len(delays) or decoded != indexed[pos].convert('RGB').tobytes():
                    raise ValueError(f'Frame mismatch in {path.name} at {i}')
                remaining -= delays[pos]
                pos += 1
            if remaining:
                raise ValueError('Incorrect playback timing in ' + path.name)
        if pos != len(delays):
            raise ValueError('Missing frames in ' + path.name)
        return dict(frames=result.n_frames, duration_ms=sum(delays), sha256=sha(path))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--maps', type=Path, help='UK atlas folder for the native drive')
    parser.add_argument('--list', action='store_true')
    args = parser.parse_args()
    if args.list:
        for _, name, _ in SCENES:
            print(name+'.gif')
        return
    if not args.maps or not (args.maps/'atlas.cpa').is_file():
        parser.error('--maps requires a built UK atlas')
    programs = {name:sha(ROOT/'clio843'/name) for name in ('clio040','cliospl','clioa2dp')}
    inputs = ['tools/render_gallery.py', 'tools/render_previews.py', 'prototype/showcase.c',
              'prototype/runtime.c', 'prototype/driving.h', 'card-template/clio843/prefs.ini','clio843/font.bin']
    native = {p.relative_to(ROOT).as_posix():sha(p) for p in sorted((ROOT/'clio843/src').rglob('*'))
              if p.suffix in ('.c','.h','.cc') and 'recovered' not in p.parts and p.is_file()}
    manifest = dict(schema='clioplay-readme-previews-1', version=(ROOT/'VERSION').read_text().strip(),
                    native_sources=native, executables=programs,
                    generator_inputs={f:sha(ROOT/f) for f in inputs}, previews={})
    demo = ROOT/'docs/demo'
    index = ['# ClioPlay 6 in motion', '',
             'Choose a recording to watch at the original 480 × 272 resolution. Each clip uses the native Carminat renderer with a UK atlas and simulated inputs, including the drive, phone, weather and radio. Timing illustrates the controls, not device performance.', '',
             '[Simulator controls](../../prototype/README.md) · [Recording instructions](../release-workflow.md)']
    (ROOT/'build').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        stage = Path(tmp)
        capture(stage, args.maps)
        for section, scenes in CHAPTERS.items():
            index.extend(['', '## ' + section, ''])
            for raw, name, title in scenes:
                path = stage/(name+'.gif')
                report = encode_native(stage/(raw+'.rgb565'), path)
                manifest['previews'][path.name] = report
                index.append(f'- [{title}]({path.name}) · {report["duration_ms"]/1000:.1f} s')
        index.extend(['', 'The [Bluetooth update walkthrough](bluetooth-update.gif) pairs Link with the native update screen. Bluetooth replies are simulated.', ''])
        (stage/'README.md').write_text('\n'.join(index))
        (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
        for name in (*manifest['previews'],'README.md','manifest.json'):
            (stage/name).replace(demo/name)


if __name__=='__main__':
    main()
