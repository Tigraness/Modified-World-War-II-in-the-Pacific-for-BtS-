"""Patch 28e: put the version year ('41, '43, '45 ...) in white on the buttons of infantry,
marines and paratroopers, so versions of the same unit can be told apart at a glance.

Each version gets its own copy of its art define (same model, same size) whose <Button> is a
tagged copy of the original button. Only the first member of each unit's mesh group is
switched, because the game takes the unit's button from that member (CvUnit::getButton).

Run once from the mod root:  python tools/art/year_tags.py <stock Unit_Resource_Atlas.dds>
(the stock atlas is packed in the base game's Assets2.fpk; extract it first).
"""
import os, re, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(__file__))
import ddswrite

UNITS = {  # unit type: year shown on its button
    'UNIT_INFANTRY': '41', 'UNIT_INFANTRY_2': '43', 'UNIT_INFANTRY_3': '45',
    'UNIT_NIPPONESE': '41', 'UNIT_NIPPONESE_2': '43', 'UNIT_NIPPONESE_3': '45',
    'UNIT_GI': '41', 'UNIT_GI_2': '43', 'UNIT_GI_3': '45',
    'UNIT_BRITISH_INFANTRY': '41', 'UNIT_BRITISH_INFANTRY_2': '43', 'UNIT_BRITISH_INFANTRY_3': '45',
    'UNIT_CHINESE_INFANTRY': '41', 'UNIT_CHINESE_INFANTRY_2': '43', 'UNIT_CHINESE_INFANTRY_3': '45',
    'UNIT_RED_INFANTRY': '41', 'UNIT_RED_INFANTRY_2': '43', 'UNIT_RED_INFANTRY_3': '45',
    'UNIT_COLONIAL_INFANTRY': '41', 'UNIT_COLONIAL_INFANTRY_2': '43', 'UNIT_COLONIAL_INFANTRY_3': '45',
    'UNIT_MARINE': '40', 'UNIT_MARINE_2': '42', 'UNIT_MARINE_3': '45',
    'UNIT_AMERICAN_NAVY_SEAL': '40', 'UNIT_AMERICAN_NAVY_SEAL_2': '42', 'UNIT_AMERICAN_NAVY_SEAL_3': '45',
    'UNIT_ANZAC': '40', 'UNIT_ANZAC_2': '42', 'UNIT_ANZAC_3': '45',
    'UNIT_PARATROOPER': '42', 'UNIT_PARATROOPER_2': '45',
    # build 29 (run for these two only): 'UNIT_MACHINE_GUN': '41', 'UNIT_MACHINE_GUN_44': '44',
}
OUT_DIR = 'Art/Interface/Buttons/Units/Year'
ATLAS_DIRS = {'Unit_Resource_Atlas.dds': None, 'Beyond_the_Sword_Atlas.dds': '../../Assets/Art/Interface/Buttons/'}

def rd(p): return open(p, 'rb').read().decode('latin-1')
def wr(p, s): open(p, 'wb').write(s.encode('latin-1'))

def first_group_swap(block, year, used):
    """Switch every *ArtDefineTag of the first <UnitMeshGroup> in block to its year copy."""
    m = re.search(r'<UnitMeshGroup>.*?</UnitMeshGroup>', block, re.S)
    def sub(t):
        used.add((t.group(2), year))
        return '%s%s_%s%s' % (t.group(1), t.group(2), year, t.group(3))
    g = re.sub(r'(<(?:Early|Middle|Late)ArtDefineTag>)(\w+)(</)', sub, m.group(0))
    return block[:m.start()] + g + block[m.end():]

def load_button(spec, atlas_path):
    if spec.startswith(','):  # ,loose,atlas,col,row (1-based, 64 px cells)
        _, _, atlas, col, row = spec.split(',')
        name = os.path.basename(atlas)
        src = atlas_path if name == 'Unit_Resource_Atlas.dds' else ATLAS_DIRS[name] + name
        x, y = (int(col) - 1) * 64, (int(row) - 1) * 64
        return Image.open(src).convert('RGBA').crop((x, y, x + 64, y + 64))
    return Image.open('Assets/' + spec).convert('RGBA').resize((64, 64))

def tag(img, year):
    img = img.copy(); d = ImageDraw.Draw(img)
    font = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 19)
    text = "'" + year
    l, t, r, b = d.textbbox((0, 0), text, font=font)
    # build 29: 5 px up from the bottom edge, so the yellow frame of a selected unit no longer hides it
    x, y = 62 - (r - l) - l, 57 - (b - t) - t
    d.text((x, y), text, font=font, fill=(255, 255, 255, 255), stroke_width=2, stroke_fill=(0, 0, 0, 255))
    return img

def main(atlas_path):
    used = set()
    p = 'Assets/XML/Units/CIV4UnitInfos.xml'; s = rd(p)
    for u, y in UNITS.items():
        m = re.search(r'<UnitInfo>(?:(?!</UnitInfo>).)*?<Type>%s</Type>.*?</UnitInfo>' % u, s, re.S)
        s = s[:m.start()] + first_group_swap(m.group(0), y, used) + s[m.end():]
    wr(p, s)
    p = 'Assets/XML/Civilizations/CIV4UnitArtStyleTypeInfos.xml'; s = rd(p)
    def style(m):
        u = re.search(r'<UnitType>(\w+)</UnitType>', m.group(0)).group(1)
        return first_group_swap(m.group(0), UNITS[u], used) if u in UNITS else m.group(0)
    s = re.sub(r'<StyleUnit>.*?</StyleUnit>', style, s, flags=re.S); wr(p, s)
    p = 'Assets/XML/Art/CIV4ArtDefines_Unit.xml'; s = rd(p)
    os.makedirs('Assets/' + OUT_DIR, exist_ok=True)
    for art, y in sorted(used):
        m = re.search(r'(\t*)<UnitArtInfo>\s*<Type>%s</Type>.*?</UnitArtInfo>\r\n' % art, s, re.S)
        spec = re.search(r'<Button>(.*?)</Button>', m.group(0)).group(1)
        stem = art.replace('ART_DEF_UNIT_', '').title().replace('_', '')
        btn = '%s/%s_%s.dds' % (OUT_DIR, stem, y)
        ddswrite.save(tag(load_button(spec, atlas_path), y), 'Assets/' + btn, 'DXT3')
        copy = m.group(0).replace('<Type>%s</Type>' % art, '<Type>%s_%s</Type>' % (art, y), 1)
        copy = copy.replace('<Button>%s</Button>' % spec, '<Button>%s</Button>' % btn, 1)
        s = s[:m.end()] + m.group(1) + copy.lstrip('\t') + s[m.end():]
        print(art, y, btn)
    wr(p, s)

def redraw(atlas_path):
    """Redraw every Year button from its original art, after a change to tag(); the XML is not touched."""
    s = rd('Assets/XML/Art/CIV4ArtDefines_Unit.xml')
    for m in re.finditer(r'<Type>(\w+)_(\d\d)</Type>(?:(?!</UnitArtInfo>).)*?<Button>(%s/[^<]+)</Button>' % OUT_DIR, s, re.S):
        art, y, btn = m.groups()
        o = re.search(r'<Type>%s</Type>.*?<Button>(.*?)</Button>' % art, s, re.S)
        ddswrite.save(tag(load_button(o.group(1), atlas_path), y), 'Assets/' + btn, 'DXT3')
        print('redrawn', btn)

if __name__ == '__main__':
    redraw(sys.argv[2]) if sys.argv[1] == '--redraw' else main(sys.argv[1])
