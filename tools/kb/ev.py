import os
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..",".."))
import sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from xmlutil import load
X=REPO+'/Assets/XML/Events/'
r=load(X+'CIV4EventInfos.xml')
want=set(sys.argv[1:])
for t in r.iter('EventInfo'):
    ty=t.findtext('Type')
    if not any(w in ty for w in want): continue
    out=[]
    for c in t:
        if c.tag in('Type','Description','LocalInfoText','Button','WorldNewsTexts','OtherPlayerPopup','QuestFailText'): continue
        if len(c)==0:
            v=(c.text or '').strip()
            if v and v not in('0','NONE','-1'): out.append(f"{c.tag}={v}")
        else:
            s=' '.join(x.strip() for x in c.itertext() if x.strip())
            if s: out.append(f"{c.tag}=[{s}]")
    print(ty,':',' '.join(out))
