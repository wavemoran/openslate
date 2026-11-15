"""Generate the OpenSlate brand assets (SVGs and PNGs) in docs/brand/.

Usage: python tools/gen_brand.py [docs/brand] [fonts/AtkinsonHyperlegibleNext-Bold.ttf]
Needs: pip install fonttools cairosvg  (use a venv; keep it out of the repo)

Mark geometry is on a 240x240 grid. The wordmark is converted to outlines, so
the SVGs need no font. PNGs are rendered from the SVGs with cairosvg.
"""
import os, sys
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.boundsPen import BoundsPen
import cairosvg

OUT = sys.argv[1] if len(sys.argv) > 1 else "docs/brand"
TTF = sys.argv[2] if len(sys.argv) > 2 else "fonts/AtkinsonHyperlegibleNext-Bold.ttf"
os.makedirs(OUT, exist_ok=True)
INK="#0E1013"; BONE="#F5F2EA"; EMBER="#FF5A36"; INK_LIGHT="#16181C"

# Mark geometry on a 240 grid, center (120,120). Outer box 144x192 (3:4)
W=32; X0,X1,Y0,Y1=64,176,40,200   # ring center line box
R=48                              # center-line corner radius
GAPOFF=7.0                       # straight run from corner arc end to cap center
BX,BY=X1-R+R*0.70711,Y0+R-R*0.70711  # bead at corner arc midpoint (-45 deg)
BEAD_R=16
def ring_path():
    return (f"M{X1} {Y0+R+GAPOFF:.2f} L{X1} {Y1-R} A{R} {R} 0 0 1 {X1-R} {Y1} "
            f"L{X0+R} {Y1} A{R} {R} 0 0 1 {X0} {Y1-R} L{X0} {Y0+R} A{R} {R} 0 0 1 {X0+R} {Y0} "
            f"L{X1-R-GAPOFF:.2f} {Y0}")
def mark_group(ring=BONE, bead=EMBER, tx=0, ty=0, s=1.0, quad=True):
    q = ""
    return (f'<g transform="translate({tx:.2f} {ty:.2f}) scale({s:.5f})">{q}'
            f'<path d="{ring_path()}" fill="none" stroke="{ring}" stroke-width="{W}" stroke-linecap="round" stroke-linejoin="round"/>'
            f'<circle cx="{BX:.2f}" cy="{BY:.2f}" r="{BEAD_R}" fill="{bead}"/></g>')
def svg(w,h,body,bg=None,title="OpenSlate",rx=0):
    bgr=f'<rect width="{w}" height="{h}" rx="{rx}" fill="{bg}"/>' if bg else ""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
            f'role="img" aria-label="{title}"><title>{title}</title>{bgr}{body}</svg>\n')
def write(n,s): open(os.path.join(OUT,n),"w").write(s)
def png(n,w,h,src=None):
    s=src if src else open(os.path.join(OUT,n+".svg")).read()
    cairosvg.svg2png(bytestring=s.encode(),write_to=os.path.join(OUT,n+".png"),output_width=w,output_height=h)

font=TTFont(TTF); gs=font.getGlyphSet(); cmap=font.getBestCmap(); upm=font["head"].unitsPerEm; hmtx=font["hmtx"]
def gb(ch):
    bp=BoundsPen(gs); gs[cmap[ord(ch)]].draw(bp); return bp.bounds,hmtx[cmap[ord(ch)]][0]
def text_paths(text,size,x,baseline,fill,tracking=0.0,first_adv=None):
    s=size/upm; out=[]; cx=x
    for i,ch in enumerate(text):
        g=cmap[ord(ch)]; adv=hmtx[g][0]
        if i==0 and first_adv is not None:
            cx+=first_adv
        else:
            pen=SVGPathPen(gs); gs[g].draw(TransformPen(pen,(s,0,0,-s,cx,baseline)))
            out.append(f'<path d="{pen.getCommands()}" fill="{fill}"/>'); cx+=adv*s
        cx+=tracking*size
    return "".join(out),cx-x

write("openslate-mark.svg",svg(240,240,mark_group()))
write("openslate-mark-light.svg",svg(240,240,mark_group(ring=INK_LIGHT)))
write("openslate-mark-mono.svg",svg(240,240,mark_group(ring="currentColor",bead="currentColor")))
write("openslate-avatar.svg",svg(240,240,mark_group(),bg=INK)); png("openslate-avatar",512,512)

def lockup(fg,ring,bead):
    size=200.0; s=size/upm
    (ox0,oy0,ox1,oy1),oadv=gb("O"); o_h=(oy1-oy0)*s
    ms=(o_h*1.04)/192; mw=144*ms; mh=192*ms
    baseline=200.0
    o_cx=ox0*s+mw/2; o_cy=baseline-(oy0+oy1)/2*s
    first_adv=ox0*s+mw+(oadv-ox1)*s
    word,adv=text_paths("OpenSlate",size,0,baseline,fg,-0.01,first_adv)
    mark=mark_group(ring=ring,bead=bead,tx=o_cx-120*ms,ty=o_cy-120*ms,s=ms)
    top=o_cy-mh/2; bottom=baseline+4
    return adv,bottom-top,f'<g transform="translate(0 {-top:.2f})">{mark}{word}</g>'
for n,fg in [("openslate-lockup",BONE),("openslate-lockup-light",INK_LIGHT)]:
    w,h,b=lockup(fg,fg,EMBER); write(n+".svg",svg(round(w,1),round(h,1),b))

w,h,body=lockup(BONE,BONE,EMBER)
sc=760/w; tx=(1280-w*sc)/2; ty=270-h*sc/2
tag,tw=text_paths("Open-source firmware for 1–4 player life counters",34,0,0,"#9AA0A8")
write("openslate-social.svg",svg(1280,640,f'<g transform="translate({tx:.1f} {ty:.1f}) scale({sc:.4f})">{body}</g><g transform="translate({(1280-tw)/2:.1f} {ty+h*sc+90:.1f})">{tag}</g>',bg=INK))
png("openslate-social",1280,640)

def device(w,h,s):
    rx=round(w*0.075)
    return svg(w,h,mark_group(tx=w/2-120*s,ty=h/2-120*s,s=s),bg="#000",rx=rx)
write("openslate-device.svg",device(320,480,1.4)); png("openslate-device-320x480",320,480,device(320,480,1.4))
png("openslate-device-240x320",240,320,device(240,320,1.1))
print("ok", OUT)
