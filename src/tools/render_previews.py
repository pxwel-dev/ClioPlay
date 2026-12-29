#!/usr/bin/env python3
"""Render the README's short GIFs from ClioPlay's native framebuffer."""

import argparse
import json
from pathlib import Path
import os
import subprocess
import tempfile
from PIL import Image, ImageChops
from render_gallery import ROOT, SCENES, sha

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

def normalize_animation(path):
    # ImageIO may declare GIF87a even when writing GIF89a loop and delay
    # extensions. Preserve the palette, frame data and playback cadence.
    with path.open('r+b') as stream:
        if stream.read(6) == b'GIF87a':
            stream.seek(0)
            stream.write(b'GIF89a')


def capture(maps):
    log = ROOT/'build/check.log'
    log.parent.mkdir(exist_ok=True)
    env = dict(os.environ, CLIO_MAPS=str(maps.resolve()))
    with log.open('w') as stream:
        subprocess.run([ROOT/'prototype/check.command'], cwd=ROOT, env=env,
                       stdout=stream, stderr=subprocess.STDOUT, check=True)
    return Path(next(line[12:] for line in log.read_text().splitlines() if line.startswith('Captures in ')))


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
    inputs = ['tools/render_gallery.py', 'tools/render_previews.py', 'prototype/check.c',
              'tests/splash.c', 'prototype/runtime.c', 'prototype/driving.h', 'prototype/frames.m',
              'prototype/check.command', 'card-template/clio843/prefs.ini','clio843/font.bin']
    native = {p.relative_to(ROOT).as_posix():sha(p) for p in sorted((ROOT/'clio843/src').rglob('*'))
              if p.suffix in ('.c','.h','.cc') and 'recovered' not in p.parts and p.is_file()}
    manifest = dict(schema='clioplay-readme-previews-1', native_sources=native, executables=programs,
                    generator_inputs={f:sha(ROOT/f) for f in inputs}, previews={})
    captures = capture(args.maps)
    demo = ROOT/'docs/demo'
    index = ['# ClioPlay 6 screen captures', '',
             'These 480 × 272 recordings come from the native renderer on a UK atlas. The drive, phone and radio are simulated. Frame timing illustrates the sequence and does not measure Carminat performance.', '',
             'See the [simulator guide](../../prototype/README.md) for the controls. To regenerate the gallery on macOS, see the [release workflow](../release-workflow.md).', '']
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        stage = Path(tmp)
        # Use the same production sweep and timing as the cold-start test.
        (stage/'clio843').mkdir()
        subprocess.run(['cc','-O1','-DCLIO_HOST_ROOT="'+str(stage)+'/"',
                        ROOT/'tests/splash.c','-o',stage/'splash'],check=True)
        subprocess.run([stage/'splash',stage,captures/'boot.rgb565'],check=True)
        exe = stage/'frames'
        subprocess.run(['clang','-Werror','-fobjc-arc','-O2','-framework','Foundation',
                        '-framework','CoreGraphics','-framework','ImageIO',
                        ROOT/'prototype/frames.m','-o',exe], check=True)
        for raw,name,title in SCENES:
            path = stage/(name+'.gif')
            subprocess.run([exe,captures/(raw+'.rgb565'),path],check=True)
            normalize_animation(path)
            with Image.open(path) as im:
                duration = 0
                for i in range(im.n_frames):
                    im.seek(i)
                    im.load()
                    duration += im.info['duration']
                if im.size!=(480,272) or im.n_frames<2 or not 0<duration<=15000:
                    raise ValueError(f'Invalid recording {path.name} ({duration} ms)')
                manifest['previews'][path.name] = dict(frames=im.n_frames,duration_ms=duration,sha256=sha(path))
            index.append(f'- [{title}]({path.name})')
        index.extend(['', 'The separate [Bluetooth update walkthrough](v500-bluetooth-update.gif) pairs Link with the native update screen. Bluetooth replies are simulated.', ''])
        (stage/'README.md').write_text('\n'.join(index))
        (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
        for name in (*manifest['previews'],'README.md','manifest.json'):
            (stage/name).replace(demo/name)


if __name__=='__main__':
    main()
