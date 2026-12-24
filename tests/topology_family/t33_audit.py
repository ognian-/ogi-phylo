"""Reconstruct T33 exposures, ranks, costs and every paid state from named receipts."""
from collections import Counter,defaultdict
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory

from a15_founder import Experiment,check
from a15_founder_native import read
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode,decode
from t22_audit import physical,native
from t24_predict import contexts,distribution,exposed,triples
from t26_acquire import BINARY
from t28_founder_report import verify_donation
from t28_live_open import Surface
from t28_live_run import COST
from t29_live_open import save
from t30_forecast_neutral import contrast
from t32_plan import T31
from t33_founders import T32
from t33_rule import SCOPES,name
from u30_payments import digest,masks,room

FILES = ('t33-jobs.tsv','t33-readings.tsv','t33-verified.tsv')


def scope(row):
    return row['panel'],int(row['group']),int(row['lane'])


def eq(r,**fields):
    for k,v in fields.items():
        check(r[k]==str(v),f'different {k} at {r.get("trial","-")} {r.get("stage","-")}')


def meter(e,items):
    """Count surviving ordered terms from a multiset intersection. No prices."""
    hist = []
    work = Counter()
    for tree,menu in items:
        _,outer = contexts(e,tree,work)
        terms = Counter()
        for p,c,s in triples(tree):
            d,_ = outer(p.mask)
            for x,y in ((c.left,c.right),(c.right,c.left)):
                m = x.mask|s.mask
                lower = m,tuple(sorted((x.mask,s.mask)))
                upper = p.mask,tuple(sorted((m,y.mask)))
                if lower not in menu or upper not in menu:
                    terms[x.profile,y.profile,s.profile,d] += 1
        hist.append(terms)
    u,v,w,x = hist
    outside = sum(h.total() for h in hist)
    high,low = u|v|w|x,u&v&w&x
    live,total = len(high-low),len(high)
    width = len(e.columns)
    cost = ((6*live+work['joins'])*width + (work['scans']+48*(e.n-2))*((e.n+63)//64)
            + outside*(4*((4*width+63)//64)+5)+12*total+4*live)
    return dict(scan=cost,outside=outside,signatures=total,priced=live)


def replay_votes(e,items,rows,vote):
    a,b = rows
    check((a['trial'],b['trial'])==(vote['a'],vote['b']),'mixed vote')
    pair = a['buy']!=b['buy']
    switch = pair and int(a['used'])<int(b['used'])
    veto = switch and int(a['neutral'])>=int(b['neutral'])+2
    probes = 1+sum(int(r['sample'])+int(r['test']) for r in rows) if pair else 0
    fee = contrast(e,items)['fee'] if switch else 0
    eq(vote,paired=int(pair),release=b['trial'] if switch else a['trial'],veto=int(veto),
       decision=b['trial'] if switch and not veto else a['trial'],screen=probes,extra=fee)


def reader(root,out,dest):
    e = Experiment(root)
    folder = out/'live'
    seen_before = {v['source'] for v in read(root/T31/'live/t31-live-actions.tsv')}
    seen_before.update(v['source'] for v in read(root/T32/'t32-first.tsv'))
    seen_before.update(v['winner'] for v in read(root/T32/'t32-second.tsv'))
    starts = {scope(r):r for r in read(folder/'t33-triggers.tsv')}
    banks,menus,flags = {},{},defaultdict(dict)
    for r in read(folder/'banks.tsv'):
        ks = scope(r)
        check(digest(r['productions'])==starts[ks]['bank']==r['bank'],'wrong donor bank')
        banks[ks] = decode(r['productions'])
    for r in read(folder/'menus.tsv'):
        menu = decode(r['names'])
        check(encode(menu)==r['names'] and digest(r['names'])==r['grammar'],'lost literal name')
        menus[scope(r),r['grammar']] = menu
    for r in read(folder/'rights.tsv'):
        rule, = decode(r['production'])
        flags[scope(r),r['kind']][rule] = int(r['bit'],16)
    offers = {r['trial']:r for r in read(folder/'t33-first.tsv')}
    votes = {r['a']:r for r in read(folder/'t33-votes.tsv')}
    choices = {r['trial']:r for r in read(folder/'t33-screens.tsv')}
    loc = lambda v:(v['trial'],int(v['ordinal']))
    seconds = {loc(r):r for r in read(folder/'t33-seconds.tsv')}
    thirds = {loc(r):r for r in read(folder/'t33-thirds.tsv')}
    events = read(folder/'states.tsv')
    check(len(starts)==23 and list(starts)==SCOPES and len(offers)==len(choices)==92 and
          len(votes)==46 and len(seconds)==len(thirds)==368 and len(events)==1472,
          'panel changed')
    check(read(folder/'first-states.tsv')==events[:368] and
          read(folder/'second-states.tsv')==events[:1104],'altered grant parents')
    jobs,readings,verified = [],[],[]
    for ks,opening in starts.items():
        panel,g,l = ks
        tag = name(ks)
        here = folder/tag
        opt,pre = flags[ks,'optional'],flags[ks,'inherited']
        base,bank = menus[ks,opening['grammar']],banks[ks]
        for table in (opt,pre):
            check(table=={v:1<<i for i,v in enumerate(sorted(table))},'renamed permission')
        check(set(opt)==bank-base and digest(encode(pre))==opening['due'] and set(pre)<=base,
              'wrong permission alphabet')
        # Opening prices with no rank or physical information.
        surface = Surface(e,base,bank,opt,4)
        def order(x):
            p,n = surface.value(x)
            return p,-n,x.bit_count(),x
        ordered = sorted(surface.useful,key=order)
        pair = [x for x in ordered if order(x)[:3]==order(ordered[0])[:3]][:2]
        check(surface.fix()==pair[0] and len(pair)==int(opening['offers']),'unsupported opening')
        fee = surface.tariff()
        flip = Random('T33/order/'+tag).randrange(2)
        for i in range(4):
            pick = 0 if len(pair)==1 else flip ^ int(i in (1,2))
            r = offers[f'{tag}-{i}']
            p,n = surface.value(pair[pick])
            eq(r,origin=pick,buy=format(pair[pick],'x'),price=p,count=n,quote=fee)
        receipts = read(here/'donors.tsv')
        donors = {r['source']:r for r in receipts}
        check(len(donors)==len(receipts),'duplicated native source')
        grants = {}
        for src,r in donors.items():
            raw = here/'donor'/src
            verify_donation(raw/'start.pb',raw/'offer',r['start_pb'],r['witness_pb'],
                            r['profile'],r['tbr'],r['price'],r['after'])
            grants[src] = physical(e,r)
        states,used,stats = {},set(),Counter()
        samples,charts,quotes,tariffs = {},{},{},{}
        first,second,observed = {},defaultdict(list),defaultdict(list)
        for r in events:
            if scope(r)!=ks:
                continue
            trial,i = loc(r)
            offer,stage,key = offers[trial],r['stage'],r['state']
            check(ks==scope(offer) and key==f'T33/{trial}/{stage}/{i}' and key not in states,
                  'mixed visits')
            stats[stage] += 1
            menu = menus[ks,r['grammar']]
            held,due,buy = masks(opt,r['held']),masks(pre,r['inherited']),masks(opt,r['buy'])
            payment = digest(encode(held),encode(due))
            eq(r,payment=payment,version=digest(r['grammar'],payment,opening['bank']),
               bank=opening['bank'],room=room(held,due),pending=len(held)+len(due))
            check(not held&due and (held|due)<=menu and room(held,due)>=0,'wrong state')
            spent = Counter()
            if stage=='trigger':
                check(menu==base and not held and not buy and due==set(pre),'wrong ancestor')
                eq(r,parent=opening['parent'],winner=opening['winner'],ordinal=0)
                p,n,_ = price(e,base)
                eq(r,price=p,count=n)
            else:
                prev,old,paid,owed,bill = states[r['parent']]
                predecessor = dict(install='trigger',grant1='install',repair='grant1',grant2='repair',
                                   purchase='grant2',grant3='purchase')[stage]
                eq(prev,stage=predecessor,trial=trial,ordinal=i if stage in ('purchase','grant3') else 0)
                check((1<=i<=4) if stage in ('purchase','grant2','grant3') else i==0,'bad branch')
                spent.update(bill)
                if stage.startswith('grant'):
                    donor = donors[r['source']]
                    grant = grants[r['source']]
                    used.add(r['source'])
                    check(not buy and menu==old|grant and held==paid-grant and due==owed-grant and
                          masks(opt,r['released'])==paid&grant,'permission update')
                    if old not in samples:
                        samples[old] = distribution(e,old)
                    p,n,pick,draw = samples[old]
                    draw += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
                    which = {'grant1':'first','grant2':'second','grant3':'third'}[stage]
                    rng = Random(f'T33/{trial}/{which}/{i if stage=="grant2" else 0}')
                    j = rng.randrange(n)
                    tree = pick(j)
                    literal = literal_tree(tree)
                    eq(prev,price=p,count=n)
                    check(literal<=old and e.score(tree)==p==int(donor['price']),'absent winner')
                    eq(r,rank=j,source=tree.key.hex(),source_price=p,after=donor['after'],
                       donor=donor['key'],fresh=len(grant-old),old_released=len(owed&grant))
                    stats[stage+'_prior'] += r['source'] in seen_before
                    stats['optional'] += len(paid&grant)
                    stats['inherited'] += len(owed&grant)
                    spent.update(sample=draw,tbr=int(donor['tbr']),profile=int(donor['profile']))
                    if stage=='grant1':
                        _,strict,neutral,_,full = exposed(e,tree,p,old,set())
                        eq(offer,rank=j,source=r['source'],sample=draw,used=len(literal&paid),
                           test=3*((e.n+63)//64)*len(paid),strict=strict,neutral=neutral,full=full)
                        first[trial] = tree,old
                        stats['correct_first'] += literal&paid==grant&paid
                    elif stage=='grant2':
                        eq(seconds[trial,i],rank=j,source=r['source'],count=n,draw=draw,parent=prev['state'])
                        _,strict,neutral,_,full = exposed(e,tree,p,old,set())
                        predicted = literal&(paid|owed)
                        actual = grant&(paid|owed)
                        stats['correct_second'] += predicted==actual
                        second[trial].append((tree,old))
                        observation = dict(panel=panel,group=g,lane=l,trial=trial,ordinal=i,
                                           source=r['source'],draw=draw,predicted=len(predicted),
                                           optional=len(literal&paid),inherited=len(literal&owed),
                                           optional_fee=3*((e.n+63)//64)*len(paid),
                                           actual=len(actual),exact=int(predicted==actual),
                                           neutral=neutral,strict=strict,full=full,
                                           test=3*((e.n+63)//64)*(len(paid)+len(owed)),
                                           score=r['price'],count=r['count'],room=r['room'])
                        readings.append(observation)
                        observed[trial].append(observation)
                    else:
                        eq(thirds[trial,i],parent=prev['state'],version=prev['version'],source=r['source'],
                           price=p,count=n,rank=j,draw=draw,mask=prev['buy'],
                           room=states[prev['parent']][0]['room'])
                else:
                    check(held==paid|buy and due==owed and not buy&old and menu==old|buy,
                          'illegal change of rights')
                    if stage=='install':
                        eq(r,buy=offer['buy'],price=offer['price'],count=offer['count'])
                        spent['quote'] += fee
                    else:
                        slots = room(paid,owed)
                        domain = old,slots
                        if domain not in quotes:
                            direct = Surface(e,old,bank,opt,5)
                            k = direct.fix(cap=slots)
                            quotes[domain] = direct.decode(k),direct.value(k)
                        target,value = quotes[domain]
                        check(target==buy and value==(int(r['price']),int(r['count'])),
                              'unsupported additive quote')
                        if (old,paid) not in tariffs:
                            explicit = Surface(e,old-paid,bank,opt,5)
                            k = explicit.fix(explicit.mask(paid))
                            check(explicit.decode(k)==held,'different paid optimum')
                            tariffs[old,paid] = explicit.tariff()
                        spent['quote'] += tariffs[old,paid]
                        stats[stage+'_active'] += bool(buy)
                if menu not in charts:
                    tree,extra,q,work = native(e,here,'install',len(charts),{'job':(menu,frozenset(),0)})['job']
                    p,n,_ = price(e,menu)
                    x = e.read(frozenset(m for m,_ in tree if m!=e.full))
                    check(not extra and literal_tree(x)==tree and p==q==e.score(x),'wrong winner')
                    charts[menu] = p,n,x.key.hex(),work
                p,n,witness,work = charts[menu]
                eq(r,price=p,count=n,winner=witness)
                if stage not in ('repair','purchase') or buy:
                    spent['charts'] += work
            eq(r,**{k:spent[k] for k in COST},grammar_work=sum(spent[k] for k in COST[2:]))
            states[key] = r,menu,held,due,spent
        for i in range(4):
            trial = f'{tag}-{i}'
            if i%2==0:
                sibling = f'{tag}-{i+1}'
                replay_votes(e,[first[trial],first[sibling]],[offers[trial],offers[sibling]],votes[trial])
            frame = choices[trial]
            rows = observed[trial]
            check([r['ordinal'] for r in rows]==[1,2,3,4],'incomplete second draws')
            z = [r['neutral'] for r in rows]
            marks = [r['predicted'] for r in rows]
            leads = z.count(max(z))
            selected = max(range(4),key=lambda j:(z[j],marks[j]))+1
            cost = rows[0]['test']
            parent = states[frame['parent']][0]
            eq(parent,stage='repair',trial=trial,version=frame['version'])
            eq(frame,first=1,release=1+marks.index(max(marks)),neutral=1+z.index(max(z)),lead=leads,
               screen=selected,fullscan=selected,predicted=','.join(map(str,marks)),
               relative=','.join(str(v-z[0]) for v in z),draws=sum(r['draw'] for r in rows),
               test=cost,tie=leads*cost+leads-1 if leads>1 else 0,**meter(e,second[trial]))
        check(used==set(donors) and len(charts)==len(list((here/'native').glob('*.in'))),
              'unclaimed physical work')
        check(len(states)==64 and [stats[k] for k in ('repair','grant1','grant2','purchase','grant3')]==
              [4,4,16,16,16],'wrong histories')
        labels = ('repair_active purchase_active optional inherited correct_first correct_second '
                  'grant1_prior grant2_prior grant3_prior')
        jobs.append(dict(panel=panel,group=g,lane=l,visits=len(states),grants=36,donors=len(donors),
                         charts=len(charts),tbr=sum(int(v['tbr']) for v in receipts),
                         profile=sum(int(v['profile']) for v in receipts),chart=sum(t[-1] for t in charts.values()),
                         **{k:stats[k] for k in labels.split()}))
        for trial,values in observed.items():
            vote = choices[trial]
            verified.append(dict(panel=panel,group=g,lane=l,trial=trial,
                                 full=sum(r['full'] for r in values),ordered=vote['scan'],
                                 least_strict=min(int(r['strict']) for r in values),
                                 strict=sum(int(r['strict']) for r in values),
                                 exact=sum(r['exact'] for r in values)))
    for path,rows in zip(FILES,(jobs,readings,verified),strict=True):
        save(dest/path,rows)
    print('T33 reconstructed',len(events),'visits',sum(r['donors'] for r in jobs),'donors',flush=True)


def reissue(root,out):
    from t22_replay import receipts
    from t25_replay import donor
    total = checks = 0
    for ks in SCOPES:
        folder = out/'live'/name(ks)
        with TemporaryDirectory() as work:
            _,j = receipts(root/BINARY,folder,Path(work))
            checks += j
        for r in read(folder/'donors.tsv'):
            with TemporaryDirectory() as work:
                source = folder/'donor'/r['source']/'start.pb'
                donor(root/BINARY,source,Path(work)/'fresh',r)
            total += 1
        print('T33 replay',name(ks),checks,total,flush=True)
