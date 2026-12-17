"""Build flash-only fonts, logo, questions and English audio from the web project."""
import io, json, os, pathlib, subprocess
from PIL import Image, ImageDraw, ImageFont
import cairosvg

here = pathlib.Path(__file__).resolve().parent
os.chdir(here.parent)
src = here / 'SAIL'
data = json.loads(subprocess.check_output(['node','--input-type=module','-e',"""
 import {cards,version} from './watch/watch.mjs'
 import {demoClass} from './docs/classdemo.js'
 const p=demoClass().people[0]
 console.log(JSON.stringify({cards:cards(p),version:version(p)}))
"""]))
text = json.dumps(data, ensure_ascii=False)
for name in ['face.h','study.h','SAIL.ino','watch_network.h','watch_update.h']:
    if (src/name).exists():
        text += (src/name).read_text()
text += pathlib.Path('docs/campus.js').read_text()+pathlib.Path('watch/watch.mjs').read_text()
chars = sorted(set(chr(i) for i in range(32,127)) | {c for c in text if ord(c)>127})
def array(out, label, values, typ='uint8_t'):
    print('static const',typ,label+'[] = {',file=out)
    for n in range(0,len(values),32):
        print(','.join(map(str,values[n:n+32]))+',',file=out)
    print('};',file=out)

with (src/'generated.h').open('w') as out:
    print('#pragma once\n#include <stdint.h>',file=out)
    print('static const char deckVersion[]="'+data['version']+'";',file=out)
    for name,rows in zip(['english','maths'],data['cards']):
        print('static const char *const '+name+'[][2]={',file=out)
        for a,b in rows:
            print('{'+json.dumps(a,ensure_ascii=False)+','+json.dumps(b,ensure_ascii=False)+'},',file=out)
        print('};',file=out)
    logo=Image.open(io.BytesIO(cairosvg.svg2png(url='docs/brand/marks/sail.svg',output_width=80,output_height=103)))
    bg=Image.new('RGB',logo.size,'#190e1c')
    bg.paste(logo,mask=logo.getchannel('A'))
    array(out,'sailLogo',[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in bg.getdata()],'uint16_t')
    print('struct Glyph {uint32_t code,offset; int16_t x,y,w,h,advance;};',file=out)
    for size in [23,29,38]:
        file='NotoSansCJK-'+('Regular' if size==23 else 'Bold')+'.ttc'
        font=ImageFont.truetype(str(pathlib.Path(os.environ.get('NOTO','/usr/share/fonts/opentype/noto'))/file),size,index=2)
        pixels=bytearray()
        print('static const Glyph glyphs'+str(size)+'[] = {',file=out)
        for c in chars:
            l,t,r,b=font.getbbox(c,anchor='ls')
            tile=Image.new('L',(r-l,b-t))
            ImageDraw.Draw(tile).text((-l,-t),c,font=font,anchor='ls',fill=255)
            print('{%d,%d,%d,%d,%d,%d,%d},'%(ord(c),len(pixels),l,t,r-l,b-t,round(font.getlength(c))),file=out)
            pixels.extend(tile.tobytes())
        print('};',file=out)
        array(out,'mask'+str(size),pixels)
with (src/'generatedVoice.h').open('w') as out:
    audio=bytearray()
    offsets=[0]
    for word,_ in data['cards'][0]:
        assert word.replace(' ','').isalpha()
        audio.extend(subprocess.check_output(['ffmpeg','-v','error','-f','lavfi','-i',
          'flite=voice=slt:text='+word,'-af','volume=1.5','-ar','16000','-ac','1','-f','s16le','-']))
        offsets.append(len(audio))
    array(out,'pcmOffset',offsets,'uint32_t')
    array(out,'pcm',audio)
