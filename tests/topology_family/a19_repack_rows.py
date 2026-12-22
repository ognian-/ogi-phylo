"""Signed d10 projected rows and integer checks shared by the search and replay driver."""
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations

from a18_transfer import assignments
from a19_repack import Proof, Screen, tags, masks, parse, projection, records, table, check, crosses
from target import incompatible

DEN = 10**10
CAP = 628
PRIORITY = ((417, 442), (11, 417), (624, 656), (588, 656))
LEVELS = ("paid", "bank", "pairs", "trees")


def canonical(groups):
    return tuple(sorted(groups.items()))


def terms(costs):
    return ",".join(f"{k}={v}" for k, v in sorted(costs.items())) or "-"


def parse_terms(raw):
    result = {}
    if raw != "-":
        for tag in raw.split(","):
            k, v = map(int, tag.split("="))
            check(k not in result and v > 0, "invalid multiplier")
            result[k] = v
    check(terms(result) == raw, "noncanonical price")
    return result


def pack(bank, conditions, weights, cuts=()):
    """Prove a lower bound with arbitrary precision, scaling all positive terms jointly."""
    load = Counter()
    rhs = 0
    for j, v in weights.items():
        check(0 <= j < len(bank.rows)+len(cuts) and v > 0, "foreign price")
        if j >= len(bank.rows):
            a, b = cuts[j-len(bank.rows)]
        else:
            a, b = bank.rows[j]
            b += int(j in conditions.raised)
        check(b > 0 or j >= len(bank.rows), "unproved conditional row")
        rhs += b*v
        for i, c in a:
            load[i] += c*v
    scale = DEN
    for i, v in load.items():
        if i not in conditions.perfect:
            scale = max(scale, -(-v // bank.copies[i]))
    for i, lb in conditions.paid.items():
        rhs += (scale*bank.copies[i] - load[i])*lb
    return rhs + scale*bank.base, scale


class PairProofs:
    """One proof per minimal signed premise, shared only under containment."""
    def __init__(self, bank, policy):
        self.bank = bank
        self.policy = policy
        self.cache = defaultdict(list)
        self.rows = []
        self.visits = 0
        self.cover_checks = 0
        self.reuses = 0
        self.lookups = 0

    def prove(self, q, need, ban):
        # The address is never part of the proof. Only the signs and mask identities matter.
        for key in self.cache[q]:
            self.lookups += 1
            r, b = self.rows[key][2:]
            if r <= need and b <= ban:
                self.reuses += 1
                return key
        candidates = self.bank.common[q]
        def damage(lit):
            return sum(1 << j for j, z in enumerate(candidates)
                       if (-lit in z if lit < 0 else any(crosses(lit, y) for y in z)))
        literals = sorted(need) + [-x for x in sorted(ban)]
        self.cover_checks += len(literals)*len(candidates)
        hits = {x: mask for x in literals if (mask := damage(x))}
        goal = (1 << len(candidates))-1
        if self.policy == "deletion":
            chosen = list(hits)
            for x in hits:
                covered = 0
                for y in chosen:
                    self.visits += 1
                    if y != x:
                        covered |= hits[y]
                if covered == goal:
                    chosen.remove(x)
        else:
            by = [[x for x, v in hits.items() if v >> j & 1] for j in range(len(candidates))]
            check(all(by), "no pair cover")

            @lru_cache(None)
            def best(todo):
                if not todo:
                    return ()
                self.visits += 1
                choices = min((by[j] for j in range(len(by)) if todo >> j & 1), key=len)
                return min(((x, *best(todo & ~hits[x])) for x in choices), key=lambda z: (len(z), z))

            chosen = best(goal)
            best.cache_clear()
        r = frozenset(x for x in chosen if x > 0)
        b = frozenset(-x for x in chosen if x < 0)
        self.bank.check_core(q, r, b)
        key = len(self.rows)
        self.rows.append((*q, r, b))
        self.cache[q].append(key)
        return key

    def export(self, root):
        table(root / f"cores-{self.policy}.tsv", "proof i j required forbidden",
              ((k, i, j, masks(a), masks(b)) for k, (i, j, a, b) in enumerate(self.rows)))
        widths = Counter(len(a)+len(b) for _, _, a, b in self.rows)
        return (self.policy, len(self.rows), self.reuses, self.lookups, self.cover_checks,
                self.visits, sum(k*v for k, v in widths.items()), max(widths, default=0))


class Bank:
    def __init__(self, data):
        p = self.proof = Proof(data)
        self.screen = Screen(p, 47)
        self.base = sum(p.floor.values())
        # A simultaneous renaming at all tips and the reference preserves the optimum
        # site score on each topology. A sole repeated state can label every internal node.
        groups = defaultdict(list)
        for i, col in enumerate(p.cols, 1):
            if sum(v > 1 for v in Counter(col).values()) >= 2:
                pattern = tuple(sorted(sum(1 << j for j, x in enumerate(col) if x == y) for y in set(col)))
                groups[pattern].append(i)
        self.owner = {i: v[0] for v in groups.values() for i in v}
        self.patterns = {v[0]: k for k, v in groups.items()}
        self.copies = {v[0]: len(v) for v in groups.values()}
        check((self.base, len(self.owner), len(self.copies)) == (375, 199, 180), "pattern pool")
        self.rows, self.labels, self.limit = [], [], {}
        self.upgrade = {}
        for j, a, b, _, k in p.paid:
            if k is not None:
                self.upgrade[k] = len(self.rows)
            self.add(f"h{j}", a, b)
        self.limit["paid"] = len(self.rows)

        # R21's native checker validates all original weight terms, even those
        # with zero multiplier. Keep the existing 151 positive hybrid rows too.
        weights = defaultdict(Counter)
        for t in p.rows["weight_site"]:
            check(t["numerator"] == t["denominator"] == 1, "unexpected weight")
            weights[t["row"]][t["site"]] += 1
        wn = p.rows["weight_row"]
        for j, t in enumerate(wn):
            check(t["ordinal"] == j and t["denominator"] == 1 and len(weights[j]) == t["count"],
                  "bad source term")
            self.add(f"w{j}", weights[j], t["numerator"])
        self.limit["bank"] = len(self.rows)

        uni = self.multi = [i for i in self.copies if len(self.patterns[i]) > 2]
        self.common, self.pair_id = {}, {}
        tuples = {i: assignments(self.patterns[i]) for i in uni}
        order = list(dict.fromkeys((*PRIORITY, *combinations(uni, 2))))
        for i, j in order:
            options = [a | b for a in tuples[i] for b in tuples[j]
                       if all(not crosses(x, y) for x in a for y in b)]
            if options:
                self.common[i, j] = options
                self.pair_id[i, j] = len(self.rows)
                self.add(f"p{i}+{j}", {i: 1, j: 1}, 0)
        self.limit["pairs"] = len(self.rows)

        # A second projection bank. In a disconnected graph even the open
        # domain misses d-1. Retain only bridges past the enumeration cutoff.
        families = {}
        self.graphs = []
        todo = [(i, j) for i, j in combinations(self.copies, 2)
                if incompatible(self.patterns[i], self.patterns[j])]
        todo.extend(B for B in sorted({tuple(sorted(w)) for w in weights.values()})
                    if 3 <= len(B) <= 5 and all(i in self.copies for i in B))
        for B in todo:
            values = p.values(B)
            b = len(set(values))-1-sum(p.floor[i] for i in B)
            if b < 0 or len(set(values)) > 18:
                continue
            v, e, raw, exact, bridge, opts = projection(values, p.n, 500, allow_disconnected=True)
            index = len(self.rows)
            self.graphs.append((index, tags(B), v, e, raw, exact, len(opts)))
            families[index] = opts
            self.add("g"+tags(B).replace(",", "+"), dict.fromkeys(B, 1), b)
        self.limit["trees"] = len(self.rows)
        labels = sorted({x for v in (*self.common.values(), *families.values()) for g in v for x in g})
        self.bit = {x: 1 << k for k, x in enumerate(labels)}
        def encode(v):
            return [sum(self.bit[x] for x in g) for g in v]
        self.families = {k: encode(v) for k, v in families.items()}
        self.joint = {q: encode(v) for q, v in self.common.items()}
        self.rule = lru_cache(maxsize=8192)(self._rule)

    def add(self, name, a, b):
        body = Counter()
        for i, c in a.items():
            if i in self.owner:
                body[self.owner[i]] += c
        check(b >= 0 and min(body.values(), default=0) >= 0, "unexpected signed coefficient")
        self.rows.append((canonical(body), b))
        self.labels.append(name)

    def check_core(self, pair, need, ban):
        i, j = pair
        # Use the independently enumerated one-site clade families from
        # spanning trees, instead of the component parent maps used above.
        for left in self.proof.single[i]:
            for right in self.proof.single[j]:
                if any(crosses(x, y) for x in left for y in right):
                    continue
                q = left | right
                check(q & ban or any(crosses(x, y) for x in q for y in need), "insufficient pair premise")

    def _rule(self, m):
        return sum(v for x, v in self.bit.items() if crosses(x, m))

    def export(self, root):
        table(root / "catalog.tsv", "row label rhs body",
              ((j, self.labels[j], b, terms(dict(a))) for j, (a, b) in enumerate(self.rows)))
        table(root / "graphs.tsv", "row sites vertices edges subsets trees options", self.graphs)


class Conditions:
    def __init__(self, bank, need, ban):
        self.need, self.ban = need, ban
        self.bank = bank
        p = bank.proof
        m = bank.screen.drop(need, ban)
        extra, invalid, *_ = bank.screen.assess(m)
        self.paid = {i: 1 for i in extra if i in bank.copies}
        self.perfect = {i for i in bank.copies if any(v <= need for v in p.single[i])}
        check(not self.perfect & self.paid.keys(), "contradictory projections")
        self.raised = {bank.upgrade[k] for k in invalid}
        drop = sum(bank.bit.get(x, 0) for x in ban)
        for x in need:
            drop |= bank.rule(x)
        self.drop = drop
        self.pairs = [q for q, v in bank.joint.items() if not (set(q) & self.paid.keys())
                      and all(x & drop for x in v)]
        self.raised.update(bank.pair_id[q] for q in self.pairs)

    def strengthen(self, terms=None):
        keys = self.bank.families if terms is None else self.bank.families.keys() & terms
        self.raised.update(j for j in keys if all(g & self.drop for g in self.bank.families[j]))


def domains(bank, root):
    source = bank.proof.domains
    result = {}
    lines = records(root / "fixed47.tsv")
    for (i, j), (need, ban, mass, cells) in source.items():
        r = next(lines)
        n, out, actual, left = bank.screen.close(need, ban, True)
        check((r["box"], r["piece"], r["outcome"], r["rounds"], r["left"]) ==
              (str(i), str(j), out, str(n), str(left)) and parse(r["additions"]) == actual-need,
              "foreign pressure result")
        if out not in ("debit", "cross") and int(r["mass"]):
            result[i, j] = actual, ban, int(r["mass"]), int(r["max_cells"])
    check(next(lines, None) is None and len(result) == 1882, "wrong pressure survivor ledger")
    return result
