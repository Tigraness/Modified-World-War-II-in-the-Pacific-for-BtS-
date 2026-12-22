import xml.etree.ElementTree as ET
def load(f):
    r=ET.parse(f).getroot()
    for e in r.iter(): e.tag=e.tag.split('}')[-1]
    return r
def kids(e):
    return {c.tag:c for c in e}
