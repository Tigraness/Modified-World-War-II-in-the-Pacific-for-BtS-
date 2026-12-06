import os
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..",".."))
import sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from xmlutil import load
X=REPO+'/Assets/XML/Events/'
r=load(X+'CIV4EventTriggerInfos.xml')
act=0
for t in r.iter('EventTriggerInfo'):
    g=lambda k:(t.findtext(k) or '').strip()
    w=g('iWeight'); pg=g('iPercentGamesActive')
    if w in('0','') or pg=='0': continue
    act+=1
    ev=[e.text for e in t.iter('Event')]
    extras=[f"{k}={g(k)}" for k in ('iWeight','iPercentGamesActive','bRecurring','bSinglePlayer','iMinTurns'.replace('iMinTurns','bTeam'),'PythonCanDo','PythonCanDoCity','PythonCanDoUnit','iNumUnits','iMinPopulation','bPickCity') if g(k) not in ('','0','NONE')]
    techs=[e.text for e in t.iter('PrereqTech')]+[e.text for e in t.iter('OrPreReq')]
    print(g('Type'),'|',' '.join(extras),'| events:',','.join(ev),'| tech:',','.join(techs))
print('active',act)
