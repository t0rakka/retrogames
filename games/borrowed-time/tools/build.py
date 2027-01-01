"""Bundle the two supplied C64 images and the preview into one offline page."""
from pathlib import Path
import base64
import hashlib

root = Path(__file__).resolve().parents[1]
src = root / 'source'


def disk(number, digest):
    path = root / 'data' / f'borrowedtime-{number}.d64'
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'{path.name} does not match the layout used by this build')
    return data


def encode(data):
    return base64.b64encode(data).decode('ascii')


engine = disk(1, 'fcc237328f6a60465399e84f56159c3ff65793012689c123baff32cf2fcf961e')
story = disk(2, '696107f12041c2d5a04cce1825536cb4b5f87cffce94c10430bb253bf4d882d2')
# ADVENT uses linear offsets excluding track 18 (BAM and directory).
story = story[:357 * 256] + story[(357 + 19) * 256:]
# Leave the original owner's save slots out of the bundle.
data = f'const CODE = "{encode(engine[0x4a00:0x5e00])}", STORY = "{encode(story[:0x2891c])}";'
build = root / 'build'
build.mkdir(exist_ok=True)
atlas = encode((root / 'data/remaster.png').read_bytes())
scripts = [data, f'const ATLAS = "data:image/png;base64,{atlas}";'] + [(src / name).read_text(encoding='utf8')
                    for name in ('cpu.js', 'game.js', 'pictures.js', 'nouns.js', 'ui.js')]
html = (src / 'index.html').read_text(encoding='utf8')
page = html.replace('/* scripts */', '\n'.join(scripts)).encode('utf8')
(build / 'borrowed-time.html').write_bytes(page)
site = build / 'site'
site.mkdir(exist_ok=True)
(site / 'index.html').write_bytes(page)
