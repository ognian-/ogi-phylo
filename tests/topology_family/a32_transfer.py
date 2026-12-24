"""Re-license the strictly stronger, single-projection consequences of failed joins."""
from collections import Counter, defaultdict
from types import SimpleNamespace

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a27_modes_base import population
from a28_reprice import Results, key
from a31_grid import span
from a32_frontier import RANKS
from a32_join import Join, JOIN, PROBE, incoming, split_check, receivers

COMMON = 'sites sources cells edges trees supports licensed mass body rhs'
SIGNED = 'rank box piece path sites remaining active'


def dead(row):
    for group,side in (('first','left'),('second','right')):
        if int(row[side])==0:
            yield row[group]


def strengthen(root,data,models,states,checking):
    limits,_ = incoming(data)
    prior = population(data)
    sources = defaultdict(set)
    probes = Results(root/'d10-ending-probes.tsv',PROBE,checking)
    extra = Results(root/'d10-ending-joins.tsv',JOIN,checking)
    trail = {}
    for cohort in RANKS:
        for r in records(root/cohort/'joined.tsv'):
            for group in dead(r):
                sources[group].add(int(r['rank']))
        for r in records(root/cohort/'points.tsv'):
            trail[int(r['rank'])] = r
    additional = defaultdict(list)
    bank = next(iter(models.values()))[-1]
    helper = None
    for n,state in states.items():
        if not int(state.last['point']):
            continue
        if helper is None:
            helper = Join(bank)
        p,stack,need,ban,b = models[n]
        r = trail[n]
        check(r['branch']==stack[-1][0] and key(r)==key(state.last),'foreign terminal')
        vector = parse_terms(r['vector'])
        x = {i:vector.get(j,0) for j,i in enumerate(b.copies)}
        stats,results = helper.prove(SimpleNamespace(need=need,ban=ban),x,n,0)
        probes.add(stats)
        for z in results:
            extra.add(z)
            for group in dead(dict(zip(JOIN.split(),z,strict=True))):
                sources[group].add(n)
            additional[n].append((tuple(parse_terms(z[-2]).items()),z[-1]))
    probes.finish()
    extra.finish()
    report = Results(root/'d10-singletons.tsv',COMMON,checking)
    signs = Results(root/'singletons.tsv',SIGNED,checking)
    for label in sorted(sources):
        group = tuple(map(int,label.split(',')))
        cells = len(set(bank.proof.values(group)))
        rhs = cells-sum(bank.proof.floor[i] for i in group)
        body = tuple((i,1) for i in group)
        result = span(bank,group)
        split_check(bank,group,result)
        trees,edges,table = result
        options = set(q for choices in table.values() for q in choices)
        licensed = mass = 0
        origin = set()
        for r in limits:
            if not int(r['effective']):
                continue
            n = int(r['rank'])
            u,v = prior[key(r)][0][:2]
            free = receivers(options,u,v)
            signs.add((n,*key(r),label,free,int(not free)))
            if not free:
                origin.add(n)
                licensed += 1
                mass += int(r['effective'])
                if n in states and states[n].pending:
                    additional[n].append((body,rhs))
        check(sources[label]<=origin,'failed to relicense empty family')
        report.add((label,','.join(map(str,sorted(sources[label]))),cells,edges,trees,len(options),
                    licensed,mass,terms(dict(body)),rhs))
    signs.finish()
    report.finish()
    ix = {i:j for j,i in enumerate(bank.copies)}
    for n,rows in additional.items():
        p = models[n][0]
        for body,rhs in rows:
            rule = tuple((ix[i],a) for i,a in body),rhs
            if rule not in p.rows:
                p.rows.append(rule)
