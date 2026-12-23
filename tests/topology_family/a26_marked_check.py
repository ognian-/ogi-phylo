"""Small named exhaustions and independent checks of the physical charges."""
from collections import Counter,defaultdict
from functools import cache
from itertools import product
from pathlib import Path
from subprocess import check_output
from a15_marked_oracle import trees,sides
from a25_marked_check import literal
from a25_marked_prices import bits,crossing
from a26_marked import axes,check,divided,encode,filename,inputs,key,parser,read
from a26_marked_prices import STAGES,affordable,channels,curve,hierarchy


def project(side,query):
    red=sum(1<<j for j,z in enumerate(query) if z==1)&side
    blue=sum(1<<j for j,z in enumerate(query) if z==2)&side
    return red,blue


def toy_factor(side,queries):
    grants=defaultdict(int)
    floor=[]
    for j,q in enumerate(queries):
        x,y=project(side,q)
        if not x or not y:
            floor.append(0)
            continue
        if min(x.bit_count(),y.bit_count())<2:
            floor.append(1)
            continue
        floor.append(2)
        for t in range(1,side+1):
            if t&side==t and ((x&t==x and not y&t) or (y&t==y and not x&t)):
                grants[t]|=1<<j
    return side,dict(sorted(grants.items())),floor


def physical_data(factor,tree):
    side,arcs,floor=factor
    actual,cuts=sides(tree)
    check(actual==side,'missing labelled leaf')
    union=selected=0
    for i,(arc,g) in enumerate(arcs.items()):
        if arc in cuts:
            selected|=1<<i
            union|=g
    return selected,union


def test_small(engine,wide):
    # The unrooted binary tree must display the middle edge. Include
    # crossing cuts, shared grants, an ambiguous slot and duplicates.
    queries=[tuple(map(int,s)) for s in (
        '11221111','12121111','12211111','22221122','11111212',
        '11221122','11221122','12121212','11232112','21112221')]
    if wide:queries+=queries[:1]*58
    ids=[813,504,177,1665]+list(range(len(queries)-4))
    factors=[toy_factor(t,queries) for t in (15,240)]
    forces=[tuple(sum(1<<j for j,u in enumerate(col) if u==x) for x in (1,2))
            for col in zip(*queries)]
    physical=[]
    both=0
    for l,r in product(trees(15),trees(240)):
        a,b=physical_data(factors[0],l),physical_data(factors[1],r)
        both+=bool(a[1]&b[1])
        values=[literal((l,r),q)[1] for q in queries]
        physical.append((a,b,values))
    check(both>0 and len(physical)==225,'missing simultaneous grant')
    # A portfolio price on a proper support, certified on all 225 trees.
    support=(1<<0)|(1<<3)|(1<<5)
    gain=min(sum(v[j] for j in (0,3,5)) for a,b,v in physical)-6
    offers=sorted([(0,0),(gain,support)],reverse=True)
    tested=0
    removed=[0]*4
    for target in sorted(set(sum(v) for a,b,v in physical)):
        info=(7,2*len(ids)-target,ids,offers,queries,forces,factors)
        output=check_output([engine],input=encode(info,(0,0)).encode()).splitlines()
        records=[tuple(map(int,s.split())) for s in output[:-1]]
        controls=[list(map(int,t.split(b','))) for t in output[-1].split()[6::2]]
        stages=list(map(int,output[-1].split()[5::2]))
        for i in range(4):removed[i]+=stages[i]-stages[i+1]
        actual=0
        measured=0
        for a,b,v in physical:
            if sum(v)>target:continue
            actual+=1
            def includes(factor,selected,pair):
                if selected&~pair[0]:return False
                credited=0
                for j,g in enumerate(factor[1].values()):
                    if selected>>j&1:credited|=g
                return credited==pair[1]
            check(any(includes(factors[0],x,a) and includes(factors[1],y,b)
                      and all(v[j]<=cap for j,cap in zip(axes(info,(0,0)),caps,strict=True))
                      for x,y,d,*caps in records),'actual resolution omitted')
            tested+=1
        for x,y,d,*caps in records:
            left,right=[hierarchy(f,w)[0] for f,w in zip(factors,(x,y))]
            best=10**100
            for j,cap in zip(axes(info,(0,0)),caps,strict=True):
                q=queries[j]
                u,v=[channels(curve(nodes,q)) for nodes in (left,right)]
                counted=affordable(u,v,cap)
                literal_count=sum(values[j]<=cap and not (x&~a[0] or y&~b[0])
                                  for a,b,values in physical)
                check(counted==literal_count,'conditional convolution')
                best=min(best,counted)
            measured+=best
        check(all(sum(h)>=actual for h in controls) and actual<=measured<=sum(controls[-1]),
              'false upper in the tiny domain')
    print('named two-sided sweep',len(queries),len(physical),both,tested,removed,flush=True)


def rebuild(factor,w,q):
    # Independent undirected network for one witness, with port 0 its root.
    side,arcs,demand=factor
    cuts={t for i,(t,g) in enumerate(arcs.items()) if not g or w>>i&1}
    choices=[g for i,g in enumerate(arcs.values()) if w>>i&1]
    earn=duplicate=0
    for g in choices:
        duplicate|=earn&g
        earn|=g
    check(all(g&~duplicate for g in choices),'nonminimal grant witness')
    links=defaultdict(list)
    for t in cuts|set(bits(side)):
        owner=min((z for z in cuts|{side} if z!=t and z&t==t),key=int.bit_count)
        links[owner].append(t)
        links[t].append(owner)
    return links,[v-int(bool(earn>>i&1)) for i,v in enumerate(demand)]


def network(links,root,q):
    # Compute actual directional messages by separate edge deletion.
    @cache
    def visit(t,parent):
        if t.bit_count()==1:
            return tuple(v[t.bit_length()-1] for v in q),[0]*len(q)
        desc=[visit(x,t) for x in links[t] if x!=parent]
        masks,score=[],[]
        for j in range(len(q)):
            colors={m[j] for m,s in desc}-{3}
            masks.append(next(iter(colors)) if len(colors)==1 else 3)
            score.append(sum(s[j] for m,s in desc)+int(len(colors)==2))
        return masks,score
    obligations=set()
    for t,nbr in links.items():
        if len(nbr)<4:continue
        incoming=[]
        for u in nbr:
            mask,_=visit(u,t)
            incoming.append(tuple(sum(1<<j for j,v in enumerate(mask) if v==z) for z in (1,2)))
        obligations.update(crossing(incoming,(1<<len(q))-1))
    return visit(root,0)[1],obligations


@cache
def tau(graph):
    if not graph:return 0
    return 1+min(tau(tuple(e for e in graph if not e&x)) for x in bits(graph[0]))


def independent(info,ref,line):
    n,k,ids,offers,q,forces,factors=info
    x,y,d,*caps=map(int,line.split())
    whole={}
    local=[]
    floors=[]
    for factor,chosen in zip(factors,(x,y),strict=True):
        links,assigned=rebuild(factor,chosen,q)
        soft,edges=network(links,factor[0],q)
        under=sum(1<<j for j,(s,a) in enumerate(zip(soft,assigned)) if s<a)
        local.append({e for e in edges if not under&e})
        floors.append(list(map(max,soft,assigned)))
        whole.update(links)
    a,b=[f[0] for f in factors]
    whole[a].append(b)
    whole[b].append(a)
    total,obligations=network(whole,a,q)
    base=[u+v for u,v in zip(*floors)]
    high=list(map(max,total,base))
    def remove(edges,mask):
        return tuple(sorted(e for e in edges if not e&mask))
    taken=sum(1<<i for i in range(len(q)) if total[i]>base[i])
    muted=sum(1<<i for i in range(len(q)) if total[i]<base[i])
    joint=set(remove(obligations,muted))|set(remove(local[0]|local[1],taken))
    def due(mask):
        return max(tau(remove(joint,mask)),sum(tau(remove(g,taken|mask)) for g in local))
    target=2*len(q)-k
    floor=max(sum(base)+sum(tau(tuple(sorted(g))) for g in local),
              max(g+sum(2 if u>>i&1 else x for i,x in enumerate(high))+due(u) for g,u in offers))
    check(target-floor==d,('different physical allowance',ref,d,target-floor))
    for j,v in zip(axes(info,ref),caps,strict=True):
        check(v==target-sum(high)-due(1<<j)+high[j],'reserved axis changed')


def audit(panel,out,engine):
    for wide in (False,True):test_small(engine,wide)
    sampled=0
    for ref in panel.factored:
        info=divided(panel,ref)
        with (out/'charts'/filename(ref)).open() as stream:
            first=stream.readline()
            if not first.startswith('summary'):
                independent(info,ref,first)
                sampled+=1
        if ref in {(134,1),(214,2),(125,9),(205,1),(126,1)}:
            n,k,ids,offers,q,forces,factors=info
            reverse=(n,k,ids,offers,q,forces,factors[::-1])
            rows=check_output([engine],input=encode(reverse,ref).encode()).splitlines()
            old=(out/'charts'/filename(ref)).read_bytes().splitlines()
            check(rows[-1].split()[5:]==old[-1].split()[5:],'reverse aggregate')
            def swap(s):
                x,y,t=s.split(b' ',2)
                return b' '.join((y,x,t))
            check(sorted(swap(s) for s in rows[:-1])==sorted(old[:-1]),'different reverse chart')
    print('physical reprices',sampled,'and five fully reversed menus',flush=True)
    check_ledger(panel,out)


def check_ledger(panel,out):
    ledger={key(r):r for r in read(out,'d6-ledgers.tsv')}
    check(len(ledger)==552 and ledger.keys()==panel.previous.keys(),'ledger domain')
    totals=Counter()
    for flat in (False,True):
        records=read(out,'d6-flat-receipts.tsv' if flat else 'd6-receipts.tsv')
        fields=['covered','first','joint'] if flat else STAGES.split()[1:-1]
        for r in records:
            ref=key(r)
            k=int(r['k'])+int(r['extra'])
            for alias in panel.aliases[ref]:
                offset=k-panel.meta[alias]
                if not 0<=offset<len(panel.copies[alias]):continue
                factor=panel.ways[alias]*panel.copies[alias][offset]
                for field in fields:totals[alias,field]+=factor*int(r[field])
    final,=read(out,'d6-final.tsv')
    for j,r in ledger.items():
        v=panel.previous[j]
        check(int(r['prior'])==v,'base cap')
        if panel.refs[j] in panel.factored:
            for field in STAGES.split()[1:-1]:
                v=min(v,totals[j,field])
                check(int(r[field])==v,'different weighted price')
        if panel.refs[j] in panel.flat:v=min(v,totals[j,'joint'])
        check(int(r['joint'])==v,'different alias total')
    check(int(final['classes'])==len(ledger) and
          int(final['zero'])==sum(int(r['joint'])==0 for r in ledger.values()) and
          int(final['improved'])==sum(int(r['joint'])<panel.previous[k] for k,r in ledger.items()),
          'incorrect census')
    for f in STAGES.split():
        check(sum(int(row[f]) for row in ledger.values())==int(final[f]),'total')


if __name__=='__main__':
    p=parser()
    p.add_argument('engine',type=Path)
    a=p.parse_args()
    audit(inputs(a.data),a.out,a.engine)
