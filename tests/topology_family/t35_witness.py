"""Retrospective control. No historical witness is a free local action."""
from collections import defaultdict

from a15_founder import Experiment,check
from a15_founder_native import read
from t20_menu import decode
from t28_live_open import words
from t29_live_open import save
from t33_bills import COST,add,bill,fits,paths
from t33_effects import compare
from t34_sets import Queries
from t35_rule import LIMITS,ordinary
from t35_signal import inventory
from u30_payments import masks,room

FILES = ('t35-witness.tsv','t35-witness-summary.tsv')


def retrospective(root,out,dest):
    """Quote historical output plus the current menu. Do not mix with registered decisions."""
    e,stock,solve = Experiment(root),inventory(root),Queries(root)
    width = 3*words(e)
    local = out/'live'
    menus = {r['grammar']:decode(r['names']) for r in read(local/'menus.tsv')}
    before = {r['state']:r for r in read(local/'states.tsv') if r['stage'] in ('repair','purchase')}
    votes = {r['trial']:r for r in read(local/'t35-screens.tsv')}
    flags = defaultdict(lambda:defaultdict(dict))
    for r in read(local/'rights.tsv'):
        name, = decode(r['production'])
        flags[r['group'],r['lane']][r['kind']][name] = int(r['bit'],16)
    predictions = []
    for when in ('early','late'):
        for r in read(local/f't35-{when}.tsv'):
            parent = before[r['parent']]
            rights = flags[parent['group'],parent['lane']]
            held = masks(rights['optional'],parent['held'])
            due = masks(rights['inherited'],parent['inherited'])
            old = menus[parent['grammar']]
            historical = stock[r['entry']].grant
            menu = old|historical
            p,n,joins = solve(menu)
            left = room(held-historical,due-historical)
            # Charge a full return read, lookup of each pending name, the
            # grammar scan, exterior-inclusive column joins and room arithmetic.
            fee = int(r['gate'])+width*(len(historical)+len(held)+len(due)+len(menu))
            fee += joins*len(e.columns)+4
            predictions.append(dict(timing=when,trial=r['trial'],parent=r['parent'],
                ordinal=int(r['ordinal']),entry=r['entry'],p=p,n=n,room=left,fee=fee))
    # No T35 extended outcomes are consulted to compute the preceding quotes.
    post = paths(out/'extension')
    histories = paths(local)
    observed = {(r['method'],r['trial']):r for r in read(dest/'budgets.tsv')
                if r['cap']=='unlimited'}
    rows,summary = [],[]
    cases = defaultdict(list)
    for i in range(0,len(predictions),4):
        items = predictions[i:i+4]
        chosen = min(items,key=lambda q:(q['p'],-q['n'],-q['room']))
        trial,when = chosen['trial'],chosen['timing']
        for q in items:
            r = post[trial][when,q['ordinal']]
            check((q['p'],q['n'],q['room'])==tuple(int(r[k]) for k in ('price','count','room')),
                  'archived output has changed')
        cost = sum(q['fee'] for q in items)+3+9
        prior = 0
        if when=='late':
            v = votes[trial]
            grant = histories[trial]['grant2',int(v['tolerance'])]
            credit = int(grant['sample'])-int(histories[trial]['repair',0]['sample'])
            prior = ordinary(v,'tolerance')[1]-credit
        endpoint = post[trial]['return' if when=='early' else 'late',chosen['ordinal']]
        spent = add(bill(endpoint),(0,0,cost+prior))
        whole,full = (observed[when+'-'+k,trial] for k in ('whole','full'))
        check(endpoint['state']==whole['winner'],'disagrees with buying all offers')
        record = dict(timing=when,trial=trial,entry=chosen['entry'],parent=chosen['parent'],
                      winner=endpoint['state'],changed=int(full['winner']!=endpoint['state']),
                      quote=cost,price=endpoint['price'],count=endpoint['count'],room=endpoint['room'],
                      **dict(zip(COST,spent,strict=True)))
        for k,ceiling in LIMITS.items():
            limit = ceiling or (None if k=='unlimited' else bill(observed[k,trial]))
            if limit:
                record['fits_'+k] = int(fits(spent,limit))
        rows.append(record)
        cases[when].append((record,full))
    for when,pairs in cases.items():
        fields = ['changed','quote',*COST,*(k for k in rows[0] if k.startswith('fits_'))]
        summary.append(dict(timing=when,**compare(pairs),**{k:sum(r[k] for r,_ in pairs) for k in fields}))
    check(len(rows)==160,'incomplete witness comparison')
    for f,data in zip(FILES,(rows,summary),strict=True):
        save(dest/f,data)
    print('T35 retrospective',len(predictions),'historical-output projections',flush=True)
