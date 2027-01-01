"""Rebuild Commando's equipment sprites with librsvg and DejaVu Sans."""
from html import escape
from pathlib import Path
import subprocess

out = Path(__file__).resolve().parents[1] / "data/art"
svg = []


def gradient(name, colors, horizontal=False):
    axis = 'x2="100%" y2="0%"' if horizontal else 'x2="0%" y2="100%"'
    svg.append(f'<linearGradient id="{name}" {axis}>')
    for i, color in enumerate(colors.split()):
        svg.append(f'<stop offset="{i/(len(colors.split())-1)}" stop-color="#{color}"/>')
    svg.append('</linearGradient>')


def paint(color):
    return '#' + color if len(color) == 6 and all(c in '0123456789abcdef' for c in color.lower()) else 'url(#' + color + ')'


def rect(x, y, w, h, color, r=0):
    svg.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{paint(color)}"/>')


def circle(x, y, r, color):
    svg.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{paint(color)}"/>')


def path(d, color, width=0):
    style = f'fill="none" stroke="{paint(color)}" stroke-width="{width}"' if width else f'fill="{paint(color)}"'
    svg.append(f'<path d="{d}" {style}/>')


def label(x, y, size, text, color):
    svg.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans" font-weight="bold" '
               f'font-size="{size}" text-anchor="middle" fill="#{color}">{escape(text)}</text>')


def save(name, w, h):
    data = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}">' + ''.join(svg) + '</svg>'
    subprocess.run(['rsvg-convert', '-o', out / (name+'.png')], input=data.encode(), check=True)
    svg.clear()


def keyboard():
    # 60% ANSI layout. Each unit is 24 pixels.
    gradient('rim', 'adb7c1 535c66 202832 121821 67727e')
    gradient('cap', '53606d 414956 333944')
    gradient('move', 'ffe590 ffc44d ef9631')
    gradient('load', 'a4fff3 64edd6 29bdb3')
    gradient('space', 'ceff97 a5ea71 70ba56')
    rect(0, 0, 376, 132, '080b10', 8)
    rect(1, 1, 374, 128, 'rim', 7)
    rect(3, 3, 370, 124, '303642', 5)
    rect(6, 6, 364, 119, '080c12', 3)
    special = {'W': 'move', 'A': 'move', 'S': 'move', 'D': 'move', 'R': 'load', 'SPACE': 'space'}
    rows = [
        list('~1234567890-=') + [('BACK', 2)],
        [('TAB', 1.5)] + list('QWERTYUIOP[]') + [('\\', 1.5)],
        [('CAPS', 1.75)] + list("ASDFGHJKL;'") + [('ENTER', 2.25)],
        [('SHIFT', 2.25)] + list('ZXCVBNM,./') + [('SHIFT', 2.75)],
        [('CTRL', 1.25), ('◆', 1.25), ('ALT', 1.25), ('SPACE', 6.25),
         ('ALT', 1.25), ('FN', 1.25), ('≡', 1.25), ('CTRL', 1.25)]
    ]
    for row, keys in enumerate(rows):
        x, y = 8, 8+row*23
        for key in keys:
            legend, units = key if isinstance(key, tuple) else (key, 1)
            w = int(units*24)
            active = legend in special
            rect(x, y, w-1, 22, '151b24', 3)
            rect(x+1, y, w-3, 21, '414c4c' if active else '252932', 3)
            rect(x+1, y, w-3, 18, 'fff3bc' if active else '75828d', 3)
            rect(x+1, y+1, w-3, 17, special.get(legend, 'cap'), 3)
            size = 14 if active else 9
            if len(legend)>1:
                size = 12 if active else 7
            label(x+w/2-1, y+9+size*.36, size, legend, '101922' if active else 'd8dfe5')
            if legend in ('J','F'):
                rect(x+8, y+15, 7, 1, '87909a')
            x += w
        assert x == 368
    save('keyboard', 376, 132)


def mouse():
    gradient('rim', '4c565f 929da6 101318 04070a 5f6673 242c36', True)
    gradient('body', '131a23 303944 505865 383f4c 242c38 0f131a', True)
    gradient('left', 'ffd5a0 ff906b de4631 ab3029')
    gradient('right', 'd4fff8 6efdec 2ac9bf 178784')
    gradient('wheel', '0a0a0a 5c6066 282930 0c0d0e', True)
    path('M49 19 V0', '111821', 6)
    path('M48 19 V0', '667683', 1)
    path('M49 12 C12 12 7 28 5 65 L1 111 C-2 170 100 170 97 111 L93 65 C92 28 85 12 49 12Z', 'rim')
    path('M49 13 C16 13 9 25 7 69 L4 112 C1 164 97 164 94 112 L91 69 C89 25 82 13 49 13Z', '090d14')
    path('M48 15 Q8 13 9 65 L36 71 Q44 71 44 55Z', 'left')
    path('M50 15 Q90 13 89 65 L62 71 Q54 71 54 55Z', 'right')
    path('M49 65 Q53 73 62 73 L86 68 C83 93 98 119 83 133 C68 152 30 152 15 133 C0 119 15 93 12 68 L36 73 Q45 73 49 65Z', 'body')
    path('M10 73 Q8 83 8 95 M88 73 Q90 83 90 95', '8794a2', 1)
    path('M19 134 Q49 156 79 134', '77858f', 1)
    rect(40, 23, 18, 40, '13161d', 9)
    rect(42, 26, 14, 33, '090b0e', 7)
    rect(43, 28, 12, 29, 'wheel', 5)
    for i in range(9):
        rect(44, 30+i*3, 10, 1, '11131a')
    rect(44, 70, 10, 15, '1b2029', 4)
    rect(46, 72, 6, 10, '65707d', 2)
    for j in range(3):
        rect(45, 114+4*j, 8, 1, '94a1a9')
    save('mouse', 98, 156)


def station():
    """RT-524 transceiver and R-442 receiver."""
    gradient('steel', '25271f e5d9bb 969786 423d35 1e1c18', True)
    gradient('lid', '80855b a3a77f 70744f')
    gradient('face', '76795b 63684c 444933 353b2a')
    gradient('rim', 'cec8a4 636955 34372b')
    ink = '191915'

    # Oblique view of the rack. Recess the tops and vented right walls
    # behind the faceplates, keeping the knobs and hanging cables together.
    svg.append('<g transform="matrix(.72 .1 0 .75 1 11)">')
    path('M4 68 l21 -17 h140 l-13 24 H6 Z', '392719')
    for x, w in ((5, 98), (105, 46)):
        path(f'M{x} 11 l21 -22 h{w} l-21 22 Z', 'lid')
        path(f'M{x+w} 11 l21 -22 v48 l-21 22 Z', '343626')
        for i in range(5):
            path(f'M{x+w+4} {14+5*i} l13 -14', '1d2017', 2)
        path(f'M{x+3} 9 l18 -18 h{w-4}', 'b2b48a', 1.5)
        for i in range(4):
            path(f'M{x+12+i*4} 6 l11 -12', '464b32', 2)
    rect(10, 67, 136, 6, '30261d')
    for x in (12, 86, 108, 132):
        rect(x, 59, 12, 9, ink, 2)
        rect(x, 62, 12, 2, 'rim')

    # Sloped lids, front grab bars and the shock mount rails.
    for x, w in ((5, 98), (105, 46)):
        rect(x, 11, w, 49, ink, 2)
        rect(x+2, 12, w-4, 44, 'face')
        rect(x, 10, w, 3, 'rim')
        rect(x+1, 56, w-2, 4, 'rim')
        rect(x+2, 66, w-4, 3, 'rim')
        for u in (x+2, x+w-7):
            rect(u, 15, 6, 40, ink, 3)
            rect(u, 15, 5, 38, 'steel', 2)
            for y in (13, 57):
                circle(u+2, y, 1.4, ink)
                rect(u+1, y-1, 2, 1, 'b0b09a')

    def switch(x, y, angle):
        circle(x+1, y+2, 4, '26291f')
        circle(x, y, 4, 'rim')
        circle(x, y, 3, '32382d')
        svg.append(f'<g transform="translate({x} {y}) rotate({angle})">')
        rect(-3, -1, 9, 3, ink, 1)
        rect(-3, -2, 9, 3, 'rim', 1)
        rect(2, -2, 3, 1, 'faf2cc')
        svg.append('</g>')

    for x, y, angle in ((27, 21, -22), (54, 21, 28), (66, 21, -24),
                        (23, 35, 83), (37, 35, 12), (53, 34, -35),
                        (23, 48, 14), (36, 48, -55), (125, 21, -20),
                        (121, 34, 86), (136, 34, 18)):
        rect(x-3, y-6, 6, 1, 'dcd7ad')
        switch(x, y, angle)
    rect(34, 17, 13, 9, 'ebe4c2')
    path('M34 20h13 M34 23h13 M38 17v9 M43 17v9', '887e66', .7)
    rect(72, 15, 12, 5, 'e2bc6b')
    rect(74, 17, 8, 1, '543919')
    for x in (43, 114):
        rect(x, 43, 10, 8, '151813')
        rect(x+1, 45, 8, 1, 'd4cda9')
        rect(x+2, 48, 6, 1, '888876')
    circle(17, 20, 3.5, ink)
    circle(17, 20, 2, 'a23d15')

    # The circular perforated speaker is the most distinctive feature.
    rect(68, 24, 27, 30, 'rim', 3)
    circle(81.5, 39, 13, ink)
    circle(81.5, 39, 12, '858571')
    for row in range(-5, 6):
        for col in range(-5, 6):
            dx, dy = 2.5*col+1.25*(row%2), 2*row
            if dx*dx+dy*dy < 123:
                circle(81.5+dx, 39+dy, 1, '171b13')
    for x in (70, 93):
        for y in (26, 52):
            circle(x, y, 1, ink)

    def cable(d):
        path(d, '151410', 4)
        path(d, '494941', 1.3)

    def socket(x, y):
        circle(x, y, 4.5, 'rim')
        circle(x, y, 3, ink)
        for dx in (-1, 1):
            circle(x+dx, y, .65, 'ccad72')

    def plug(x, y):
        socket(x, y)
        rect(x-3, y, 6, 9, 'steel', 2)
        rect(x-3, y+5, 6, 1, '292a21')
        rect(x-2, y+8, 4, 4, '30312c')

    socket(63, 37)
    socket(136, 20)
    cable('M88 18 Q106 18 103 6')
    cable('M116 20 Q108 14 115 5')
    socket(88, 18)
    socket(116, 20)
    cable('M58 56 C58 89 3 94 4 57 L5 32')
    cable('M65 58 C65 101 130 78 130 57')
    cable('M139 57 Q141 80 152 62 L151 33')
    for x in (58, 65, 130, 139):
        plug(x, 48)
    for i in range(10):
        path(f'M2 {37+2*i} l5 -1', '71716a', 1)
    svg.append('</g>')
    save('station', 128, 88)


if __name__ == '__main__':
    keyboard()
    mouse()
    station()
