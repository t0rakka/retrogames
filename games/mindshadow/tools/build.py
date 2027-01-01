"""Extract the MINDSHADOW PRG from the supplied 35-track disk."""
from base64 import b64encode
from hashlib import sha256
from pathlib import Path
import json

root = Path(__file__).resolve().parents[1]
src = root / 'source'
disk = (root / 'data' / 'mindshadow.d64').read_bytes()
if sha256(disk).hexdigest() != '473a47f7b679660a4b51f74014efd82e7506c9b5805abdc1bd83576ebf917277':
    raise ValueError('Expected the original mindshadow.d64')

sectors = [21]*17 + [19]*7 + [18]*6 + [17]*5


def block(track, sector):
    offset = 256 * (sum(sectors[:track-1]) + sector)
    return disk[offset:offset+256]


# The only file occupies the first directory entry on track 18.
track, sector = block(18, 1)[3:5]
program = bytearray()
while track:
    data = block(track, sector)
    track, sector = data[:2]
    # The final sector stores the index of the last used byte.
    program.extend(data[2:] if track else data[2:sector+1])

# Disk A stores vector pictures in descending sector order within each
# track, skipping track 18. Records include the original room description.
art = (root / 'data' / 'Mindshadow_A.d64').read_bytes()
if sha256(art).hexdigest() != '7c35965cb44e5d7ac956a4be3b92255df4c69f03c7b4b38c11150bcc603268b8':
    raise ValueError('Expected the supplied Mindshadow disk A')


def picture_offset(index):
    start = 0xa200 + index * 3
    track, sector, byte = art[start:start+3]
    return (sum(sectors[:track]) - 1 - sector) * 256 + byte


linear = b''.join(art[i*256:i*256+256] for track in range(35)
                  for i in reversed(range(sum(sectors[:track]), sum(sectors[:track+1]))))
linear = linear[:357*256] + linear[376*256:]
offsets = [picture_offset(i) for i in range(94)]
offsets = [pos if pos < 357*256 else pos - 19*256 for pos in offsets]
# Resume at an intact drawing command after the damaged portions of three sectors.
gaps = {13: (195, 242), 32: (30, 247), 70: (136, 319)}
records = []
for number, (start, end) in enumerate(zip(offsets, offsets[1:]), 1):
    record = linear[start:end]
    if number in gaps:
        left, right = gaps[number]
        record = record[:left] + record[right:]
    records.append(b64encode(record).decode())

atlas = b64encode((root / 'data/remaster.png').read_bytes()).decode()
scripts = [f'const PRG = "{b64encode(program).decode()}";']
scripts.append(f'const PICTURES = {json.dumps(records)}.map(s => Uint8Array.from(atob(s), c => c.charCodeAt(0)));')
scripts.append(f'const REMASTER = "data:image/png;base64,{atlas}";')
items = b64encode((root / 'data/items.png').read_bytes()).decode()
scripts.append(f'const ICONS = "data:image/png;base64,{items}";')
scripts.extend((src / name).read_text(encoding='utf8')
               for name in ('cpu.js', 'game.js', 'pictures.js', 'nouns.js', 'ui.js'))
html = (src / 'index.html').read_text(encoding='utf8')
page = html.replace('/* scripts */', '\n'.join(scripts)).encode()
build = root / 'build'
site = build / 'site'
site.mkdir(parents=True, exist_ok=True)
(build / 'mindshadow.html').write_bytes(page)
(site / 'index.html').write_bytes(page)
