"""Fixed depth reads, payment member questions and retained check bits."""
from collections import Counter,defaultdict
from fractions import Fraction
from pathlib import Path
import json
import sys
from a15_founder import Experiment,check,parse
from a15_founder_native import read
from t18_founder_addresses import Shape,apply
from t28_founders import HERE,depth
from t29_live_open import save
from t36_compare import T35
from t36_stream import cohort_history

REWARDS = ((6,11),(9,17),(10,17),(12,96))


def rewards(data,src,dest,earlier):
    base = src/'founders/temporal'
    seen,ids = set(),set()
    for _,files in cohort_history(earlier):
        for f in files:
            if f.endswith('/native.tsv'):
                for r in read(data/f):
                    seen.add(r['key'])
                    ids.add(r['seed'])
    native = {(r['seed'],int(r['step'])):r for f in sorted(base.glob('prefix-*/native.tsv'))
              for r in read(f)}
    seeds = sorted({s for s,_ in native})
    keys = {r['key'] for r in native.values()}
    check(not seen & keys and not ids.intersection(seeds) and len(seeds)==40 and
          len(keys)==len(native)==120,'leaked cohort')
    e = Experiment(data)
    detail = []
    actions = {r['seed']:r for f in sorted(base.glob('prefix-*/actions.tsv')) for r in read(f)}
    addresses = {}
    for f in sorted(base.glob('prefix-*/pledges.tsv')):
        for r in read(f):
            v = tuple(r[k] for k in ('source','action','scanned','m','d','x','moved','destination'))
            check(addresses.setdefault(r['seed'],v)==v,'multiple pledges')
    for s in seeds:
        r,q = native[s,0],native[s,1]
        a = actions[s]
        source,idx,n,m,d,x,first,second = addresses[s]
        check(source==r['key'] and idx==a['id'] and n==a['scanned']=='1','wrong address')
        tag = tuple(int(k,16) for k in (m,d,x))
        shape = Shape(e,parse(r['clades']))
        tree = shape.render(e)
        p = e.score(tree)
        before = e.work['join']
        child = apply(e,tree,tag)
        value = e.score(child)
        joins = e.work['join']-before
        u,v = (depth(shape,z) for z in tag[:2])
        check(int(r['score'])==p and child.key.hex()==a['key'] and int(a['score'])==value==int(q['score'])
              and p-value==int(a['gain'])==2 and joins==int(a['joins']) and
              u==int(first)==1 and v==int(second) and joins==v+2,'unverified native move')
        detail.append(dict(seed=s,group=r['group'],id=idx,key=a['key'],same=int(q['key']==a['key']),
                           gain=p-value,moved=u,destination=v,joins=joins,cost=1+joins))
    save(dest/'t36-founders.tsv',detail)
    ledger = []
    for panel in ('all','fresh','reserve'):
        rows = [r for r in detail if panel=='all' or (int(r['group'])<8)==(panel=='fresh')]
        N = len(rows)
        mean = Fraction(sum(r['cost'] for r in rows),N)
        maximum = sum(max(0,mean-r['cost']) for r in rows)
        for reward,limit in REWARDS:
            returns = [reward*r['gain']-r['cost'] for r in rows]
            accepted = [x for x,r in zip(returns,rows,strict=True) if r['destination']<=limit]
            paid = sum(accepted)
            oracle = sum(max(0,x) for x in returns)
            buy = sum(returns)
            check(oracle-max(buy,0)<=maximum,'too much information')
            ledger.append(dict(panel=panel,n=N,same=sum(r['same'] for r in rows),
                reward=reward,threshold=limit,accept=len(accepted),skip=0,buy=buy,
                zero=buy if reward>=10 else 0,one=paid-N,two=paid-N-len(accepted),
                prepaid=paid,oracle=oracle,gain=oracle-max(0,buy),cross=mean/2,peak=maximum))
    save(dest/'t36-rewards.tsv',ledger)


def payments(src,controls,panels,cohort):
    live = src/'live'
    index = {(r['group'],r['lane'],r['kind'],int(r['bit'],16)):r['production']
             for r in read(live/'rights.tsv')}
    ledger,states,values = {},{},{}
    fees = defaultdict(Counter)
    pairs = []
    for r in read(live/'states.tsv'):
        tag = r['state']
        states[r['trial'],r['stage'],r['ordinal']] = r
        rights = set()
        for kind,name in (('optional','held'),('inherited','inherited')):
            mask = int(r[name],16)
            while mask:
                bit = mask&-mask
                rights.add((kind,index[r['group'],r['lane'],kind,bit]))
                mask -= bit
        check(len(rights)==int(r['pending']) and tag not in ledger,'bad literal permissions')
        ledger[tag] = rights
    for r in states.values():
        tag = r['state']
        start = r['stage']=='trigger'
        for target,(qs,masks) in panels.items():
            fee = fees[r['panel'],target]
            literal = sum(1<<j for j,q in enumerate(qs) if q in ledger[tag])
            def parity(bits):
                return sum(((bits&m).bit_count()%2)<<j for j,m in enumerate(masks))
            if start:
                fee['inits'] += 1
                fee['initial_reads'] += len(qs)
                raw,bits = literal,parity(literal)
            else:
                parent = r['parent']
                raw,bits = values[parent,target]
                fee['edges'] += 1
                for q in sorted(ledger[tag]^ledger[parent]):
                    fee['lookups'] += 1
                    if q in qs:
                        toggle = 1<<qs.index(q)
                        raw ^= toggle
                        bits ^= parity(toggle)
                        fee['raw_flips'] += 1
                        fee['bit_flips'] += parity(toggle).bit_count()
            check((literal,parity(literal))==(raw,bits),'update disagrees with literal payment')
            values[tag,target] = raw,bits
    for r in read(controls):
        t = r['trial']
        a,b = (states[t,'purchase',r[k]] for k in ('left','right'))
        x,y = (states[t,'grant3',r[k]] for k in ('left','right'))
        check(a['bank']==b['bank'] and a['room']==b['room']==r['before'] and
              a['grammar']==b['grammar'] and a['payment']!=b['payment'] and
              x['source']==y['source'] and x['grammar']==y['grammar'] and
              x['room']==r['lower'] and y['room']==r['higher'],'incomparable payment')
        for k in panels:
            if k=='room' and r['lower']==r['higher'] or k=='count' and r['left_count']==r['right_count']:
                continue
            (c,g),(d,h) = (values[z['state'],k] for z in (a,b))
            pairs.append(dict(cohort=cohort,panel=a['panel'],trial=t,target=k,left=r['left'],right=r['right'],
                              mask=c^d,parity=g^h,price_changed=int(r['left_price']!=r['right_price'])))
            fees[a['panel'],k].update(dict(pairs=1,raw=int(c!=d),coded=int(g!=h)))
    return pairs,[dict(cohort=cohort,panel=p,target=k,columns=len(panels[k][0]),bits=2,
                 **{j:v[j] for j in ('inits','initial_reads','edges','lookups','raw_flips','bit_flips',
                                     'pairs','raw','coded')}) for (p,k),v in fees.items()]


def run(root,src,dest,earlier=()):
    rewards(root,src,dest,earlier)
    panels = {k:(list(map(tuple,v['questions'])),v['masks'])
              for k,v in json.loads((HERE/'t36_panels.json').read_text()).items()}
    public = HERE.parents[1]/'publication/A35-B35'
    old,a = payments(root/T35,public/'u35-refill.tsv',panels,'T35')
    check(Counter(r['target'] for r in old)==dict(count=32,room=33,all=57) and
          all(r['mask'] and r['parity'] for r in old),'invalid historical code')
    fresh,b = payments(src,dest/'u36-refill.tsv',panels,'current')
    save(dest/'t36-panels.tsv',a+b)
    save(dest/'t36-contrasts.tsv',old+fresh)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:4]),sys.argv[4:])
