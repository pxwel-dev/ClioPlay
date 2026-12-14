#!/usr/bin/env python3
"""Capture the local Link PWA at a genuine portrait viewport, with real OSM tiles.
Only the Bluetooth transport is simulated. Never substitutes offline-grid captures.
"""
import argparse
import functools
import http.server
import json
import re
import threading
import time
from pathlib import Path
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright, TimeoutError as PlaywrightTimeout
from PIL import Image

STOPS = [{'name':'Manchester Airport','lat':53.36500,'lon':-2.27280},
         {'name':'Stockport','lat':53.40830,'lon':-2.14940},
         {'name':'MediaCityUK','lat':53.47220,'lon':-2.29900}]
VIEWPORT = {'width':390,'height':844}
LAYOUT = 'portrait-osm-v1'
SIM = r'''
// Capture-only transport override; production UI and routing display stay intact.
ClioTransport.prototype.sendTrip=async function(stops,{onStep}={}){
 if(stops.length!==3 || stops.some((s,i)=>s.name!==['Manchester Airport','Stockport','MediaCityUK'][i]))throw Error('Wrong demo itinerary');
 const schedule=buildClp3TripPackets(stops,this.nextSeq,this.batchSeq);
 if(schedule.length!==3)throw Error('Wrong CLP3 schedule');
 for(let i=0;i<schedule.length;i++){
  onStep?.(i,schedule.length,schedule[i].stopIndex,'sending');
  await new Promise(r=>setTimeout(r,700));
  onStep?.(i,schedule.length,schedule[i].stopIndex,'done');
 }
 this.clp3Confirmed=true;return {ok:true,status:'ack',count:schedule.length};
};
ClioTransport.prototype.ping=async function(){this.clp3Confirmed=true;return {ok:true,status:'ack'};};
ClioTransport.prototype.syncChanges=async function(){this.clp3Confirmed=true;return {ok:true,status:'ack'};};
ClioTransport.prototype.syncWeatherPreference=async function(){return {ok:true,status:'ack',enabled:true};};
ClioTransport.prototype.confirmH2ForecastInventory=async function(){return {ok:true,status:'ack'};};
ClioTransport.prototype.sendDurableH2ForecastSnapshot=async function(){this.clp3Confirmed=true;return {ok:true,status:'ack'};};
ClioTransport.prototype.withWeatherForeground=async function(fn){return await fn();};
'''
# Observe the production tile cache after draw; no tile URLs, pixels or layout are modified.
MAP_OBSERVER = r'''
const originalDemoDraw = ClioMiniMap.prototype.draw;
ClioMiniMap.prototype.draw = function(...args) {
 const result = originalDemoDraw.apply(this,args);
 window.__phoneDemoMap = this;
 return result;
};
'''
TILE_STATUS = r'''() => {
 const m=window.__phoneDemoMap;
 if(!m || !m.width || !m.height || m.stops.length!==3) return null;
 const z=Math.max(3,Math.min(18,Math.round(m.zoom))), n=2**z;
 const scale=256*2**(m.zoom-z);
 const lat=Math.max(-85.051128,Math.min(85.051128,m.centerLat))*Math.PI/180;
 const cx=(m.centerLon+180)/360*n;
 const cy=(1-Math.log(Math.tan(lat)+1/Math.cos(lat))/Math.PI)/2*n;
 const x0=Math.floor(cx-m.width/2/scale), x1=Math.ceil(cx+m.width/2/scale)-1;
 const y0=Math.max(0,Math.floor(cy-m.height/2/scale)), y1=Math.min(n-1,Math.ceil(cy+m.height/2/scale)-1);
 let total=0,loaded=0,failed=0;
 for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){
  total++;const tile=m.tiles.get(`${z}:${((x%n)+n)%n}:${y}`);
  if(tile?.loaded && !tile.failed && tile.img?.naturalWidth>0) loaded++;
  if(tile?.failed) failed++;
 }
 return {total,loaded,failed,zoom:z};
}'''
class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self,*args): pass

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--link',required=True,type=Path)
    p.add_argument('--output',required=True,type=Path)
    p.add_argument('--tile-timeout',type=int,default=60,help='Seconds to wait for visible OSM tiles')
    a=p.parse_args()
    if a.tile_timeout<1:p.error('--tile-timeout must be positive')
    root=a.link.resolve();out=a.output.resolve()
    for name in ('index.html','transport.js','mini-map.js'):
        if not (root/name).is_file():p.error(f'Missing Link file: {root/name}')
    out.mkdir(parents=True,exist_ok=False)
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(root)))
    threading.Thread(target=server.serve_forever,daemon=True).start()
    base=f'http://127.0.0.1:{server.server_port}';shots=[];tile_errors=[]
    try:
      with sync_playwright() as pw:
        browser=pw.chromium.launch(headless=True)
        context=browser.new_context(viewport=VIEWPORT,device_scale_factor=2,is_mobile=True,has_touch=True,
                                    color_scheme='dark',service_workers='block',locale='en-GB')
        page=context.new_page()
        transport=(root/'transport.js').read_text()+SIM
        minimap=(root/'mini-map.js').read_text()+MAP_OBSERVER
        def route_request(route):
            url=urlsplit(route.request.url)
            if f'{url.scheme}://{url.netloc}'==base:
                if url.path=='/transport.js':return route.fulfill(status=200,content_type='application/javascript',body=transport)
                if url.path=='/mini-map.js':return route.fulfill(status=200,content_type='application/javascript',body=minimap)
                return route.continue_()
            # Ordinary visible map requests only; no bulk download or external weather/geocoding.
            if url.scheme=='https' and url.netloc=='tile.openstreetmap.org' and re.fullmatch(r'/\d+/\d+/\d+\.png',url.path):
                return route.continue_()
            if url.scheme=='https' and url.netloc=='api.open-meteo.com':
                # Fast deterministic forecast stub so sendTrip/adaptiveWeather completes without external weather calls.
                hrs=[f'2026-10-21T{h:02d}:00' for h in range(24)]+[f'2026-10-22T{h:02d}:00' for h in range(24)]
                body=json.dumps({'latitude':53.46,'longitude':-2.33,'hourly':{
                    'time':hrs,'temperature_2m':[14.0]*48,'wind_speed_10m':[18.0]*48,
                    'wind_gusts_10m':[26.0]*48,'visibility':[15000.0]*48,'precipitation':[0.0]*48,
                    'precipitation_probability':[20]*48,'weather_code':[2]*48}})
                return route.fulfill(status=200,content_type='application/json',body=body)
            return route.abort()
        page.route('**/*',route_request)
        def response(resp):
            if urlsplit(resp.url).netloc=='tile.openstreetmap.org' and not resp.ok:
                tile_errors.append(f'{resp.status} {resp.url}')
        page.on('response',response)
        page.add_init_script('''(stops=>{localStorage.setItem('clp-trip-queue',JSON.stringify(stops));localStorage.setItem('clp-online-enabled','1');localStorage.setItem('clp-app-theme','dark');localStorage.setItem('clp-app-lang','en');localStorage.setItem('clioplay-link-dismissed-release','5.0.0');})(%s)'''%json.dumps(STOPS))
        page.goto(base+'/',wait_until='domcontentloaded')
        page.locator('#tripList').get_by_text('Manchester Airport',exact=True).wait_for()
        canvas=page.locator('#miniMapCanvas');canvas.wait_for(state='visible')
        canvas.evaluate("el=>el.scrollIntoView({block:'center',behavior:'instant'})")
        try:
            page.wait_for_function(f'() => {{ const s=({TILE_STATUS})(); return s && s.total>0 && s.loaded===s.total; }}',timeout=a.tile_timeout*1000)
        except PlaywrightTimeout as exc:
            status=page.evaluate(TILE_STATUS)
            raise RuntimeError(f'OSM map incomplete: {status}; tile HTTP errors: {tile_errors[:8]}. Check network/OSM availability and use a fresh output directory; no demo was generated.') from exc
        page.wait_for_timeout(250) # allow the last loaded tile to be painted
        status=page.evaluate(TILE_STATUS)
        if not status or status['loaded']!=status['total'] or status['total']<=0:raise RuntimeError(f'Map incomplete: {status}')
        def capture(ms):
            name=f'phone-{ms:05d}.png';path=out/name
            page.screenshot(path=str(path),animations='disabled',scale='device')
            with Image.open(path) as image:
                if image.size!=(780,1688):raise RuntimeError(f'Unexpected phone capture dimensions: {image.size}')
            shots.append({'file':name,'ms':ms,'direct_panel':True})
            return path
        # First frame shows real OSM map, then use ordinary scrolling to the send dock.
        ready=capture(0)
        with Image.open(ready) as im:im.convert('RGB').save(out/'ready.jpg',quality=95)
        page.locator('#sendButton').scroll_into_view_if_needed();page.wait_for_timeout(100)
        capture(1500);page.locator('#sendButton').click(no_wait_after=True);start=time.monotonic()
        for ms in [1600,1850,2200,2350,2650,2900,3050,3350,3650,4000,4550,5250]:
            page.wait_for_timeout(max(0,int((ms-1600)-(time.monotonic()-start)*1000)))
            # Return to the mapped itinerary after transmission so the map is visible again.
            if ms==4000:
                canvas.evaluate("el=>el.scrollIntoView({block:'center',behavior:'instant'})")
                page.wait_for_timeout(50)
            capture(ms)
        page.locator('#navSettings').click();page.wait_for_timeout(150);capture(6400)
        page.locator('#navCar').click();page.wait_for_timeout(150);capture(7400);capture(10600)
        (out/'frames.json').write_text(json.dumps(shots,indent=2)+'\n')
        (out/'scenario.json').write_text(json.dumps({'scenario':'v43-airport-trip','stops':STOPS,'transport':'simulated',
            'layout':LAYOUT,'viewport':VIEWPORT,'device_scale_factor':2,'osm_tiles':status,'local_link':str(root)},indent=2)+'\n')
        browser.close()
    finally:server.shutdown();server.server_close()
    print(f'{out}: verified {status["loaded"]}/{status["total"]} visible OSM tiles')

if __name__=='__main__':main()
