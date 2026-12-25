"""Independent local audit of changes to the T34 panel and its retry conditions."""
from collections import Counter,defaultdict
from random import Random
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_founder import Experiment,check
from a15_founder_native import read
from t18_policy import price
from t20_menu import encode,decode
from t24_predict import distribution,exposed
from t28_live_open import Surface
from t28_live_run import COST
from t29_live_open import save
from t32_plan import T31
from t33_founders import T32
from t33_audit import scope,eq,meter,replay_votes
from t34_audit import Receipts,grant_row,permissions,replay_vote
from t34_cache import Quotes
from t34_founders import T33
from t35_founders import T34
from t35_rule import SCOPES,name
from u30_payments import digest
from t26_acquire import BINARY

FILES = ('t35-jobs.tsv','t35-readings.tsv','t35-verified.tsv','t35-quotes.tsv')


def check_retry(frame,rows):
    z = [v['neutral'] for v in rows]
    release = [v['optional'] for v in rows]
    sets = [[i for i in range(4) if max(z)-z[i]<=gap] for gap in (1,2)]
    a,b = [max(group,key=lambda i:(release[i],z[i])) for group in sets]
    delta = release[b]-release[a]
    check(a==b or (delta>0 and max(z)-z[b]==2),'invalid wider option')
    n,k = map(len,sets)
    price = rows[0]['optional_fee']
    shared = 4+4+4+1+2*(n+k-2)+k*price*int(k>1)
    eq(frame,extra_release=delta,retry_fee=shared,changed=int(a!=b))


def check_plans(events,plans):
    check(len(events)==len(plans)==320,'incomplete prefixes')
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


def reader(root,out,dest):
    e = Experiment(root)
    folder = out/'live'
    seen = {v['source'] for v in read(root/T31/'live/t31-live-actions.tsv')}
    seen.update(v['source'] for v in read(root/T32/'t32-first.tsv'))
    seen.update(v['winner'] for v in read(root/T32/'t32-second.tsv'))
    seen.update(v['source'] for v in read(root/T33/'live/states.tsv') if v['source']!='-')
    seen.update(v['source'] for n in ('states','regression') for v in read(root/T34/f'live/{n}.tsv')
                if v['source']!='-')
    starts = {scope(r):r for r in read(folder/'t35-triggers.tsv')}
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
    offers = {r['trial']:r for r in read(folder/'t35-first.tsv')}
    votes = {r['a']:r for r in read(folder/'t35-votes.tsv')}
    choices = {r['trial']:r for r in read(folder/'t35-screens.tsv')}
    loc = lambda v:(v['trial'],int(v['ordinal']))
    seconds = {loc(r):r for r in read(folder/'t35-seconds.tsv')}
    thirds = {loc(r):r for r in read(folder/'t35-thirds.tsv')}
    events = read(folder/'states.tsv')
    check(len(starts)==20 and list(starts)==SCOPES and len(offers)==len(choices)==80 and
          len(votes)==40 and len(seconds)==len(thirds)==320 and len(events)==1280,
          'panel changed')
    check(read(folder/'first-states.tsv')==events[:320] and
          read(folder/'second-states.tsv')==events[:960],'altered grant parents')
    check_plans([r for r in events if r['stage']=='grant2'],read(folder/'t35-seeds.tsv'))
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
        flip = Random('T35/order/'+tag).randrange(2)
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
            check(ks==scope(offer) and key==f'T35/{trial}/{stage}/{i}' and key not in states,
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
                    rng = Random(f'T35/{trial}/{which}/{i if stage=="grant2" else 0}')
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
            check_retry(frame,rows)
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
    check(len(cache)==400,'missing purchases')
    for path,rows in zip(FILES,(jobs,readings,verified,cache),strict=True):
        save(dest/path,rows)
    print('T35 reconstructed',len(events),'visits',sum(r['donors'] for r in jobs),'donors',flush=True)


def reissue(root,out,jobs):
    from t22_replay import receipts
    from t25_replay import donor
    total = checks = 0
    for folder in [*(out/'live'/name(ks) for ks in SCOPES),jobs]:
        with TemporaryDirectory() as work:
            _,j = receipts(root/BINARY,folder,Path(work))
            checks += j
        for r in read(folder/'donors.tsv'):
            with TemporaryDirectory() as work:
                source = folder/'donor'/r['source']/'start.pb'
                donor(root/BINARY,source,Path(work)/'fresh',r)
            total += 1
        print('T35 replay',folder.name,checks,total,flush=True)
