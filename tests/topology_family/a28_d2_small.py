"""Small exhaustive d2 tests for the oriented exchange and the native labels."""
from collections import Counter
from pathlib import Path
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, text
from a25_joint_profile import direction
from a28_d2 import check, options, packed, save, table
from a28_d2_exchange import clauses


def literal_controls(out,build=None):
    n = 7
    full = 255
    x,a = 0x0f,0x33
    b = full^a
    terms = [v for i,j,v in clauses(n,x,a,b)]
    check(len(set(terms))==2,'identical orientations')
    # A test query carries one repeated ordinary grant, the common trigger,
    # two requirements, a final test and both named bans.
    labels = [0,0,1,1,2,2,3,3]
    marks = [sum(1<<j for j,k in enumerate(labels) if PALETTE[k][i]==1) for i in range(3)]
    events = [(3,1,0),(7,1,0),(15,0,16),(12,0,32),(48,0,32),
              (112,0,96),(17,0,255),(35,0,255)]
    events.sort(key=lambda t:(t[0].bit_count(),t[0]))
    name = 'literal'
    if build:
        raw = text(labels,events,(1,1,4),2,255)
        counts,work = direction(build/'test_topology_family_joint_chain',raw)
        save(out,name,counts,work,metrics:=[])
        table(out/'literal-work.tsv','name work bytes nanoseconds',metrics)
    observed = packed(out/'charts/literal.json')
    target = Counter()
    seen = displayed = paid = opposite = absent = 0
    # Slot 4 can choose either side. Narrowing its mask fixes the assignment.
    old = [1]*4+[3]+[2]*3
    restricted = list(old)
    restricted[4] = 2
    candidates = options(old,[15,31])
    allowed = options(restricted,candidates)
    check(candidates==[15,31] and allowed==[15],'incorrect restricted split')
    narrowed = 0
    for inner in all_trees(127,set()):
        seen += 1
        tree = inner,n
        edges = set()
        score = literal(tree,a,b,edges)[0]
        if x in edges:
            displayed += 1
            right = any(v<=edges for v in terms)
            check(right==(score==2),'unlicensed two-change price')
            paid += score>2
            opposite += (not right and bool(edges&{3,12}) and bool(edges&{48,63}))
        elif edges&{48,63}:
            absent += 1
        for obs,legal in ((old,candidates),(restricted,allowed)):
            first = sum(1<<j for j,v in enumerate(obs) if v==1)
            second = sum(1<<j for j,v in enumerate(obs) if v==2)
            check((literal(tree,first,second,set())[0]==1)==bool(edges&set(legal)),
                  'mask and exact score disagree')
        narrowed += bool(edges&set(candidates)) and not bool(edges&set(allowed))
        i,j,t = [literal(tree,u,full^u,set())[0] for u in marks]
        if max(0,i-2)+max(0,j-2)+4*max(0,t-2)>2:
            continue
        tag = int(bool(edges&{3,7}))+sum(k for z,r,k in events if z in edges)
        target[min(255,tag),i,j,t] += 1
    check(target==observed and any(c==255 for c,i,j,t in target),'literal label disagreement')
    check(seen==10395 and displayed and paid and opposite and absent and narrowed,
          'uninformative literal controls')
    print('trees',seen,'displayed',displayed,'excess',paid,'opposite',opposite,
          'absent',absent,'narrowed',narrowed,'native admitted',sum(target.values()))


if __name__=='__main__':
    literal_controls(*map(Path,sys.argv[1:]))
