"""Bundle the four supplied disks and browser runtime into one offline page."""
from pathlib import Path
import base64
import hashlib

root = Path(__file__).resolve().parents[1]
src = root / 'source'
digests = [
    'b0c8ae9baadb95f02fe547b6b883e061e6bdc9ebdad4a1059a574f0825c0a510',
    '43f2bd9d4ed7eca3c45be81472002682c3a2a4030655261e7d1ef1c69dffe9c6',
    '00ff028ee95d609be70d9e57756355edb3e0714f3b34ac541c4c2722e66da184',
    'c02b71475572d4f79f4f845922d61a8ce6aec4ed74e39824c43dc35cb21b4d2c',
]
images = []
for number, digest in enumerate(digests, 1):
    path = root / 'data' / f'neuromancer{number}.d64'
    data = bytearray(path.read_bytes())
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'Unexpected image layout in {path.name}')
    if number == 1:
        # Never ship existing player saves. Four 9-sector slots at 4/7 through 5/20.
        data[0x4600:0x6a00] = bytes(0x2400)
    images.append('"' + base64.b64encode(data).decode('ascii') + '"')

scripts = ['const disks = [' + ','.join(images) +
           '].map(s => Uint8Array.from(atob(s), c => c.charCodeAt(0)));']
scripts.extend((src / name).read_text(encoding='utf8')
               for name in ('cpu.js', 'game.js', 'video.js', 'input.js', 'ui.js'))
page = (src / 'index.html').read_text(encoding='utf8').replace('/* scripts */', '\n'.join(scripts))
build = root / 'build'
site = build / 'site'
site.mkdir(parents=True, exist_ok=True)
for path in [build / 'neuromancer.html', site / 'index.html']:
    path.write_bytes(page.encode('utf8'))
