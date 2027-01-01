"""Inspect the Dallas Quest D64 and render its base bitmaps."""
from pathlib import Path
from hashlib import sha256
import csv
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build'
SECTORS = [21]*17 + [19]*7 + [18]*6 + [17]*5
# Approximate VIC-II RGB values. The color indices come from the game.
RGB = '000000 ffffff 883932 67b6bd 8b3f96 55a049 40318d bfce72 8b5429 574200 b86962 505050 787878 94e089 7869c4 9f9f9f'.split()


def offset(track, sector):
    if not (1 <= track <= 35 and 0 <= sector < SECTORS[track-1]):
        raise ValueError((track, sector))
    return 256 * (sum(SECTORS[:track-1]) + sector)


def program(disk, slot):
    entry = offset(18, 1) + 32*slot
    kind, track, sector = disk[entry+2:entry+5]
    if kind != 0x82:
        raise ValueError('Expected a PRG')
    data = bytearray()
    seen = set()
    while track:
        pos = offset(track, sector)
        if pos in seen:
            raise ValueError('Sector loop')
        seen.add(pos)
        track, sector = disk[pos:pos+2]
        data.extend(disk[pos+2:pos+(256 if track else sector+1)])
    return data


def decode(disk, pos):
    # $3775 reads sequential sectors. High bit selects repeats over literals.
    data = bytearray()
    while count := disk[pos]:
        pos += 1
        if count & 128:
            data.extend([disk[pos]] * ((count & 127) or 256))
            pos += 1
        else:
            data.extend(disk[pos:pos+count])
            pos += count
    return bytes(data), pos+1


def render(data, cols, colors):
    width = cols * 8
    image = Image.new('P', (width, len(data)//cols))
    image.putpalette(bytes.fromhex(''.join(RGB)))
    for i, value in enumerate(data):
        x = i % width // 8 * 8
        y = i // width * 8 + i % 8
        for shift in (6, 4, 2, 0):
            color = colors[(value >> shift) & 3]
            image.putpixel((x, y), color)
            image.putpixel((x+1, y), color)
            x += 2
    return image.convert('RGBA')


def read_disk():
    # Keep both the source D64 and the donor archive untouched.
    disk = bytearray((ROOT / 'data/dallasquest.d64').read_bytes())
    if sha256(disk).hexdigest() != 'c9f64dd0ef38f363eb1b5922b39667586b85f775666f1518ae2cfb7e430067d0':
        raise ValueError('Expected the original Dallas Quest D64')
    sector = (ROOT / 'data/track16-sector13.bin').read_bytes()
    if sha256(sector).hexdigest() != 'd8b8c76c9c80b9ce31e7a2ca5c1dde065a502e27f01368f30b93745ef5320844':
        raise ValueError('Unexpected donor sector')
    disk[offset(16, 13):offset(16, 14)] = sector
    return disk


def main():
    disk = read_disk()
    if len(disk) != sum(SECTORS)*256:
        raise ValueError('Expected a 35-track D64')
    OUT.mkdir(exist_ok=True)
    loader, game = (program(disk, i) for i in range(2))
    for name, data in [('loader', loader), ('game', game)]:
        (OUT / f'{name}.prg').write_bytes(data)
        print(name, len(data), hex(int.from_bytes(data[:2], 'little')))
    render(loader[257:], 40, (7, 2, 11, 1)).save(OUT / 'title.png')
    ram = bytes(0x900) + game[2:]
    sheet = Image.new('RGB', (4*272, 11*124), '#18191c')
    pen = ImageDraw.Draw(sheet)
    unique = set()
    with (OUT / 'pictures.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['id','track','sector','bytes','palette','png'])
        for k in range(1, 45):
            t, s = ram[0x594e+2*k:0x5950+2*k]
            # Special scenes pass explicit palette addresses to $2c92.
            palette = {39: 0x59ed, 40: 0x59cc, 41: 0x59c3, 42: 0x59a8,
                       43: 0x59b1, 44: 0x59c0}.get(k, 0x59a5+3*k)
            bg, screen, ink = ram[palette:palette+3]
            colors = (bg, screen >> 4, screen & 15, ink)
            data, _ = decode(disk, offset(t, s))
            x, y = 8+(k-1)%4*272, 6+(k-1)//4*124
            pen.text((x,y), f'{k:02}   T{t:02} S{s:02}', fill='white')
            name = ''
            if len(data) == 3072:
                unique.add(data)
                pic = render(data, 32, colors)
                name = f'picture-{k:02}.png'
                pic.save(OUT / name)
                sheet.paste(pic, (x,y+17))
            else:
                print('Unexpected length', k, t, s, len(data))
                pen.text((x,y+50), f'Invalid size ({len(data)} bytes)', fill='salmon')
            writer.writerow([k,t,s,len(data),bytes(colors).hex(),name])
    sheet.save(OUT / 'pictures.png')
    print(len(unique), 'unique complete bitmaps')


if __name__ == '__main__':
    main()
