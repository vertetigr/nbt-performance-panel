"""Developer tooling for bundled graphics and the two documentation screens."""
from pathlib import Path
from io import BytesIO
from zipfile import ZipFile
import math
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'app/png'
WHITE = '#F2F5FF'
SILVER = '#AAB6CA'
MUTED = '#919BAD'
AMBER = '#EFA348'
S = 3
sprites = {}
font_data = None
native = False


def face(size):
    if native:
        # Keep identical layout with or without libraqm installed.
        size = {21:24, 23:25, 59:63}.get(size,size)
        return ImageFont.truetype(BytesIO(font_data),size*S,layout_engine=ImageFont.Layout.BASIC)
    return ImageFont.truetype(BytesIO(font_data),size*S)


def canvas(w=256,h=81):
    return Image.new('RGBA',(S*w,S*h))


def save(image, key):
    png=image.resize(tuple(n//S for n in image.size), Image.Resampling.LANCZOS)
    png=png.quantize(colors=128,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE)
    data=BytesIO()
    png.save(data,format='PNG',optimize=True)
    sprites[key]=data.getvalue()


def text(im,x,y,s,size=59,color=WHITE,align='mm'):
    font=face(size)
    ImageDraw.Draw(im).text((round(x*S),round(y*S)),s,font=font,fill=color,anchor=align)


def icon(im,idx,x,y):
    pen=ImageDraw.Draw(im)
    def line(*points):
        pen.line([((x+a)*S,(y+b)*S) for a,b in points],SILVER,round(1.7*S),joint='curve')
    def ring(cx,cy,r):
        pen.ellipse(((x+cx-r)*S,(y+cy-r)*S,(x+cx+r)*S,(y+cy+r)*S),outline=SILVER,width=round(1.7*S))
    if idx in (0,5):
        line((2,12),(6,12),(9,16),(15,16),(19,13),(24,13),(17,21),(6,21),(6,17),(2,13))
        line((6,12),(6,9),(11,9))
        line((25,16),(23,19),(25,21),(26,19),(25,16))
        if idx==0:
            line((15,1),(15,11))
            ring(15,11,2)
            for i in [3,6,9]:line((15,i),(19,i))
        else:
            line((10,5),(10,9))
            line((6,5),(14,5))
    if idx==1:
        ring(13,13,10)
        for i in range(12):
            a=math.pi*i/6
            line(*[(13+r*math.cos(a),13+r*math.sin(a)) for r in (9,13)])
        line((13,6),(13,16))
        ring(13,16,2)
        for y1 in (8,11):line((13,y1),(16,y1))
    if idx==2:
        for i in (18,23):
            line(*[(n+1,i+(n//3%2)*2) for n in range(0,25,3)])
        line((12,1),(12,13))
        ring(12,13,3)
        for i in (3,6,9):line((12,i),(18,i))
    if idx==3:
        line((1,9),(14,9),(16,7),(15,4),(12,4),(10,6))
        line((1,13),(16,13))
        line((1,17),(12,17),(14,19),(13,22),(10,22),(8,20))
        line((22,3),(22,17))
        ring(22,18,3)
    if idx==4:
        line((11,3),(25,3),(25,11),(18,11),(16,8))
        ring(11,14,10)
        ring(11,14,3)
        for i in range(6):
            a=i*math.pi/3
            line(*[(11+r*math.cos(a+d),14+r*math.sin(a+d)) for r,d in [(3,0),(5,.1),(7,.5)]])
    if idx==6:
        line((4,9),(7,9),(9,6),(17,6),(20,9),(22,9),(22,19),(19,19),(17,22),(9,22),(6,19),(4,19),(4,9))
        line((8,3),(18,3));line((13,3),(13,6));line((1,10),(1,18));line((25,9),(25,19))
    if idx==7:
        line((13,1),(5,14),(12,14),(10,24),(21,10),(14,10),(16,1),(13,1))
        line((21,4),(24,1));line((22,7),(26,7));line((6,5),(3,2))


def labels(en):
    im=canvas(1024,374)
    pen=ImageDraw.Draw(im)
    for x in (256,512,768):
        for row in (0,160):
            for i in range(137):
                pen.line((x*S,(row+10+i)*S,x*S,(row+11+i)*S),
                         (149,166,200,int(90*math.sin(math.pi*i/137))),S)
    for i in range(1024):
        pen.line((i*S,319*S,(i+1)*S,319*S),(157,173,204,int(135*math.sin(math.pi*i/1024))),S)
    names=(['Engine oil','Gearbox','Coolant','Intake','Boost','Oil pressure','Misfires','Knock'] if en else
           ['Масло ДВС','Темп. КПП','Антифриз','Впуск','Наддув','Давление масла','Пропуски','Детонация'])
    for i,name in enumerate(names):
        size=21
        while True:
            width=face(size).getlength(name)/S
            if width<208:break
            size-=1
        x=round((i%4)*256+128-(width+34)/2)
        y=(i//4)*160+115
        icon(im,i,x,y-13)
        text(im,x+34,y-1,name,size,align='lm')
    save(im,56600 if en else 56000)
    for n in (0,1):
        im=canvas(1024,55)
        if n:
            text(im,536,26,'Engine speed' if en else 'Обороты двигателя',21,align='rm')
            text(im,628,26,'rpm' if en else 'об/мин',21,align='lm')
        else:text(im,512,26,'No data' if en else 'Нет данных',21,MUTED)
        save(im,(56601 if en else 56400)+n)
    im=canvas()
    text(im,91,60,'.' if en else ',',48,align='ms')
    text(im,213,60,'bar' if en else 'бар',25,align='ms')
    save(im,56603 if en else 56521)


def preview(en, destination):
    # Compose directly from the released sprites and model coordinates.
    destination.mkdir(exist_ok=True)
    im=Image.new('RGBA',(1024,374))
    def put(key,x,y):
        im.alpha_composite(Image.open(BytesIO(sprites[key])).convert('RGBA'),(x,y))
    put(56600 if en else 56000,0,0)
    for i,n in enumerate([99,76,92,34]):put(56141+n,28+i*256,16)
    for i,nums in enumerate([' 068',' 341']):
        put(56603 if en else 56521,i*256,176)
        for x,c in zip([5,44,101,140],nums):put(56510 if c==' ' else 56500+int(c),x+i*256,176)
    put(56500,620,176)
    put(56523,768,176)
    put(56602 if en else 56401,0,319)
    for j,c in enumerate('2840'):put(56410+int(c),552+j*17,319)
    from frame import screen
    screen(im,face).save(destination/('panel-en.png' if en else 'panel-ru.png'))


def render(font, use_native):
    global font_data, native
    font_data, native = font, use_native
    sprites.clear()
    for en in [True,False]:labels(en)
    for n in range(-41,201):
        im=canvas(200)
        if n==-41:text(im,100,36,'—',57,MUTED)
        else:
            t=str(n).replace('-','−')
            w=face(59).getlength(t)/S
            x=(200-w-40)/2
            text(im,x,61,t,align='ls')
            text(im,x+w+6,60,'°C',27,align='ls')
        save(im,56141+n)
    for n,c in enumerate('0123456789 '):
        im=canvas(17,55)
        text(im,8.5,26,c,23)
        save(im,56410+n)
    for n,c in enumerate('0123456789 −'):
        im=canvas(40)
        text(im,20,61,c,align='ms')
        save(im,56500+n)
    for key,c,color in [(56520,'—',MUTED),(56522,' ',WHITE),(56523,'0',WHITE),(56604,'1',AMBER)]:
        im=canvas()
        text(im,128,61 if key!=56520 else 55,c,59,color,'ms')
        save(im,key)


def draw_icons():
    strip=bytearray()
    for i in range(8):
        im=canvas(30,30)
        icon(im,i,2,2)
        mask=im.resize((30,30),Image.Resampling.LANCZOS).getchannel('A')
        strip.extend(32+round(v*31/255) for v in mask.tobytes())
    return strip


if __name__=='__main__':
    if sys.argv[1:]==['--preview-native']:
        # Use the actual offline installation path for every content pixel.
        sys.path.insert(0,str(ROOT))
        from install import native_images
        native=True
        font_data=sys.stdin.buffer.read()
        with ZipFile(BytesIO(native_images(lambda command: font_data))) as pack:
            sprites={int(k[:-4]):pack.read(k) for k in pack.namelist()}
        for en in [True,False]:preview(en,ROOT/'docs')
    else:
        render(Path(sys.argv[1]).read_bytes(),False)
        OUT.mkdir(exist_ok=True)
        for key,data in sprites.items():
            (OUT/f'{key}.png').write_bytes(data)
        for en in [True,False]:preview(en,ROOT/'build')
        (ROOT/'build/icons.gray').write_bytes(draw_icons())
