"""Compile the two HUD type sizes into a coverage atlas. Build time only."""
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

symbols = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.♥←'
atlas = Image.new('RGBA', (20*len(symbols), 42))
for scale, top in [(1,0),(2,14)]:
    font = ImageFont.truetype('/usr/share/fonts/truetype/lato/Lato-Heavy.ttf', 80)
    for i, char in enumerate(symbols):
        glyph = Image.new('L', (128,128))
        if char=='♥':
            ImageDraw.Draw(glyph).polygon([(0,14),(12,2),(22,2),(30,10),(38,2),
                                           (48,2),(60,14),(60,27),(30,56),(0,27)],fill=255)
        else:
            ImageDraw.Draw(glyph).text((0,0),char,font=font,fill=255)
        glyph = glyph.crop(glyph.getbbox())
        w = min(10*scale, round(glyph.width*scale*.217))
        h = min(14*scale, round(glyph.height*scale*.24))
        x = i*20+(10*scale-w)//2
        y = top+(14*scale-h)//(1 if char=='.' else 2)
        atlas.paste((255,255,255,255),(x,y,x+w,y+h),glyph.resize((w,h),Image.Resampling.LANCZOS))
atlas.save(Path(__file__).resolve().parents[1] / 'data/art/lettering.png')
