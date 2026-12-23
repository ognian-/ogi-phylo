"""Prefix-only packet and replacement screens. No live future is read here."""
from collections import Counter,defaultdict
from hashlib import sha256
from math import log2
from pathlib import Path
import json
import sys

from a15_founder import check,table
from a15_founder_native import digest,read
from b25_packet import candidates
from t18_policy import CAP
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_paths import paths
from t25_response_acquire import Physical,writepins

HERE=Path(__file__).parent
PREVIOUS='larch3-A25-B25.utnRMJaI/temporal'
WIDTH=8
LIMIT=6


def save(path,data):
    path.write_text(json.dumps(data,sort_keys=True,separators=(',',':'),allow_nan=False)+'\n')


def order(r):
    return sha256(encode(r).encode()).digest()


def bits(n):
    return log2(1+n)


def conditional(e,menu,rights,bill,trace=False):
    """Minimum conditional price and exact multiplicity, then winning edges only."""
    bill['charts']+=1
    bill['scans']+=len(menu)
    dp={m:{v.profile:[0,1,[]]} for m,v in e.tips.items()}
    cost=0
    for m,(a,b) in sorted(menu):
        if a not in dp or b not in dp: continue
        dest=dp.setdefault(m,{})
        cost+=len(dp[a])*len(dp[b])
        check(cost<=CAP,'inside work cap')
        for x,(u,n,_) in dp[a].items():
            for y,(v,k,_) in dp[b].items():
                z,h=e.fitch.join(x,y)
                q=u+v+h
                if z not in dest or q<dest[z][0]: dest[z]=[q,0,[]]
                if q==dest[z][0]:
                    dest[z][1]+=n*k
                    if trace: dest[z][2].append((a,x,b,y))
    bill['joins']+=cost
    if e.full not in dp: return None,0,{},[]
    roots=[(v+e.fitch.join(z,e.fitch.leaves[0])[1],z,c)
           for z,(v,c,_) in dp[e.full].items()]
    bill['joins']+=len(roots)
    best=min(v for v,z,n in roots)
    total=sum(n for v,z,n in roots if v==best)
    if not trace:return best,total,{},[]
    tags={r:1<<j for j,r in enumerate(sorted(rights))}
    live={(e.full,z) for v,z,n in roots if v==best}
    arcs=[]
    for m in sorted(dp,reverse=True):
        for z,(_,_,edges) in dp[m].items():
            if (m,z) not in live: continue
            for a,x,b,y in edges:
                live.update(((a,x),(b,y)))
                arcs.append((m,z,a,x,b,y))
    histogram=defaultdict(Counter)
    for m,t in e.tips.items():histogram[m,t.profile][0]=1
    for m,z,a,x,b,y in reversed(arcs):
        flag=tags.get((m,(a,b)),0)
        for i,k in histogram[a,x].items():
            for j,n in histogram[b,y].items():
                histogram[m,z][i|j|flag]+=k*n
                bill['mask_products']+=1
    hist=Counter()
    for v,z,n in roots:
        if v==best:hist.update(histogram[e.full,z])
    check(hist.total()==total,'incomplete histogram')
    return best,total,hist,arcs


def avoid(e,menu,pair,value,bill):
    """The pair remains banned even after a later physical grant."""
    bill['avoid']+=1
    alive=set(e.tips)
    sub=menu-pair
    bill['scans']+=len(sub)
    for m,(a,b) in sorted(sub):
        if a in alive and b in alive: alive.add(m)
    if e.full not in alive: return None,0
    q,n,_,_=conditional(e,sub,(),bill)
    check(q>=value,'nonmonotone deletion')
    return q-value,n


def blocking(e,arcs,rights,bill):
    """Intersection of all traces surviving one ban. New mandatory rules
    complete the inclusion-minimal pairs involving that ban."""
    rules=sorted({(m,(a,b)) for m,z,a,x,b,y in arcs})
    index={r:1<<j for j,r in enumerate(rules)}
    data=[(m,z,a,x,b,y,index[m,(a,b)]) for m,z,a,x,b,y in reversed(arcs)]
    work=(len(rules)+63)//64
    def must(ban):
        inside={(m,t.profile):0 for m,t in e.tips.items()}
        for m,z,a,x,b,y,u in data:
            if u==ban or (a,x) not in inside or (b,y) not in inside: continue
            val=inside[a,x]|inside[b,y]|u
            inside[m,z]=inside.get((m,z),val)&val
        result=(1<<len(rules))-1
        found=False
        for (m,z),v in inside.items():
            if m==e.full:
                found=True
                result&=v
        check(found,'individually essential')
        bill['block_words']+=len(data)*work
        return result
    common=must(0)
    optional={x for x in rules if not index[x]&common}
    # All optional packet anchors and two background anchors. The latter
    # keep a diagnostic when the packet has no active permissions.
    anchors=sorted(rights&optional)+sorted(optional-rights,key=lambda r:order([r]))[:2]
    result=set()
    for x in anchors:
        partners=must(index[x])&~common
        while partners:
            b=partners&-partners
            y=rules[b.bit_length()-1]
            check(y in optional and x!=y,'invalid partner')
            result.add(frozenset((x,y)))
            partners-=b
    return sorted(result,key=order)


def summary(e,base,rights,baseline,bill):
    score,count,hist,arcs=conditional(e,base|rights,rights,bill,True)
    check(score is not None and score<=baseline[0],'invalid offer')
    # Historical packet may be supplied by a donor. Count only those
    # winners using a permission not yet physically supplied.
    missing=sum(1<<j for j,r in enumerate(sorted(rights)) if r not in base)
    extra=sum(n for k,n in hist.items() if k&missing)
    check(count-extra==(baseline[1] if score==baseline[0] else 0),'background count')
    prob={k:n/count for k,n in hist.items()}
    expo=sum(k.bit_count()*v for k,v in prob.items())
    numeric=[baseline[0]-score,bits(count),bits(extra),extra/count,
             expo,len(hist),1-sum(v*v for v in prob.values()),
             prob.get((1<<len(rights))-1,0)]
    return dict(score=score,count=count,extra=extra,hist=dict(hist),expo=expo),numeric,arcs


def history_signals(query,sources,bill):
    """Contact of each queried production and its parent with the observed path."""
    marks={m for m,_ in query}
    exact=[]
    parents=[]
    for rules,spans in sources:
        exact.append(len(query&rules))
        parents.append(len(marks&spans))
        bill['scans']+=len(query)+len(marks)
    def profile(x):
        return [x[-1],sum(x),sum(k>0 for k in x),
                sum(abs(b-a) for a,b in zip(x,x[1:])),
                x[-1]-x[-2],sum(k*2**(-i) for i,k in enumerate(reversed(x)))]
    return profile(exact)+profile(parents)


def packet_features(e,base,rights,prior,sources,baseline,oldbase,bill,bank,bankprice):
    begin=units(e,bill)
    rec,direct,arcs=summary(e,base,rights,baseline,bill)
    bill['price_packet']+=units(e,bill)-begin
    before,old,_=summary(e,prior,rights,oldbase,bill)
    temporal=old+[a-b for a,b in zip(direct,old,strict=True)]
    temporal+=history_signals(rights,sources,bill)
    mark=units(e,bill)
    options=blocking(e,arcs,rights,bill)
    groups=defaultdict(list)
    for pair in options:
        g,n=avoid(e,base|rights,pair,rec['score'],bill)
        check(g!=0,'nonblocking pair')
        groups[g is None].append((pair,g,n))
    bill['price_pair']+=units(e,bill)-mark
    direct.extend([len(groups[False]),len(groups[True]),
                   min((g for _,g,_ in groups[False]),default=0),
                   max((g for _,g,_ in groups[False]),default=0)])
    pairs=[]
    for impossible in (False,True):
        trials=sorted(groups[impossible],key=lambda t:(not bool(t[0]&rights),order(t[0])))
        for pair,g,n in trials[:LIMIT]:
            prev,volume=avoid(e,prior|rights,pair,before['score'],bill)
            (x,_),(y,_)=sorted(pair)
            # Oracle-free direct contrast. Extend by the historical bank
            # only, keeping both productions unavailable globally.
            mark=units(e,bill)
            estimate,bn=avoid(e,bank|rights,pair,bankprice,bill)
            bill['price_bank']+=units(e,bill)-mark
            local=[int(x==y),int(not x&y),int((x&y) in (x,y)),x.bit_count(),
                   y.bit_count(),(x&y).bit_count(),len(rights&pair),bits(n),g or 0]
            lag=[float(prev is None),prev or 0,bits(volume)]
            lag+=history_signals(pair,sources,bill)
            pairs.append(dict(pair=encode(pair),gap=g,volume=n,estimate=estimate,
                              d=direct+local,t=temporal+lag+[int(estimate is None),
                                  estimate or 0,bits(bn)]))
    rec.update(rights=encode(rights),d=direct,t=temporal,pairs=pairs)
    return rec


def frame(e,g,history,base,donor,packets):
    check(len(history)>=2 and len(set(packets))==len(packets)<=WIDTH and packets,'menu size')
    check(all(0<len(p)<=4 and not base&p for p in packets),'permission overlap')
    sets=[literal_tree(t) for t in history]+[literal_tree(donor)]
    sources=[(x,{m for m,_ in x}) for x in sets]
    # Remove first-wave splits absent from the historical bank. This is
    # an observable prefix ablation, not an assertion about old seats.
    prior=base-(sets[-1]-frozenset.union(*sets[:-1]))
    bill=Counter()
    bill['scans']+=sum(map(len,sets))
    mark=units(e,bill)
    a=conditional(e,base,(),bill)
    bill['price_packet']+=units(e,bill)-mark
    b=conditional(e,prior,(),bill)
    if b[0] is None: prior,b=base,a
    bank=base|frozenset.union(*sets[:-1])|frozenset.union(*packets)
    mark=units(e,bill)
    bankprice=conditional(e,bank,(),bill)[0]
    bill['price_bank']+=units(e,bill)-mark
    items=[packet_features(e,base,r,prior,sources,a,b,bill,bank,bankprice) for r in packets]
    bill['units']=units(e,bill)
    bill['price_temporal']=bill['units']-sum(bill['price_'+k] for k in ('bank','packet','pair'))
    return dict(g=g,base=encode(base),score=a[0],count=a[1],items=items,bill=dict(bill))


def units(e,bill):
    return (bill['joins']*len(e.active)+bill['scans']*((e.n+63)//64)+
            bill['block_words']+bill['mask_products'])


def outcomes(e,group,donations):
    check(len(donations)==2,'missing donor')
    base=uncode(group['base'])
    result=[]
    for donor in donations:
        base=base|donor
        bill=Counter()
        background=conditional(e,base,(),bill)
        labels=[]
        for item in group['items']:
            rights=uncode(item['rights'])
            rec,_,_=summary(e,base,rights,background,bill)
            rec['pairs']=[avoid(e,base|rights,uncode(p['pair']),rec['score'],bill)
                          for p in item['pairs']]
            labels.append(rec)
        bill['units']=units(e,bill)
        result.append(dict(donor=encode(donor),score=background[0],count=background[1],
                           items=labels,bill=dict(bill)))
    return result


def historical(root,out):
    temporal=root/PREVIOUS
    e=Physical(root,'d10')
    train=[]
    for g in range(10):
        views,methods=paths(e,temporal,g)
        path=methods['combined']
        history=views['stage'][2]
        base=path[1].menu
        selected=uncode(path[1].event['planned'])
        check(selected,'no historical offer')
        offers=list(candidates(e,history,base,selected))[:WIDTH]
        group=frame(e,g,history,base,fetch(e,temporal,g,path[1]),offers)
        donors=[literal_tree(fetch(e,temporal,g,path[j])) for j in (2,3)]
        train.append([group,outcomes(e,group,donors)])
        print('historical',g,len(offers),flush=True)
    save(out/'train.json',train)


def fetch(e,folder,g,frame):
    from a15_founder import parse
    rec,=[r for r in read(folder/f'live-{g}'/'witnesses.tsv') if r['key']==frame.row['donor']]
    u=e.read(parse(rec['clades']))
    check(u.key.hex()==rec['key'],'witness drift')
    return u


def live(root,folder):
    from t26_live import load,packets,seal
    check((folder/'opening.sha256').read_text()==seal(folder),'live seal drift')
    e=Physical(root,'d10')
    groups=[]
    for g in range(10):
        history,menu,t,donor,held,selected=load(e,folder,g)
        options=list(packets(e,folder,g))[:WIDTH]
        check(options[0]==selected and selected<=menu,'selection drift')
        groups.append(frame(e,g,history,menu-selected,donor,options))
    return groups


if __name__=='__main__':
    historical(*(Path(s).resolve() for s in sys.argv[1:]))
