import sys,re,collections
f=sys.argv[1]
txt=open(f,encoding='latin-1').read().replace('\r','')
# players
players=re.findall(r'BeginPlayer\n(.*?)EndPlayer',txt,re.S)
for i,p in enumerate(players):
    d=dict(re.findall(r'\t(\w+)=(.*)',p))
    if d.get('CivType','NONE')=='NONE': continue
    civics=re.findall(r'CivicOption=\w+, Civic=(\w+)',p)
    print(i,d.get('CivType'),d.get('LeaderType'),'team',d.get('Team'),'gold',d.get('StartingGold'),'hcap',d.get('Handicap'),'playable',d.get('PlayableCiv'),'civics',','.join(c.replace('CIVIC_','') for c in civics), 'state', d.get('StateReligion'))
teams=re.findall(r'BeginTeam\n(.*?)EndTeam',txt,re.S)
for t in teams:
    tid=re.search(r'TeamID=(\d+)',t).group(1)
    war=re.findall(r'AtWar=(\d+)',t); perm=re.findall(r'PermanentWarPeace=(\d+)',t); vas=re.findall(r'Vassal(?:Of)?=(\d+)|MasterTeam=(\d+)',t)
    tech=len(re.findall(r'Tech=',t)); proj=re.findall(r'ProjectType=(\w+)',t)
    if war or tech: print('team',tid,'atwar',war,'techs',tech,'extra',[l.strip() for l in t.split('\n') if 'Vassal' in l or 'Master' in l or 'Project' in l or 'OpenBorders' in l][:5])
m=re.search(r'BeginMap\n(.*?)EndMap',txt,re.S).group(1); print(m)
# plots: cities and units
plots=re.findall(r'BeginPlot\n(.*?)EndPlot',txt,re.S)
cities=[];units=collections.Counter();uowner=collections.Counter()
for p in plots:
    x=re.search(r'x=(\d+),y=(\d+)',p)
    for c in re.findall(r'BeginCity\n(.*?)EndCity',p,re.S):
        d=dict(re.findall(r'\t(\w+)=(.*)',c))
        b=[s.replace('BUILDING_','') for s in re.findall(r'BuildingType=(\w+)',c)]
        rel=[s for s in re.findall(r'ReligionType=(\w+)',c)]
        cities.append((int(d.get('CityOwner',-1)),d.get('CityName'),x.group(1)+','+x.group(2),d.get('CityPopulation'),rel,b))
    for u in re.findall(r'BeginUnit\n(.*?)EndUnit',p,re.S):
        m2=re.search(r'UnitType=(\w+), UnitOwner=(\d+)',u)
        if m2: units[(int(m2.group(2)),m2.group(1))]+=1
cities.sort()
for c in cities: print('CITY',c[0],c[1],c[2],'pop',c[3],'mp',','.join(x.replace('RELIGION_','') for x in c[4]),'| '+' '.join(c[5]))
tot=collections.Counter()
for (o,t),n in sorted(units.items()): tot[o]+=n
print('UNITS per owner',dict(tot))
for (o,t),n in sorted(units.items()): print('U',o,t,n)
