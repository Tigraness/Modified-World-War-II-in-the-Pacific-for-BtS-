import re,sys
lines=open(sys.argv[1]).read().split('\n')
out=[];fn=None;spawn=[];cur=None;plot=None
def flush():
    global spawn
    if spawn:
        # group
        agg=[]
        for s in spawn:
            if agg and agg[-1][0]==s: agg[-1][1]+=1
            else: agg.append([s,1])
        out.append('    SPAWN: '+'; '.join((f"{n}x " if n>1 else '')+s for s,n in agg))
    spawn=[]
for l in lines:
    s=l.strip()
    if s.startswith('def '):
        flush(); out.append(s); continue
    if s.startswith('###'): flush(); out.append('\n'+s); continue
    m=re.search(r"'(UNIT_\w+)'",s)
    if m and 'findInfoTypeNum' in s: cur=m.group(1); continue
    m=re.search(r'plot\((\d+),\s*(\d+)\)',s)
    if m and s.startswith('plot ='): plot=m.group(1)+','+m.group(2); continue
    if 'initUnit' in s and 'iUnitType' in s:
        spawn.append(f"{cur}@{plot}"); continue
    m=re.search(r'setName\("([^"]*)"\)',s)
    if m and spawn: spawn[-1]+=f' "{m.group(1)}"'; continue
    m=re.search(r'PROMOTION_\w+',s)
    if m and 'setHasPromotion' in s and spawn and 'unit.' in s.split('setHasPromotion')[0][-6:]: spawn[-1]+=f' +{m.group(0)[10:]}'; continue
    if re.match(r'(unit\.setExperience|unit\.setMoves|unit = player.initUnit|kTriggeredData =|player = gc.getPlayer|iEvent =|eTrigger =|ePlayer =|iCity =|city = player.getCity|namedict|for i in range|unit\.setName\(namedict|unit\.finishMoves)',s): continue
    if not s: continue
    flush(); out.append('    '+s)
flush()
sys.stdout.write('\n'.join(out))
