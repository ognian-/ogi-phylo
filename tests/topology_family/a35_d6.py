"""Named d6 optimum bounds on the retained A34 sample and its leading keys."""
from dataclasses import dataclass
from hashlib import file_digest
from subprocess import run

from a26_marked import ROOT,check,key,read
from a26_marked_prices import hierarchy
from a28_d6 import MENUS,weights
from a31_d6 import encode_side,edges
from a35_d6_star import PANEL
import a34_d6 as prior
import a34_d6_right as wider

# Keep A34 coordinates first. Append the thirteenth left reading and
# then every unmeasured site in increasing chart order.
PREFIX=prior.COLUMNS+wider.MORE+(1671,)
LI=tuple(PREFIX.index(s)for s in PANEL)


def premises(data):
    p,infos,_=prior.premises(data)
    p.a34=data/'larch3-A34-B34.5CDG4dw9/d6'
    for row in (ROOT/'publication/A34-B34/d6-marked.sha256').read_text().splitlines():
        digest,name=row.split()
        with (p.a34/name).open('rb') as stream:
            check(file_digest(stream,'sha256').hexdigest()==digest,'different A34 receipt')
    return p,infos


@dataclass(frozen=True,slots=True)
class Quote:
    r:tuple
    i:int
    x:int
    y:int
    e:int
    old:int
    rhs:int
    left:int
    measured:int
    segment:int
    aligned:int
    room:int
    association:int
    extended:int
    previous:int
    weight:int
    focus:int


def terms(p,all_rows=False):
    fees={r:weights(p,r)for r in MENUS}
    focused={(key(t),int(t['rank'])):t for t in read(p.a34,'d6-focus.tsv')}
    leaders={int(t['measured_key'])for t in read(p.a34,'d6-next.tsv')if t['panel']=='left'}
    keys={int(t['key']):i for i,t in enumerate(read(p.a34,'d6-right-keys.tsv'))}
    check(all(t['previous']==t['joint']for t in read(p.a34,'d6-condition.tsv')),
          'changed A34 anchors')
    with (p.a34/'d6-rows.tsv').open()as stream,(p.a34/'d6-widen.tsv').open()as wide:
        next(stream)
        next(wide)
        pending=tuple(map(int,next(wide).split()))
        sampled=0
        for line in stream:
            b,c,i,x,y,e,l,h,f,m,t,a,s,v,q,u,w=map(int,line.split())
            r=b,c
            value=w
            extra=-1
            if pending[:3]==(b,c,i):
                check(pending[3:7]==(x,y,e,h) and pending[-2]==w,'wrong A34 quote')
                extra=keys[pending[7]]
                value=pending[-1]
                pending=tuple(map(int,next(wide,'').split()))
            if not all_rows and t and m not in leaders:continue
            if not t:sampled+=1
            flag=0
            if (r,i)in focused:
                receipt=focused.pop((r,i))
                check(tuple(int(receipt[j]) for j in ('left','right','extra','price'))==(x,y,e,value),
                      'wrong focus replacement')
                flag=1+int(e>0)
            yield Quote(r,i,x,y,e,l,h,f,m,t,a,s,w,extra,value,fees[r][e],flag)
        check(not pending and not focused and sampled==16384,'incomplete sample')


def columns(info):
    ids=info[2]
    all_=PREFIX+tuple(s for s in ids if s not in PREFIX)
    check(len(set(all_))==len(all_)==len(ids)<=128,'different site set')
    return all_


@dataclass(slots=True)
class Context:
    L:tuple
    R:tuple
    fees:tuple
    E:tuple
    F:tuple
    plans:tuple


def contexts(infos,quotes,replay):
    active=None
    for t in quotes:
        r=t.r
        if active!=r:
            active=r
            info=infos[r]
            n,k,ids,h,q,forces,factors=info
            ordered=columns(info)
            ii=tuple(ids.index(s)for s in ordered)
            rename=tuple(ordered.index(s)for s in ids)
            slots=[tuple(j for j in range(len(q))if z>>j&1)for _,z in h]
            masks=[sum(1<<rename[j]for j in use)for use in slots]
            def side(j,w):
                v=encode_side(info,j,w,ii,slots,replay)
                return (*v,hierarchy(factors[j],w)[1])
            left={}
            right={}
        if t.x not in left:left[t.x]=side(0,t.x)
        if t.y not in right:right[t.y]=side(1,t.y)
        a,b=left[t.x],right[t.y]
        miss=((a[2]&b[3])|(a[3]&b[2]))&~(a[4]|b[4])
        check(2*len(q)-k-t.e-a[0]-b[0]-miss.bit_count()==t.room,'different allowance')
        fees=tuple(f+g+int(bool(miss>>j&1))for f,g,j in zip(a[1],b[1],ii,strict=True))
        X,Y=(edges(z[5],miss,ids,rename)for z in (a,b))
        plans=[]
        for j,(gain,support)in enumerate(h):
            credit=gain+2*support.bit_count()-a[7][j]-b[7][j]-(miss&support).bit_count()
            if credit>0:plans.append((credit,masks[j]))
        yield Context(a,b,fees,X,Y,tuple(plans))


def issue(quotes,contexts,lookup,rights,build):
    with (build/'requests').open('w')as stream:
        for t,c in zip(quotes,contexts,strict=True):
            print(*t.r,t.i,t.x,t.y,t.e,t.old,t.rhs,t.left,t.measured,t.segment,t.aligned,
                  t.room,t.association,t.extended,t.previous,t.focus,lookup.get((t.r,t.i),-1),
                  rights.get((t.r,t.y),-1),c.L[-1],c.R[-1],len(c.fees),*c.fees,*c.L[6],*c.R[6],
                  len(c.E),*(i for e in c.E for i in e),len(c.F),*(i for e in c.F for i in e),
                  len(c.plans),*(w for gain,s in c.plans for w in(gain,s>>64,s%(1<<64))),file=stream)


def price(p,build,target,replay):
    with (build/'requests').open('r')as stream,(target/'d6-rows.tsv').open('w')as output:
        with (target/'price.log').open('w')as log:
            run([build/'price',p.a28,p.a31,p.a32,p.a34,build,target,str(int(replay))],
                stdin=stream,stdout=output,stderr=log,check=True)


def setup(p,infos,build,replay):
    from a34_d6_panels import combine
    design=prior.design(p,infos)
    prior.align(p,infos,design,build,replay)
    combine(design,p,p.a34,build)


def measure(p,infos,build,out,quotes,chosen,replay):
    import a35_d6_star as star
    import a35_d6_right as right
    import a35_d6_wide as wide
    import a35_d6_credit as credit
    from a35_d6_check import focus
    target=build/'replay'if replay else out
    target.mkdir(exist_ok=True)
    cs=list(contexts(infos,quotes,replay))
    inv=star.key_data(infos,quotes,cs,replay)
    batches=star.batches(inv)
    programs=[]
    for label,group in batches.items():
        print('d6 left',label,len(group),'replay',replay,flush=True)
        star.solve(build,group,label,target,replay)
        programs.extend(group)
    lookup=star.read_joint(build,target,programs,list(batches))
    rights=right.acquire(p,infos,right.inventory(infos,quotes,cs),target,replay)
    setup(p,infos,build,replay)
    issue(quotes,cs,lookup,rights,build)
    print('d6 pricing',len(quotes),flush=True)
    price(p,build,target,replay)
    focus(infos,quotes,cs,target,target)
    wide.transfer(infos,build,target,chosen,replay,out)
    credit.evaluate(p,infos,quotes,target,target,replay)
    if replay:
        for response in list(target.glob('d6-*.txt'))+list(target.glob('d6-*.tsv')):
            # The opposite anchor can change the number of oriented
            # products, while preserving all counted cells and weights.
            if response.name in ('d6-products.tsv','d6-tail-work.tsv'):continue
            run(['cmp',response,out/response.name],check=True)
        def selected(directory):
            fields='profile case degree copies subsets retained cells'.split()
            return [tuple(t[k]for k in fields)for t in read(directory,'d6-products.tsv')]
        check(selected(target)==selected(out),'different replay inventory')
        print('d6 independent replay complete',flush=True)


def campaign(data,out,build,mode):
    from a35_d6_check import literal,verify
    from a35_d6_wide import terms as wider_terms
    from a35_d6_report import report
    p,infos=premises(data)
    print('d6 premises checked through A34',flush=True)
    literal(build,out,mode=='full')
    quotes=list(terms(p))
    chosen=wider_terms(p)
    if mode=='full':
        measure(p,infos,build,out,quotes,chosen,False)
        report(p,out)
    if mode!='check':
        measure(p,infos,build,out,quotes,chosen,True)
    verify(p,out,quotes,chosen)
