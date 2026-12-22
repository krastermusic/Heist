#!/usr/bin/env python3
"""Build the Heist user manual from docs/manual-source.txt (requires reportlab)."""
from pathlib import Path
import re
from xml.sax.saxutils import escape
from io import BytesIO
from PIL import Image, ImageOps
from reportlab.pdfgen import canvas
from reportlab.lib.utils import ImageReader
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import Paragraph
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'output/pdf/Heist-User-Manual.pdf'
version = '11.28.' + re.search(r'#define HEIST_MAC_BUILD (\d+)', (ROOT/'src/plugin.h').read_text()).group(1)
photo = Image.open(ROOT/'docs/manual-assets/shuttle-photo.png').convert('RGB')
for name, path in [('Body','tahoma.ttf'), ('BodyBold','tahomabd.ttf'),
                   ('Display','BarlowCondensed-Bold.ttf'), ('DisplayMed','BarlowCondensed-SemiBold.ttf')]:
    pdfmetrics.registerFont(TTFont(name, str(ROOT / 'tools/fonts' / path)))
pdfmetrics.registerFontFamily('Body', normal='Body', bold='BodyBold')
W,H = A4
paper='#F6F1E8'; white='#FFFDF8'; ink='#281C20'; muted='#66565B'; wine='#79243C'
deep='#401926'; rose='#E9D1D1'; rule='#D8C8BF'; gold='#AE7951'; dark='#281F23'
def col(s): return colors.HexColor(s)
def fill(c): cv.setFillColor(col(c))
def stroke(c): cv.setStrokeColor(col(c))
def rect(x,y,w,h,c,rad=0):
    fill(c)
    if rad: cv.roundRect(x,y,w,h,rad,fill=1,stroke=0)
    else: cv.rect(x,y,w,h,fill=1,stroke=0)
def txt(x,y,s,font='Body',size=10,c=ink):
    fill(c); cv.setFont(font,size); cv.drawString(x,y,s)
def right(x,y,s,font='Body',size=10,c=ink):
    fill(c); cv.setFont(font,size); cv.drawRightString(x,y,s)
def line(x,y,x2,y2,c=rule,w=1):
    stroke(c); cv.setLineWidth(w); cv.line(x,y,x2,y2)
def photo_panel(x,y,w,h,strength):
    # Tint the photograph to the paper palette and fade its edges into the page.
    size=(int(w*2),int(h*2))
    src=ImageOps.fit(photo,size,method=Image.Resampling.LANCZOS)
    tint=ImageOps.colorize(ImageOps.grayscale(src),black=deep,white=paper)
    base=Image.new('RGB',size,paper)
    mask=Image.new('L',size)
    mask.putdata([int(255*strength*min(1,xp/(size[0]*.13),
                  (size[0]-1-xp)/(size[0]*.10),yp/(size[1]*.13),
                  (size[1]-1-yp)/(size[1]*.10)))
                  for yp in range(size[1]) for xp in range(size[0])])
    img=Image.composite(tint,base,mask)
    cv.drawImage(ImageReader(img),x,y,w,h)
def para(s,x,top,width,size=11,leading=16):
    style=ParagraphStyle('p',fontName='Body',fontSize=size,leading=leading,textColor=col(ink),
                         spaceAfter=0,splitLongWords=False)
    p=Paragraph(escape(s),style)
    _,h=p.wrap(width,1000); p.drawOn(cv,x,top-h)
    return h
def knob(x,y,r):
    rect(x-r-2,y-r-3,2*r+4,2*r+4,deep,r+2)
    fill('#D4B89A'); cv.circle(x,y,r,fill=1,stroke=0)
    fill('#E6D1B4'); cv.circle(x-1,y+1,r-2,fill=1,stroke=0)
    line(x,y,x+r*.52,y+r*.58,deep,2)
def header(n,category):
    rect(0,0,W,H,paper)
    rect(0,H-8,W,8,wine)
    txt(40,H-34,'HEIST', 'Display',17,wine)
    right(W-40,H-33,'USER MANUAL  /  '+category, 'BodyBold',8,muted)
    line(40,H-43,W-40,H-43)
    line(40,42,W-40,42)
    txt(40,26,'HEIST  /  '+version,'BodyBold',8,muted)
    right(W-40,26,str(n).zfill(2),'BodyBold',9,wine)
def pageend(): cv.showPage()
raw=(ROOT/'docs/manual-source.txt').read_text()
parts=re.split(r'^@@(\d+)\|([^|\n]+)\|([^\n]+)\n',raw,flags=re.M)
pages=[]
for i in range(1,len(parts),4):
    num,cat,title,body=parts[i:i+4]
    pages.append((int(num),cat,title,body.strip().splitlines()))
assert len(pages)==42
# Each diagram is a reading aid, not a literal screenshot.
flows={
1:('SIGNAL PATH',['Sample / Synth','Pad mixer','Engine / output']),
2:('INSTALLATION',['Release ZIP','Whole bundle','Host scan']),
3:('EDITING',['Select','Adjust','Audition']),
4:('BROWSER LOAD',['Choose file','Drum / Melodic','Destination']),
5:('SOUND STRUCTURE',['Engine','Pad','Layers + synth']),
6:('SAMPLE REGION',['Start','Loop region','End']),
7:('ARTICULATION',['Attack','Hold / decay','Release']),
8:('SYNTH PATH',['Oscillator + noise','Drive / filter','Pad bus']),
9:('MODULATION',['Source','Signed depth','Destination']),
10:('HYBRID SOUND',['Samples + synth','Balance / envelope','Pad output']),
11:('PATTERN EDIT',['Place hits','Graph values','Variation']),
12:('PIANO ROLL',['Pitch','Note duration','Time']),
13:('CHORD VOICING',['Root / degree','Voicing','Chord tones']),
14:('RECORDING',['MIDI input','Quantize / count','Pattern']),
15:('ARPEGGIATION',['Held notes','Direction / rate','Gated steps']),
16:('DRAG EDIT',['Base value','Event offset','Playback']),
17:('MELODY IDEAS',['Pitch / time','Variation','Generate']),
18:('CHORD IDEAS',['Rate × count','Edit blocks','Apply']),
19:('SLICING',['Loop','Markers','Slices']),
20:('EXTRACTION',['Markers','Audio / pattern','Done']),
21:('MIX STAGES',['Layer','Pad','Global']),
22:('ROUTING',['Pad Out','Host bus','Return track']),
23:('EFFECT CHAIN',['Input','Effect slot','Mix / output']),
24:('DUCKER',['Trigger','Gain envelope','Ducked audio']),
25:('TAPE DELAY',['Input','Stereo repeats','Filtered return']),
26:('TRANSMOD',['Source slot','Depth','Control']),
27:('SCENE',['Engine patterns','Snapshot','Recall']),
28:('SONG',['Pattern / scene','Timeline','Render']),
29:('MIDI CONTROL',['Controller','Mapping range','Heist control']),
30:('EXPORT',['Source','File layout','WAV']),
31:('DIAGNOSE',['Source','Signal path','Host']),
32:('NAVIGATION',['Select','Edit','Undo']),
33:('SYNTH DESIGN',['Spectrum','Amplitude','Output']),
34:('CONTROL SIGNAL',['Modulator','Depth','Destination']),
35:('RECIPE',['Set base','Add movement','Compare']),
36:('DELIVERY',['Save','Verify','Export']),
37:('PHRASE TOOLS',['Chord / melody','Rhythm','Render / copy']),
38:('KIT BUILDER',['Library folder','Role matching','Pads 1-9']),
39:('AFTERSHOCK',['Preset','Shape / motion','Pad sound']),
40:('REVERB PATH',['Input / predelay','Diffuse / decay','Stereo output']),
41:('OUTPUT',['Pad / layer','Engine','Master']),
42:('WORKSPACE',['Skin','Scale / scroll','Sample view'])}
def sketch(num, x, y, w):
    # Schematic views of the actual editing concepts, drawn at print scale.
    if num == 11:
        for row in range(3):
            for step in range(16):
                xx=x+step*w/16; yy=y+row*14
                on=(row==0 and step%4==0) or (row==1 and step in (4,12)) or (row==2 and step%2==0)
                rect(xx,yy,w/16-2,11,'#C95470' if on else '#684154',2)
        return True
    if num == 12:
        for row in range(4):
            line(x,y+row*11,x+w,y+row*11,'#734859',.5)
            rect(x,y+row*11+1,19,9,'#E6CDB8' if row in (0,1,3) else '#86616B',1)
        for pos,row,length in [(0,0,.24),(.25,2,.19),(.46,3,.18),(.66,1,.3)]:
            rect(x+23+pos*(w-23),y+row*11+2,(w-23)*length-3,8,'#D86B83',2)
        return True
    if num == 18:
        for i,(label,bg) in enumerate([('I','#9A3D57'),('REST','#65414E'),('IV','#9A3D57'),('V','#9A3D57')]):
            xx=x+i*w/4; rect(xx,y+2,w/4-5,37,bg,4)
            if label=='REST':
                for z in range(5): line(xx+5+z*13,y+5,xx+12+z*13,y+13,'#A37A83',.7)
            fill('#FFF0DD'); cv.setFont('BodyBold',10); cv.drawCentredString(xx+(w/4-5)/2,y+22,label)
        return True
    if num == 6 or num == 19:
        import math
        mid=y+22
        line(x,mid,x+w,mid,'#85586A',.6)
        for i in range(1,180):
            amp=(.3+.7*abs(math.sin(i*.17)))*math.exp(-i/145)*17
            xx=x+i*w/180
            line(xx,mid-amp,xx,mid+amp,'#C17B8C',.8)
        marks=[.12,.84] if num==6 else [.08,.32,.55,.81]
        for m in marks:
            xx=x+m*w; line(xx,y+2,xx,y+43,'#F5D7A5',1.4)
            rect(xx-3,y+38,6,6,'#F5D7A5',1)
        return True
    return False
def diagram(num):
    title,nodes=flows[num]
    x,y,w,h=40,64,W-80,113
    rect(x,y,w,h,deep,9)
    txt(x+15,y+h-23,title,'DisplayMed',13,'#F1D3C0')
    if sketch(num,x+15,y+17,w-30): return
    gap=18; nw=(w-30-2*gap)/3
    for i,node in enumerate(nodes):
        xx=x+15+i*(nw+gap)
        rect(xx,y+19,nw,43,'#633044',5)
        stroke('#A86370'); cv.setLineWidth(.7); cv.roundRect(xx,y+19,nw,43,5,fill=0,stroke=1)
        # Fit labels within each block.
        fs=10.2
        while pdfmetrics.stringWidth(node,'BodyBold',fs)>nw-10 and fs>7: fs-=.3
        fill('#FFF0DD'); cv.setFont('BodyBold',fs); cv.drawCentredString(xx+nw/2,y+36,node)
        if i<2:
            ax=xx+nw+3; ay=y+40
            line(ax,ay,ax+11,ay,'#E7B5A7',1)
            line(ax+7,ay+3,ax+11,ay,'#E7B5A7',1)
            line(ax+7,ay-3,ax+11,ay,'#E7B5A7',1)
def content_page(num,cat,title,rows):
    actual=num+4
    header(actual,cat)
    if num in (1,11,19,23,27,33,37,40):
        photo_panel(W-315,H-390,290,252,.075)
    cv.bookmarkPage('topic'+str(num)); cv.addOutlineEntry(title,'topic'+str(num),0,False)
    txt(40,H-77,cat.upper(),'DisplayMed',15,wine)
    txt(40,H-112,title,'Display',34,ink)
    line(40,H-127,W-40,H-127,wine,1.4)
    # Layout is measured first, then drawn with a small fallback size if required.
    blocks=[]; heading=None
    for row in rows:
        if row.startswith('# '): heading=row[2:]; blocks.append(('h',heading))
        elif row.startswith('> '): blocks.append(('c',row[2:]))
        elif row.strip(): blocks.append(('p',row))
    def measure(size,leading):
        total=0
        for kind,s in blocks:
            if kind=='h': total+=28
            else:
                style=ParagraphStyle('m',fontName='Body',fontSize=size,leading=leading,splitLongWords=False)
                _,hh=Paragraph(escape(s),style).wrap(W-80-(16 if kind=='c' else 0),1000)
                total+=hh+(15 if kind=='c' else 10)
        return total
    size,leading=11,16.3
    available=(H-146)-194
    while measure(size,leading)>available and size>9.2:
        size-=.2; leading-=.35
    if measure(size,leading)>available: raise ValueError(f'Overflow {num}')
    y=H-146
    for kind,s in blocks:
        if kind=='h':
            txt(40,y-15,s,'Display',19,wine); y-=28
        elif kind=='c':
            sty=ParagraphStyle('c',fontName='Body',fontSize=size,leading=leading)
            _,hh=Paragraph(escape(s),sty).wrap(W-96,1000)
            rect(40,y-hh-9,W-80,hh+10,rose,4)
            para(s,48,y-4,W-96,size,leading); y-=hh+15
        else:
            y-=para(s,40,y,W-80,size,leading)+10
    diagram(num)
    pageend()

OUT.parent.mkdir(parents=True,exist_ok=True)
cv=canvas.Canvas(str(OUT),pagesize=A4,pageCompression=1)
cv.setTitle('Heist User Manual'); cv.setAuthor('Heist'); cv.setSubject('Heist '+version+' user guide')
# Cover
rect(0,0,W,H,deep)
rect(28,28,W-56,H-56,paper,12)
rect(40,H-69,70,7,wine,3)
txt(40,H-124,'HEIST','Display',80,wine)
txt(42,H-158,'USER MANUAL','Display',29,ink)
txt(42,H-183,'Drum sampler  /  sequencer  /  percussion synthesizer','Body',11,muted)
photo_panel(40,205,W-80,420,.82)
line(42,184,W-42,184,wine,1.3)
txt(42,151,'REFERENCE  /  WORKFLOWS  /  SOUND DESIGN','DisplayMed',15,wine)
txt(42,112,'VERSION '+version,'BodyBold',11,wine)
txt(42,89,'macOS  /  VST3 · CLAP · AUv2','Body',11,muted)
pageend()
# Clickable contents
for part in range(3):
    header(part+2,'CONTENTS')
    txt(40,H-83,'CONTENTS','Display',33,ink)
    txt(40,H-108,f'Guide index  /  {part+1} of 3','Body',10,muted)
    y=H-145
    subset=pages[part*14:(part+1)*14]
    for num,cat,title,_ in subset:
        rect(40,y-28,32,28,rose,4)
        txt(46,y-18,f'{num+4:02d}','BodyBold',10,wine)
        txt(83,y-10,cat,'DisplayMed',10,wine)
        txt(83,y-25,title,'BodyBold',11,ink)
        line(40,y-35,W-40,y-35)
        cv.linkRect('', 'topic'+str(num), (40,y-32,W-40,y+2),relative=0,thickness=0)
        y-=49
    pageend()
for page in pages: content_page(*page)
cv.save()
print(OUT)
