"""Regenerate MAP_REFERENCE.md from the scenario map.
Usage (from repo root): python3 tools/map-reference/make_map_reference.py
Gold verdicts and landmass names are hand-written below; review new gold tiles by hand."""
import sys, os, json, math, collections, subprocess
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.dirname(os.path.dirname(HERE))
MAP=os.path.join(ROOT,"PrivateMaps","Pacific War+.CivBeyondSwordWBSave")
plots={}; cur=None; city=None
for line in open(MAP, encoding='latin-1'):
    s=line.strip()
    if s=='BeginPlot': cur={}; continue
    if s=='EndPlot': plots[(cur['x'],cur['y'])]=cur; cur=None; continue
    if cur is None: continue
    if s=='BeginCity': city={'buildings':[]}; continue
    if s=='EndCity': cur['city']=city; city=None; continue
    if city is not None:
        k,_,v=s.partition('=')
        if k=='BuildingType': city['buildings'].append(v)
        elif k in('CityOwner','CityName','CityPopulation'): city[k]=v
        continue
    if s.startswith('x='):
        a,b=s.split(','); cur['x']=int(a[2:]); cur['y']=int(b[2:]); continue
    k,_,v=s.partition('=')
    if k in('TerrainType','PlotType','BonusType','FeatureType','ImprovementType','RiverNSDirection','RiverWEDirection','RouteType'): cur[k]=v
P={(p["x"],p["y"]):p for p in plots.values()}
W,H=170,117
land=lambda k: P[k]['PlotType']!='3'
comp={};comps=[]
for k in P:
    if land(k) and k not in comp:
        i=len(comps);st=[k];comp[k]=i;tiles=[]
        while st:
            c=st.pop();tiles.append(c)
            for dx in(-1,0,1):
                for dy in(-1,0,1):
                    n=(c[0]+dx,c[1]+dy)
                    if n in P and land(n) and n not in comp: comp[n]=i;st.append(n)
        comps.append(tiles)
cities=[(p['city']['CityName'],k) for k,p in P.items() if 'city' in p]
def near(k):
    return min(cities,key=lambda c:(c[1][0]-k[0])**2+(c[1][1]-k[1])**2)
# Hand review of gold tiles (Dec 2026). H = sits on/near a real gold field of the era, P = plausible but loose, A = looks auto-generated.
GOLD={
(8,59):('H','Hyderabad/Mysore gold belt (Hutti, Kolar), the main Indian gold fields'),
(10,106):('A','West Siberian forest near Omsk; no gold field there (the Altai/Kuznetsk fields lie further east)'),
(25,60):('A','Lower Burma by Rangoon; Burma had no notable gold mining'),
(26,91):('A','Western Mongolia; the Mongolian fields (Zaamar, Boroo) are north of Ulan Bator, not here'),
(29,49):('A','Phuket/Kra Isthmus is tin country, not gold (Raub in Pahang is the Malayan gold mine, further south)'),
(33,93):('A','Gobi near Biger; no gold field'),
(38,55):('H','Bong Mieu mine (Quang Nam), worked by the French, near Hue/Tourane'),
(38,98):('H','Transbaikal gold fields east of Lake Baikal'),
(42,99):('H','Balei / Nerchinsk gold fields near Chita'),
(47,13):('H','Kalgoorlie-Coolgardie (Golden Mile), inland east of Perth'),
(47,17):('H','Murchison field (Cue, Mount Magnet, Wiluna) inland from Geraldton'),
(48,39):('P','Celebes had gold, but the mines were in the north (Minahasa), not by Makassar'),
(49,22):('H','Pilbara field (Marble Bar, Nullagine)'),
(54,97):('H','Zeya / Amur gold fields near Blagoveshchensk'),
(58,22):('H','Tennant Creek (1930s gold rush) / The Granites'),
(58,95):('P','Lower Amur; plausible but doubles the Khabarovsk tile at (63,95)'),
(61,110):('H','Aldan gold field (1920s rush), inland from Okhotsk'),
(63,95):('P','Lower Amur near Khabarovsk; region had placer gold'),
(63,100):('H','Amgun / Kerbi placers by Nikolayevsk-on-Amur'),
(67,81):('P','Northern Honshu (Tohoku/Sado) gold; Sado and Konomai were the big Japanese mines'),
(67,99):('H','Amgun / Kerbi placers on the mainland opposite Sakhalin'),
(72,8):('H','Ballarat / Bendigo, Victoria'),
(74,113):('H','Kolyma fields (Dalstroy), the USSR\'s biggest gold source in WW2'),
(76,9):('P','NSW (Bathurst, Hill End); historic but small by 1941'),
(76,18):('H','Mount Morgan, Queensland'),
(99,7):('H','Waihi / Martha mine, Coromandel'),
(100,4):('P','Second North Island tile; Thames/Coromandel field, overlaps (99,7)'),
(143,115):('H','Interior Alaska (Fairbanks) / Yukon side'),
(147,112):('H','Alaska-Juneau mine, one of the largest gold mines running in 1941'),
(151,109):('H','Yukon / Atlin (Klondike region)'),
(159,97):('H','Bridge River (Bralorne, Pioneer), British Columbia'),
(160,100):('H','Cariboo (Barkerville), British Columbia'),
(162,94):('P','Northern Idaho / NE Washington; Coeur d\'Alene is mainly silver'),
(163,80):('P','Between Los Angeles and Reno: Mojave (Randsburg) or Nevada camps; the Mother Lode by Sacramento has none'),
(168,94):('H','Helena, Montana (Last Chance Gulch)'),
}
MISSING=[
'Wau-Bulolo, New Guinea (near Lae): the richest Pacific gold field of 1941 and a battle site (Wau, Jan 1943). No gold there.',
'Baguio, Luzon: the Philippines were a top-5 world gold producer in 1941. No gold on Luzon.',
'Unsan and other Korean mines: Korea was Japan\'s main gold source. No gold in Korea.',
'Kinkaseki (Jinguashi), Formosa: famous mine and POW camp. No gold on Formosa.',
'Vatukoula, Fiji (opened 1930s). No gold on Fiji.',
'California Mother Lode near Sacramento. None there.',
]
DATE=subprocess.run(["git","-C",ROOT,"log","-1","--format=%cs"],capture_output=True,text=True).stdout.strip() or "?"
REV=subprocess.run(["git","-C",ROOT,"rev-parse","--short","HEAD"],capture_output=True,text=True).stdout.strip() or "?"
OWN={0:'Japan',1:'USA',2:'Britain/Commonwealth',3:'Nationalist China',4:'Netherlands',5:'USSR',6:'India',7:'Communist China',8:'Thailand',9:'Vichy France',18:'Barbarian (Tibet)'}
NAMES={'Bombay':'Eurasia mainland: India, Burma, China, Indochina, Malaya, Korea, Manchuria, Siberia, Kamchatka',
'SAN FRANCISCO':'North America: Alaska, Canada, US West Coast',
'SYDNEY':'Australia (incl. Cape York)','PORT MORESBY':'New Guinea','TOKYO':'Japan home islands (Kyushu, Honshu, Hokkaido as one landmass)',
'Balikpapan':'Borneo','Medan':'Sumatra','Auckland':'New Zealand (North Island only)','Makassar':'Celebes (Sulawesi)',
'Toyohara':'Sakhalin','BATAVIA':'Java','MANILA':'Luzon','Davao':'Mindanao','Trincomalee':'Ceylon','Formosa':'Formosa (Taiwan)',
'Leyte':'Leyte / Visayas','Rabaul':'New Britain','Hainan':'Hainan','Amboina':'Ceram / Amboina','Noumea':'New Caledonia','Fiji':'Fiji (Viti Levu)',
'Launceston':'Tasmania (north)','Papeete':'Tahiti','Hilo':'Hawaii (Big Island)','Port Blair':'Andaman Islands','Koepang':'Timor','Ternate':'Halmahera','GUADALCANAL':'Guadalcanal','KWAJALEIN':'Kwajalein (Marshalls)',
'Waingapoe':'Sumba','OKINAWA':'Okinawa','Palau':'Palau','Guam':'Guam','SAIPAN':'Saipan','Matsuwa':'Matsuwa (Kurils)','Espiritu Santo':'Espiritu Santo (New Hebrides)',
'Wake':'Wake','Attu':'Attu','Tarawa':'Tarawa','Kiska':'Kiska','MIDWAY':'Midway','Samoa':'Samoa','PEARL HARBOR':'Oahu','Bora Bora':'Bora Bora'}
out=[]
w=out.append
w('# Map reference: Pacific War+ scenario')
w('')
w('Generated from `PrivateMaps/Pacific War+.CivBeyondSwordWBSave` as of commit '+REV+' ('+DATE+').')
w('This is the only scenario map in the repo on this branch. Check this file first when discussing map positions,')
w('and regenerate or edit it whenever the map changes (see "Keeping this file current" at the end).')
w('')
w('## Size, edges and coordinates')
w('')
w('- 170 x 117 tiles (x = 0..169, y = 0..116), 19,890 plots, world size HUGE. No wrap on either axis: all four edges are hard edges.')
w('- Coordinates are WorldBuilder `x=,y=` values. (0,0) is the bottom-left (south-west) corner; x grows east, y grows north.')
w('- The map is a schematic, not to scale. Asia fills the north-west, Australia the south-centre, North America the north-east corner,')
w('  and the open Pacific is squeezed between them. Hawaii sits at about (125,63), east of Midway (107,70) and south of the Aleutians.')
w('- Edges: the west edge cuts through India (Bombay x=3, Addu Atoll x=2); the north edge cuts across Siberia, Alaska (Anchorage y=116)')
w('  and Canada; the east edge cuts the US interior (Helena, Phoenix, Salt Lake City at x=168); the south edge is open ocean below Australia and New Zealand.')
w('- Terrain counts: ocean 12,187, coast 2,085, grassland 2,776, tundra 1,658, plains 818, desert 366. Land plots: 3,798 flat, 1,525 hills, 295 peaks.')
w('- Starting turn 22, max turns 194, resources not randomized.')
w('')
w('Players (owner numbers used below): ' + ', '.join('%d %s'%(k,v) for k,v in OWN.items()) + '.')
w('')
w('## Coarse outline of landmasses')
w('')
w('Landmass = 8-connected group of land tiles. Size is in land tiles; box is x-range / y-range.')
w('')
w('| Landmass | Tiles | x | y | Cities |')
w('|---|---|---|---|---|')
named=[];unnamed=[]
for i,t in sorted(enumerate(comps),key=lambda a:-len(a[1])):
    xs=[a for a,b in t];ys=[b for a,b in t]
    cs=[c[0] for c in cities if comp.get(c[1])==i]
    key=next((c for c in cs if c in NAMES),None)
    if key: named.append((NAMES[key],len(t),'%d-%d'%(min(xs),max(xs)),'%d-%d'%(min(ys),max(ys)),len(cs) if len(cs)>5 else ', '.join(cs)))
    elif cs: named.append(('/'.join(cs),len(t),'%d-%d'%(min(xs),max(xs)),'%d-%d'%(min(ys),max(ys)),', '.join(cs)))
    else: unnamed.append((t,near(t[0])[0]))
for r in named: w('| %s | %s | %s | %s | %s |'%r)
w('')
w('Small islands without a city (%d groups, %d tiles), by nearest city:'%(len(unnamed),sum(len(t) for t,_ in unnamed)))
w('')
g=collections.defaultdict(list)
for t,n in unnamed: g[n].append('(%d,%d)%s'%(t[0][0],t[0][1],'' if len(t)==1 else ' %d tiles'%len(t)))
for n in sorted(g): w('- near %s: %s'%(n,', '.join(sorted(g[n]))))
w('')
w('### ASCII map')
w('')
w('North is up. `#` flat land, `n` hills, `^` peaks, `*` city, `,` coast water, `.` ocean. Row labels are y; column ruler is x.')
w('')
w('```')
w('    '+''.join(str(x//100) if x%10==0 else ' ' for x in range(170)))
w('    '+''.join(str((x//10)%10) if x%10==0 else ' ' for x in range(170)))
w('    '+''.join(str(x%10) for x in range(170)))
for y in range(116,-1,-1):
    r=''
    for x in range(170):
        p=P[(x,y)]
        r+='*' if 'city' in p else ('.' if p['TerrainType']=='TERRAIN_OCEAN' else ',') if p['PlotType']=='3' else '^' if p['PlotType']=='0' else 'n' if p['PlotType']=='1' else '#'
    w('%3d %s'%(y,r))
w('```')
w('')
w('## Cities (%d)'%len(cities))
w('')
w('Capitalized names are victory objectives as named in the map. Pop is starting population.')
w('')
for o in sorted(OWN):
    cs=sorted([(p['city']['CityName'],k,p['city'].get('CityPopulation','?')) for k,p in P.items() if 'city' in p and int(p['city']['CityOwner'])==o],key=lambda c:c[0].lower())
    if not cs: continue
    w('### %d %s (%d cities)'%(o,OWN[o],len(cs)))
    w('')
    w('| City | x,y | Pop |')
    w('|---|---|---|')
    for n,k,pop in cs: w('| %s | %d,%d | %s |'%(n,k[0],k[1],pop))
    w('')
w('## Resources (%d)'%sum(1 for p in P.values() if 'BonusType' in p))
w('')
w('Each entry is `(x,y) nearest city`; `[sea]` marks a water tile, `[mine]` etc. an improvement already built in the map.')
w('')
by=collections.defaultdict(list)
for k,p in P.items():
    if 'BonusType' in p: by[p['BonusType']].append(k)
for b in sorted(by):
    lst=[]
    for k in sorted(by[b]):
        p=P[k];tag=''
        if p['PlotType']=='3': tag=' [sea]'
        if 'ImprovementType' in p: tag+=' ['+p['ImprovementType'].replace('IMPROVEMENT_','').lower()+']'
        lst.append('(%d,%d) %s%s'%(k[0],k[1],near(k)[0],tag))
    w('### %s (%d)'%(b.replace('BONUS_INCENSE','OPIUM').replace('BONUS_','').title(),len(lst)))
    w('')
    w('; '.join(lst))
    w('')
w('## Gold: historical fields vs auto-generated')
w('')
w('Hand review (Dec 2026). The map is schematic, so "historical" means the tile sits in the right region next to the right city.')
w('H = on a real gold field of the era, P = plausible but loose or a duplicate, A = looks auto-generated (no gold field there).')
w('')
w('| x,y | Nearest city | Verdict | Why |')
w('|---|---|---|---|')
cnt=collections.Counter()
for k in sorted(by.get('BONUS_GOLD',[]),key=lambda k:(GOLD.get(k,('?',))[0]!='A',GOLD.get(k,('?',))[0],k)):
    v,why=GOLD.get(k,('?','not reviewed yet: new tile since Dec 2026'))
    cnt[v]+=1
    w('| %d,%d | %s | %s | %s |'%(k[0],k[1],near(k)[0],v,why))
w('')
w('Totals: %d H, %d P, %d A%s.'%(cnt['H'],cnt['P'],cnt['A'],(', %d not reviewed'%cnt['?']) if cnt['?'] else ''))
w('')
w('Real WW2-era gold fields with no gold tile on the map:')
w('')
for m in MISSING: w('- '+m)
w('')
w('## Keeping this file current')
w('')
w('Regenerate after any map edit: `python3 tools/map-reference/make_map_reference.py` from the repo root.')
w('Landmass names and gold verdicts are hand-written in that script; add a verdict for any new gold tile.')
open(os.path.join(ROOT,"MAP_REFERENCE.md"),'w').write('\n'.join(out)+'\n')
