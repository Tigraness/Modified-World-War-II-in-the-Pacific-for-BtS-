import sys,csv,re,os,collections
src,out=sys.argv[1],sys.argv[2]
os.makedirs(out,exist_ok=True)
CORP={'CORPORATION_1':'General Mills','CORPORATION_2':'Vickers-Armstrongs','CORPORATION_3':'Kawasaki','CORPORATION_4':'Ford','CORPORATION_5':'Mitsubishi','CORPORATION_6':'De Havilland','CORPORATION_7':'Chung Hing Coal'}
MP={'RELIGION_JUDAISM':'Japanese','RELIGION_CHRISTIANITY':'American','RELIGION_ISLAM':'British','RELIGION_HINDUISM':'Chinese','RELIGION_BUDDHISM':'Soviet','RELIGION_CONFUCIANISM':'ANZAC','RELIGION_TAOISM':'Indian'}
L=[l.rstrip('\n') for l in open(src,encoding='latin-1')]
players=[];cur=None;game={}
plots=[];sec=None
i=0
for l in L:
    s=l.strip()
    if s=='BeginGame':sec='game';continue
    if s=='EndGame':sec=None;continue
    if s=='BeginPlayer':cur={};sec='player';continue
    if s=='EndPlayer':players.append(cur);sec=None;continue
    if sec=='game' and '=' in s:
        k,v=s.split('=',1);game.setdefault(k,[]).append(v)
    if sec=='player' and '=' in s:
        k,v=s.split('=',1)
        if k=='CivicOption':cur.setdefault('civics',[]).append(v.split('Civic=')[1])
        else:cur.setdefault(k,v)
    if s=='BeginPlot':p={'units':[],'city':None,'bonus':'','terrain':'','feature':''};sec='plot';continue
    if s=='EndPlot':plots.append(p);sec=None;continue
    if sec=='plot':
        if s=='BeginCity':c={'bld':[],'rel':[],'corp':[],'holy':[],'culture':{}};sec='city';continue
        if s=='BeginUnit':u={'prom':[]};sec='unit';continue
        if s.startswith('x='):a=re.findall(r'-?\d+',s);p['x'],p['y']=int(a[0]),int(a[1])
        elif s.startswith('BonusType='):p['bonus']=s.split('=')[1]
        elif s.startswith('TerrainType='):p['terrain']=s.split('=')[1]
        elif s.startswith('FeatureType='):p['feature']=s.split('=')[1].split(',')[0]
        elif s.startswith('ImprovementType='):p['impr']=s.split('=')[1]
    elif sec=='city':
        if s=='EndCity':p['city']=c;sec='plot';continue
        k,_,v=s.partition('=')
        if k=='CityOwner':c['owner']=int(v)
        elif k=='CityName':c['name']=v
        elif k=='CityPopulation':c['pop']=v
        elif k=='BuildingType':c['bld'].append(v.replace('BUILDING_',''))
        elif k=='ReligionType':c['rel'].append(v)
        elif k=='HolyCityReligionType':c['holy'].append(v)
        elif k=='CorporationType':c['corp'].append(CORP.get(v,v))
        elif re.match(r'Player\d+Culture',k):c['culture'][int(k[6:-7])]=int(v)
    elif sec=='unit':
        if s=='EndUnit':p['units'].append(u);sec='plot';continue
        if s.startswith('UnitType='):
            a,b=s.split(', ');u['type']=a.split('=')[1].replace('UNIT_','');u['owner']=int(b.split('=')[1])
        elif s.startswith('UnitName='):u['name']=s.split('=',1)[1]
        elif s.startswith('Level='):u['level']=s.split(',')[0].split('=')[1]
        elif s.startswith('PromotionType='):u['prom'].append(s.split('=')[1].replace('PROMOTION_',''))
        elif s.startswith('UnitAIType='):u['ai']=s.split('=')[1].replace('UNITAI_','')
def pn(i):
    return players[i].get('CivShortDesc','?') if 0<=i<len(players) else str(i)
with open(f'{out}/players.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['id','nation','name','leader','team','start_gold','handicap','civics'])
    for i,p in enumerate(players):
        w.writerow([i,p.get('CivShortDesc'),p.get('CivDesc'),p.get('LeaderName'),p.get('Team'),p.get('StartingGold'),p.get('Handicap','').replace('HANDICAP_',''),' '.join(x.replace('CIVIC_','') for x in p.get('civics',[]))])
cities=[p for p in plots if p['city']]
with open(f'{out}/cities.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['name','owner','x','y','pop','manpower','corporations','buildings','units_in_city','plot_bonus','top_culture'])
    for p in sorted(cities,key=lambda p:(p['city'].get('owner',99),p['city'].get('name',''))):
        c=p['city'];uc=collections.Counter(f"{pn(u['owner'])+':' if u['owner']!=c.get('owner') else ''}{u['type']}" for u in p['units'])
        cul=sorted(c['culture'].items(),key=lambda t:-t[1])[:2]
        w.writerow([c.get('name'),pn(c.get('owner',-1)),p['x'],p['y'],c.get('pop'),' '.join(MP.get(r,r) for r in c['rel']),'; '.join(c['corp']),' '.join(c['bld']),'; '.join(f'{n} {t}' for t,n in uc.items()),p['bonus'].replace('BONUS_',''),' '.join(f'{pn(k)}={v}' for k,v in cul)])
with open(f'{out}/units.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['owner','type','name','level','ai','x','y','in_city','promotions'])
    for p in plots:
        for u in p['units']:
            w.writerow([pn(u['owner']),u['type'],u.get('name',''),u.get('level',''),u.get('ai',''),p['x'],p['y'],p['city']['name'] if p['city'] else '',' '.join(u['prom'])])
with open(f'{out}/resources.csv','w',newline='') as f:
    w=csv.writer(f);w.writerow(['resource','x','y','terrain','improvement','nearest_city','nearest_city_owner','distance'])
    for p in plots:
        if not p['bonus']:continue
        best=min(cities,key=lambda c:max(abs(c['x']-p['x']),abs(c['y']-p['y'])))
        d=max(abs(best['x']-p['x']),abs(best['y']-p['y']))
        w.writerow([p['bonus'].replace('BONUS_',''),p['x'],p['y'],p['terrain'].replace('TERRAIN_',''),p.get('impr','').replace('IMPROVEMENT_',''),best['city']['name'],pn(best['city']['owner']),d])
# summary
uc=collections.Counter(pn(u['owner']) for p in plots for u in p['units'])
cc=collections.Counter(pn(p['city']['owner']) for p in cities)
mp=collections.defaultdict(list)
for p in cities:
    for r in p['city']['rel']:mp[MP.get(r,r)].append(f"{p['city']['name']} ({pn(p['city']['owner'])})")
W=max(p['x'] for p in plots)+1;H=max(p['y'] for p in plots)+1
with open(f'{out}/summary.md','w') as f:
    f.write(f"# Scenario map summary\n\nGrid {W} x {H}. Start turn {game['GameTurn'][0]}, max turns {game['MaxTurns'][0]}, start year {game['StartYear'][0]}.\nSource: PrivateMaps/Pacific War+.CivBeyondSwordWBSave on {sys.argv[3] if len(sys.argv)>3 else 'an unnamed branch'}. Manpower = renamed religions.\nOptions: {' '.join(o.replace('GAMEOPTION_','') for o in game.get('Option',[]))}\n\n## Cities and starting units per nation\n\n| Nation | Cities | Units |\n|---|---|---|\n")
    for i in range(len(players)):
        n=pn(i)
        if not cc.get(n) and not uc.get(n):continue
        f.write(f"| {n} | {cc.get(n,0)} | {uc.get(n,0)} |\n")
    f.write("\n## Cities with each manpower\n\n")
    for k in MP.values():
        f.write(f"- **{k}** ({len(mp[k])}): {', '.join(sorted(mp[k]))}\n")
print(len(players),len(cities),sum(len(p['units']) for p in plots))
