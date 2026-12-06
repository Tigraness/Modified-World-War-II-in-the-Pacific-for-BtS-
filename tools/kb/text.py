import sys,re,xml.etree.ElementTree as ET
for f in sys.argv[1:]:
    t=ET.parse(f).getroot()
    for el in t.iter():
        el.tag=el.tag.split("}")[-1]
    out=sys.stdout; out.write('## '+f.split('/')[-1]+'\n')
    for e in t.iter('TEXT'):
        tag=e.findtext('Tag'); en=e.find('English')
        if en is None: continue
        s=en.text if len(en)==0 else (en.findtext('Text') or '')
        s=re.sub(r'\[(/?)(PARAGRAPH|NEWLINE|TAB|BOLD|ICON_\w+|COLOR_\w+|LINK=[^\]]*|/LINK|/COLOR|H\d|/H\d)[^\]]*\]',' ',s or '')
        out.write(f"{tag}: {' '.join(s.split())}\n")
