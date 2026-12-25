"""Audit support changes when the very same archive file is paid first or last."""
from collections import defaultdict

from a15_founder import Experiment,check
from a15_founder_native import read
from t19_replan import literal_tree
from t20_menu import decode
from t24_predict import distribution
from t29_live_open import save
from t33_bills import add,bill,paths
from t33_effects import compare,vote
from t35_rule import ordinary

FILES = ('t35-time.tsv','t35-time-summary.tsv')


def timing(root,out,dest):
    local,ext = paths(out/'live'),paths(out/'extension')
    menus = {r['grammar']:decode(r['names']) for sub in ('live','extension')
             for r in read(out/sub/'menus.tsv')}
    e = Experiment(root)
    tables = {}
    def draw(a,b):
        menu = menus[a['grammar']]
        if menu not in tables:
            tables[menu] = distribution(e,menu)
        p,n,pick,_ = tables[menu]
        t = pick(int(b['rank']))
        check(t.key.hex()==b['source'] and (p,n)==(int(a['price']),int(a['count'])),
              'changed order draw')
        return literal_tree(t),p
    def allowed(t,x):
        rules,p = t
        return int(rules<=menus[x['grammar']] and p==int(x['price']))

    by_file = defaultdict(list)
    for r in read(out/'live/t35-early.tsv'):
        by_file[r['trial']].append(r)
    late = {(r['trial'],r['ordinal']):r for r in read(out/'live/t35-late.tsv')}
    rows,summary = [],[]
    cases = defaultdict(list)
    for v in read(out/'live/t35-screens.tsv'):
        trial = v['trial']
        x,y = local[trial],ext[trial]
        repair = x['repair',0]
        j = int(v['tolerance'])
        first,paid = x['grant2',j],x['purchase',j]
        ordinary_tree = draw(repair,first)
        _,fee = ordinary(v,'tolerance')
        fee -= int(first['sample'])-int(repair['sample'])
        for r in by_file[trial]:
            i = int(r['ordinal'])
            s = late[trial,r['ordinal']]
            archive,refill,end = y['early',i],y['refill',i],y['return',i]
            other = y['late',i]
            check(archive['source']==other['source']==s['source'] and r['entry']==s['entry'],
                  'misaligned files')
            next_tree = draw(refill,end)
            ea = add(bill(end),(0,0,int(r['gate'])+3))
            la = add(bill(other),(0,0,int(s['gate'])+3+fee))
            after = allowed(ordinary_tree,archive)
            now = allowed(ordinary_tree,refill)
            back = allowed(next_tree,repair)
            row = dict(trial=trial,entry=r['entry'],ordinal=i,early=end['state'],late=other['state'],
                start=repair['price'],archive=archive['price'],buy_x=refill['buy'],buy_y=paid['buy'],
                local=first['price'],early_price=end['price'],early_count=end['count'],
                early_room=end['room'],late_price=other['price'],late_count=other['count'],
                late_room=other['room'],early_tbr=ea[0],early_profile=ea[1],early_work=ea[2],
                late_tbr=la[0],late_profile=la[1],late_work=la[2],result=vote(end,other),
                after_grant=after,after_refill=now,reverse=back,
                same_local=int(first['source']==end['source']),
                same_menu=int(end['grammar']==other['grammar']),
                same_payments=int(end['payment']==other['payment']),
                same_full=int(r['full']=='1' and s['full']=='1'))
            rows.append(row)
            for k,include in [('all',True),(r['entry'],True),('still_legal',now),
                              ('lost',not now),('same_full',row['same_full'])]:
                if include:
                    cases[k].append((row,end,other))
    for k,data in cases.items():
        fields = ('after_grant','after_refill','reverse','same_local','same_menu','same_payments',
                  'early_tbr','late_tbr','early_profile','late_profile','early_work','late_work')
        summary.append(dict(series=k,**compare([(a,b) for _,a,b in data]),
                       **{q:sum(r[q] for r,_,_ in data) for q in fields}))
    check(len(rows)==320,'unmatched time comparison')
    for f,data in zip(FILES,(rows,summary),strict=True):
        save(dest/f,data)
