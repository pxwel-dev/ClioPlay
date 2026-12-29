"""Render a paired Link/Carminat update demo with a local changes-only bundle and simulated transport, offline."""
import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path
from urllib.parse import urlsplit

from PIL import Image, ImageDraw, ImageFont
from playwright.sync_api import sync_playwright
from render_previews import (ROOT, PHONE_PANEL_BOX, PHONE_COMPOSITE_SIZE,
                             PHONE_HEAD_WIDTH, encode_gif, sha)

DEMO = ROOT/'docs/demo'
NAME = 'bluetooth-update.gif'
MAP = DEMO/'trips-empty-layout.gif'
SCREEN = ROOT/'clio843/src/update/screen.h'
VERSION = (ROOT/'VERSION').read_text().strip()
BUNDLE = f'clioplay-{VERSION}-0-from-5.3.4.cpupd'
GROUPS = 0
# Only the native draw routine is needed. The host must never run installation
# code, write markers or touch the real Bluetooth interface.
HOST = r'''
#define HOST_TEST
#define CLIO_HOST_ROOT "./"
#define main clio_host_main
#include "clio040.c"
#undef main
#include <stdio.h>
static char update_label[]="ClioPlay " CLIOPLAY_VERSION;
static u32 update_count,update_size;
@DRAW@
int main(void){
 if(!load_font())return 1;
 pref.theme=THEME_NIGHT;
 apply_palette(1);
 int states[]={UPD_READY,UPD_RECEIVING,UPD_VERIFY,UPD_CONFIRM,UPD_INSTALL,UPD_SAVED};
 for(int phase=0;phase<6;phase++){
  update_state=states[phase];
  update_size=phase?@COUNT@:0;
  for(update_count=phase==1?64:update_size;;update_count+=64){
   if(update_count>update_size)update_count=update_size;
   update_draw();
   fwrite(display_fb,sizeof(u16),W*H,stdout);
   if(update_count==update_size)break;
  }
 }
}
'''


def native(work,packet_count):
    source = SCREEN.read_text()
    draw = source[source.index('static void update_draw('):source.index('static void update_step(')]
    (work/'demo.c').write_text(HOST.replace('@DRAW@',draw).replace('@COUNT@',str(packet_count)))
    subprocess.run(['cc','-O1','-I',ROOT/'clio843/src',work/'demo.c','-lm','-o',work/'demo'],check=True)
    # The host presenter writes clio040.fb relative to its working directory.
    (work/'clio843').mkdir()
    (work/'clio843/font.bin').write_bytes((ROOT/'clio843/font.bin').read_bytes())
    raw = subprocess.check_output([work/'demo'],cwd=work)
    size = 480*272*2
    assert len(raw)==size*(GROUPS+5)
    for i in range(GROUPS+5):
        Image.frombytes('RGB',(480,272),raw[i*size:(i+1)*size],'raw','BGR;16').save(work/f'head{i}.png')
    return hashlib.sha256(raw).hexdigest()


# Hold each simulated Bluetooth response until the browser has been captured.
# The real update dialog, download checks, modem encoder and progress UI run.
SIM = r'''
window.demoStart=release=>{
 Object.assign(state.car,{version:"5.3.4",updateVariant:0,deltaUpdates:true,stereoUpdates:true});
 state.latestRelease=release;
 switchTab("car");renderCarTab();
 let clock=0, probe=true, answer;
 performance.now=()=>clock;
 window.advance=()=>{
   const bits=answer;answer=null;
   bits.forEach(bit=>transport._onAvrcpSignal(!bit));
 };
 transport._openSession=async()=>{};
 transport._publishMetadata=({title})=>{
   const code=title.slice(5,9);
   if(!["9993","9996","9995"].includes(code))throw Error(title);
   answer=code==="9993"?[1,1,0,1]:[1,0,1,0];
 };
 window.ready=()=>!!answer;
 window.AudioContext=class{
   state="running";
   resume(){} async close(){}
   createBuffer(){return {duration:0,copyToChannel(){}}}
   createBufferSource(){return {connect(){},start(){
     if(probe){probe=false;return}
     clock+=3000;
     answer=[0];
   }}}
 };
};
'''


def phone(work,link):
    release = json.loads((link/'release.json').read_text())
    data = (link/BUNDLE).read_bytes()
    assert release['version']==VERSION and (len(data)+32767)//32768==GROUPS
    assert hashlib.sha256(data).hexdigest()==release['bluetooth']['0']['deltas']['5.3.4']['sha256']
    with sync_playwright() as api:
        browser=api.chromium.launch()
        page=browser.new_page(viewport={'width':390,'height':844},device_scale_factor=2,
                              is_mobile=True,has_touch=True,service_workers='block',color_scheme='dark')
        page.set_default_timeout(6000)
        def route(r):
            url=urlsplit(r.request.url)
            if url.hostname!='localhost':return r.abort()
            path=link/(url.path.lstrip('/') or 'index.html')
            if path.name=='release.json':
                return r.fulfill(json={**json.loads(path.read_text()),**release})
            if path.name=='app.js':
                return r.fulfill(content_type='application/javascript',body=path.read_text()+SIM)
            if path.suffix=='.cpupd':return r.fulfill(body=data,content_type='application/octet-stream')
            if path.is_file() and path.resolve().is_relative_to(link):return r.fulfill(path=path)
            r.abort()
        page.route('**/*',route)
        page.on('pageerror',lambda error:print(error))
        page.add_init_script(f"""localStorage.setItem('clp-app-theme','dark');
            localStorage.setItem('clp-app-lang','en');
            localStorage.setItem('clioplay-link-dismissed-release','{VERSION}');""")
        page.goto('http://localhost/',wait_until='networkidle')
        page.evaluate('release=>demoStart(release)',release)
        def shot(key,selector=None):
            page.wait_for_timeout(60)
            page.screenshot(path=work/f'phone{key}.png',animations='disabled')
            if selector:
                box=page.locator(selector).bounding_box()
                return (box['x']+box['width']*.78,box['y']+box['height']*.5)
        offer='#carSoftwareUpdate'
        start='#softwareUpdate button:first-of-type.pill-action-primary'
        page.locator(offer).scroll_into_view_if_needed()
        tap1=shot('car',offer)
        page.click(offer)
        page.wait_for_selector(start+':enabled')
        tap2=shot('start',start)
        page.click(start)
        for key in ['probe','open','calibrate',*range(GROUPS)]:
            page.wait_for_function('window.ready()')
            shot(key)
            page.evaluate('advance()')
        page.wait_for_function('document.querySelector("#softwareUpdate output").textContent.startsWith("Sent.")')
        shot('sent')
        browser.close()
        return tap1,tap2


def compose(work,link,taps,digest):
    font=ImageFont.truetype(str(ROOT/'fonts/Vera.ttf'),12)
    small=ImageFont.truetype(str(ROOT/'fonts/Vera.ttf'),10)
    cyan='#67dcff'
    sequence=[]
    def frame(key,head,ms,title,hint,tap=None):
        canvas=Image.new('RGB',PHONE_COMPOSITE_SIZE,(12,18,26))
        draw=ImageDraw.Draw(canvas)
        draw.text((10,6),'ClioPlay Link',font=font,fill='white')
        draw.text((130,6),'ClioPlay  /  Carminat',font=font,fill='white')
        draw.text((469,7),'Simulated  •  sped up',font=small,fill='#a4bacd',anchor='ra')
        left,top,right,bottom=PHONE_PANEL_BOX
        with Image.open(work/f'phone{key}.png') as shot:
            assert shot.size==(780,1688)
            panel=shot.convert('RGB')
            if tap:
                (x,y),radius=tap
                x*=2
                y*=2
                r=radius*2
                ring=ImageDraw.Draw(panel,'RGBA')
                ring.ellipse((x-r,y-r,x+r,y+r),outline='white',width=7,fill=(69,210,255,85))
                ring.ellipse((x-13,y-13,x+13,y+13),fill='white')
            panel.thumbnail((right-left,bottom-top),Image.Resampling.LANCZOS)
            canvas.paste(panel,(left,top))
        with Image.open(MAP if head is None else work/f'head{head}.png') as capture:
            image=capture.convert('RGB')
            image.thumbnail((PHONE_HEAD_WIDTH,272),Image.Resampling.LANCZOS)
            canvas.paste(image,(130,24))
        for y,text,colour in [(225,title,cyan),(244,hint,'white')]:
            assert draw.textlength(text,font=font)<=PHONE_HEAD_WIDTH,text
            draw.text((130,y),text,font=font,fill=colour)
        path=f'frame{len(sequence)}.png'
        canvas.save(work/path)
        sequence.append((path,ms))

    for key,title,hint,point in [
            ('car','1. Open Car in Link','Tap Update over Bluetooth while parked.',taps[0]),
            ('start','2. Tap Start transfer','Keep the ignition on and Link open.',taps[1])]:
        frame(key,None,1250,title,hint)
        for radius in (14,22,30,38):
            frame(key,None,80,title,hint,(point,radius))
    frame('probe',None,500,'3. Link contacts the paired Carminat','The car checks for a stationary GPS fix.')
    frame('open',0,1100,'3. The update screen opens automatically','The Carminat mutes playback.')
    frame('calibrate',0,1050,'4. Link tests the Bluetooth connection','It selects a transfer speed for this phone.')
    for i in range(GROUPS):
        frame(i,i+1,max(20,3400//GROUPS//10*10),'5. Keep Link open during the transfer','Link sends the changes over Bluetooth.')
    frame('sent',GROUPS+1,1050,'6. The car checks the signed update','Wait for the version number to appear.')
    frame('sent',GROUPS+2,1950,'7. Check the version on the Carminat','Press OK to install or Back to cancel.')
    frame('sent',GROUPS+3,650,'8. Wait for the car to save the update','Keep the ignition on.')
    frame('sent',GROUPS+4,1850,'9. Restart the car after the saved message','Use Sync from Car to check the new version.')
    report=encode_gif(work,work/NAME,sequence)
    assert report['duration_ms']<=15000
    report.update(transport='simulated',example_version=VERSION,from_version='5.3.4',viewport=[390,844],
                  native_rgb565_sha256=digest,
                  inputs={p.relative_to(ROOT).as_posix():sha(p) for p in
                          (SCREEN,MAP,ROOT/'tools/render_update_demo.py',ROOT/'clio843/font.bin')},
                  link={n:sha(link/n) for n in ('release.json','app.js','index.html','styles.css','software-update.js','update-modem.js')},
                  browser_frames={p.name:sha(p) for p in sorted(work.glob('phone*.png'))})
    (DEMO/'update-demo.json').write_text(json.dumps(report,indent=2)+'\n')
    for destination in (DEMO,link/'demo'):
        (destination/NAME).write_bytes((work/NAME).read_bytes())
    print(NAME,report['frames'],report['duration_ms'])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('link',type=Path,help='Local ClioPlay Link checkout')
    folder=parser.parse_args().link.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        size=(folder/BUNDLE).stat().st_size
        GROUPS=(size+32767)//32768
        compose(work,folder,phone(work,folder),native(work,(size+511)//512))
