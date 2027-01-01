"""Bundle only the program, loader bitmap and picture sectors. No saved games."""
from base64 import b64encode
from PIL import Image
from extract import ROOT, OUT, RGB, offset, program, decode, read_disk

disk = read_disk()
game = program(disk, 1)
ram = bytes(0x900) + game[2:]
pictures = bytearray(offset(20, 12))
offsets = []
for k in range(1,45):
    t, s = ram[0x594e+2*k:0x5950+2*k]
    start = offset(t,s)
    offsets.append(start)
    data, end = decode(disk, start)
    if len(data) != 3072:
        raise ValueError(f'Picture {k} at {t}/{s} has {len(data)} bytes')
    end = (end+255)//256*256
    pictures[start:end] = disk[start:end]

def binary(data):
    return 'Uint8Array.from(atob("' + b64encode(data).decode() + '"), c=>c.charCodeAt(0))'

src = ROOT / 'source'

def png(name, size):
    path = ROOT / 'data' / name
    with Image.open(path) as image:
        if image.size != size or image.mode != 'RGBA' or image.format != 'PNG':
            raise ValueError(f'Expected an RGBA PNG of size {size} at {path}')
    return 'data:image/png;base64,' + b64encode(path.read_bytes()).decode()

script = f"""const PICTURES = {offsets};
const REMASTER = "{png('remaster.png', (5*256, 9*96))}";
const OBJECTS = "{png('objects.png', (400, 400))}";
const COVER = "{png('title.png', (320, 200))}";
const GAME = {binary(game)};
const DISK = {binary(pictures)};
const TITLE = {binary(program(disk,0)[257:])};
const RGB = {RGB};
"""
for name in ['cpu', 'game', 'video', 'audio', 'ui']:
    script += (src / f'{name}.js').read_text() + '\n'
html = (src / 'index.html').read_text().replace('/* BUNDLE */', script)
(OUT / 'site').mkdir(parents=True,exist_ok=True)
for path in [OUT / 'dallas-quest.html', OUT / 'site/index.html']:
    path.write_text(html)
