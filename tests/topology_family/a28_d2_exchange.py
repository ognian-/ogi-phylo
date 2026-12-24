"""Price both A27 exchanges on the same tree with the actual attachments."""
from collections import Counter
from functools import cache
from itertools import combinations
from pathlib import Path
import sys

import a24_d2 as triple
import a27_joint_chain as chain
from a25_joint_profile import simplify, direction
from a27_joint_edges import compatible
from a27_joint_bans import RADIX
from a28_d2 import Panel, SWAPS, check, local_masks, packed, routed, charges, save, table


def clauses(n,x,a,b):
    """Both sides are mixed. A two-change solution must expose the same color
    to the joining edge, so the two separated distal sets have the same color.
    Include pendant edges implicitly and orient nontrivial cuts at slot n.
    """
    full = (1<<(n+1))-1
    check(a|b==full and not a&b and x and not x>>n,'incomplete projection')
    check(a&x and a&~x and b&x and b&~x,'missing two-sided witness')
    def edge(y):
        return y^full if y>>n else y
    for v in (a,b):
        left,right = v&x,v&~x
        yield edge(left),edge(right),frozenset([x]+[edge(z) for z in (left,right)
                                                    if min(z.bit_count(),n+1-z.bit_count())>1])


def patterns(panel):
    slots = panel.children + [((1<<len(panel.row['probes'][0][1]))-1)^panel.parent]
    full = (1<<(panel.n+1))-1
    def compact(cut):
        check(sum(x for x in panel.children if x&cut)==cut,'partial exchanged edge')
        return sum(1<<j for j,x in enumerate(panel.children) if x&cut)
    original = {s:(m,c) for s,m,c in panel.row['probes']}
    before = {s:{compact(x) for x in c} for s,m,c in panel.baseline['probes'] if s in (424,427)}
    ledger = []
    terms = {}
    for s,r in SWAPS:
        terms[s] = {}
        for z in original[s][1]:
            x = compact(z)
            for color in range(1,8):
                a,b,mixed = local_masks(original[r][0],slots,color)
                if (a|b)==full and a&x and b&x and a&~x and b&~x:
                    break
            else:
                raise ValueError('incomplete charged exchange')
            # Pooled witnesses must be sound for every lift. Confirm even the
            # same projected attachment choices survive each observed narrowing.
            for _,obs,_ in panel.tuples:
                check(local_masks(obs[r],slots,color)==(a,b,mixed),'receiver split by observation')
            terms[s][z] = []
            for v,(i,j,req) in enumerate(clauses(panel.n,x,a,b)):
                check(i in before[s] or j in before[s],'new grant without old surrogate')
                terms[s][z].append(req)
                ledger.append((s,r,hex(x),color,v,hex(i),hex(j),','.join(map(hex,sorted(req)))))
    # Every old and new refund is a Boolean function of these nine physical edges.
    atoms = sorted(set.union(*(before[s] for s,r in SWAPS)) |
                   {x for group in terms.values() for opts in group.values() for t in opts for x in t})
    check(len(atoms)==9,'unrecognized exchange menu')
    answers = {}
    for mask in range(1<<len(atoms)):
        cuts = {x for j,x in enumerate(atoms) if mask>>j&1}
        if not all(compatible(x,y) for x,y in combinations(cuts,2)):
            continue
        def lost(s,keep):
            active = bool(cuts&before[s])
            viable = any(req<=cuts for z in keep[s] for req in terms[s][z])
            check(not viable or active,'undominated exchange')
            return int(active and not viable)
        answers[mask] = tuple((lost(424,keep),lost(427,keep)) for g,obs,keep in panel.plans.values())
    return atoms,answers,ledger


def partition(atoms,answers):
    """A minimum-leaf decision tree on the remaining compatible masks.
    Its sibling leaves share a chart by tagging the final test separately.
    """
    @cache
    def visit(indices):
        if len({answers[k] for k in indices})==1:
            return 1,answers[indices[0]]
        candidates = []
        for j in range(len(atoms)):
            one = tuple(k for k in indices if k>>j&1)
            if not one or len(one)==len(indices):
                continue
            zero = tuple(k for k in indices if not k>>j&1)
            l,r = visit(zero),visit(one)
            candidates.append((l[0]+r[0],(j,l[1],r[1])))
        return min(candidates,key=lambda x:x[0])
    def leaf(tree):
        return isinstance(tree[0],tuple)
    def walk(tree,required,banned):
        j,l,r = tree
        z = atoms[j]
        if leaf(l) and leaf(r) and len(required)<=2:
            yield required,banned,z,[l,r]
            return
        for branch,yes,no in ((l,required,banned+[z]),(r,required+[z],banned)):
            if leaf(branch):
                yield yes,no,0,[branch]
            else:
                yield from walk(branch,yes,no)
    return list(walk(visit(tuple(answers))[1],[],[]))


def query(panel):
    atoms,answers,ledger = patterns(panel)
    specs = partition(atoms,answers)
    print('91 atoms',len(atoms),'compatible',len(answers),'queries',len(specs),flush=True)
    for mask,value in answers.items():
        cuts = {x for j,x in enumerate(atoms) if mask>>j&1}
        hits = [values[int(z in cuts)] for yes,no,z,values in specs
                if set(yes)<=cuts and not set(no)&cuts]
        check(hits==[value],'incomplete or overlapping partition')
    labels,grants,w,earned,marks = chain.request(panel.data,panel.drops,SWAPS,True)
    check(not any(earned),'recoded credit')
    junction,_ = simplify(panel.baseline,marks)
    old = packed(panel.folder/'91-ban413-2.json')
    check(max(c%RADIX for c,i,j,t in old)==15,'inadequate base')
    check(Counter(k for x,m,k in grants if k>=RADIX)==Counter({32:1,64:2}),
          'changed trigger or ban')
    # The low four bits are the old credit, followed by the common trigger.
    # A saturated count is disallowed. Either named ban saturates the chart.
    base = [(x,m,16 if k==32 else 255 if k==64 else k) for x,m,k in grants]
    for k,(yes,no,z,values) in enumerate(specs):
        extra = {routed(x,junction):32 for x in yes}
        for x in no:
            extra[routed(x,junction)] = 255
        if z:
            extra[routed(z,junction)] = 32*(len(yes)+1)
        events = charges(base,extra)
        check(max(y for x,m,y in events)<=255 and (len(yes)+1)*len(values)<=7,
              'too many flags')
        raw = triple.text(labels,events,w,2,255,mib=2750)
        yield f'91-leaf-{k:02}',raw,(yes,no,z,values)


def control(panel):
    """Retain the complete 91 chart, including both banned counts, before exclusions."""
    labels,grants,w,earned,marks = chain.request(panel.data,panel.drops,SWAPS,True)
    check(not any(earned),'control mark')
    junction,_ = simplify(panel.baseline,marks)
    old = next(c for i,m,c in panel.row['probes'] if i==424)
    x = sum(1<<j for j,y in enumerate(panel.children) if y&old[0])
    base = [(cut,m,k//2 if k>=32 else k) for cut,m,k in grants]
    events = charges(base,{routed(x,junction):96})
    return triple.text(labels,events,w,2,192,mib=2750)


def acquire(panel,tool):
    work = []
    counts,metrics = direction(tool,control(panel))
    save(panel.out,'91-control',counts,metrics,work)
    for name,raw,spec in query(panel):
        counts,metrics = direction(tool,raw)
        save(panel.out,name,counts,metrics,work)
    table(panel.out/'chain-work.tsv','name work bytes nanoseconds',work)


if __name__=='__main__':
    data,out,build = map(Path,sys.argv[1:4])
    acquire(Panel(data,out,91),build/'test_topology_family_joint_chain')
