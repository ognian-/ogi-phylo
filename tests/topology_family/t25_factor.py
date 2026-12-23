"""Audit delayed T25 packet usage via exact independent cuts and local overlaps."""
from collections import Counter,defaultdict
from dataclasses import dataclass
from itertools import product
from math import prod
from pathlib import Path
from random import Random
from types import SimpleNamespace
import sys

from a13_response_junction import Fitch
from a15_founder import check,table
from a15_founder_native import digest,read
from t18_policy import viable
from t18_small import families,cost
from t21_menu import uncode
from t25_paths import paths

STAGES=('start','grant','stop')
HERE=Path(__file__).parent
FILES=('groups','blocks','toy','waves','controls','interfaces','profile')
INPUTS=('t25_factor.py','t25_response_scale.py','t25_paths.py','t25_live.py','t18_policy.py',
        't25_response_acquire.py','t18_walk.py','t22_audit.py')
HEAD=('group stage wave price total blocks marked active supplied usage charged '
      'same_usage same_charged grant_only local_same named_same arcs_same size_same')
LOCAL=('group stage root tips outlets bits active size overlap usage same_usage named_same '
       'arcs_same size_same')
WAVES=('group checkpoints first_grant first_usage_change first_charge_change '
       'usage_changes charge_changes usage_returns charge_returns')


def norm(a,b):
    return a.keys()==b.keys() and all(v*b.total()==b[k]*a.total() for k,v in a.items())


def text(hist):
    return ','.join(f'{k}={hist[k]}' for k in sorted(hist))


def parse(s):
    return Counter({int(k):int(v) for k,v in (x.split('=') for x in s.split(','))})


def collapse(hist,free):
    restricted=Counter()
    for k,v in hist.items(): restricted[k&~free]+=v
    return restricted


def combine(a,b,flag=0):
    out=Counter()
    for (x,n),(y,k) in product(a.items(),b.items()): out[x|y|flag]+=n*k
    return out


@dataclass
class Block:
    # Distinct laminar outlets have independent interior choices. Fix one
    # reachable profile at each, leaving a unique trace per projected tree.
    root:int
    arcs:frozenset
    holes:dict
    hist:Counter


def tagged(root,arcs,holes,tags):
    dp=defaultdict(Counter)
    one=Counter({0:1})
    def operand(m,x):
        if m in holes: return one if x==holes[m] else Counter()
        return one if m.bit_count()==1 else dp[m,x]
    for m,z,a,x,b,y in sorted(arcs):
        dp[m,z].update(combine(operand(a,x),operand(b,y),tags.get((m,(a,b)),0)))
    hist=Counter()
    for (m,z),values in dp.items():
        if m==root: hist.update(values)
    return hist


def intersection(old,new):
    """Match projected named splits, allowing distinct conditional profiles."""
    check(old.root==new.root and old.holes.keys()==new.holes.keys(),'unequal outlets')
    right=defaultdict(list)
    for m,z,a,x,b,y in new.arcs: right[m,a,b].append((z,x,y))
    dp=Counter()
    def side(m,x,p):
        if m in old.holes:
            return int(x==old.holes[m] and p==new.holes[m])
        return 1 if m.bit_count()==1 else dp[m,x,p]
    for m,z,a,x,b,y in sorted(old.arcs):
        for v,p,q in right[m,a,b]:
            dp[m,z,v]+=side(a,x,p)*side(b,y,q)
    total=sum(n for (m,x,y),n in dp.items() if m==old.root)
    check(total<=min(old.hist.total(),new.hist.total()),'duplicated local language')
    return total


def project(e,t,cuts,parents,tags,owner):
    from t25_response_scale import blocks
    size,arcs=blocks(e,t,cuts,parents)
    boundary=defaultdict(dict)
    for c,m in parents.items(): boundary[m][c]=min(v[1] for v in arcs[c] if v[0]==c)
    local={}
    hist=Counter({0:1})
    for m in sorted(set(owner.values())):
        symbols={r:b for r,b in tags.items() if owner[r]==m}
        h=tagged(m,arcs[m],boundary[m],symbols)
        check(h.total()==size[m],'incorrect projected multiplicity')
        local[m]=Block(m,frozenset(arcs[m]),boundary[m],h)
        hist=combine(hist,h)
    outside=prod(size[m] for m in cuts if m not in local)
    for k in hist: hist[k]*=outside
    check(hist.total()==t.count,'product mismatch')
    return local,hist


def comparison(e,charts,rights,grants,waves,g,fixed=False):
    tags={r:1<<j for j,r in enumerate(sorted(rights))}
    cuts=set.intersection(*(set(t.mass) for t in charts))
    if fixed:
        cuts={e.full}|{m for m,x in charts[0].profiles.items()
                       if all(t.profiles.get(m)==x for t in charts)}
    parents={m:min(c for c in cuts if c!=m and c&m==m) for m in cuts if m!=e.full}
    owner={r:min(c for c in cuts if c&r[0]==r[0]) for r in rights}
    rows=[]
    factors=[]
    for i,(t,free) in enumerate(zip(charts,grants,strict=True)):
        local,h=project(e,t,cuts,parents,tags,owner)
        z=collapse(h,free)
        if i==0:
            anchor=local
            initial=h
            check(free==0,'already free')
        checks=[]
        active=0
        for m,v in sorted(local.items()):
            old=anchor[m]
            overlap=intersection(old,v)
            size=v.hist.total()
            bits=sum(tags[r] for r,c in owner.items() if c==m)
            live=any(v.hist)
            active+=live
            eq=(norm(old.hist,v.hist),overlap==size==old.hist.total(),
                old.arcs==v.arcs,size==old.hist.total())
            check(not eq[1] or old.hist==v.hist,'fixed topology changed bits')
            checks.append(eq)
            factors.append([g,STAGES[i],format(m,'x'),m.bit_count(),len(v.holes),bits,
                            int(live),size,overlap,text(v.hist),*map(int,eq)])
        same=norm(initial,h)
        preserved=[all(k) for k in zip(*checks,strict=True)]
        check(preserved[0]==same,'independence criterion failed')
        rows.append([g,STAGES[i],waves[i],t.price,t.count,len(cuts),len(local),active,free,
                     text(h),text(z),int(same),int(norm(initial,z)),
                     int(norm(collapse(initial,free),z)),*map(int,preserved)])
    return rows,factors


def control():
    from t25_response_scale import chart
    # Reference 0, patterns 1110 and 1101. The bonus for a winning
    # three-tip clade forces a complete turnover in the optimal family.
    cols=((0,1,1,1,0),(0,1,1,0,1))
    f=Fitch([[1<<x for x in c] for c in cols])
    e=SimpleNamespace(full=15,tips={m:SimpleNamespace(profile=x)
                                  for m,x in f.leaves.items() if m},fitch=f)
    rights={(3,(1,2))}
    pool=families(15)
    def take(*masks):
        t,=[t for t in pool if {m for m,_ in t}=={15,*masks}]
        return t
    base=take(3,12)|take(5,10)
    larger=base|take(3,7)|take(9,11)
    largest=larger|take(3,11)|take(5,7)
    menus=(base,larger,largest)
    charts=[chart(e,m) for m in menus]
    rows,blocks=comparison(e,charts,rights,(0,0,0),(0,1,2),'tiny')
    for menu,row,expected in zip(menus,rows,((4,2),(3,2),(3,4)),strict=True):
        labels={t:cost(t,cols) for t in pool if t<=menu}
        price=min(labels.values())
        winners=[t for t,v in labels.items() if v==price]
        usage=Counter(int(bool(rights&t)) for t in winners)
        check(tuple(row[3:5])==expected==(price,len(winners)) and row[9]==text(usage),
              'literal check')
    check(len(blocks)==3 and all(r[8]==0 and r[10] for r in blocks[1:]),'example lost')
    return [[*row[1:5],row[9],block[8],block[10],block[11],block[13]]
            for row,block in zip(rows,blocks,strict=True)]


def exhaustive():
    """Compare every possible five-tip cut and marked-block intersection to literal sets."""
    from t25_response_scale import chart
    gen=Random(2542)
    pool=families(31)
    for trial in range(32):
        cols=[[gen.randrange(3) for _ in range(6)] for i in range(4)]
        f=Fitch([[1<<x for x in c] for c in cols])
        e=SimpleNamespace(full=31,tips={m:SimpleNamespace(profile=v)
                                      for m,v in f.leaves.items() if m},fitch=f)
        base=frozenset.union(*gen.sample(pool,2))
        grant=base|gen.choice(pool)
        menus=(base,grant,grant|gen.choice(pool))
        rights=set(gen.sample(sorted(base),4))
        charts=[chart(e,m) for m in menus]
        rows,details=comparison(e,charts,rights,(0,1,7),(0,1,2),trial)
        cuts=set.intersection(*(set(t.mass) for t in charts))
        tags={r:1<<j for j,r in enumerate(sorted(rights))}
        previous={}
        for menu,t,row in zip(menus,charts,rows,strict=True):
            labels={v:cost(v,cols) for v in pool if v<=menu}
            winners=[v for v,x in labels.items() if x==min(labels.values())]
            h=Counter(sum(tags[k] for k in v&rights) for v in winners)
            check(min(labels.values())==t.price and len(winners)==t.count and
                  row[9]==text(h),'literal histogram')
            for m in {m for m,_ in menu}:
                inside=[frozenset(r for r in v if r[0]&m==r[0]) for v in winners]
                ext={v-u for u,v in zip(inside,winners,strict=True)}
                complete=all(any(r[0]==m for r in v) for v in winners)
                factor=complete and len(set(inside))*len(ext)==len(winners)
                check((m in t.mass)==factor,'incorrect product cut')
            for rec in details:
                if rec[1]!=row[1]: continue
                m=int(rec[2],16)
                shapes={frozenset(r for r in v if min(c for c in cuts if c&r[0]==r[0])==m)
                        for v in winners}
                previous.setdefault(m,shapes)
                check(len(shapes)==rec[7] and len(shapes&previous[m])==rec[8],
                      'literal block intersection')


def run(root,base):
    from t25_response_scale import chart
    from t25_response_acquire import Physical
    exhaustive()
    e=Physical(root,'d10')
    ledgers=read(base/'packets/transfer.tsv')
    outcomes={(r['method'],int(r['group']),r['delay']):r for r in ledgers
              if r['event']=='packet'}
    runs=[]
    factors=[]
    timeline=[]
    controls=[]
    interfaces=[]
    profile=[]
    for g in range(10):
        _,methods=paths(e,base/'temporal',g)
        for method in ('combined','no-clock','no-local','now'):
            path=methods[method]
            i,=[j for j,f in enumerate(path) if j and uncode(f.event['packet'])]
            rights=uncode(path[i].event['packet'])
            check(len(rights)==4,'packet drift')
            stages=(i,i+1,len(path)-1)
            menus=(path[i].menu,path[i+1].before,path[-1].menu)
            charts=[chart(e,viable(e,v)) for v in menus]
            def free_at(j):
                return sum(1<<k for k,r in enumerate(sorted(rights)) if r in path[j].free)
            grants=[free_at(j) for j in stages]
            rows,parts=comparison(e,charts,rights,grants,stages,g)
            coarse,alt_parts=comparison(e,charts,rights,grants,stages,g,True)
            for row,alt in zip(rows,coarse,strict=True):
                check(row[9:15]==alt[9:15] and row[5]>=alt[5],'coarsening error')
                interfaces.append([method,g,row[1],row[11],row[5],alt[5],
                                   row[15],alt[15],row[16],alt[16],row[17],alt[17]])
                native=outcomes[method,g,row[1]]
                check([str(row[j]) for j in (2,3,4,8,9,10,11,12)]==
                      [native[k] for k in ('wave','price','count','supplied','usage','bins',
                                            'same_usage','same')],'B25 mismatch')
            if method!='combined':
                controls.extend([[method,*row] for row in rows])
                continue
            runs.extend(rows)
            factors.extend(parts)
            profile.extend(alt_parts)
            timeline.append(history(e,path,i,rights,free_at,rows,g))
        print('factor',g,flush=True)
    return runs,factors,control(),timeline,controls,interfaces,profile


def history(e,path,i,rights,free_at,rows,g):
    """Check all intermediate donor grants and subsequent purchases separately."""
    from t25_response_scale import chart
    tags={r:1<<j for j,r in enumerate(sorted(rights))}
    seq=[]
    for j in range(i,len(path)):
        if j==i:
            steps=[('purchase',path[j].menu)]
        else:
            steps=[('grant',path[j].before)]
            if path[j].menu!=path[j].before: steps.append(('purchase',path[j].menu))
        for kind,menu in steps:
            t=chart(e,viable(e,menu))
            h=tagged(e.full,t.arcs,{},tags)
            z=collapse(h,free_at(j))
            check(h.total()==t.count,'tagged count')
            if kind=='purchase' or path[j].menu==path[j].before:
                check((t.price,t.count)==(int(path[j].row['price']),int(path[j].row['count'])),
                      'temporal count')
            seq.append((j,kind,free_at(j),h,z))
    for k,row in zip((0,1,-1),rows,strict=True):
        check((text(seq[k][3]),text(seq[k][4]))==tuple(row[9:11]),'projected mask mismatch')
    def key(r): return str(r[0])+'-'+r[1]
    first=lambda event:next((key(r) for r in seq if event(r)),'-')
    def change(pos):
        return [not norm(a[pos],b[pos]) for a,b in zip(seq,seq[1:])]
    def returns(pos):
        return sum(not norm(seq[0][pos],a[pos]) and norm(seq[0][pos],b[pos])
                   for a,b in zip(seq,seq[1:]))
    return [g,len(seq),first(lambda r:r[2]),*[first(lambda r:not norm(seq[0][p],r[p]))
               for p in (3,4)],*[sum(change(p)) for p in (3,4)],*[returns(p) for p in (3,4)]]


def locks(root,base):
    items=[(HERE/name,'source/'+name) for name in INPUTS]
    site='larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution/witness.pb'
    items.append((root/site,'data/'+site))
    files=['packets/transfer.tsv','temporal/lineages.tsv','temporal/choices.tsv']
    for g in range(10):
        files.extend(f'temporal/install-{g}/{kind}.tsv' for kind in ('offers','donors'))
        files.extend(f'temporal/live-{g}/{kind}.tsv' for kind in ('witnesses','events','runs'))
    items.extend((base/name,name) for name in files)
    return ''.join(f'{digest(path)}  {name}\n' for path,name in items)


def audit(base):
    """Check all product, restriction and normalization identities from the rows."""
    path=base/'factors'
    groups=read(path/'t25-factor-groups.tsv')
    local=read(path/'t25-factor-blocks.tsv')
    wave=read(path/'t25-factor-waves.tsv')
    oracle={(r['group'],r['delay']):r for r in read(base/'packets/transfer.tsv')
            if r['method']=='combined' and r['event']=='packet'}
    check([(r['group'],r['stage']) for r in groups]==[(str(g),s) for g in range(10)
          for s in STAGES] and [int(r['group']) for r in wave]==list(range(10)),
          'incomplete check')
    openings={}
    controls=read(path/'t25-factor-controls.tsv')
    interfaces=read(path/'t25-factor-interfaces.tsv')
    check(len(controls)==90 and len(interfaces)==120,'control drift')
    for r in interfaces:
        check(int(r['products'])>=int(r['profiles']),'coarse cut drift')
    for r in groups:
        g,stage=r['group'],r['stage']
        q=oracle[g,stage]
        check(all(r[k]==q[j] for k,j in (('wave','wave'),('total','count'),('price','price'),
              ('supplied','supplied'),('usage','usage'),('charged','bins'),
              ('same_usage','same_usage'),('same_charged','same'))),'native replay')
        h=parse(r['usage'])
        z=parse(r['charged'])
        supplied=int(r['supplied'])
        check(h.total()==int(r['total']) and z==collapse(h,supplied),'marked projection')
        if stage=='start': opening=h
        check(norm(z,collapse(opening,supplied))==bool(int(r['grant_only'])),'grant-only drift')
        parts=[b for b in local if b['group']==g and b['stage']==stage]
        check(len(parts)==int(r['marked']),'incomplete factor row')
        allbits=0
        combined=Counter({0:1})
        for b in parts:
            bits=int(b['bits'])
            sub=parse(b['usage'])
            check(not bits&allbits and bits>0 and all(not k&~bits for k in sub),'invalid marker')
            allbits|=bits
            combined=combine(combined,sub)
            key=g,b['root']
            if stage=='start': openings[key]=sub
            prior=openings[key]
            overlap=int(b['overlap'])
            check(sub.total()==int(b['size']) and int(b['active'])==int(any(sub)) and
                  norm(prior,sub)==bool(int(b['same_usage'])) and
                  overlap<=min(sub.total(),prior.total()) and
                  (overlap==prior.total()==sub.total())==bool(int(b['named_same'])) and
                  (sub.total()==prior.total())==bool(int(b['size_same'])),'factor drift')
        check(allbits==15 and norm(combined,h) and h.total()%combined.total()==0,
              'invalid Cartesian product')
        for k,j in (('same_usage','local_same'),('named_same','named_same'),
                    ('arcs_same','arcs_same'),('size_same','size_same')):
            check(all(int(b[k]) for b in parts)==bool(int(r[j])),'group flag drift')
        check(r['local_same']==r['same_usage'],'lost equivalence')


def main(phase,root,base,publish):
    archive=base/'factors'
    names=[f't25-factor-{key}.tsv' for key in FILES]
    if phase=='run':
        archive.mkdir(exist_ok=True)
        publish.mkdir(exist_ok=True,parents=True)
        data=run(root,base)
        headers=(HEAD,LOCAL,'stage wave price total usage overlap same_usage same_named same_size',
                 WAVES,'method '+HEAD,'method group stage same_usage products profiles '
                 'product_named profile_named product_arcs profile_arcs product_size profile_size',LOCAL)
        for filename,header,rows in zip(names,headers,data,strict=True):
            table(archive/filename,header,rows)
            (publish/filename).write_bytes((archive/filename).read_bytes())
    else:
        check(phase=='check','unknown phase')
    audit(base)
    manifest=locks(root,base)
    for name in names:
        check(digest(publish/name)==digest(archive/name),'published drift')
        manifest+=f'{digest(archive/name)}  {name}\n'
    if phase=='run': (archive/'factors.sha256').write_text(manifest)
    check((archive/'factors.sha256').read_text()==manifest,'factor replay drift')
    print('T25 factors checked')


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
