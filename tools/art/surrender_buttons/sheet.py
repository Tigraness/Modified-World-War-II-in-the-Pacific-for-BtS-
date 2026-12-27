import sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
repo, out = sys.argv[1], sys.argv[2]
B = repo + '/Assets/Art/Interface/Buttons/'
try: F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18); f2 = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 14)
except Exception: F = f2 = ImageFont.load_default()
rows = [('Fanatic Regime', 'Buildings/MoraleDirectorate.dds', 'shared with Morale Directorate', 'FanaticRegime'),
        ('Homeland Mobilization', 'Buildings/training_grounds.dds', 'shared with Training Grounds', 'HomelandMobilization'),
        ('Martial Law', 'Buildings/training_grounds.dds', 'shared with Training Grounds', 'MartialLaw')]
W, H = 1000, 70 + 3 * 190 + 150
S = Image.new('RGB', (W, H), (30, 32, 38)); d = ImageDraw.Draw(S)
d.text((20, 18), 'Now (shared)', font=F, fill=(200, 200, 200)); d.text((300, 18), 'New', font=F, fill=(200, 200, 200))
d.text((640, 18), 'New, in-game size', font=F, fill=(200, 200, 200))
for i, (name, old, note, new) in enumerate(rows):
    y = 60 + i * 190
    o = Image.open(B + old).convert('RGBA'); n = Image.open(out + '/' + new + '.dds').convert('RGBA')
    S.paste(o.resize((128, 128), Image.LANCZOS), (20, y), o.resize((128, 128), Image.LANCZOS))
    S.paste(n.resize((128, 128), Image.LANCZOS), (300, y), n.resize((128, 128), Image.LANCZOS))
    S.paste(n, (640, y + 32), n); S.paste(o, (720, y + 32), o)
    d.text((20, y + 136), note, font=f2, fill=(170, 170, 170)); d.text((300, y + 136), name, font=F, fill=(240, 240, 240))
    d.text((640, y + 100), 'new   old', font=f2, fill=(170, 170, 170))
y = 60 + 3 * 190
d.text((20, y), 'Next to the mod\'s other building buttons, in-game size (brightness check):', font=f2, fill=(200, 200, 200))
refs = ['Buildings/Modern_Granary.dds', 'Buildings/fortifications.dds', 'out:FanaticRegime', 'Buildings/Palace_button.dds',
        'out:HomelandMobilization', 'Buildings/shipyard.dds', 'out:MartialLaw', 'Buildings/POWBarracks.dds', 'Buildings/Plague.dds']
for k, r in enumerate(refs):
    im = Image.open(out + '/' + r[4:] + '.dds' if r.startswith('out:') else B + r).convert('RGBA')
    S.paste(im, (20 + k * 76, y + 30), im)
S.save(out + '/preview.png')
