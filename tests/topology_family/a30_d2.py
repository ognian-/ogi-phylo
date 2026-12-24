"""Price A30 d2 triples, preserving A29's grant basis in every cell."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys

from a15_d2_report import table
from a21_joint_profiles import local
from a21_joint_run import marked_tips
from a22_d2 import encode
from a24_d2 import PALETTE, text
from a25_joint_profile import simplify
from a28_d2 import PUB, bans, charges, check, pair, records, routed
from a29_d2 import panel, remove_events, request as previous, solve

OMIT = {'':set(), 'm':{41,406}, 'n':{41,406,1135}}


def request(data,out,name):
    box,arm,h = name.split('-')
    if box=='91':
        import a30_d2_exchange
        return a30_d2_exchange.request(data,arm,int(h))
    p = panel(data,out,int(box))
    old = f'{box}-{arm[0]}s-{h}'
    raw,free,earned,missing = previous(data,out,old)
    if arm[1:]=='m':
        return previous(data,out,f'{box}-{arm[0]}m-{h}')
    if arm[1:]!='n':
        check(len(arm)==1,'unrecognized arm')
        return raw,free,earned,missing
    check(box=='3' and arm[0]=='h','higher-fee comparison only')
    row = remove_events(p.baseline,p.parent,OMIT['n'])
    marks = pair(p.axes,'12')
    marks.append(deepcopy(next(a for a in p.axes if a['remove']==[574])))
    for j in (0,2):
        marks[j]['mark'][1:] = marks[j]['mark'][1:][::-1]
    for k in missing:
        marks[2]['mark'][1] &= ~(1<<k)
    marked_tips(row,marks)
    junction,bonus = simplify(row,marks)
    check(bonus==earned,'changed earned credits')
    n,pivot,_ = junction
    labels = [PALETTE.index(tuple(local(*m['mark'][1:],j) for m in marks)) for j in range(n+1)]
    labels[n],labels[pivot] = labels[pivot],labels[n]
    grants = encode(junction,None)[1]
    flags = {routed(y,junction):32 for x,y in bans(p)}
    check(len(flags)==5,'lost named ban')
    events = charges(grants,flags)
    return (text(labels,events,(1,1,1),int(h),32,mib=6144),
            text(labels,[],(1,1,1),int(h),192,mib=6144),earned,missing)


def tail_request(data,out,name,floor):
    raw,free,bonus,missing = request(data,out,name)
    check(int(raw.split()[8])==32 and int(free.split()[8])==192,'wrong ban encoding')
    if floor%128>=32:
        k = floor%128//32
        check(bonus==(1,)*k+(0,)*(3-k),'wrong prefix bonus')
    items = free.split()
    items[8] = '32'
    return f'{floor} '+raw,'0 '+' '.join(items)+'\n',bonus,missing


def problem(data,out,r):
    if r['engine']=='native':
        check(int(r['floor'])==int(r['prefix'])==0,'native cutoff')
        return request(data,out,r['query'])
    check(r['engine'] in ('tail','reroot') and 0<=int(r['prefix'])<=3 and 0<=int(r['floor'])<32,
          'invalid tail dimensions')
    cutoff = int(r['floor'])+32*int(r['prefix'])+128*int(r['engine']=='reroot')
    return tail_request(data,out,r['query'],cutoff)


def acquire(data,out,build,tail):
    work = []
    for r in records(PUB/'A30-B30/d2-plan.tsv'):
        name = r['query']
        tool = tail if r['engine']!='native' else build/'test_topology_family_joint_chain'
        raw,free,earned,_ = problem(data,out,r)
        work.append(solve(tool,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(solve(tool,free,(),out/f'charts/{name}-free.json'))
    table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:]))
