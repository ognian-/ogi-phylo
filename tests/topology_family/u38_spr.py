"""Transfer the Strassen LIV one-question repairs in both directions.

No sibling checkout needed. Use the same fixed 95-tip inputs as U36.
"""
from collections import Counter
from contextlib import redirect_stdout
from functools import lru_cache, reduce
from itertools import combinations
from operator import or_
from pathlib import Path
import io
import sys
from optimal import check
from t29_live_open import save
from u30_run import rows
from u36_probes import FOREST,LEAVES,ORIGINAL,JOINT,MASK,direct,edit
from u38_gather import acquire,edited,series,encode,REPAIR,EDITS,PANELS
from u38_tips import explicit,shrink,fit,losses
import u38_blocks

# Bit positions are those of the original names, before compression.
NEW=(1<<3,1<<60,1<<7)
ADD=(1<<9)|(1<<57)
check(JOINT[3]==(1<<60,1<<96,1<<98),'different fourth question')
FROZEN=ORIGINAL+JOINT
PAPERS={'old33':FROZEN,'new33':FROZEN[:29]+[NEW]+FROZEN[30:],
        'append34':FROZEN+[ADD]}


def physical(raw):
    q=list(map(int,raw.split(',')))
    return q[0]if len(q)==1 else tuple(q)


def panels(dest):
    groups=dict(PAPERS)
    groups['repair39']=PANELS['repair']
    groups['repair43']=groups['repair39']+[physical(r['physical'])for r in rows(dest/'gather-added.tsv')]
    for r in rows(dest/'guards-panels.tsv'):
        if r['panel'] in ('known','either','union','unknown'):
            groups.setdefault(r['panel'],[]).append(physical(r['address']))
    for name,length in zip(('known','either','union','unknown'),(22,24,61,269),strict=True):
        check(len(set(groups[name]))==len(groups[name])==length,'changed guard')
    return groups


def positions(menu,panels):
    check(len(set(menu))==len(menu),'repeated question')
    return {k:sum(1<<menu.index(q)for q in group)for k,group in panels.items()}


def risks(menu):
    scope=[q if type(q)==int else sum(q) for q in menu]
    lost={x:sum(1<<i for i,q in enumerate(scope)if q&x)for x in LEAVES}

    def tips(v):
        while v:
            yield v&-v
            v&=v-1

    @lru_cache(maxsize=None)
    def assess(d):
        if not d:
            return 0,1,1
        hidden=0
        for x in tips(scope[(d&-d).bit_length()-1]):
            r=d&~lost[x]
            if not r:
                return d.bit_count(),1,1
            if any(not (r&~lost[y]) for y in tips(scope[(r&-r).bit_length()-1])):
                hidden=1
        return d.bit_count(),0,hidden
    return assess


def summary(data,total):
    rows=[]
    for (name,phase),hist in sorted(data.items()):
        attempts,distinct,unique=total[phase]
        check(sum(hist.values())==unique,'lost edits')
        rows.append(dict(bank=name,edit=phase,attempts=attempts,accepted=distinct,cases=unique,
                    distance=min(d for d,k,h in hist),
                    equal=sum(n for (d,k,h),n in hist.items()if d==0),
                    wrong=sum(n for (d,k,h),n in hist.items()if d<3),
                    known=sum(n for (d,k,h),n in hist.items()if k),
                    hidden=sum(n for (d,k,h),n in hist.items()if h)))
    return rows


def charge(data,masks,codes,assess,phase,i,x,count):
    for name,m in masks.items():
        diffs=[assess(m&(x^b))for j,b in enumerate(codes)if i!=j]
        grade=min(q[0]for q in diffs),max(q[1]for q in diffs),max(q[2]for q in diffs)
        data.setdefault((name,phase),Counter())[grade]+=count


def grafts(work,dest):
    with redirect_stdout(io.StringIO()):
        menu=encode(REPAIR+[NEW])
    masks=positions(menu,{**PAPERS,'repair39':PANELS['repair']})
    codes=[direct(t,menu)for t in FOREST]
    check(dict(series(work,'base'))==dict(enumerate(codes)),'different original')
    assess=risks(menu)
    data={}
    for i,phase,x,count,a,b,c,e in series(work,'code'):
        check(direct(edited(i,phase,a,b,c,e),menu)==x,'bad modal class')
        charge(data,masks,codes,assess,EDITS[phase],i,x,count)
    totals={EDITS[p]:(n+ex,n,n)for p,n,ex,_ in series(work,'total')}
    report=summary(data,totals)
    old={(r['edit'],r['menu']):r for r in rows(dest/'gather-summary.tsv')if r['comparison']=='changed'}
    for r in report:
        if r['bank']in ('repair39','old33'):
            other=old[r['edit'],'repair'if r['bank']=='repair39'else 'joint']
            check(all(r[k]==int(other[v])for k,v in zip(
                ('cases','equal','wrong','known','hidden'),('events','equal','wrong1','tip_missing','tip_wrong'),
                strict=True)),'different historical counts')
    save(dest/'spr-gather.tsv',report)
    examples=[]
    for i,phase,x,_,a,b,c,e in series(work,'failure'):
        t=edited(i,phase,a,b,c,e)
        check(direct(t,menu)==x and phase==0,'wrong collision')
        for j,y in enumerate(codes):
            if i==j or masks['new33']&(x^y):
                continue
            check(direct(t,PAPERS['new33'])==direct(FOREST[j],PAPERS['new33']) and
                  (x^y)&masks['old33'],'physical name collision')
            examples.append(dict(source=i,target=j,a=LEAVES[a].bit_length()-1,
                      b=LEAVES[b].bit_length()-1,c=LEAVES[c].bit_length()-1,edge=e,
                      changed=len(t^FOREST[j]),lost=(masks['old33']&(x^y)).bit_count()))
    check(len(examples)==sum(r['equal']for r in report if r['bank']=='new33'),
          'different exact event count')
    save(dest/'spr-equal.tsv',examples)


def regrafts(tree,phase):
    nodes=sorted((*tree,*LEAVES))
    if phase=='swap':
        for a,b in combinations(LEAVES,2):
            yield edit(tree,0,(a,b))
        return
    if phase=='nni':
        for a in sorted(tree-{MASK}):
            parent=min((v for v in tree if v!=a and v&a==a),key=int.bit_count)
            x=max((v for v in nodes if v!=a and v&a==v),key=int.bit_count)
            for c in (x,a^x):
                yield edit(tree,1,(a,c,(parent^a)|c))
        return
    for cut in nodes:
        if cut==MASK or min(cut.bit_count(),3)!=phase:
            continue
        moved={v for v in tree if v&cut==v}
        core={v&~cut for v in nodes if v&~cut}
        check(len(core)==2*(95-cut.bit_count())-1,'residual span')
        for target in sorted(core):
            yield frozenset(moved|{cut|target}|{v|cut if v!=target and v&target==target else v
                                                for v in core if v.bit_count()>1})


def single(dest,work):
    groups=panels(dest)
    menu=list(dict.fromkeys(q for p in groups.values()for q in p))
    masks=positions(menu,groups)
    originals=[direct(t,menu)for t in FOREST]
    assess=risks(menu)
    known=set()
    totals={}
    data={}
    index={}

    def identity(T):
        # The complete set of 94 distinct clade indices. Equality is exact.
        return tuple(sorted(index.setdefault(v,len(index))for v in T))

    @lru_cache(maxsize=None)
    def code(v):
        return direct((v,),menu)

    controls=[]
    letters=groups['union']
    packed=[1<<menu.index(q)for q in letters]
    changed=set()
    caught=[]
    for phase,tag in [('swap','swap'),('nni','nni'),(1,'single'),(2,'two'),(3,'larger')]:
        seen={}
        count=admit=new=0
        for i,T in enumerate(FOREST):
            for H in regrafts(T,phase):
                count+=1
                if H in FOREST:
                    continue
                admit+=1
                check(len(H)==94 and MASK in H,'bad regraft')
                key=identity(H)
                if key in seen:
                    check(seen[key]==i,'same edit from another source')
                    continue
                seen[key]=i
                if key not in known:
                    new+=1
                x=reduce(or_,map(code,H))
                if admit%131==1:
                    check(x==direct(H,menu),'regraft answers')
                charge(data,masks,originals,assess,tag,i,x,1)
                for j,y in enumerate(originals):
                    if j==i:
                        continue
                    changed.add((x^y)&masks['union'])
                    d,b,_=assess((x^y)&masks['either'])
                    if d<3 or b:
                        check(x==direct(H,menu),'different literal failure')
                        caught.append(dict(edit=tag,source=i,target=j,distance=d,known=b,
                            remove=','.join(hex(v)for v in sorted(T-H)),
                            add=','.join(hex(v)for v in sorted(H-T))))
        totals[tag]=count,admit,len(seen)
        known.update(seen)
        controls.append(dict(edit=tag,distinct=len(seen),added=new,union=len(known)))
    check([tuple(z[k]for k in ('distinct','added'))for z in controls]==
          [(22210,22210),(930,658),(87706,86870),(19290,19010),(56314,55602)],'name controls')
    report=summary(data,totals)
    for r in report:
        if r['bank'] in PAPERS:
            wanted=({'two':58,'larger':376}.get(r['edit'],0) if r['bank']=='old33'else 0)
            check(r['wrong']==wanted,'wrong SPR price')
    save(dest/'spr-physical.tsv',report)
    save(dest/'spr-union.tsv',controls)
    save(dest/'spr-misses.tsv',caught)
    rows61=sorted(sum(1<<j for j,x in enumerate(packed)if x&d)for d in changed)
    (work/'rows.txt').write_text(''.join(f'{v}\n'for v in rows61))


def combine(work,dest,tool):
    p=panels(dest)
    pool=p['union']
    spr=list(map(int,(work/'rows.txt').read_text().split()))
    checks=[]
    old=explicit(dest,tool,'union',pool,1,checks,{})
    demands=shrink(set(spr+old),len(pool))
    history=[]
    prices=[]
    panel=fit(pool,demands,3,history,prices)
    # Among the minimum panels, prioritize preserving the installed 24.
    # A distance-one comparison forces at least two additions. Enumerate
    # all pairs before trying a deletion. Every failed old requirement
    # has to be fixed even in the superset before that deletion.
    check(len(panel)==25,'changed minimum')
    prior=positions(pool,{'old':p['either']})['old']
    failed=[v for v in demands if (v&prior).bit_count()<3]
    lost=shrink({v&~s for s in losses(pool)for v in demands},len(pool))
    check(min((d&prior).bit_count()for d in failed)==1,'missing size obstruction')
    def safe(mask):
        return all((d&mask).bit_count()>=3 for d in demands) and all(v&mask for v in lost)
    extensions=[]
    resets=[]
    for a,b in combinations([i for i in range(len(pool))if not prior>>i&1],2):
        mask=prior|1<<a|1<<b
        if not all((v&mask).bit_count()>=3 for v in failed)or not safe(mask):
            continue
        drops=[i for i in range(len(pool))if prior>>i&1 and safe(mask^(1<<i))]
        extensions.append(dict(left=a,right=b,removable=','.join(map(str,drops))or '-'))
        resets.extend(mask^(1<<i)for i in drops)
    check(len(resets)==1 and len(extensions)==8,'changed replacement')
    selected,=resets
    panel=[q for i,q in enumerate(pool)if selected>>i&1]
    save(dest/'spr-extensions.tsv',extensions)
    unchanged=len(set(panel)&set(p['either']))
    retained=[]
    for i,q in enumerate(panel):
        body=(q,)if type(q)==int else q
        retained.append(dict(index=i,pool=pool.index(q),address=','.join(map(str,body)),prior=int(q in p['either'])))
    chargeable=losses(pool)
    stats=[]
    for tag,group in [('gather',old),('spr',spr)]:
        distance=min((v&selected).bit_count()for v in group)
        residual=min((v&selected&~x).bit_count()for v in shrink(group,len(pool))for x in chargeable)
        check(distance>=3 and residual>=1,'incorrect joint panel')
        stats.append(dict(domain=tag,masks=len(group),joint_minimal=len(demands),size=len(panel),
            unchanged=unchanged,distance=distance,residual=residual))
    again=explicit(dest,tool,'extended',panel,1,checks,{})
    check(min(map(int.bit_count,again))==stats[0]['distance'],'new panel')
    u38_blocks.run(dest,tool,pool,prior,selected,demands,old,spr,checks)
    for label,lines in [('rounds',history),('proof',prices),('joint',stats),('panel',retained),('checks',checks)]:
        save(dest/f'spr-{label}.tsv',lines)


def run(work,dest,tool,verifier):
    with redirect_stdout(io.StringIO()):
        menu=encode(REPAIR+[NEW])
    acquire(work,[NEW],tool,positions(menu,PAPERS)['new33'])
    grafts(work,dest)
    single(dest,work)
    combine(work,dest,verifier)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
