"""Independent box 125 pricing, directed and adaptive all-ties controls."""
import csv
import json
from argparse import ArgumentParser
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import product, combinations
from pathlib import Path
from a15_marked import Fitch, bits, constraints, inputs, hierarchy
from a16_stems import select
from a17_marked import ROOT, table, read, check
from residuals import reprice, replay

csv.field_size_limit(1 << 26)


def signed(root, receipt):
    # Rebuild closure by implications X_a -> -X_b, not by the deletion
    # order of the supplying program. No histogram is replaced by a bit.
    facts = {(i, a, j, b) for i,a,j,b in root['halfspaces']['edges']}
    held = {(*a,*c) for a,b,c in receipt[2]}
    known = {(i,a,j,b) for i,a,j,b in facts if (i,a,j,b) not in held and (j,b,i,a) not in held}
    retained = len(known)
    known |= {(j,b,i,a) for i,a,j,b in known}
    while True:
        extra = {(i,a,j,b) for i,a,k,u in known for l,v,j,b in known if i!=j and k==l and u!=v}
        if extra <= known:
            break
        known.update(extra)
    check(facts <= known and retained + len(held) == len(facts), 'wrong signed closure')
    return len(facts), retained


def envelope(root):
    marginals = {k:dict(m) for k,m in root['marginals']}
    mask = {k for a,b,c,r,*_ in root['rows'] for k,m in r}
    pairs = {}
    for (i,j), d in root['joints']:
        pairs[i,j] = {tuple(t):n for t,n in d}
        for v, site in enumerate((i,j)):
            result = Counter()
            for t,n in d:
                check(n>0, 'nonpositive pair mass')
                result[t[v]] += n
            check(result == marginals[site] and sum(result.values()) == root['mass'], 'lost mass')
    check(len(mask) == 10 and set(pairs)==set(combinations(sorted(mask),2)), 'missing pair support')
    counts = Counter()
    for chosen in product(*(marginals[k] for k in sorted(mask))):
        x = dict(zip(sorted(mask), chosen, strict=True))
        if any((x[i],x[j]) not in pairs[i,j] for i,j in pairs):
            continue
        prices = {1:0}
        for i,j,c,r,*_ in root['rows']:
            if i==1:
                prices[j] = -c-sum(dict(m)[x[k]] for k,m in r)
        value = min(prices.values())
        check(len(prices)==18 and min(prices[3], prices[9])==value, 'missing cheap exterior')
        counts[tuple(sorted(k for k in prices if prices[k]==value))] += 1
    return counts


def readers(packs, results, fixed, score):
    trees = []
    for i, (ids, examples) in enumerate(packs):
        for prices, tail in examples:
            check(score(fixed+tail) == prices and
                  [j+1 for j,p in enumerate(prices) if p==min(prices)] == ids, 'wrong pack')
            trees.append((i, set(tail[:-1])))
    probes = defaultdict(set)
    for i,(_, row) in enumerate(trees):
        for x in row:
            probes[x].add(i)
    for ids in probes.values():
        check(len(ids)==len({trees[i][0] for i in ids}), 'non-disjoint pack')
    private = results['private']
    check(len(private)==len(trees)==214 and all(probes[x]=={i} for i,x in enumerate(private)), 'wrong private tests')
    lower = []
    for keep, n, worst, plan, dual in results['results']:
        # A no-answer branch eliminates all but one pack. Each question
        # can eliminate at most one row outside the dual vertex cover.
        discard = {i for i,(k,_) in enumerate(trees) if k!=keep}
        hard = discard-set(dual)
        check(set(dual)<=discard and all(len(ids & hard)<=1 for ids in probes.values()), 'not a cover')
        alive = set(range(len(trees)))
        costs = []
        for j,x in enumerate(plan,1):
            yes = sorted(alive & probes[x])
            for t,i in enumerate(yes):
                check(all(private[u] not in trees[i][1] for u in yes[:t]), 'bad branch')
                costs.append(j+min(t+1,len(yes)-1))
            alive -= set(yes)
        check(not alive & discard and len(plan)==n==len(hard) and max([n,*costs])==worst, 'reader upper')
        lower.append(n)
    check(len(lower)==3 and min(lower)==80, 'lost all-ties obstruction')
    return len(trees)


def paths(cols, a, b):
    # Every spanning path of the observed square is uniquely specified
    # by its three Hamming-one edges. Orient splits away from the reference.
    V = list(zip(cols[a-1], cols[b-1], strict=True))
    edges = [(x,y) for x,y in combinations(set(V),2) if (x[0]==y[0]) != (x[1]==y[1])]
    check(len(edges)==4, 'expected square')
    for chosen in combinations(edges,3):
        partitions = set()
        for skip in chosen:
            reach = {V[0]}
            for _ in range(3):
                for edge in chosen:
                    if edge!=skip and reach.intersection(edge):
                        reach.update(edge)
            side = sum(1<<j for j,z in enumerate(V[1:]) if z not in reach)
            if 1<side.bit_count()<len(V)-1:
                partitions.add(side)
        yield partitions


def blocks(data, cols, boxes, n):
    note = data/'larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d6/solution/certificate/proof.txt'
    header,raw = replay.receipt(note.read_text())
    numerator, D, _, paid = reprice({k.removeprefix('topology_certify_'):v for k,v in raw.items()},cols,header)
    gap = 853*D-numerator
    money = Counter()
    for a,b,w in paid:
        if len(a)==2 and set(a.values())=={1} and b==1:
            money[tuple(sorted(a))] += w
    forced = sorted(x for x,w in money.items() if w>gap)
    check(forced==[(687,1728),(1392,1620)], 'changed tight blocks')
    result = []
    for i in (3,4,6,7):
        need,ban = map(set,constraints(boxes[i],n))
        def compatible(parts):
            return not parts & ban and all(x&y in (0,x,y) for x,y in combinations(need|parts,2))
        options = [list(paths(cols,*x)) for x in forced]
        completions = [a|b for a,b in product(*options) if compatible(a|b)]
        check(completions, 'no path survives')
        result.append((i, gap, *(money[k] for k in forced), len(completions), len(set.intersection(*completions)-need)))
    return result


def audit(data, source, output):
    pins = dict(r.split()[::-1] for r in (ROOT/'publication/A19-B19/d6-inputs.sha256').read_text().splitlines())
    def get(file):
        key = file+'.json'
        content = (source/key).read_bytes()
        check(sha256(content).hexdigest()==pins[key], 'changed '+key)
        return json.loads(content)
    n, cols, boxes, _, cut = inputs(data/'larch3-r21.e5SIe8JE', data/'larch3-A13-B13.Qmik1IPg/run/all')
    output.mkdir(exist_ok=True,parents=True)
    table(output/'d6-paid.tsv','box dual_slack price20 price110 compatible_paths new_universal_clades',
          blocks(data,cols,boxes,n))
    fitch = Fitch(cols)
    need,ban = ({x for x in group if x&cut==x} for group in constraints(boxes[125],n))
    samples = get('campaign33/stems') + get('campaign33/trace')['examples']
    control = get('campaign34/readers')['readers']
    groups = []
    aggregate = []
    for mode in ('reroot', 'palette'):
        folder = data/'larch3-A18-B18.gDtsiCTc/capacity'/mode
        menu = {int(r['class']):(int(r['price']),int(r['joint_masks'],16)) for r in read(folder,'pool.tsv') if int(r['class'])}
        weight = {int(r['class']):int(r['ways']) for r in read(folder,'replacements.tsv') if r['box']=='125'}
        check(set(weight)==set(menu)==set(range(1,19)), 'missing labels')
        region = next(r for r in read(folder,'regions.tsv') if r['box']=='125')
        regions = [int(x,16) for x in region['regions'].split(',')]
        check(set(regions)==set(select(cut,need)), 'wrong regional partition')
        from a16_stems import regional
        views = regional(folder,n,cols)
        a,b = map(frozenset,constraints(boxes[125],n))
        local = {w:views[a,b,w] for w in regions}
        def score(clades):
            check(len(set(clades))==len(clades)==94 and need<=set(clades) and not ban.intersection(clades), 'illegal named tree')
            states = {t:fitch.leaves[t] for t in bits(cut)}
            charges = {}
            children = hierarchy(n, sorted({*clades,(1<<n)-1}))
            for side,(u,v) in ((s,t) for s,t in children.items() if s&cut==s):
                states[side], charges[side] = fitch.join(states[u],states[v])
            for side,(allowed,positions) in local.items():
                cost = sum(w for x,w in charges.items() if x&side==x)
                vector = tuple((states[side]>>(4*(len(cols)-1-i)))&15 for i in positions)
                check((cost,vector) in allowed, 'lost regional filter')
            return [p+fitch.empty(mask & states[cut]).bit_count()-fitch.empty(mask).bit_count()
                    for i,(p,mask) in sorted(menu.items())]
        observed = set()
        for group, (_, prices, tree) in samples:
            check(score(tree)==prices, 'wrong named price')
            check(group == [i+1 for i,p in enumerate(prices) if p==min(prices)], 'wrong tie set')
            observed.add(tuple(group))
        panel = get('campaign32/stems')[mode][-1]
        answer = get('campaign33/winners')['modes'][mode]
        edges, kept = signed(panel, answer['closure'][-1])
        counts = envelope(panel)
        check(set(counts)==observed and len(counts)==5, 'incomplete physical coverage')
        for group,mass in sorted(counts.items()):
            groups.append((mode, ','.join(map(str,group)), mass, sum(weight[x] for x in group)))
        count = readers(control['packs'], get('campaign35/readers')['readers'], control['fixed'],score)
        aggregate.append((mode, edges, kept, edges-kept, len(panel['joints']), len(counts), count, 80))
    table(output/'d6-winners.tsv', 'mode ids outer_tuples label_multiplicity', groups)
    table(output/'d6-readers.tsv', 'mode signed generators recovered weighted_pairs winning_sets packed_trees query_lower',aggregate)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--strassen', type=Path, default=ROOT.parent/'strassen/artifacts')
    a = p.parse_args()
    audit(a.data, a.strassen, a.output)
