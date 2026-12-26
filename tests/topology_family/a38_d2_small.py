"""Literal final-join controls with one and two exceptional tips."""
from pathlib import Path
from collections import Counter
import subprocess as sp
import sys
import json
from hashlib import sha256
from optimal import check
from campaign import table
from a24_d2 import text
from a29_d2 import score
from a33_d2_small import PAIR,marks,all_trees,literal
from a38_d2_pendant import divide


def native(tool,raw):
    p=sp.run([tool,'--directional'],input=raw,capture_output=True,text=True)
    check(p.returncode==0,'native mismatch '+p.stderr)
    work=int(p.stderr.split()[0].split('=')[1])
    v=Counter()
    for line in p.stdout.splitlines()[1:]:
        *k,c=map(int,line.split())
        check(c>0 and tuple(k)not in v,'native cell')
        v[tuple(k)]=c
    return v,work


def test(tool,out):
    saved=Path(__file__).with_name('a38_pendant.json')
    dry=str(tool)=='-'
    fixture=json.loads(saved.read_text())if dry else {}
    seen=set()
    def run(tool,raw):
        key=sha256(raw.encode()).hexdigest()
        seen.add(key)
        if dry:
            work,entries=fixture[key]
            return Counter({tuple(r[:-1]):r[-1]for r in entries}),work
        v,work=native(tool,raw)
        fixture[key]=[work,[[*k,x] for k,x in sorted(v.items())]]
        return v,work
    palette={k:v+(v[2],)for k,v in PAIR.items()}
    palette.update({15:(1,2,1,2),33:(1,1,1,2)})
    menu=[(3,513,0),(6,1024,32),(24,1<<23,2),(96,2048,16),(7,4097,0),(15,0,255)]
    results=[]
    for extra in (3,10):
        labels=[0,1,2,3,extra,3,15,33]
        axes=marks(labels,palette)
        trees=[]
        for inner in all_trees(127,set()):
            cuts=set()
            q=tuple(literal((inner,7),a,b,cuts)[0]for a,b in axes)
            v=sum(price+(m&~511)for x,m,price in menu if x in cuts)
            v+=int(any(m&511 and x in cuts for x,m,price in menu))
            trees.append((cuts,v,q))
        check(len(trees)==10395,'enumeration')
        for x in range(4):
            cut=127^(1<<x)
            for h,f in ((1,0),(4,1)):
                cells=[Counter(),Counter()]
                for cuts,v,q in trees:
                    if v&511>=255 or v%16<f or score(q)+3*max(q[-1]-2,0)>h:continue
                    cells[0][v,*q]+=1
                    if cut in cuts:cells[1][v,*q]+=1
                raw=str(f)+' '+text(labels,menu+[(cut,0,255)],(1,1,1),h,255,mib=512)
                total=0
                for expected,(part,query)in zip(cells,divide(raw),strict=True):
                    got,bill=run(tool,query)
                    check(got==expected,'wrong '+part+' response')
                    total+=bill
                check(not cells[1]-cells[0]and sum(cells[1].values())>0,'missing pendant case')
                direct=0
                if extra==3:
                    v=raw.split()
                    v.insert(3,'0')
                    control,direct=run(tool,' '.join(v)+'\n')
                    check(control==cells[0]-cells[1],'unprojected mismatch')
                results.append((extra,x,h,f,*(sum(v.values())for v in cells),total,direct))
        bad='0 '+text(labels,menu,(1,1,1),1,255,mib=512)
        v=bad.split()
        v.insert(3,'1')
        if not dry:
            p=sp.run([tool,'--directional'],input=' '.join(v)+'\n',capture_output=True,text=True)
            check(p.returncode and 'mixed pendant event'in p.stderr,'invalid pendant accepted')
    check(fixture.keys()==seen,'unused fixture')
    if not dry:
        if '--save'in sys.argv:
            saved.write_text(json.dumps(fixture,sort_keys=True,separators=(',',':'))+'\n')
        check(fixture==json.loads(saved.read_text()),'native response changed')
    table(out/'pendant.tsv','extra fixed slack floor whole forced work direct',results)


if __name__=='__main__':
    test(*map(Path,sys.argv[1:3]))
