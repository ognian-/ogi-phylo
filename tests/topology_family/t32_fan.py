"""Exploratory exact neutral differences across four concurrent grant proposals.

Retain multiplicities. Drop only the part common to every proposal. With
the test 'old price equals swapped price' the unused quartet pairing
determines both alternatives as an unordered pair, even for equal profiles.
"""
from collections import Counter, defaultdict
from itertools import product

from a15_founder import check
from t24_predict import contexts, triples
from t28_live_open import words


def canonical(x,y,s,d):
    # Sort inside the unused edges and then between them. The canonical
    # tuple names the two opposite pairs (a,b) and (c,h).
    a,b = (x,d) if x<=d else (d,x)
    c,h = (y,s) if y<=s else (s,y)
    return (a,b,c,h) if (a,b)<=(c,h) else (c,h,a,b)


def tiny():
    """For all one-column profiles compare both prices with literal states."""
    def value(x,y,s,d):
        # Conditional Fitch profiles can include any nonempty subset of
        # A,C,G,T. Optimize the two internal vertex states directly.
        left = [int(not x&a)+int(not y&a) for a in (1,2,4,8)]
        right = [int(not s&a)+int(not d&a) for a in (1,2,4,8)]
        return min(min(x+y for x,y in zip(left,right,strict=True)),min(left)+min(right)+1)
    seen = {}
    for x,y,s,d in product(range(1,16),repeat=4):
        old = value(x,y,s,d)
        new = value(x,s,y,d)
        signature = canonical(x,y,s,d)
        check(seen.setdefault(signature,tuple(sorted((old,new))))==tuple(sorted((old,new))),
              'changed pair of prices')
    check(len(seen)==7260,'incomplete canonical quartet table')


def fan(e,items):
    """The input is just the repaired menu and four sampled winning trees."""
    check(len(items)==4 and all(items[0][1]==i[1] for i in items),'unrelated siblings')
    meter,ids = Counter(),{}
    direct = defaultdict(lambda:[0]*4)
    compact = defaultdict(lambda:[0]*4)
    for i,(tree,menu) in enumerate(items):
        _,up = contexts(e,tree,meter)
        for p,c,s in triples(tree):
            d,_ = up(p.mask)
            for x,y in ((c.left,c.right),(c.right,c.left)):
                m = x.mask|s.mask
                lower = m,tuple(sorted((x.mask,s.mask)))
                upper = p.mask,tuple(sorted((m,y.mask)))
                meter['moves'] += 1
                if lower in menu and upper in menu:
                    continue
                meter['outside'] += 1
                label = tuple(ids.setdefault(z,len(ids)) for z in (x.profile,y.profile,s.profile,d))
                direct[label][i] += 1
                compact[canonical(*label)][i] += 1
    check(meter['moves']==8*(e.n-2),'missed rotation')
    profiles = list(ids)
    def score(a,b,c,d):
        u,p = e.fitch.join(a,b)
        v,q = e.fitch.join(c,d)
        return p+q+e.fitch.join(u,v)[1]
    result = dict(moves=meter['moves'],outside=meter['outside'],profiles=len(profiles),
                  joins=meter['joins'])
    relative = None
    width = len(e.columns)
    overhead = (meter['joins']*width+(meter['scans']+6*meter['moves'])*words(e)
                +4*meter['outside']*((4*width+63)//64))
    for label,group in [('ordered',direct),('canonical',compact)]:
        active = 0
        counts = [0]*4
        for quartet,weights in group.items():
            shared = min(weights)
            if all(w==shared for w in weights):
                continue
            active += 1
            a,b,c,d = [profiles[i] for i in quartet]
            if label=='canonical':
                # Unused ab|cd, so compare ac|bd and ad|bc.
                old,new = score(a,c,b,d),score(a,d,b,c)
            else:
                old,new = score(a,b,c,d),score(a,c,b,d)
            if old==new:
                for i,w in enumerate(weights):
                    counts[i] += w-shared
        delta = [v-counts[0] for v in counts]
        if relative is None:
            relative = delta
        check(relative==delta,'wrong rotation symmetry')
        # Four exact interning operations and a multiplicity update per
        # incidence. Four comparisons suffice to canonicalize IDs. For
        # each signature charge four minima, four subtractions, four
        # zero checks and up to four accumulator updates per active term.
        extra = 4*meter['outside'] if label=='canonical' else 0
        tariff = overhead+5*meter['outside']+extra+12*len(group)+(6*width+4)*active
        result.update({label+'_terms':len(group),label+'_priced':active,label+'_bill':tariff})
    return relative,result


def evaluate(e,rows,items):
    relative,work = fan(e,items)
    check(relative==[r['neutral']-rows[0]['neutral'] for r in rows], 'full census mismatch')
    best = [i for i,v in enumerate(relative) if v==max(relative)]
    pick = max(best,key=lambda i:rows[i]['predicted'])
    # These are just scan bills. The paid comparison also charges the
    # four draws, three comparisons, any release tie-break and TBR.
    return dict(trial=rows[0]['trial'],offer=rows[0]['offer'],parent=rows[0]['parent'],
                relative=','.join(map(str,relative)),ties=len(best),selected=pick+1,
                full_bill=sum(r['census'] for r in rows),**work)


def reprice(e,root,out,tmp,cases,menus):
    """Value the NEXT additive offer, without applying it or altering a trial."""
    from fractions import Fraction
    from a15_founder_native import read
    from t18_policy import price
    from t20_menu import decode,encode
    from t28_live_open import Surface
    from t29_live_open import save
    from t32_plan import T31
    from t32_score import CAPS,merit
    from u30_payments import digest,lane,masks,room

    states = {r['state']:r for r in read(out/'t32-states.tsv')}
    triggers = {lane(r):r for r in read(root/T31/'exchange/triggers.tsv')}
    bank = {k:decode(r['bank_names']) for k,r in triggers.items()}
    flags = defaultdict(dict)
    for r in read(out/'t32-rights.tsv'):
        x, = decode(r['production'])
        flags[lane(r),r['kind']][x] = int(r['bit'],16)
    paths = {(r['trial'],r['offer'],r['method']):r for r in read(out/'tails.tsv') if r['cap']=='full'}
    grants = {(r['parent'],int(r['ordinal'])):r for r in states.values() if r['stage']=='grant2'}
    cache = {}

    def quote(v):
        k,g = lane(v),v['grammar']
        menu = menus[g]
        opt,pre = flags[k,'optional'],flags[k,'inherited']
        paid,due = masks(opt,v['held']),masks(pre,v['inherited'])
        payment = digest(encode(paid),encode(due))
        seats = room(paid,due)
        check(paid|due<=menu and not paid&due and payment==v['payment'] and
              digest(g,payment,v['bank'])==v['version'] and digest(encode(menu))==g and
              digest(encode(bank[k]))==v['bank'] and seats==int(v['room'])>=0,'wrong quote state')
        key = k,g,seats
        if key not in cache:
            s = Surface(e,menu,bank[k],opt,5)
            buy = s.fix(cap=seats)
            added = s.decode(buy)
            target = s.value(buy)
            check(s.value(0)==(int(v['price']),int(v['count'])) and
                  price(e,menu|added)[:2]==target and not added&menu and
                  len(added)==buy.bit_count()<=seats,'invalid additive quote')
            cache[key] = buy,target,s.tariff()
        return cache[key]

    def compare(x,y):
        return (x>y)-(x<y)

    logs = []
    summary = defaultdict(Counter)
    for c in cases:
        key = c['trial'],c['offer']
        a = paths[*key,'neutral_release']
        b = paths[*key,'four']
        selected = states[a['winner']]
        paid = [grants[c['parent'],i+1] for i in range(int(b['attempts']))]
        first = max(paid,key=merit)
        reserve = max(paid,key=lambda r:(merit(r),int(r['room'])))
        check(first['state']==b['winner'] and grants[c['parent'],c['selected']]==selected and
              a['weight']==b['weight'],'different physical endpoint')
        weight = Fraction(a['weight'])
        selected_quote = quote(selected)
        for label,v,path in [('screen',selected,a),('earliest',first,b),('room',reserve,b)]:
            check(v['parent']==c['parent'] and v['grammar']==selected['grammar'] and
                  merit(v)==merit(selected),'different literal result')
            purchase,(p,n),fee = quote(v)
            # The reserve comparator pays one extra scalar comparison
            # for every additional funded attempt, even if it lost on price.
            adjustment = {'screen':c['ordered_bill']-c['full_bill'],
                          'earliest':0,'room':len(paid)-1}[label]
            billed = int(path['grammar'])+adjustment+fee
            check(all(0<=v<=u for v,u in zip((int(path['tbr']),int(path['profile']),billed),
                                               CAPS['full'],strict=True)),'unfunded quote')
            prior = selected_quote[1]
            contrast = compare((-prior[0],prior[1]),(-p,n))
            log = dict(trial=key[0],offer=key[1],method=label,parent=c['parent'],weight=weight,
                       state=v['state'],version=v['version'],grammar=v['grammar'],payment=v['payment'],
                       room=v['room'],held=v['held'],inherited=v['inherited'],price=v['price'],
                       count=v['count'],offer_mask=format(purchase,'x'),offer_price=p,offer_count=n,
                       quote=fee,tbr=path['tbr'],profile=path['profile'],grammar_work=billed,
                       screen_comparison=contrast)
            logs.append(log)
            stats = summary[label]
            stats.update(anchors=1,mass=weight,paid=fee,purchases=int(bool(purchase)),
                         payment_changed=selected['payment']!=v['payment'],
                         room_changed=selected['room']!=v['room'],
                         offer_changed=selected_quote[0]!=purchase,price_changed=prior[0]!=p,
                         count_changed=prior[1]!=n,screen_win=contrast>0,screen_loss=contrast<0,
                         weighted_quote=fee*weight,weighted_grammar=billed*weight,
                         weighted_count=n*weight,weighted_room=int(v['room'])*weight,
                         weighted_win=weight*(contrast>0),weighted_loss=weight*(contrast<0))
    check(len(logs)==456 and all(s['mass']==1 for s in summary.values()),'incomplete quote panel')
    save(tmp/'t32-fan-quotes.tsv',logs)
    save(tmp/'t32-fan-quote-summary.tsv',[dict(method=k,**s) for k,s in summary.items()])
    print('T32 post-grant quotes',len(logs),len(cache),'distinct domains',flush=True)


def calculate(root,out,tmp):
    from fractions import Fraction
    from a15_founder import Experiment
    from a15_founder_native import read
    from t20_menu import decode
    from t24_predict import distribution
    from t29_live_open import save
    from t32_score import CAPS

    tiny()
    e = Experiment(root)
    menus = {r['grammar']:decode(r['names']) for r in read(out/'menus.tsv')}
    parents = {r['state']:r for r in read(out/'t32-states.tsv') if r['stage']=='repair'}
    labels = defaultdict(list)
    for r in read(out/'t32-tail-draws.tsv'):
        if r['trial'].endswith('sentinel'):
            continue
        labels[r['parent']].append({k:int(v) if k in ('predicted','neutral','census') else v
                                    for k,v in r.items()})
    draws = {(r['parent'],r['ordinal']):r for r in read(out/'t32-second.tsv')}
    methods = ('ordered','canonical')
    fees = {k:Counter() for k in ('full',*methods)}
    installs = {}
    treated = [r for r in read(out/'tails.tsv') if r['method']=='neutral_release']
    lookup = {(r['trial'],r['offer'],r['cap']):r for r in treated}
    cases = []
    for state,rows in labels.items():
        check([int(x['ordinal']) for x in rows]==[1,2,3,4], 'missing candidate')
        frame = parents[state]
        key = frame['grammar']
        if key not in installs:
            installs[key] = distribution(e,menus[key])
        p,n,sample,_ = installs[key]
        check((p,n)==(int(frame['price']),int(frame['count'])),'wrong rank support')
        items = []
        for r in rows:
            locked = draws[state,r['ordinal']]
            t = sample(int(locked['rank']))
            check(t.key.hex()==r['source']==locked['winner'] and e.score(t)==p,
                  'different incoming tree')
            items.append((t,menus[key]))
        report = evaluate(e,rows,items)
        for tag in fees:
            fee = report[tag+'_bill']
            fees[tag]['bill'] += fee
            for cap in ('half','full'):
                base = lookup[report['trial'],report['offer'],cap]
                check(report['selected']==int(base['first']) and base['attempts']=='1',
                      'different elected outcome')
                billed = int(base['grammar'])+fee-report['full_bill']
                check(int(base['extra'])+fee>=report['full_bill'] and
                      all(0<=c<=b for c,b in zip((int(base['tbr']),int(base['profile']),billed),
                                                 CAPS[cap],strict=True)), 'unfunded fan')
                if cap=='half':
                    weight = Fraction(base['weight'])
                    fees[tag]['mass'] += weight
                    fees[tag]['weighted_bill'] += weight*fee
                    fees[tag]['grammar'] += billed
                    fees[tag]['weighted_grammar'] += weight*billed
                    fees[tag]['cheaper'] += fee<report['full_bill']
                    fees[tag]['equal'] += fee==report['full_bill']
        cases.append(report)
    check(len(cases)==152 and all(stats['mass']==1 for stats in fees.values()), 'wrong panel')
    save(tmp/'t32-fan.tsv',cases)
    save(tmp/'t32-fan-summary.tsv',[dict(method=k,population=len(cases),**stats)
                                    for k,stats in fees.items()])
    print('T32 signed counts',len(cases),'panels',sum(x['outside'] for x in cases),
          'rotations',*[v['bill'] for v in fees.values()],flush=True)
    reprice(e,root,out,tmp,cases,menus)


def run(root,out,mode):
    from pathlib import Path
    from shutil import copyfile
    from tempfile import TemporaryDirectory
    from t28_founders import manifest,seal
    from t32_plan import HERE,PUBLIC,T31
    names = ('t32-fan.tsv','t32-fan-summary.tsv','t32-fan-quotes.tsv','t32-fan-quote-summary.tsv')
    pin = 't32-fan.sha256'
    target = out/'fan'
    with TemporaryDirectory() as work:
        tmp = Path(work)
        calculate(root,out,tmp)
        files = ['t32-second.tsv','menus.tsv','t32-states.tsv','t32-tail-draws.tsv','tails.tsv',
                 't32-rights.tsv']
        scripts = ['t32_fan.py','t32_fan.sh','t24_predict.py','t32_score.py','t18_policy.py',
                   't28_live_open.py','t32_plan.py','u30_payments.py']
        (tmp/'sources.sha256').write_text(manifest(HERE,scripts))
        (tmp/'inputs.sha256').write_text(manifest(out,files))
        (tmp/'founders.sha256').write_text(manifest(root,[T31+'/exchange/triggers.tsv']))
        required = (*names,'sources.sha256','inputs.sha256','founders.sha256')
        value = manifest(tmp,required)
        if mode=='run':
            target.mkdir()
            for f in required:
                copyfile(tmp/f,target/f)
            seal(target/pin,value)
        check(manifest(target,required)==value==(target/pin).read_text(),'changed fan receipts')
        if mode=='publish':
            for n in (*names,pin):
                copyfile(target/n,PUBLIC/n)
        if mode!='run':
            check(manifest(PUBLIC,names)==manifest(target,names)
                  and (PUBLIC/pin).read_text()==value,'published fan drift')


if __name__=='__main__':
    from argparse import ArgumentParser
    from pathlib import Path
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode',choices=('run','check','publish'))
    parser.add_argument('out',type=Path)
    parser.add_argument('root',type=Path)
    args = parser.parse_args()
    run(args.root.resolve(),args.out.resolve(),args.mode)
