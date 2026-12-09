#!/usr/bin/env python3
"""Render real ClioPlay C framebuffer animations without map files.

These previews intentionally show the production 'Map data missing' pill; no
roads, navigation geometry, or external map assets are fabricated. The route,
phone and saved-place states are controlled fixtures from tests/native.c.

Requires a host C compiler and Pillow: python3 -m pip install Pillow
Run: python3 tools/render_mapless_gifs.py --output docs/demo
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
from preview_parallel import job_option, worker_count, split_work, run_native, process_map

from PIL import Image

from mobility_stories import DESTINATION_EVENTS, FREQUENT_PLACE_EVENTS
from render_gallery import TRIPS_EMPTY_EVENTS, V216_BLUETOOTH_HIDDEN_EVENTS, V216_HUD_SETTINGS_EVENTS

ROOT = Path(__file__).resolve().parents[1]
INTERVAL_MS = 100

# Actual production key handlers and page transitions, not painted screenshots.
STORIES = {
    'trips-empty-layout.gif': {'duration': 10500, 'events': TRIPS_EMPTY_EVENTS},
    'v216-hud-settings.gif': {'duration': 10000, 'events': V216_HUD_SETTINGS_EVENTS},
    'v216-bluetooth-hidden.gif': {'duration': 9600, 'events': V216_BLUETOOTH_HIDDEN_EVENTS},
    'v220-frequent-place.gif': {'duration': 5900, 'events': FREQUENT_PLACE_EVENTS},
    'v220-destination-prediction.gif': {'duration': 6500, 'events': DESTINATION_EVENTS},
}


def build_c(root: Path, work: Path):
    native = (root / 'tests/native.c').read_text()
    native = native.replace('int main(int argc,char**argv)', 'int unused_test_main(int argc,char**argv)')
    native = native.replace('#include "fixtures/route.h"', '#include "' + str(root / 'tests/fixtures/route.h') + '"')
    functions = []
    for index, (name, story) in enumerate(STORIES.items()):
        cases = '\n'.join(f'case {when // INTERVAL_MS}: {{{action} break;}}' for when, action in story['events']
                          if when % INTERVAL_MS == 0)
        # Align sub-frame events to the next sampling tick; no action is dropped.
        cases += '\n' + '\n'.join(f'case {(when + INTERVAL_MS - 1) // INTERVAL_MS}: {{{action} break;}}'
                                  for when, action in story['events'] if when % INTERVAL_MS)
        functions.append(f'''
static void story_{index}(void){{
  fixture();hud_capture_clock=1;hud_capture_ms=s_now_ms();
  mapok=0;pref.theme=THEME_NIGHT;apply_palette(1);screen=SCR_MAP;
  pref.top_swap=pref.bottom_swap=0;hw_bluetooth_enabled=1;
  menu_reset(hud_now_ms());popup_reset();
  u32 start=hud_capture_ms;
  for(int t=0;t<{story['duration']//INTERVAL_MS};t++){{
    hud_capture_ms=start+(u32)t*{INTERVAL_MS}u;
    switch(t){{{cases}default:break;}}
    if(t==0)settle(); /* First frame begins on a readable, completed pose. */
    draw();
    assert(pref.theme==THEME_NIGHT&&theme_resolved==1);
    if(sheet_page&&sheet_page!=P_NAME){{
      assert(sheet_to_box.y>=40);
      assert(sheet_to_box.y+sheet_to_box.h<=HUD_BOTTOM_Y-7);
      assert(bottom_to==256);
    }}
    if(sheet_page==P_NAME)assert(bottom_to==0);
    if(modal!=MOD_NONE){{
      assert(popup.to.y>=40);
      assert(popup.to.y+popup.to.h<=HUD_BOTTOM_Y-7);
    }}
    char filename[100];snprintf(filename,sizeof(filename),"scene-{index}-%04d",t);
    snapshot(filename);
  }}
}}
''')
    code = '#define CLIO_BOOT_ART "' + str(root / 'clio843/src/boot_art.h') + '"\n'
    code += '#define CLIO_SOURCE "' + str(root / 'clio843/src/clio040.c') + '"\n'
    code += '#define CLIO_HOST_ROOT "host/"\n'
    code += native
    code += '\n'.join(functions)
    code += '''
int main(int argc,char**argv){
 assert(argc==4);outdir=argv[1];setbuf(stdout,0);
 unsigned first=(unsigned)atoi(argv[2]),end=(unsigned)atoi(argv[3]);
 assert(first<end&&end<=STORY_COUNT);assert(load_font());
'''
    for i in range(len(STORIES)):
        code += f' if(first<={i}&&{i}<end){{story_{i}();printf("story {i}\\n");}}\n'
    code += 'return 0;}\n'
    code = code.replace('STORY_COUNT', str(len(STORIES)))
    c = work / 'capture.c'
    c.write_text(code)
    exe = work / 'capture'
    subprocess.run(['cc', '-O1', '-Wno-unused-function', '-DCLIO_UNICODE=0', str(c), '-o', str(exe)], check=True)
    return exe


def decode(raw):
    # The production framebuffer uses native little-endian RGB565.
    import array
    pixels = array.array('H')
    pixels.frombytes(raw)
    if __import__('sys').byteorder != 'little':
        pixels.byteswap()
    rgb = bytearray(480 * 272 * 3)
    for i, pixel in enumerate(pixels):
        at = 3 * i
        r, g, b = (pixel >> 11) & 31, (pixel >> 5) & 63, pixel & 31
        rgb[at] = (r << 3) | (r >> 2)
        rgb[at+1] = (g << 2) | (g >> 4)
        rgb[at+2] = (b << 3) | (b >> 2)
    return Image.frombytes('RGB', (480, 272), bytes(rgb))


def encode(captures, path):
    height = 272
    shared = Image.new('RGB', (480, height * len(captures)))
    for index, frame in enumerate(captures):
        shared.paste(frame, (0, index * height))
    pal = shared.quantize(colors=256, dither=Image.Dither.NONE)
    palette = Image.new('P', (1, 1))
    palette.putpalette(pal.getpalette())
    frames = [image.quantize(palette=palette, dither=Image.Dither.NONE) for image in captures]
    path.parent.mkdir(parents=True, exist_ok=True)
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=INTERVAL_MS,
                   loop=0, optimize=True, disposal=2)
    with Image.open(path) as check:
        assert check.n_frames > 2 and check.size == (480, 272)
        print(f'{path}: {check.n_frames} frames, {path.stat().st_size/1024:.1f} KiB')


def encode_story(task):
    index,name,duration,temp,output=task
    frames=[decode((temp/f'scene-{index}-{tick:04d}.rgb565').read_bytes())
            for tick in range(duration//INTERVAL_MS)]
    encode(frames,output/name)
    return name


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, default=ROOT/'docs/demo')
    p.add_argument('--only', '--gif', dest='only', nargs='+', metavar='GIF',
                   help='Regenerate only selected animations (with or without .gif suffix)')
    p.add_argument('--list', action='store_true', help='List available mapless GIF names and exit')
    job_option(p)
    args = p.parse_args()
    if args.list:
        for name in sorted(STORIES):
            print(name)
        return
    if args.only:
        chosen = {n if n.endswith('.gif') else f'{n}.gif' for n in args.only}
        unknown = sorted(chosen - set(STORIES))
        if unknown:
            raise SystemExit(f"Unknown mapless GIF(s): {', '.join(unknown)}\nAvailable: {', '.join(sorted(STORIES))}")
        for name in tuple(STORIES):
            if name not in chosen: del STORIES[name]
    with tempfile.TemporaryDirectory(prefix='clioplay-mapless-') as temporary:
        temp = Path(temporary)
        exe=build_c(ROOT,temp)
        shards=split_work(list(range(len(STORIES))),worker_count(args.jobs,len(STORIES)))
        commands=[]
        for index,shard in enumerate(shards):
            cwd=temp/f'worker-{index:02d}'
            target=cwd/'host/clio843';target.mkdir(parents=True)
            shutil.copyfile(ROOT/'clio843/font.bin',target/'font.bin')
            commands.append(([exe,temp,shard[0],shard[-1]+1],cwd,cwd/'capture.log',len(shard)))
        run_native(commands,'Mapless render')
        tasks=[(i,name,story['duration'],temp,temp) for i,(name,story) in enumerate(STORIES.items())]
        names=process_map(encode_story,tasks,args.jobs,'GIF encoding')
        args.output.mkdir(parents=True,exist_ok=True)
        for name in names:
            shutil.copyfile(temp/name,args.output/name)


if __name__ == '__main__':
    main()
