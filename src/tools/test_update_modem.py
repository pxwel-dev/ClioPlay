"""Loop Link PCM through FFmpeg SBC, the device SBC decoder and update receiver."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--link',type=Path,default=ROOT.parent.parent/'ClioPlay-Send')
parser.add_argument('--ffmpeg',default='ffmpeg')
parser.add_argument('--rate',type=int,default=320)
parser.add_argument('--volume',type=float,default=.3)
mode=parser.add_mutually_exclusive_group()
mode.add_argument('--robust',action='store_true')
mode.add_argument('--stereo',type=int,choices=(2,3),help='Bits per channel symbol')
parser.add_argument('--delay',type=int,default=0,help='Delay in 48 kHz samples')
parser.add_argument('--clock',type=int,default=44100,help='Simulated source sample clock')
parser.add_argument('--erase',action='store_true',help='Silence a packet per stereo group')
parser.add_argument('--bundle',type=Path,help='Loop an actual full or delta file through SBC')
parser.add_argument('--limit',type=int,default=0)
args=parser.parse_args()
raw=b''.join((ROOT/'clio843'/p).read_bytes() for p in ('clio040','clioa2dp'))
raw+=(ROOT/'card-template/clio843/btstart.sh').read_bytes()
data=args.bundle.read_bytes() if args.bundle else zlib.compress(raw,9,wbits=-15)
if not 0<len(data)<=1572864: raise ValueError("Bundle outside wire budget")
data+=bytes(-len(data)%512)
if args.limit:
    data=data[:args.limit*512]
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    def run(*args,**kwargs):
        return subprocess.run(args,check=True,cwd=work,**kwargs)
    run('cc','-O2',ROOT/'tests/update_stereo.c','-o','receiver')
    with (work/'audio').open('wb') as out:
        run('node','--input-type=module','-e','''
import fs from "node:fs";
const {packet,stereoPacket}=await import(process.argv[1]);
const data=fs.readFileSync(0);
const count=data.length/512;
const bits=Number(process.argv[3]);
function stereo(chunk,idx,erase=false){
  const [left,right]=stereoPacket(chunk,idx,count,bits);
  const interleaved=new Float32Array(left.length*2);
  if(!erase)for(let i=0;i<left.length;i++){
    interleaved[2*i]=left[i];interleaved[2*i+1]=right[i];
  }
  fs.writeSync(1,Buffer.from(interleaved.buffer));
}
if(bits){
  for(let base=0;base<count;base+=64){
    const end=Math.min(base+64,count),parity=new Uint8Array(512);
    for(let i=base;i<end;i++){
      const chunk=data.subarray(512*i,512*i+512);
      for(let j=0;j<512;j++)parity[j]^=chunk[j];
      stereo(chunk,i|(end-base===1?32768:0),process.argv[4]==="1"&&i===base+1);
    }
    if(end-base>1)stereo(parity,base|0xc000);
  }
}else for(let i=0;i<count;i++){
  const request=(i%16===15||i===count-1)?0x8000:0;
  fs.writeSync(1,Buffer.from(packet(data.subarray(512*i,512*i+512),i|request,count,process.argv[2]==="1").buffer));
}
fs.writeSync(1,Buffer.alloc(2048));
''',(args.link/'update-modem.js').resolve().as_uri(),str(int(args.robust)),str(args.stereo or 0),str(int(args.erase)),input=data,stdout=out)
    run(args.ffmpeg,'-loglevel','error','-f','f32le','-ar','44100','-ac','2' if args.stereo else '1','-i','audio',
        '-af',f'asetrate={args.clock},aresample=48000,volume={args.volume},adelay={args.delay}S:all=1,aresample=44100','-ac','2','-c:a','sbc','-b:a',f'{args.rate}k','test.sbc')
    for flags in [('music',),() if args.stereo else ('mono',)]:
        with (work/'test.sbc').open('rb') as stream:
            run('./receiver',*flags,stdin=stream)
    result=(work/'received').read_bytes()
    seconds=(work/'audio').stat().st_size/(8 if args.stereo else 4)/44100
    good=sum(result[i:i+512]==data[i:i+512] for i in range(0,len(data),512))
    print(f'{good}/{len(data)//512} packets, {good*512/seconds:.0f} payload B/s before feedback')
    if data!=result:
        raise SystemExit('Data loss or mismatch')
