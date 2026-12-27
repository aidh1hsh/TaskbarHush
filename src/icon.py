import struct as s
from math import hypot
from pathlib import Path

def draw(n, paused):
    buf=bytearray()
    for j in reversed(range(n)):
        for i in range(n):
            rgb=[0,0,0]
            count=0
            for a in range(4):
                for b in range(4):
                    x=(i+(a+.5)/4)*16/n
                    y=(j+(b+.5)/4)*16/n
                    # A folded leaf floats over a narrow taskbar.
                    if hypot(max(0,abs(x-8)-5),y-14)<=1:
                        c=(110,81,45)
                    else:
                        u=(x-y+5)/14
                        v=x+y-14
                        if not 0<u<1: continue
                        width=4.1*(4*u*(1-u))**.85
                        if abs(v)>width: continue
                        c=(163,162,16) if v<0 else (119,98,18)
                        if abs(v)<.65*(1-u) and u<.83: c=(245,255,247)
                    if paused:
                        blue, green, red = c
                        gray = (blue * 11 + green * 59 + red * 30 + 50) // 100
                        c = (gray, gray, gray)
                    count+=1
                    for k in range(3):rgb[k]+=c[k]
            buf.extend([v//max(count,1) for v in rgb]+[round(count*255/16)])
    return s.pack('<IiiHH6I',40,n,n*2,1,32,0,len(buf),0,0,0,0)+buf+bytes(((n+31)//32)*4*n)

def write_icon(filename, sizes, paused=False):
    head = s.pack('<HHH', 0, 1, len(sizes))
    data = b''
    for n in sizes:
        block = draw(n, paused)
        head += s.pack('<BBBBHHII', n, n, 0, 0, 1, 32, len(block), 6+16*len(sizes)+len(data))
        data += block
    Path(__file__).with_name(filename).write_bytes(head + data)

write_icon('taskbarhush.ico', [16, 20, 24, 32, 40, 48, 64])
write_icon('paused.ico', [16, 20, 24, 32], paused=True)
