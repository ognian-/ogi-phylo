"""Audit collision-triggered indexing and fixed-width suffix keys on physical A17 menus."""
import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import permutations
import json
from pathlib import Path
from a19_repack import check,table

ORDER = {order:i for i,order in enumerate(permutations(range(5,-1,-1)),1)}
DIGITS = [tuple(i for i in range(6) if left>>i&1) for left in range(64)]
LANES = [sum(15<<(4*i) for i in group) for group in DIGITS]
PROPER = [sum(1<<j for j in range(mask) if not j&~mask) for mask in range(64)]
RULES = ('direct','prefix','switch','packed','lanes')
COSTS = 'menus calls hits collisions changes reads index discovery total ban_tests ban_masks prices price_coordinates joins'


def solve(menu,negative,rule,bill):
    _,_,_,blocked,start,rows,labels,wanted,column,_ = menu
    check(len(rows)==6 and len(set(blocked))==len(blocked) and
          all(0<=i<64 for i in blocked),'bad suffix')
    check(all(0<x<16 for row in [start]+rows for x in row) and
          all(len(row)==len(start) for row in rows),'non-Fitch suffix')
    bill['menus'] += 1
    trace = []
    observed,collisions = set(),0
    if rule in ('packed','lanes'):
        packed = sum(row[column]<<(4*i) for i,row in enumerate(rows))
        bill['reads'] += 6
        if rule=='packed':
            bans = sum(1<<i for i in blocked)
            bill['ban_masks'] += len(blocked)
    @cache
    def coords(mask):
        if not mask:
            return ()
        bill['index'] += 1
        bill['reads'] += 1
        i = mask.bit_length()-1
        return (*coords(mask^(1<<i)),rows[i][column])

    def signature(left):
        nonlocal collisions
        # The decision uses only collisions at earlier requests on this menu.
        indexing = rule=='prefix' or (rule=='switch' and collisions>=2)
        if rule=='switch' and not indexing:
            bill['discovery'] += 1
        if left in observed:
            bill['collisions'] += 1
            collisions += 1
            if collisions==2 and rule=='switch':
                bill['changes'] += 1
        observed.add(left)
        if rule=='packed':
            # One data word and the lane mask. Count ban reads separately.
            bill['index'] += 2
            bill['ban_masks'] += 2
            return packed&LANES[left],bans&PROPER[left]
        if rule=='lanes':
            bill['index'] += 2
            active = packed&LANES[left]
        elif indexing:
            bill['index'] += 1
            active = coords(left)
        else:
            active = tuple(rows[i][column] for i in DIGITS[left])
            bill['reads'] += len(active)
        bill['ban_tests'] += len(blocked)
        return active,tuple(x for x in blocked if x!=left and not x&~left)

    @cache
    def possible(left,value):
        if not left:
            return value==8
        k = (left,value,*signature(left))
        bill['calls'] += 1
        hit = k in negative
        trace.append((left,value,hit))
        if hit:
            bill['hits'] += 1
            return False
        for i in DIGITS[left]:
            rest = left^(1<<i)
            b = rows[i][column]
            if rest not in blocked and possible(rest,(b&value) or (b|value)):
                return True
        negative.add(k)
        return False

    def descend(left,state,path):
        if not left:
            bill['prices'] += 1
            bill['price_coordinates'] += sum(len(w) for _,w in labels)
            prices = {p+sum(bool(b) and not a&b for a,b in zip(state,w,strict=True)) for p,w in labels}
            return ORDER[path] if len(prices)==wanted else 0
        for i in reversed(DIGITS[left]):
            rest = left^(1<<i)
            a,b = state[column],rows[i][column]
            if rest in blocked or not possible(rest,(a&b) or (a|b)):
                continue
            bill['joins'] += 1
            joined = tuple((x&y) or (x|y) for x,y in zip(state,rows[i],strict=True))
            answer = descend(rest,joined,(*path,i))
            if answer:
                return answer
        return 0
    result = descend(63,start,()) if possible(63,start[column]) else 0
    possible.cache_clear()
    coords.cache_clear()
    return result,trace


def main(root):
    panels = defaultdict(list)
    for row in json.loads((root/'suffix.json').read_text()):
        panels[row[0]].append(row)
    check(list(panels)==['native','shuffle','rarity','carriers','combined','held','extra'],'wrong cohorts')
    rows = []
    for arm,menus in panels.items():
        saved = {}
        for rule in RULES:
            negative = set()
            bill = Counter()
            for i,menu in enumerate(menus):
                result,trace = solve(menu,negative,rule,bill)
                check(result==menu[-1],'different first full separator')
                if rule=='direct':
                    saved[i] = trace
                else:
                    check(saved[i]==trace,'changed DP visit or memo hit')
            bill['total'] = bill['reads']+bill['index']+bill['discovery']
            rows.append((arm,rule,*(bill[f] for f in COSTS.split())))
        print(arm,len(menus),[r[10] for r in rows[-len(RULES):]],flush=True)
    table(root/'a25-suffix.tsv','panel policy '+COSTS,rows)


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    main(p.parse_args().root)
