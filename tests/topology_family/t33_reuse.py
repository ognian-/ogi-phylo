"""When identical immediate offers conceal different next payments."""
from collections import Counter
from itertools import combinations

from a15_founder import check
from t29_live_open import save
from t33_bills import paths
from t33_effects import COHORTS,member,merit,vote

FILES = ('t33-siblings.tsv','t33-reuse.tsv')


def bit(r,k):
    return int(r[k],16)


def checked(path,a,b):
    # Compare every sibling pair, not just the two selected donors.
    states = [(path[stage,a],path[stage,b]) for stage in ('grant2','purchase','grant3')]
    (x,y),(u,v),(s,t) = states
    check(x['parent']==y['parent'],'mismatched repair')
    for r,w in states:
        for i in (r,w):
            check(bit(i,'inherited').bit_count()<=11 and
                  int(i['room'])==5-bit(i,'held').bit_count(),'wrong optional limit')
    surface = x['grammar']==y['grammar']
    tied = x['room']==y['room']
    same = u['grammar']==v['grammar']
    aligned = same and u['room']==v['room']
    if surface:
        # A larger allowance can copy every feasible purchase of the smaller.
        diff = int(x['room'])-int(y['room'])
        check(diff*vote(u,v)>=0,'more room made a quote worse')
        if tied:
            check(same and u['buy']==v['buy'] and aligned,'same additive domain gave different quote')
    if same:
        check((s['source'],s['rank'],s['donor'],s['grammar'])==
              (t['source'],t['rank'],t['donor'],t['grammar']),'common donor mismatch')
        if u['payment']==v['payment']:
            check(s['version']==t['version'],'equal payments changed result')
    if aligned:
        released = bit(s,'released').bit_count()-bit(t,'released').bit_count()
        check(released==int(s['room'])-int(t['room']),'different grant effect')
    return dict(panel=x['panel'],group=x['group'],lane=x['lane'],trial=x['trial'],left=a,right=b,
                grammar=int(surface),price_count=int(merit(x)==merit(y)),
                paid_diff=int(x['payment']!=y['payment']),room_diff=int(not tied),
                offer_diff=int(u['buy']!=v['buy']),value_diff=int(merit(u)!=merit(v)),
                price_diff=int(u['price']!=v['price']),
                quote_fee_diff=int(int(u['quote'])-int(x['quote'])!=int(v['quote'])-int(y['quote'])),
                after_same=int(same),aligned=int(aligned),held_diff=int(u['payment']!=v['payment']),
                fresh_diff=int(u['held']!=v['held']),inherited_diff=int(u['inherited']!=v['inherited']),
                third_same=int(s['grammar']==t['grammar']),third_room_diff=int(s['room']!=t['room']),
                third_paid_diff=int(s['payment']!=t['payment']),third_value_diff=int(merit(s)!=merit(t)))


def reuse(out,dest):
    trajectories = paths(out/'live')
    rows = [checked(path,i,j) for path in trajectories.values() for i,j in combinations(range(1,5),2)]
    check(len(rows)==552,'missing sibling pairs')
    summaries = []
    for cohort in COHORTS:
        frame = [v for v in rows if member(v,cohort)]
        same = [v for v in frame if v['grammar']]
        matched = [v for v in same if not v['room_diff']]
        unpaid = [v for v in matched if v['paid_diff']]
        aligned = [v for v in frame if v['aligned'] and v['held_diff']]
        def total(data,k):
            return sum(v[k] for v in data)
        summaries.append(dict(panel=cohort,pairs=len(frame),equal=total(frame,'price_count'),
            equal_grammar=len(same),different_paid=total(same,'paid_diff'),
            different_room=total(same,'room_diff'),different_buy=total(same,'offer_diff'),
            changed_value=total(same,'value_diff'),changed_price=total(same,'price_diff'),
            same_grammar_room=len(matched),different_id=len(unpaid),different_fee=total(unpaid,'quote_fee_diff'),
            after_paid_diff=total(unpaid,'third_paid_diff'),after_room_diff=total(unpaid,'third_room_diff'),
            aligned_different_id=len(aligned),different_optional=total(aligned,'fresh_diff'),
            different_inherited=total(aligned,'inherited_diff'),
            aligned_after_room_diff=total(aligned,'third_room_diff'),
            aligned_after_paid_diff=total(aligned,'third_paid_diff')))
    for f,data in zip(FILES,(rows,summaries),strict=True):
        save(dest/f,data)
