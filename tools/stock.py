"""Small offline renderer for the single verified Classic font revision.

The installer verifies the complete font before use. This only handles the
cmap, outlines, metrics and composite aliases the panel actually needs.
"""
from io import BytesIO
from math import ceil
from struct import pack, unpack_from
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
from zlib import compress, crc32


def u16(b, offset):
    return unpack_from('>H', b, offset)[0]


def u32(b, offset):
    return unpack_from('>I', b, offset)[0]


def outlines(data):
    """Expand TrueType point flags and delta coordinates for a simple glyph."""
    count = u16(data, 0)
    ends = unpack_from('>'+str(count)+'H', data, 10)
    p = 10 + count*2
    p += 2 + u16(data, p)
    flags = []
    while len(flags) <= ends[-1]:
        flag = data[p]
        p += 1
        repeat = data[p] if flag & 8 else 0
        p += bool(flag & 8)
        flags.extend([flag]*(1+repeat))
    axes = []
    for short, same in ((2, 16), (4, 32)):
        coords = []
        position = 0
        for flag in flags:
            if flag & short:
                position += data[p] if flag & same else -data[p]
                p += 1
            elif not flag & same:
                position += unpack_from('>h', data, p)[0]
                p += 2
            coords.append(position)
        axes.append(coords)
    points = list(zip(*axes, (f & 1 for f in flags)))
    start = 0
    for end in ends:
        ring = points[start:end+1]
        start = end+1
        # Consecutive quadratic controls imply a point at their midpoint.
        expanded = []
        for i, (x, y, on) in enumerate(ring):
            a, b, prev = ring[i-1]
            if not (on or prev):
                expanded.append(((x+a)/2, (y+b)/2, 1))
            expanded.append((x, y, on))
        if not expanded[0][2]:
            expanded.insert(0, expanded.pop())
        yield expanded + [expanded[0]]


def edges(contour):
    x, y, _ = contour[0]
    for i, (a, b, on) in enumerate(contour[1:], 1):
        if on:
            yield x, y, a, b
        else:
            c, d, _ = contour[i+1]
            start_x, start_y = x, y
            for j in range(1, 13):
                t = j/12
                u = 1-t
                nx = u*u*start_x + 2*u*t*a + t*t*c
                ny = u*u*start_y + 2*u*t*b + t*t*d
                yield x, y, nx, ny
                x, y = nx, ny
            continue
        x, y = a, b


class Typeface:
    def __init__(self, data):
        tables = {}
        for i in range(u16(data, 4)):
            name, _, offset, size = unpack_from('>4sIII', data, 12+16*i)
            tables[name] = memoryview(data)[offset:offset+size]
        self.tables = tables
        self.cache = {}
        cmap = tables[b'cmap']
        self.map = cmap[u32(cmap, 8):]
        if u16(self.map, 0) != 4 or u16(tables[b'head'], 18) != 1000:
            raise ValueError('Unexpected font format')

    def index(self, c):
        code = ord(c)
        table = self.map
        stride = u16(table, 6)
        for p in range(14, 14+stride, 2):
            if code <= u16(table, p):
                start = u16(table, p+stride+2)
                if start > code:
                    break
                delta = u16(table, p+2*stride+2)
                addr = p+3*stride+2
                off = u16(table, addr)
                gid = u16(table, addr+off+2*(code-start)) if off else code
                if gid and (gid+delta) & 65535:
                    return (gid+delta) & 65535
                break
        raise ValueError('Missing panel character '+c)

    def shape(self, gid):
        offsets = self.tables[b'loca']
        data = self.tables[b'glyf'][u32(offsets, gid*4):u32(offsets, gid*4+4)]
        if not data:
            return []
        if u16(data, 0) == 65535:
            # The required Cyrillic composites are single unshifted aliases.
            if u16(data, 10) & (8|32|64|128) or u16(data, 14):
                raise ValueError('Unsupported composite')
            return self.shape(u16(data, 12))
        return [e for contour in outlines(data) for e in edges(contour)]

    def glyph(self, c, size):
        if (c, size) in self.cache:
            return self.cache[c, size]
        gid = self.index(c)
        width = u16(self.tables[b'hmtx'], 4*gid)*size/1000
        # Eight vertical samples per row, fractional coverage at both edges.
        rows = {}
        for x, y, a, b in self.shape(gid):
            x, y, a, b = x*size/1000, -y*size/125, a*size/1000, -b*size/125
            if y > b:
                x, y, a, b = a, b, x, y
            for j in range(ceil(y-.5), ceil(b-.5)):
                rows.setdefault(j, []).append(x+(a-x)*(j+.5-y)/(b-y))
        coverage = {}
        for j, cuts in rows.items():
            cuts.sort()
            if len(cuts)%2:
                raise ValueError('Open outline')
            for left, right in zip(cuts[::2], cuts[1::2]):
                for col in range(int(left//1), ceil(right)):
                    xy = col, j//8
                    coverage[xy] = coverage.get(xy, 0) + min(col+1,right)-max(col,left)
        dots = [(x,y,round(a*31/8)) for (x,y),a in coverage.items() if a*31>=4]
        self.cache[c, size] = width, dots
        return width, dots

    def width(self, s, size):
        return sum(self.glyph(c, size)[0] for c in s)

    def draw(self, im, x, y, s, size, anchor=.5):
        x -= anchor*self.width(s, size)
        for c in s:
            advance, dots = self.glyph(c, size)
            for dx, dy, value in dots:
                im[y+dy][round(x)+dx] = value
            x += advance


def chunk(tag, data):
    return pack('>I', len(data))+tag+data+pack('>I', crc32(tag+data))


def png(im, color):
    palette = bytes(color)*32 + bytes((170,182,202))*32
    alpha = bytes(round(255*i/31) for i in range(32))*2
    raw = b''.join(b'\0'+row for row in im)
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',pack('>IIBBBBB',len(im[0]),len(im),8,3,0,0,0))+
            chunk(b'PLTE',palette)+chunk(b'tRNS',alpha)+chunk(b'IDAT',compress(raw,9))+chunk(b'IEND',b''))


def canvas(w=256, h=81):
    return [bytearray(w) for _ in range(h)]


def archive(data, icons):
    font = Typeface(data)
    muted = (145,155,173)
    out = BytesIO()
    def save(key, im, color=(242,245,255)):
        info = ZipInfo(f'{key}.png')
        info.create_system = 3
        z.writestr(info, png(im,color), compress_type=ZIP_DEFLATED)

    with ZipFile(out, 'w') as z:
        for en in (False, True):
            im = canvas(1024,374)
            for x in (256,512,768):
                for top in (10,170):
                    for y in range(137):
                        im[top+y][x] = 32+round(11*(1-((y-68)/68)**2))
            for x in range(1024):
                im[319][x] = 32+round(16*(1-((x-512)/512)**2))
            labels = (['Engine oil','Gearbox','Coolant','Intake','Boost','Oil pressure','Misfires','Knock'] if en else
                      ['Масло ДВС','Темп. КПП','Антифриз','Впуск','Наддув','Давление масла','Пропуски','Детонация'])
            for i, label in enumerate(labels):
                width = font.width(label,24)
                if width>208:
                    raise ValueError('Label too long')
                x = round((i%4)*256+128-(width+34)/2)
                y = (i//4)*160+115
                for j in range(30):
                    start = i*900+j*30
                    im[y-15+j][x-2:x+28] = icons[start:start+30]
                font.draw(im,x+34,y+8,label,24,0)
            save(56600 if en else 56000,im)
            im = canvas(1024,55)
            font.draw(im,512,35,'No data' if en else 'Нет данных',24)
            save(56601 if en else 56400,im,muted)
            im = canvas(1024,55)
            font.draw(im,536,35,'Engine speed' if en else 'Обороты двигателя',24,1)
            font.draw(im,628,35,'rpm' if en else 'об/мин',24,0)
            save(56602 if en else 56401,im)
            im = canvas()
            font.draw(im,91,60,'.' if en else ',',48)
            font.draw(im,213,60,'bar' if en else 'бар',25)
            save(56603 if en else 56521,im)
        for n in range(-41,201):
            im = canvas(200)
            if n == -41:
                font.draw(im,100,55,'—',57)
            else:
                value = str(n).replace('-','−')
                w = font.width(value,63)
                left = (200-w-40)/2
                font.draw(im,left,61,value,63,0)
                font.draw(im,left+w+6,60,'°C',27,0)
            save(56141+n,im,muted if n==-41 else (242,245,255))
        for n,c in enumerate('0123456789 '):
            im = canvas(17,55)
            font.draw(im,8.5,35,c,25)
            save(56410+n,im)
        for n,c in enumerate('0123456789 −'):
            im = canvas(40)
            font.draw(im,20,61,c,63)
            save(56500+n,im)
        for key,c,color in [(56520,'—',muted),(56522,' ',(242,245,255)),
                            (56523,'0',(242,245,255)),(56604,'1',(239,163,72))]:
            im = canvas()
            font.draw(im,128,55 if key==56520 else 61,c,63)
            save(key,im,color)
    return out.getvalue()
