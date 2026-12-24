"""Re-license charged triple cuts at each receiving sign set, including live terminals."""
from collections import Counter
from functools import lru_cache
from itertools import combinations, product
from pathlib import Path
from a27_literal import excess
from independent import hierarchy

from a19_repack import check, pin, crosses, records
from a19_repack_rows import terms, parse_terms
from a27_modes_base import population
from a28_reprice import Results, key
from a31_grid import pairs, triples, span, validate, compatible, tags, join_price

A31 = 'larch3-A31-B31.hrSfmI5A/proof'
MAIN = (374, 952, 198, 1303, 368)
EXTRA = (499, 583, 1746, 271, 1888)
TRANSFER = 'rank box piece path ' + ' '.join(f'{k}_{i}' for i in (600,452) for k in ('blocking','free'))
LIFTS = (((306,489,624), (489,600,624), 600),
         ((372,432,619), (372,452,619), 452))
JOIN = 'rank wave first second left right joined profiles body rhs'
PROBE = 'rank wave eligible refused trials tested conflicts lifted'


@lru_cache(maxsize=1)
def incoming(data):
    src = data/A31
    manifest = Path(__file__).resolve().parents[2]/'publication/A31-B31/d10-proof.sha256'
    pin(manifest,'c37eaf9e09f20409388cf3d0558f94f2862bccdc74f64d0b5ca37a59691f40ea')
    for line in manifest.read_text().splitlines():
        digest, name = line.split()
        pin(src/name, digest)
    limits = list(records(src/'limits.tsv'))
    domains = list(records(src/'domains.tsv'))
    order = sorted(limits, key=lambda r:(-int(r['effective']), key(r)))
    check((len(limits), len(domains)) == (2092,1783) and
          tuple(int(r['rank']) for r in order[:10]) == MAIN+EXTRA, 'wrong A31 endpoint')
    return limits, domains


def lift(a,b,k):
    count = Counter((*a,*b))
    return tuple(sorted((i,2*v+int(i==k)) for i,v in count.items())),14


def split_check(bank,group,result):
    """Build a different realization of each projected mark set and reprice it."""
    validate(bank,group,result)
    proof = bank.proof
    full = (1<<proof.n)-1
    for target,choices in result[2].items():
        for marks in set(choices):
            parts = hierarchy(proof.n,sorted(marks|{full}))
            def refine(t):
                if t not in parts:
                    return t.bit_length()-1
                kids = iter(parts[t])
                node = refine(next(kids))
                for u in kids:
                    node = node,refine(u)
                return node
            tree = refine(full)
            actual = tuple(excess(tree,proof.cols[i-1]) for i in group)
            check(actual==target,'wrong projected score split')


@lru_cache(maxsize=4)
def blocks(bank, a, b, site):
    """Deduplicate all bad support unions before applying any receiver signs."""
    options = []
    for group in (a,b):
        result = span(bank, group)
        split_check(bank,group,result)
        check(len(set(bank.proof.values(group)))-1-sum(bank.proof.floor[i] for i in group)==3,
              'wrong charged floor')
        options.append([(dict(zip(group, costs, strict=True)),u) for costs, opts in result[2].items()
                        for u in opts])
    shared = set(a)&set(b)
    blockers = set()
    joined = bad = 0
    profiles = set()
    for (x,u),(y,v) in product(*options):
        if any(x[j]!=y[j] for j in shared) or not compatible(u,v):
            continue
        joined += 1
        z = x|y
        profiles.add(tuple(sorted(z.items())))
        if z[site] < 2:
            bad += 1
            blockers.add(u|v)
    check(joined > 0, 'empty control')
    stats = site, len(options[0]), len(options[1]), joined, len(profiles), bad, len(blockers)
    return stats, blockers


def receivers(blockers, need, ban):
    marks = frozenset().union(*blockers)
    forbidden = (marks & ban) | {x for x in marks if any(crosses(x,v) for v in need)}
    return sum(not bool(o&forbidden) for o in blockers)


def transfer(root, data, bank, replay):
    limits,_ = incoming(data)
    prior = population(data)
    log = Results(root/'d10-transfer.tsv', TRANSFER, replay)
    summary = Results(root/'d10-lifts.tsv', 'site left right joined profiles bad distinct parents mass terms rhs', replay)
    certificates = [blocks(bank,*g) for g in LIFTS]
    n, mass = Counter(), Counter()
    accepted = {}
    for r in limits:
        weight = int(r['effective'])
        if not weight:
            continue
        k = key(r)
        rank = int(r['rank'])
        need,ban = prior[k][0][:2]
        row = []
        accepted[rank] = []
        for g,(stats,blockers) in zip(LIFTS, certificates, strict=True):
            free = receivers(blockers, need, ban)
            row.extend((len(blockers),free))
            if not free:
                accepted[rank].append(lift(*g))
                n[g[-1]] += 1
                mass[g[-1]] += weight
        log.add((rank,*k,*row))
    for g,(stats,_) in zip(LIFTS, certificates, strict=True):
        site = g[-1]
        body,rhs = lift(*g)
        summary.add((*stats,n[site],mass[site],terms(dict(body)),rhs))
    summary.finish()
    log.finish()
    return accepted


class Join:
    """Probe the per-site excess split first. Only the complete support join may cut."""
    def __init__(self, bank):
        self.b = bank
        self.list = tuple(triples(bank,pairs(bank)))
        self.lookup = lru_cache(384)(lambda a:span(bank,a))
        self.verified = set()

    def prove(self, domain, x, rank, wave):
        live, sizes = {}, {}
        refused = conflicts = trials = tested = 0
        for group,h in self.list:
            target = tuple(x[i] for i in group)
            if sum(target)!=h or not min(target):
                continue
            _,_,pool = self.lookup(group)
            if pool is None:
                refused += 1
                continue
            def safe(u):
                return not u & domain.ban and compatible(domain.need,u)
            opts = tuple(u for u in pool.get(target,()) if safe(u))
            live[group] = opts
            sizes[group] = sum(map(len,pool.values()))
        candidates = sorted((sizes[a]*sizes[b],a,b) for a,b in combinations(live,2)
                            if len(set(a)&set(b))>=2)
        result = []
        for work,a,b in candidates:
            trials += 1
            if work > 350000:
                continue
            tested += 1
            if any(compatible(u,v) for u,v in product(live[a],live[b])):
                continue
            conflicts += 1
            for group in (a,b):
                if group not in self.verified:
                    split_check(self.b,group,self.lookup(group))
                    self.verified.add(group)
            _,left,right,joined,profiles,body,rhs,allocation = join_price(
                {a:live[a],b:live[b]}, self.lookup, domain, x)
            if body!='-':
                check(sum(x[i]*c for i,c in parse_terms(body).items())==allocation==rhs-1,'weak joined cut')
                result.append((rank,wave,tags(a),tags(b),left,right,joined,profiles,body,rhs))
                if len(result)==6:
                    break
        return (rank,wave,len(live)+refused,refused,trials,tested,conflicts,len(result)),result
