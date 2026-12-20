"""Documentation-only approximation of the Classic Vehicle Information screen.

All shapes are drawn here. No OEM resources or frame pixels go into the plugin.
"""
from math import sin, cos, pi, exp
from PIL import Image, ImageDraw, ImageFilter

def screen(content, face):
    scale=3
    def px(*xy):
        return tuple(round(i*scale) for i in xy)
    base=Image.new('RGB',(1280,480))
    # Dark, curved display with soft reflected light along the right bezel.
    pixels=base.load()
    for y in range(480):
        for x in range(1280):
            edge=1254+21*(1-((y-280)/320)**2)-x
            shine=exp(-((x-1100)/350)**2)
            v=(13*exp(-y/55)+11*exp(-((y-248)/34)**2))*shine
            v+=22*exp(-abs(edge)/11)+7*exp(-abs(edge)/36)
            v+=6*exp(-((x-580)/520)**2-y/140)
            pixels[x,y]=(round(6+v),round(8+v),round(16+v*1.35))
    bg=base.resize(px(1280,480)).convert('RGBA')
    def layer():
        return Image.new('RGBA',bg.size)
    def line(draw,pts,fill,width=1):
        draw.line([px(*pt) for pt in pts],fill,width=max(1,round(scale*width)),joint='curve')
    def glow(img,blur):
        bg.alpha_composite(img.filter(ImageFilter.GaussianBlur(blur*scale)))
    sheen=layer()
    g=ImageDraw.Draw(sheen)
    for i in range(10):
        pts=[(x,222+(x-880)**2*(0.00031+i*.000126)) for x in range(880,1285,3)]
        line(g,pts,(180,205,255,120-i*7),1.25)
    mask=Image.new('L',(1280,1))
    mask.putdata([round(255*min(1,max(0,(x-985)/270))**2) for x in range(1280)])
    bg.paste(Image.alpha_composite(bg,sheen),mask=mask.resize(bg.size))
    light=layer()
    g=ImageDraw.Draw(light)
    g.ellipse(px(63,49,412,62),fill=(114,169,250,165))
    line(g,[(781,6),(800,49),(808,55),(1088,55)],(106,174,255,180),5)
    glow(light,11)
    chrome=layer()
    d=ImageDraw.Draw(chrome)
    white='#eff6ff'
    for x in range(10,490):
        intensity=exp(-((x-219)/140)**2)
        line(d,[(x,57),(x+1,57)],(196,223,255,int(255*intensity)),1.6)
    for x in range(811,1150):
        line(d,[(x,55),(x+1,55)],(211,233,255,int(245*min(1,(1150-x)/225))),2)
    line(d,[(778,3),(798,46),(801,51),(805,54),(811,55)],'#c6dcf8',2.2)
    # Car, stacked list and page title.
    line(d,[(13,44),(13,28),(20,17),(25,15),(44,15),(52,28),(52,44),
            (47,44),(47,40),(18,40),(18,44),(13,44)],white,2.4)
    line(d,[(10,24),(16,25),(24,26),(44,26),(52,24)],white,2.2)
    for x in (17,40):
        line(d,[(x,30),(x+8,31),(x+6,34),(x,33),(x,30)],white,1.8)
    d.rectangle(px(34,7,59,26),fill='#101422')
    for y in [10,16,22]:
        line(d,[(37,y),(57,y)],white,3)
    def label(x,y,txt,size):
        d.text(px(x,y),txt,fill=white,font=face(size),anchor='lm')
    label(82,28,'Performance Panel',31)
    label(829,27,'17:49',30)
    # Media status.
    d.ellipse(px(1022,15,1044,37),outline=white,width=5)
    d.arc(px(1028,15,1038,37),70,295,white,4)
    line(d,[(1023,23),(1043,23)],white,1.4)
    line(d,[(1036,36),(1036,26),(1048,23),(1048,33)],white,2)
    for x,y in [(1033,36),(1045,33)]:
        d.ellipse(px(x-3,y-2,x+3,y+2),fill=white)
    # Selected toolbar item with a chequered flag.
    for y in range(69,128):
        r=round(96+135*abs((y-96)/32)**1.4)
        line(d,[(0,y),(79,y)],(r,13+round(r*.1),32+round(r*.12)),1.2)
    for y in [69,126]:
        line(d,[(0,y),(79,y)],'#ffaeb4',2)
    line(d,[(0,134),(5,126),(78,126)],'#ff737b',1.8)
    def flag(u,v):
        return (22+u*6+v*3,87-u*2.7+v*5+2*sin(u*1.4))
    line(d,[flag(0,0),flag(0,6.6)],white,3.8)
    for u in range(5):
        for v in range(4):
            poly=[px(*flag(u+a,v+b)) for a,b in [(0,0),(1,0),(1,1),(0,1)]]
            d.polygon(poly,fill='#1a2030' if (u+v)%2 else white)
    line(d,[flag(u,0) for u in range(6)]+[flag(u,4) for u in reversed(range(6))]+[flag(0,0)],white,1.6)
    # Options button.
    d.ellipse(px(1228,225,1275,272),fill='#202337',outline='#adb5ca',width=4)
    for j in range(2):
        pts=[]
        for i in range(41):
            a=pi+i*pi/40
            r=7 if j else (15 if i%5 in (2,3) else 12)
            pts.append((1251+r*cos(a),249+r*sin(a)))
        line(d,pts,white,1.6)
    label(1239,256,'OPT',12)
    bg.alpha_composite(chrome)
    result=bg.resize((1280,480),Image.Resampling.LANCZOS)
    result.alpha_composite(content,(128,70))
    return result.convert('RGB')
