"""Reconstruct T32 named grants, payments and charges from individual receipts."""
from collections import Counter, defaultdict
from random import Random

from a15_founder import Experiment, check
from a15_founder_native import digest as file_hash, read
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode, decode
from t22_audit import physical, native
from t24_predict import distribution, exposed
from t28_live_open import Surface
from t28_live_run import COST
from t32_plan import LANES, T31
from u30_payments import digest, masks, room


def scope(r):
    return int(r['group']), int(r['lane'])


def mass(root,out):
    strata = read(out/'t32-strata.tsv')
    old = read(root/T31/'live/power/t31-forecast-pressure.tsv')
    totals = Counter()
    for r in strata:
        totals[scope(r),r['first']] += int(r['mass'])
    for r in old:
        if r['cohort']!='t31' or r['stream']!='independent' or scope(r) not in LANES:
            continue
        rows = [x for x in strata if scope(x)==scope(r) and x['first']==r['first']]
        def total(predicate):
            return sum(int(x['mass']) for x in rows if predicate(x['cell']))
        check((totals[scope(r),r['first']],total(lambda x:x!='stay'),total(lambda x:x.endswith('v'))) ==
              tuple(int(r[k]) for k in ('total','switch','veto')), 'T31 conditional mass drift')


def payments(root,out):
    mass(root,out)
    e = Experiment(root)
    old = root/T31/'exchange'
    triggers = {scope(r):r for r in read(old/'triggers.tsv')}
    old_states = {r['state']:r for r in read(old/'states.tsv')}
    old_rights = {(scope(r),r['kind'],r['bit']):r['names'] for r in read(old/'rights.tsv')}
    rights = defaultdict(dict)
    for r in read(out/'t32-rights.tsv'):
        check(r['production']==old_rights[scope(r),r['kind'],r['bit']], 'renamed right')
        x, = decode(r['production'])
        rights[scope(r),r['kind']][x] = int(r['bit'],16)
    votes = {r['trial']:r for r in read(out/'t32-decisions.tsv')}
    offers = {(r['trial'],r['offer']):r for r in read(out/'t32-offers.tsv')}
    draws = {(r['trial'],r['offer'],r['ordinal']):r for r in read(out/'t32-second.tsv')}
    menus = {}
    for r in read(out/'menus.tsv'):
        check(digest(r['names'])==r['grammar'], 'wrong menu hash')
        menu = decode(r['names'])
        check(encode(menu)==r['names'], 'lossy menu')
        menus[scope(r),r['grammar']] = menu
    records = read(out/'t32-states.tsv')
    prefix = read(out/'t32-first.tsv')
    check(records[:len(prefix)]==prefix and len(records)==len(prefix)+len(draws)==1264,
          'changed second-grant parents')
    audit,screens = [],[]
    for g,b in LANES:
        layer = g,b
        folder = out/f'lane-{g}-{b}'
        t = triggers[layer]
        bank = decode(t['bank_names'])
        opt,due = rights[layer,'optional'],rights[layer,'inherited']
        base = menus[layer,t['grammar']]
        check(set(opt)==bank-base and digest(encode(due))==t['payments'], 'missing permission')
        receipts = {r['source']:r for r in read(folder/'donors.tsv')}
        grants = {}
        for src,d in receipts.items():
            name = folder/'donor'/src
            check(file_hash(name/'start.pb')==d['start_pb'] and
                  file_hash(name/'offer/witness.pb')==d['witness_pb'], 'changed protobuf')
            grants[src] = physical(e,d)
        seen = {}
        charts,repairs,tariffs,samplers = {},{},{},{}
        used = set()
        stats = Counter()
        for r in records:
            if scope(r)!=layer:
                continue
            trial,arm,stage = r['trial'],r['offer'],r['stage']
            vote,offer = votes[trial],offers[trial,arm]
            key = r['state']
            check(key not in seen and scope(vote)==layer and r['trigger']==t['trigger'] and
                  r['bank']==t['bank'], 'foreign branch')
            menu = menus[layer,r['grammar']]
            held,prior = masks(opt,r['held']),masks(due,r['inherited'])
            payment = digest(encode(held),encode(prior))
            check(not held&prior and held|prior<=menu and
                  len(held)+len(prior)==int(r['pending']) and room(held,prior)==int(r['room'])>=0
                  and payment==r['payment'] and digest(r['grammar'],payment,t['bank'])==r['version'],
                  'incorrect obligations')
            buy = masks(opt,r['buy'])
            tally = Counter()
            if stage=='base':
                check(r['parent']==r['trigger'] and menu==base and not held and prior==set(due)
                      and r['version']==t['version'], 'unrelated trigger')
                q,n,_ = price(e,base)
                witness = old_states[f'T31/{g}/{b}/0/refill/a/base']['winning_tree_key']
            else:
                prev,old_menu,paid,owed,costs = seen[r['parent']]
                arc = {'install':'base','grant1':'install','repair':'grant1','grant2':'repair'}
                check((trial,arm,arc[stage])==(prev['trial'],prev['offer'],prev['stage']),
                      'combined sibling states')
                tally.update(costs)
                if stage.startswith('grant'):
                    donor = receipts[r['source']]
                    grant = grants[r['source']]
                    used.add(r['source'])
                    chosen = masks(opt,r['released'])
                    check(not buy and menu==old_menu|grant and held==paid-grant and prior==owed-grant
                          and chosen==paid&grant and len(owed&grant)==int(r['prior_released'])
                          and len(grant-old_menu)==int(r['fresh']), 'wrong permission update')
                    if old_menu not in samplers:
                        samplers[old_menu] = distribution(e,old_menu)
                    p,m,build,fee = samplers[old_menu]
                    fee += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
                    if stage=='grant1':
                        j = int(offer['rank'])
                        check(int(offer['draw'])==fee and offer['source']==r['source'], 'wrong first')
                        stats['correct_release'] += offer['used']==r['released']
                    else:
                        plan = draws[trial,arm,r['ordinal']]
                        j = Random(f"T32/second/{trial}/{arm}/{r['ordinal']}").randrange(m)
                        check((plan['parent'],plan['version'],plan['winner'],int(plan['rank']),
                               int(plan['sample']),int(plan['count']))==
                              (prev['state'],prev['version'],r['source'],j,fee,m), 'changed second')
                    x = build(j)
                    check(literal_tree(x)<=old_menu and x.key.hex()==r['source'] and
                          e.score(x)==p==int(prev['price'])==int(donor['price']) and
                          m==int(prev['count']) and int(r['rank'])==j and
                          (donor['price'],donor['after'],donor['key'])==
                          (r['source_price'],r['donor_price'],r['donor']), 'wrong physical link')
                    if stage=='grant2':
                        # Post-acquisition diagnostic. The pregrant sample and
                        # parent suffice to compute these readings and fees.
                        _,strict,neutral,_,bill = exposed(e,x,p,old_menu,set())
                        marks = literal_tree(x)&(paid|owed)
                        screens.append(dict(trial=trial,offer=arm,ordinal=r['ordinal'],
                                            parent=prev['state'],source=x.key.hex(),
                                            predicted=len(marks),neutral=neutral,strict=strict,
                                            draw=fee,test=3*((e.n+63)//64)*(len(paid)+len(owed)),
                                            census=bill,actual=len(chosen)+len(owed&grant)))
                    tally.update(sample=fee,tbr=int(donor['tbr']),profile=int(donor['profile']))
                    stats['grants'] += 1
                    stats['freed'] += len(chosen)
                    stats['inherited'] += len(owed&grant)
                    stats['added'] += len(grant-old_menu)
                else:
                    check(not buy&old_menu and held==paid|buy and menu==old_menu|buy and
                          prior==owed, 'unpaid addition')
                    if stage=='install':
                        check(r['buy']==offer['mask'] and len(buy)<=4, 'changed installation')
                        tally['quote'] += int(vote['quotes'])
                    else:
                        # Reprice independently on the literal active menu using only
                        # remaining room. The billed solver explicitly carries held names.
                        cap = room(paid,owed)
                        if (old_menu,cap) not in repairs:
                            s = Surface(e,old_menu,bank,opt,5)
                            z = s.fix(cap=cap)
                            repairs[old_menu,cap] = s.decode(z),s.value(z)
                        expected,value = repairs[old_menu,cap]
                        check(expected==buy and value==(int(r['price']),int(r['count'])),
                              'incorrect additive offer')
                        if (old_menu,paid) not in tariffs:
                            s = Surface(e,old_menu-paid,bank,opt,5)
                            target = s.fix(s.mask(paid))
                            check(s.decode(target)==held, 'different explicit optimum')
                            tariffs[old_menu,paid] = s.tariff()
                        tally['quote'] += tariffs[old_menu,paid]
                        stats['repairs'] += 1
                if menu not in charts:
                    tree,extra,q,work = native(e,folder,'install',len(charts),
                                               {'job':(menu,frozenset(),0)})['job']
                    p,n,_ = price(e,menu)
                    x = e.read(frozenset(m for m,_ in tree if m!=e.full))
                    check(not extra and tree==literal_tree(x) and e.score(x)==p==q, 'wrong chart')
                    charts[menu] = q,n,work,x.key.hex()
                q,n,work,witness = charts[menu]
                if stage!='repair' or buy:
                    tally['charts'] += work
            check((q,n,witness)==(int(r['price']),int(r['count']),r['key']), 'wrong winners')
            check(all(tally[k]==int(r[k]) for k in COST) and
                  sum(tally[k] for k in COST[2:])==int(r['grammar_work']), 'bad standalone cost')
            if vote['cell']=='sentinel' and stage!='grant2':
                former = old_states[f'T31/{g}/{b}/3/refill/{arm}/{stage}']
                check(all(former[k]==r[k] for k in ('grammar','payment','version','price','count',
                                                     'source','donor')), 'different historical prefix')
                stats['sentinel_states'] += 1
            seen[key] = r,menu,held,prior,tally
        check(set(receipts)==used and len(charts)==len(list((folder/'native').glob('*.in'))),
              'unclaimed job')
        audit.append(dict(group=g,lane=b,visits=len(seen),charts=len(charts),donors=len(used),
                          repairs=stats['repairs'],grants=stats['grants'],
                          first_exact=stats['correct_release'],freed=stats['freed'],
                          inherited=stats['inherited'],added=stats['added'],
                          sentinel_states=stats['sentinel_states']))
    return audit,screens
