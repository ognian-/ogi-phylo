"""Independent T34 reader. Verify physical names, obligations, charges and blind votes."""
from collections import Counter,defaultdict
from random import Random
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_founder import Experiment,check
from a15_founder_native import read
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode,decode
from t22_audit import physical,native
from t24_predict import distribution,exposed
from t28_founder_report import verify_donation
from t28_live_open import Surface
from t28_live_run import COST
from t29_live_open import save
from t32_plan import T31
from t33_founders import T32
from t33_audit import scope,eq,meter,replay_votes
from t34_cache import Quotes,summarize
from t34_founders import T33
from t34_grants import EXAMPLE,SPECIAL
from t34_rule import SCOPES,name
from u30_payments import digest,masks,room
from t26_acquire import BINARY


FILES = ('t34-jobs.tsv','t34-readings.tsv','t34-verified.tsv')


class Receipts:
    """Verify every distinct production assignment independently of the live engine."""
    def __init__(self,e,folder):
        self.e,self.folder = e,folder
        self.charts,self.inputs = {},{}
        self.sources = set()
        for r in read(folder/'donors.tsv'):
            src = r['source']
            check(src not in self.inputs,'duplicate physical job')
            raw = folder/'donor'/src
            verify_donation(raw/'start.pb',raw/'offer',r['start_pb'],r['witness_pb'],
                            r['profile'],r['tbr'],r['price'],r['after'])
            self.inputs[src] = r,physical(e,r)

    def install(self,r,menu,bill,requested):
        e = self.e
        if menu not in self.charts:
            tree,extra,q,work = native(e,self.folder,'install',len(self.charts),
                                        {'job':(menu,frozenset(),0)})['job']
            p,n,_ = price(e,menu)
            x = e.read(frozenset(m for m,_ in tree if m!=e.full))
            check(not extra and literal_tree(x)==tree and p==q==e.score(x),'wrong winner')
            self.charts[menu] = p,n,x.key.hex(),work
        p,n,key,work = self.charts[menu]
        eq(r,price=p,count=n,winner=key)
        if requested:
            bill['charts'] += work

    def close(self,ks,n,stats):
        check(self.sources==self.inputs.keys() and
              len(self.charts)==len(list((self.folder/'native').glob('*.in'))),'unclaimed physical work')
        labels = ('repair_active purchase_active optional inherited correct_first correct_second '
                  'grant1_prior grant2_prior grant3_prior')
        def total(k):
            return sum(int(r[k]) for r,_ in self.inputs.values())
        return dict(panel=ks[0],group=ks[1],lane=ks[2],visits=n,
                    grants=sum(stats[f'grant{i}'] for i in range(1,4)),donors=len(self.inputs),
                    charts=len(self.charts),tbr=total('tbr'),profile=total('profile'),
                    chart=sum(t[-1] for t in self.charts.values()),
                    **{k:stats[k] for k in labels.split()})


def permissions(r,opening,flags,menu):
    opt,pre = flags['optional'],flags['inherited']
    held,due,buy = masks(opt,r['held']),masks(pre,r['inherited']),masks(opt,r['buy'])
    payment = digest(encode(held),encode(due))
    eq(r,payment=payment,version=digest(r['grammar'],payment,opening['bank']),
       bank=opening['bank'],room=room(held,due),pending=len(held)+len(due))
    check(not held&due and (held|due)<=menu and room(held,due)>=0,'wrong state')
    return held,due,buy


def grant_row(e,raw,receipt,parent,state,tree,rank,fee,seen,stats,flags):
    prev,old,paid,owed,bill = parent
    menu,held,due,buy = state
    stage = raw['stage']
    donor,granted = receipt.inputs[raw['source']]
    receipt.sources.add(raw['source'])
    check(not buy and menu==old|granted and held==paid-granted and due==owed-granted and
          masks(flags,raw['released'])==paid&granted,'permission update')
    p = int(prev['price'])
    literal = literal_tree(tree)
    check(literal<=old and e.score(tree)==p==int(donor['price']),'absent winner')
    eq(raw,rank=rank,source=tree.key.hex(),source_price=p,after=donor['after'],
       donor=donor['key'],fresh=len(granted-old),old_released=len(owed&granted))
    stats[stage+'_prior'] += raw['source'] in seen
    stats['optional'] += len(paid&granted)
    stats['inherited'] += len(owed&granted)
    spent = bill.copy()
    spent.update(sample=fee,tbr=int(donor['tbr']),profile=int(donor['profile']))
    return spent,literal,granted


def replay_vote(frame,observed,metered):
    z = [r['neutral'] for r in observed]
    marks = [r['predicted'] for r in observed]
    optional = [r['optional'] for r in observed]
    leads = z.count(max(z))
    selected = max(range(4),key=lambda j:(z[j],marks[j]))+1
    cost = observed[0]['test']
    unit = observed[0]['optional_fee']
    eq(frame,first=1,release=1+marks.index(max(marks)),neutral=1+z.index(max(z)),lead=leads,
       screen=selected,fullscan=selected,predicted=','.join(map(str,marks)),
       relative=','.join(str(v-z[0]) for v in z),draws=sum(r['draw'] for r in observed),
       test=cost,tie=leads*cost+leads-1 if leads>1 else 0,variable=int(len(set(z))>1),
       optional_test=unit,overlap=','.join(map(str,optional)),**metered)
    for k,d in [('optional',0),('tolerance',1),('wide',2)]:
        ok = [j for j in range(4) if max(z)-z[j]<=d]
        choice = min(ok,key=lambda j:(-optional[j],-z[j],j))
        fees = 8*int(d>0)
        if len(ok)>1:
            fees += unit*len(ok)+(len(ok)-1)*(1+int(d>0))
        eq(frame,**{k:choice+1,k+'_fee':fees,k+'_mask':sum(1<<j for j in ok)})


def verify_seeds(events,plans):
    check(len(events)==len(plans)==416,'incomplete prefixes')
    prefix = []
    for r,s in zip(events,plans,strict=True):
        if r['ordinal']=='1':
            prefix = []
        prefix.append(r)
        a = min(prefix,key=lambda t:(int(t['price']),-int(t['count']),-int(t['room'])))
        extras = [b for b in prefix if int(b['price'])==1+int(a['price'])]
        def select(w):
            if not w:
                return '-'
            return min(w,key=lambda t:(-int(t['room']),-int(t['count'])))['state']
        eq(s,trial=r['trial'],attempts=len(prefix),champion=a['state'],any=select(extras),
           roomier=select([b for b in extras if int(b['room'])>int(a['room'])]))


def verify_regression(root,out,e,seen,menus,flags,opening):
    folder = out/'live'
    old = root/T33/'live'
    trace = {r['state']:r for r in read(old/'states.tsv')
             if r['trial']==EXAMPLE and r['stage']=='purchase'}
    prior = {r['grammar']:decode(r['names']) for r in read(old/'menus.tsv')
             if scope(r)==('fresh',2,0)}
    control = {}
    for key,r in trace.items():
        menu = prior[r['grammar']]
        check(digest(encode(menu))==r['grammar'],'wrong regression menu')
        held,due,_ = permissions(r,opening,flags,menu)
        bill = Counter({k:int(r[k]) for k in COST})
        p,n,pick,work = distribution(e,menu)
        eq(r,price=p,count=n)
        cost = work+e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
        control[key] = (r,menu,held,due,bill),n,pick,cost
    receipt = Receipts(e,folder/name(SPECIAL))
    stats = Counter()
    samples = read(folder/'t34-regression-draws.tsv')
    outcomes = read(folder/'regression.tsv')
    check(len(outcomes)==len(samples)==64,'wrong number of regression draws')
    for index,(r,s) in enumerate(zip(outcomes,samples,strict=True)):
        i,j = 2+index//32,index%32
        trial = f'regression-{j}'
        eq(r,state=f'T34/{trial}/grant3/{i}',parent=f'T33/{EXAMPLE}/purchase/{i}',
           stage='grant3',trial=trial,ordinal=i)
        check(scope(r)==SPECIAL,'wrong historical cohort')
        parent,n,pick,cost = control[r['parent']]
        v = parent[0]
        k = Random(f'T34/regression/{j}/third').randrange(n)
        tree = pick(k)
        eq(s,parent=r['parent'],ordinal=i,version=v['version'],trial=trial,mask=v['buy'],
           price=v['price'],count=n,rank=k,source=tree.key.hex(),draw=cost)
        menu = menus[SPECIAL,r['grammar']]
        state = (menu,*permissions(r,opening,flags,menu))
        stats['grant3'] += 1
        spent,_,_ = grant_row(e,r,receipt,parent,state,tree,k,cost,seen,stats,flags['optional'])
        receipt.install(r,menu,spent,True)
        eq(r,**{k:spent[k] for k in COST},grammar_work=sum(spent[k] for k in COST[2:]))
    return receipt.close(SPECIAL,64,stats)


def reader(root,out,dest):
    e = Experiment(root)
    folder = out/'live'
    seen = {v['source'] for v in read(root/T31/'live/t31-live-actions.tsv')}
    seen.update(v['source'] for v in read(root/T32/'t32-first.tsv'))
    seen.update(v['winner'] for v in read(root/T32/'t32-second.tsv'))
    seen.update(v['source'] for v in read(root/T33/'live/states.tsv') if v['source']!='-')
    starts = {scope(r):r for r in read(folder/'t34-triggers.tsv')}
    banks,menus,flags = {},{},defaultdict(lambda:defaultdict(dict))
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
        flags[scope(r)][r['kind']][rule] = int(r['bit'],16)
    offers = {r['trial']:r for r in read(folder/'t34-first.tsv')}
    votes = {r['a']:r for r in read(folder/'t34-votes.tsv')}
    choices = {r['trial']:r for r in read(folder/'t34-screens.tsv')}
    loc = lambda v:(v['trial'],int(v['ordinal']))
    seconds = {loc(r):r for r in read(folder/'t34-seconds.tsv')}
    thirds = {loc(r):r for r in read(folder/'t34-thirds.tsv')}
    events = read(folder/'states.tsv')
    check(len(starts)==26 and list(starts)==SCOPES and len(offers)==len(choices)==104 and
          len(votes)==52 and len(seconds)==len(thirds)==416 and len(events)==1664,
          'panel changed')
    check(read(folder/'first-states.tsv')==events[:416] and
          read(folder/'second-states.tsv')==events[:1248],'altered grant parents')
    verify_seeds([r for r in events if r['stage']=='grant2'],read(folder/'t34-seeds.tsv'))
    jobs,readings,verified,cache = [],[],[],[]
    for ks,opening in starts.items():
        panel,g,l = ks
        tag = name(ks)
        opt,pre = flags[ks]['optional'],flags[ks]['inherited']
        base,bank = menus[ks,opening['grammar']],banks[ks]
        for table in (opt,pre):
            check(table=={v:1<<i for i,v in enumerate(sorted(table))},'renamed permission')
        check(set(opt)==bank-base and digest(encode(pre))==opening['due'] and set(pre)<=base,
              'wrong permission alphabet')
        surface = Surface(e,base,bank,opt,4)
        def order(x):
            p,n = surface.value(x)
            return p,-n,x.bit_count(),x
        ordered = sorted(surface.useful,key=order)
        pair = [x for x in ordered if order(x)[:3]==order(ordered[0])[:3]][:2]
        check(surface.fix()==pair[0] and len(pair)==int(opening['offers']),'unsupported opening')
        fee = surface.tariff()
        flip = Random('T34/order/'+tag).randrange(2)
        for i in range(4):
            pick = 0 if len(pair)==1 else flip ^ int(i in (1,2))
            r = offers[f'{tag}-{i}']
            p,n = surface.value(pair[pick])
            eq(r,origin=pick,buy=format(pair[pick],'x'),price=p,count=n,quote=fee)
        receipt = Receipts(e,folder/tag)
        quote = Quotes(e,bank,opt)
        states,samples,stats = {},{},Counter()
        first,second,observed = {},defaultdict(list),defaultdict(list)
        for r in events:
            if scope(r)!=ks:
                continue
            trial,i = loc(r)
            offer,stage,key = offers[trial],r['stage'],r['state']
            check(ks==scope(offer) and key==f'T34/{trial}/{stage}/{i}' and key not in states,
                  'mixed visits')
            stats[stage] += 1
            menu = menus[ks,r['grammar']]
            held,due,buy = permissions(r,opening,flags[ks],menu)
            spent = Counter()
            if stage=='trigger':
                check(menu==base and not held and not buy and due==set(pre),'wrong ancestor')
                eq(r,parent=opening['parent'],winner=opening['winner'],ordinal=0)
                p,n,_ = price(e,base)
                eq(r,price=p,count=n)
            else:
                parent = states[r['parent']]
                prev,old,paid,owed,bill = parent
                predecessor = dict(install='trigger',grant1='install',repair='grant1',grant2='repair',
                                   purchase='grant2',grant3='purchase')[stage]
                eq(prev,stage=predecessor,trial=trial,ordinal=i if stage in ('purchase','grant3') else 0)
                check((1<=i<=4) if stage in ('purchase','grant2','grant3') else i==0,'bad branch')
                if stage.startswith('grant'):
                    if old not in samples:
                        samples[old] = distribution(e,old)
                    p,n,pick,draw = samples[old]
                    draw += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
                    which = {'grant1':'first','grant2':'second','grant3':'third'}[stage]
                    rng = Random(f'T34/{trial}/{which}/{i if stage=="grant2" else 0}')
                    j = rng.randrange(n)
                    tree = pick(j)
                    eq(prev,price=p,count=n)
                    spent,literal,grant = grant_row(e,r,receipt,parent,(menu,held,due,buy),
                                                  tree,j,draw,seen,stats,opt)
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
                    spent.update(bill)
                    if stage=='install':
                        eq(r,buy=offer['buy'],price=offer['price'],count=offer['count'])
                        spent['quote'] += fee
                    else:
                        result = int(r['price']),int(r['count'])
                        spent['quote'] += quote.quote(prev,old,paid,owed,buy,result)
                        stats[stage+'_active'] += bool(buy)
                receipt.install(r,menu,spent,stage not in ('repair','purchase') or bool(buy))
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
            eq(states[frame['parent']][0],stage='repair',trial=trial,version=frame['version'])
            replay_vote(frame,rows,meter(e,second[trial]))
        check(len(states)==64 and [stats[k] for k in ('repair','grant1','grant2','purchase','grant3')]==
              [4,4,16,16,16],'wrong histories')
        cache.extend(quote.rows)
        jobs.append(receipt.close(ks,len(states),stats))
        for trial,values in observed.items():
            vote = choices[trial]
            verified.append(dict(panel=panel,group=g,lane=l,trial=trial,
                                 full=sum(r['full'] for r in values),ordered=vote['scan'],
                                 strict=sum(int(r['strict']) for r in values),
                                 exact=sum(r['exact'] for r in values)))
    old = 'repeat',2,0
    jobs.append(verify_regression(root,out,e,seen,menus,flags[old],starts[old]))
    summarize(out,dest,cache)
    for path,rows in zip(FILES,(jobs,readings,verified),strict=True):
        save(dest/path,rows)
    print('T34 reconstructed',len(events)+64,'visits',sum(r['donors'] for r in jobs),'donors',flush=True)


def reissue(root,out):
    from t22_replay import receipts
    from t25_replay import donor
    total = checks = 0
    for ks in [*SCOPES,SPECIAL]:
        folder = out/'live'/name(ks)
        with TemporaryDirectory() as work:
            _,j = receipts(root/BINARY,folder,Path(work))
            checks += j
        for r in read(folder/'donors.tsv'):
            with TemporaryDirectory() as work:
                source = folder/'donor'/r['source']/'start.pb'
                donor(root/BINARY,source,Path(work)/'fresh',r)
            total += 1
        print('T34 replay',name(ks),checks,total,flush=True)
