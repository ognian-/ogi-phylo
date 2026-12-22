"""Price disjoint complementary packets without inspecting held continuations."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from math import log2
from pathlib import Path
from random import Random

from a15_founder import check, parse, table
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t17_memory import archived_tree
from t17_retention import solve
from t18_founder_addresses import trajectories
from t18_policy import packets, price, usage, viable
from t18_walk import Alignment
from t19_replan import Projection, merged, literal_tree
from t19_streams import PILOTS, PANELS

PREVIOUS = "larch3-A19-B19.eMcgLgLA/temporal"
SETS = PILOTS+PANELS
PINS = ("nodes.tsv","pairs.tsv","work.tsv","choices.tsv","method.txt")


def records(e,base,panel,held):
    """Produce indices -4,-2,0 for purchase and +4,+8 at grading."""
    groups = 4 if held else 6
    if panel in PILOTS:
        n = int(panel[4:])
        cohort = sorted(trajectories(base).items())
        check(len(cohort)==6*groups,"unaligned founders")
        def stream(i, h):
            name,path=cohort[i]
            check(name.startswith(str((37101 if held else 36101)+i)),"foreign lineage")
            return path[min(n+h,len(path)-1)]
    else:
        tape={(int(r["group"])*6+int(r["donor"]),int(r["step"])-4):r
              for r in read(base/f"{panel}-proposals.tsv")}
        def stream(i,h):
            return tape[i,h]
    def layer(g, h):
        rows=[stream(g*6+d,h) for d in range(6 if h<=0 else 3)]
        data=[]
        for r in rows:
            node=e.read(parse(r["clades"]))
            check(e.score(node)==int(r["score"]) and node.key.hex()==r["key"],"stream drift")
            data.append(node)
        return data
    return layer


def encode(block):
    return ",".join(f"{a:x}/{b:x}" for _,(a,b) in sorted(block))


def decode(value):
    block=set()
    for part in value.split(","):
        a,b=[int(x,16) for x in part.split("/")]
        check(a<b and not a&b,"bad bundle")
        block.add((a|b,(a,b)))
    check(encode(block)==value,"bundle drift")
    return frozenset(block)


class Quotes:
    """Incremental insertion into a fixed menu. Reprice the changed
    ancestors only. Cached rows retain all response costs and tie counts."""
    def __init__(self,e,active):
        self.e=e
        self.active=active
        self.rules=defaultdict(list)
        self.above=defaultdict(set)
        self.bill=Counter()
        self.rows={m:{v.profile:(0,1)} for m,v in e.tips.items()}
        for m,(a,b) in sorted(active):
            self.rules[m].append((a,b))
            self.above[a].add(m)
            self.above[b].add(m)
        for m,children in self.rules.items():
            self.rows[m]=self.combine(self.rows,children)
        self.base=self.root(self.rows[e.full])
        self.full=0

    def combine(self,rows,choices):
        dest={}
        for a,b in choices:
            for p,(x,i) in rows.get(a,{}).items():
                for q,(y,j) in rows.get(b,{}).items():
                    r,delta=self.e.fitch.join(p,q)
                    self.bill["joins"]+=1
                    cost=x+y+delta
                    old=dest.get(r)
                    if old is None or old[0]>cost:
                        dest[r]=cost,i*j
                    elif old[0]==cost:
                        dest[r]=cost,old[1]+i*j
        return dest

    def root(self,row):
        r=self.e.fitch.leaves[0]
        self.bill["roots"]+=len(row)
        values=[(v+self.e.fitch.join(p,r)[1],n) for p,(v,n) in row.items()]
        best=min(x[0] for x in values)
        return best,sum(n for v,n in values if v==best)

    def apply(self,bundle,full=False):
        extra=defaultdict(list)
        for m,ab in sorted(bundle-self.active):
            extra[m].append(ab)
        dirty=set(extra)
        stack=list(dirty)
        while stack:
            m=stack.pop()
            for u in self.above.get(m,()):
                if u not in dirty:
                    dirty.add(u)
                    stack.append(u)
        before=self.bill["joins"]
        updates={}
        # Each new production's parent is in dirty regardless of which
        # of its children appeared in the former grammar.
        for m in sorted(dirty):
            updates[m]=self.rows.get(m)
            self.rows[m]=self.combine(self.rows,self.rules.get(m,[])+extra[m])
        result=self.root(self.rows[self.e.full])
        for m,prev in updates.items():
            if prev is None:
                del self.rows[m]
            else:
                self.rows[m]=prev
        self.bill["changed"]+=len(dirty)
        self.bill["probes"]+=1
        if full:
            y,n,j=price(self.e,self.active|bundle)
            self.full+=j
            check(result==(y,n),"incremental price drift")
        return (*result,self.bill["joins"]-before)


def common(base,x,y,z):
    # At the best full price, omitting either packet leaves exactly
    # the winners that used none of its exclusive rights.
    count=lambda v: v[1] if v[0]==z[0] else 0
    check(z[0]<=min(x[0],y[0]) and max(x[0],y[0])<=base[0],"increasing menu optimum")
    n=z[1]-count(x)-count(y)+count(base)
    check(0<=n<=z[1],"inconsistent overlap")
    return n


def build(e,case,layers,project,work):
    active=[merged(f[:3]) for f in layers]
    bases=[solve(e,m) for m in active]
    pooled=[solve(e,merged(f)) for f in layers]
    work["prefix"]+=sum(c.joins for c in bases+pooled)
    uses=[usage(c)[0] for c in pooled]
    breadth=[usage(c)[1] for c in bases]
    current=active[-1]
    pool=Quotes(e,current)
    present={m for m,_ in current}|e.tips.keys()
    ordinary={}
    for layer,chart in zip(layers,pooled,strict=True):
        winner=archived_tree(e,chart,current,True)[1]
        for tree in [literal_tree(node) for node in layer]+[winner]:
            for bundle,m in packets(tree,current,present):
                if len(bundle)<=16:
                    ordinary[tuple(sorted(bundle))]=m
    work["generated"]+=len(ordinary)
    rand=Random("T20:"+case)
    # Explore retired, recently enabled and complementary packets.
    ranked=sorted(ordinary)
    rand.shuffle(ranked)
    def score(key):
        return sum(uses[-1][r] for r in key)/len(key)
    best=sorted(ranked,key=lambda b:-score(b))
    young=sorted(ranked,key=lambda b:(-int(any(uses[0][r]==0 and uses[-1][r] for r in b)),
                                       -int(not score(b))))
    singles=sorted(set(best[:4]+young[:4]+ranked[:4]))
    compound=[c for c in best if 2<=len(c)<=16]
    halves=[]
    exposed=[]
    for key in compound[:3]+[x for x in young if len(x)>=2][:3]:
        # Frontier connected components are complete in their source tree.
        # Splitting one component creates two individually unhelpful halves.
        p,q=key[:len(key)//2],key[len(key)//2:]
        halves.extend([p,q])
        exposed.append((p,q))
    chosen=sorted(set(singles+halves))
    while len(chosen)<16 and ranked:
        key=ranked.pop()
        if key not in chosen:
            chosen.append(key)
    chosen=sorted(chosen)
    nodes=[]
    labels=[]
    for i,key in enumerate(chosen):
        block=frozenset(key)
        m=ordinary.get(key,key[-1][0])
        x=pool.apply(block,full=i==0)
        slack=pool.base[0]-max(project.split(r)[0] for r in key)
        volume=[sum(c[r] for r in key)/(chart.count*len(key)) for c,chart in zip(uses,pooled,strict=True)]
        nodes.append([case,i,e.n,len(block),format(m,"x"),encode(block),
                      *(len(block&t)for t in active),*volume,*(r[m]for r in breadth),slack,*x])
        labels.append((block,x))
    pairs=[]
    for i,j in combinations(range(len(nodes)),2):
        a,x=labels[i]
        b,y=labels[j]
        if a&b or len(a|b)>16:
            continue
        z=pool.apply(a|b, full=not pairs)
        shared=common(pool.base,x,y,z)
        pairs.append([case,i,j,len(a|b),*pool.base,z[0],z[1],shared,z[2]])
    check(len(pairs)>0,"no pair")
    work.update(pool.bill)
    work["full_checks"]+=pool.full
    return nodes,pairs


def decisions(case,nodes,pairs,work):
    rng=Random("twenty-"+case)
    scores={}
    for p in pairs:
        _,a,b,k,base,orig,price,n,shared,joins=p
        x,y=nodes[a],nodes[b]
        current=1024*(base-price)+log2(n/orig)
        volume=sum((x[j]+y[j])/2 for j in (9,10,11))/3
        younger=sum(float(r[9]==0<r[11]) for r in (x,y))
        reach=sum(log2(1+r[14])-log2(1+r[12]) for r in (x,y))
        pressure=base-min(x[15],y[15])
        novelty=int(shared>0)+younger
        scores[a,b]=dict(random=rng.random(),direct=current,
                         history=volume,efficiency=current/k,
                         activation=novelty,exterior=reach,
                         projected=-pressure,coherent=current+(shared/n)+volume)
    empty={q:[r for r in scores if nodes[r[0]][11]==0 or nodes[r[1]][11]==0] for q in ["quiet"]}
    for kind,keys in (("all",list(scores)),("quiet",empty["quiet"])):
        if not keys:
            continue
        for tag in scores[keys[0]]:
            def value(pair):
                s=scores[pair]
                return -round(s[tag],11),-round(s["direct"],11),pair
            q=min(keys,key=value)
            yield [case,kind,tag,*q]


def freeze(root,out,held):
    base=out if held else root/PREVIOUS
    folder=out/("held" if held else "train")
    folder.mkdir(exist_ok=True)
    check(not (folder/"lock.sha256").exists(),"fresh acquisition required")
    nodes,pairs,tally,choices=[],[],[],[]
    for panel in SETS:
        e=Alignment(root,panel)
        project=Projection(e)
        source=records(e,base,panel,held)
        for g in range(4 if held else 6):
            name=f"{panel}-{g}"
            work=Counter()
            f=[source(g,t) for t in (-4,-2,0)]
            items,edges=build(e,name,f,project,work)
            choices.extend(decisions(name,items,edges,work))
            nodes.extend(items)
            pairs.extend(edges)
            tally.append([name,len(items),len(edges),*(work[k] for k in
                          ("generated","prefix","joins","roots","changed","full_checks"))])
        project.split.cache_clear()
        print("frozen",panel,len(nodes),len(pairs),flush=True)
    table(folder/"nodes.tsv","case id n slots anchor rules active0 active1 active2 usage0 usage1 usage2 "
          "reach0 reach1 reach2 slack price count joins",nodes)
    table(folder/"pairs.tsv","case a b slots base orig price count shared joins",pairs)
    table(folder/"work.tsv","case nodes pairs generated prefix joins roots changed full_checks",tally)
    table(folder/"choices.tsv","case scope method a b",choices)
    (folder/"method.txt").write_text(digest(Path(__file__))+"\n")
    (folder/"lock.sha256").write_text(assignments(folder,PINS))


def grade(root,out,held):
    base=out if held else root/PREVIOUS
    folder=out/("held"if held else "train")
    check((folder/"lock.sha256").read_text()==assignments(folder,PINS),"forecast drift")
    nodes=defaultdict(dict)
    for r in read(folder/"nodes.tsv"):
        nodes[r["case"]][int(r["id"])]=decode(r["rules"])
    pairs=defaultdict(list)
    for r in read(folder/"pairs.tsv"):
        pairs[r["case"]].append((int(r["a"]),int(r["b"])))
    labels,charges=[],[]
    for panel in SETS:
        e=Alignment(root,panel)
        source=records(e,base,panel,held)
        for g in range(4 if held else 6):
            case=f"{panel}-{g}"
            q=Quotes(e,merged(source(g,4)))
            x={i:q.apply(b,full=i==0) for i,b in nodes[case].items()}
            for i,(a,b) in enumerate(pairs[case]):
                z=q.apply(nodes[case][a]|nodes[case][b],full=not i)
                joint=common(q.base,x[a],x[b],z)
                labels.append([case,a,b,*q.base,*x[a][:2],*x[b][:2],*z[:2],joint])
            charges.append([case,q.bill["probes"],q.bill["joins"],q.bill["roots"],q.bill["changed"],q.full])
    table(folder/"labels.tsv","case a b base orig left left_count right right_count price count shared",labels)
    table(folder/"grading-work.tsv","case probes joins roots changed full_checks",charges)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("phase",choices=("freeze","grade"))
    cli.add_argument("source",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--held",action="store_true")
    a=cli.parse_args()
    (freeze if a.phase=="freeze" else grade)(a.source,a.out,a.held)
