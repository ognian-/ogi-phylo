"""Audit exact-response grammars, one-hole acceptance and literal price.

This independent study also tries saturation of existing state pairs on
emitted named splits. No tree beyond the serialized grammar is assumed.
"""

from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations, product

from a15_founder import check, proper, table
from a15_founder_native import read


A15 = "larch3-A15-B15.PsYgo0iE"
NESTED = {int("7c00000000000000000000000000", 16),
          int("1bfc0003ff8407b800000000000000000007e00400001fff043200b00103a0c0002503030", 16)}


class Grammar:
    """Parse productions and independently reconstruct all inside values."""

    def __init__(self, e, path, score=629):
        self.e, self.score = e, score
        self.rows, self.groups = [], defaultdict(dict)
        self.rules, self.count = [], []
        for i, row in enumerate(read(path)):
            m, n = int(row["mask"], 16), int(row["named_count"])
            check(i == int(row["state"]) and 0 < m <= e.full and n > 0, "wrong state")
            links = set()
            if row["children"] == "-":
                key, value = (e.tips[m].profile, 0), 1
            else:
                key, value = None, 0
                for token in row["children"].split(","):
                    a, b = map(int, token.split("/"))
                    check(0 <= a < i and 0 <= b < i, "unordered DAG")
                    x, y = self.rows[a][0], self.rows[b][0]
                    check(x < y and not x & y and x | y == m, "wrong named partition")
                    actual = self.join(a, b)
                    check(key is None or actual == key, "changed parent price or mask")
                    check((a, b) not in links, "duplicate rule")
                    key = actual
                    value += self.count[a] * self.count[b]
                    links.add((a, b))
            check(key not in self.groups[m] and value == n, "duplicate profile or wrong count")
            self.groups[m][key] = i
            self.rows.append((m, *key))
            self.rules.append(links)
            self.count.append(n)
            if m == e.full:
                check(self.price(i, e.fitch.leaves[0], 0) == score, "wrong rooted score")
        check(e.full in self.groups and e.tips.keys() <= self.groups.keys(), "missing tips or root")
        self.roots = list(self.groups[e.full].values())
        self.total = sum(self.count[x] for x in self.roots)
        self.order = [i for m in sorted(self.groups) for i in self.groups[m].values()]
        self.check_outside()

    def join(self, a, b):
        _, x, u = self.rows[a]
        _, y, v = self.rows[b]
        p, z = self.e.fitch.join(x, y)
        return p, u + v + z

    def price(self, i, q, z):
        _, p, u = self.rows[i]
        return u + z + self.e.fitch.empty(p & q).bit_count()

    def check_outside(self):
        # Independent derivative for each state before context grouping.
        self.above = [0] * len(self.rows)
        for i in self.roots:
            self.above[i] = 1
        for i in reversed(self.order):
            check(self.above[i] > 0, "unreachable state")
            for x, y in self.rules[i]:
                self.above[x] += self.above[i] * self.count[y]
                self.above[y] += self.above[i] * self.count[x]
        self.hits = {m: sum(self.above[x] * self.count[x] for x in group.values())
                     for m, group in self.groups.items()}
        check(sum(self.hits.values()) == self.total * (2 * self.e.n - 1) and
              all(0 < n <= self.total for n in self.hits.values()), "lost named occurrences")

    def canonical(self):
        """Stable across state numbering, profile discovery and rule ordering."""
        order = sorted(self.order, key=self.rows.__getitem__)
        rank = dict(zip(order, range(len(order)), strict=True))
        digest = sha256()
        for i in order:
            m, p, c = self.rows[i]
            pairs = sorted((rank[a], rank[b]) for a, b in self.rules[i])
            digest.update(f"{m:x}\t{p:x}\t{c}\t{self.count[i]}\t{pairs}\n".encode())
        return digest.hexdigest()

    def contains(self, tree):
        def visit(t):
            i = self.groups.get(t.mask, {}).get((t.profile, t.cost))
            if i is None or not t.left:
                return i
            return i if (visit(t.left), visit(t.right)) in self.rules[i] else None
        return visit(tree) in self.roots

    def materialize(self, e, path, delta=None):
        """Use as many new rules as possible in one witness, then reparse."""
        choice, value = {}, Counter()
        for i in self.order:
            if self.rules[i]:
                value[i], choice[i] = max((value[a] + value[b] + int(bool(delta) and (a, b) in delta[i]),
                                            (a, b)) for a, b in self.rules[i])

        def build(i):
            if i not in choice:
                return e.tips[self.rows[i][0]]
            a, b = choice[i]
            return e.join(build(a), build(b))

        root = max(self.roots, key=value.__getitem__)
        t = build(root)
        check(self.contains(t) and e.score(t) == self.score, "materialization failed")
        e.verify({self.score: [proper(t)]})
        e.export(t, path)
        return value[root]

    def saturate(self):
        """Complete a frozen family of state types, using only existing named splits."""
        delta = [set() for _ in self.rows]
        tried = 0
        for m, group in self.groups.items():
            splits = {(self.rows[a][0], self.rows[b][0]) for i in group.values() for a, b in self.rules[i]}
            for l, r in splits:
                for a, b in product(self.groups[l].values(), self.groups[r].values()):
                    tried += 1
                    target = group.get(self.join(a, b))
                    if target is not None and (a, b) not in self.rules[target]:
                        delta[target].add((a, b))
        before = self.total
        for i in self.order:
            self.rules[i].update(delta[i])
            if self.rules[i]:
                self.count[i] = sum(self.count[a] * self.count[b] for a, b in self.rules[i])
        self.total = sum(self.count[i] for i in self.roots)
        check((self.total > before) == any(delta), "wrong saturation gain")
        self.check_outside()
        return tried, delta


def quotient(g, classes, path):
    """Rebuild the deterministic winner grammar and check every product."""
    groups = defaultdict(list)
    for i in g.order:
        groups[classes[i]].append(i)
    clades, count, rules, destination = {}, {}, {}, {}
    for rank, (key, states) in enumerate(groups.items()):
        check(key == rank, "unordered acceptance classes")
        span, = {g.rows[i][0] for i in states}
        clades[key] = span
        products = Counter((classes[a], classes[b]) for i in states for a, b in g.rules[i])
        for (x, y), width in products.items():
            check((x, y) not in destination and x < rank and y < rank, "ambiguous quotient")
            check(width == len(groups[x]) * len(groups[y]), "nonrectangular child class")
            destination[x, y] = rank
        count[key] = sum(count[x] * count[y] for x, y in products) if products else 1
        check(count[key] == sum(g.count[i] for i in states), "wrong class weight")
        rules[key] = sorted(products)
    root, = {classes[i] for i in g.roots}
    check(count[root] == g.total, "wrong winner count")
    # Check every named support numerator on the quotient.
    above, hits = Counter({root: 1}), Counter()
    for i in reversed(groups):
        hits[clades[i]] += count[i] * above[i]
        for a, b in rules[i]:
            above[a] += count[b] * above[i]
            above[b] += count[a] * above[i]
    check(hits == g.hits, "marked totals changed")
    if path:
        table(path, "state mask named_count children",
              ([i, f"{clades[i]:x}", count[i], ",".join(f"{a}/{b}" for a, b in rules[i]) or "-"]
               for i in groups))
    return len(destination)


def example(g, first, other, path):
    """Substitute one subtree while keeping the same named exterior."""
    e = g.e

    def build(i):
        if not g.rules[i]:
            return e.tips[g.rows[i][0]]
        a, b = min(g.rules[i])
        return e.join(build(a), build(b))

    a, b = build(first), build(other)
    while path:
        sibling, path = path
        tree = build(sibling)
        a, b = e.join(a, tree), e.join(b, tree)
    check(g.contains(a) and not g.contains(b) and e.score(a) == e.score(b) == g.score, "bad rejection")
    e.verify({g.score: [proper(a), proper(b)]})
    return a, b


def decisions(g, path=None, examples=None):
    """Propagate every accepting context with its exact exterior response.

    A predicate at the parent is pulled through a particular sibling state.
    The same named exterior may accept many hole states. Count it once.
    """
    context = defaultdict(Counter)
    ids = {m: list(group.values()) for m, group in g.groups.items()}
    bits = {i: 1 << j for group in ids.values() for j, i in enumerate(group)}
    context[g.e.full][g.e.fitch.leaves[0], 0, (1 << len(g.roots)) - 1] = 1
    traces = defaultdict(dict)
    traces[g.e.full][next(iter(context[g.e.full]))] = None
    stats = Counter()
    details = []
    classes = {}
    witnesses = []
    for m in sorted(ids, reverse=True):
        group = ids[m]
        exterior = context.pop(m)
        incoming = traces.pop(m, None)
        row = Counter()
        row["width"] = len(group)
        row["contexts"] = len(exterior)
        row["addresses"] = sum(exterior.values())
        row["trees"] = g.hits[m]
        row["universal"] = int(g.hits[m] == g.total)
        check(exterior and all(exterior.values()), "lost contexts")
        # Each sibling state at a fixed parent span uniquely identifies the
        # named binary split, the sibling response and the target hole.
        allowed = defaultdict(Counter)
        for i in group:
            for a, b in g.rules[i]:
                allowed[b][bits[i]] |= bits[a]
                allowed[a][bits[i]] |= bits[b]
        responses = []
        for (q, z, accepted), weight in exterior.items():
            prices = tuple(g.price(i, q, z) - g.score for i in group)
            check(all(not accepted & bits[i] or d == 0 for i, d in zip(group, prices, strict=True)),
                  "accepted cell lost its price")
            for i, d in zip(group, prices, strict=True):
                if not accepted & bits[i]:
                    row["rejected"] += 1
                    row["omitted_ties"] += int(d == 0)
                    row["cheaper"] += int(d < 0)
                    if not d and examples is not None and not examples:
                        first = next(v for v in group if accepted & bits[v])
                        examples.extend(example(g, first, i, incoming[q, z, accepted]))
            responses.append((accepted, prices, weight))
            for sibling, rule in allowed.items():
                target = 0
                for parent, projection in rule.items():
                    if parent & accepted:
                        target |= projection
                if target:
                    mask, p, u = g.rows[sibling]
                    h, d = g.e.fitch.join(q, p)
                    key = h, z + u + d, target
                    context[m ^ mask][key] += weight * g.count[sibling]
                    if examples is not None and not examples:
                        traces[m ^ mask].setdefault(key, (sibling, incoming[q, z, accepted]))
                    row["steps"] += 1

        # Distinguish winning topology sets from score equality. The
        # complement of a missing production carries a rejection symbol.
        pattern = []
        for i in group:
            pattern.append(tuple(bool(accepted & bits[i]) for accepted, _, _ in responses))
            n = sum(w for a, _, w in responses if a & bits[i])
            check(n == g.above[i], "outgoing derivative disagrees with contexts")
        row["classes"] = len(set(pattern))
        for i, answer in zip(group, pattern, strict=True):
            classes[i] = m, answer
        for a, b in combinations(range(len(group)), 2):
            row["pairs"] += 1
            lost_a = lost_b = d_ab = d_ba = square = 0
            left = right = "-"
            for k, (_, prices, w) in enumerate(responses):
                square += w * (prices[a] - prices[b]) ** 2
                if pattern[a][k] and not pattern[b][k]:
                    if not lost_a:
                        left = k
                    lost_a += w
                    d_ab += w * max(prices[b], 0)
                if pattern[b][k] and not pattern[a][k]:
                    if not lost_b:
                        right = k
                    lost_b += w
                    d_ba += w * max(prices[a], 0)
            row["equal"] += int(not lost_a and not lost_b)
            row["inclusion"] += int(bool(lost_a) != bool(lost_b))
            row["incomparable"] += int(bool(lost_a) and bool(lost_b))
            row["same_price"] += int(not square)
            row["same_accept_diff_price"] += int(not lost_a and not lost_b and square > 0)
            row["same_price_diff_accept"] += int(not square and (lost_a or lost_b) > 0)
            row["false_inclusion"] += int(not d_ab and lost_a > 0) + int(not d_ba and lost_b > 0)
            if path:
                witnesses.append((f"{m:x}", group[a], group[b], lost_a, lost_b, d_ab, d_ba,
                                  square, left, right))
        stats.update(row)
        details.append((m, row))
    check(not context and stats["pairs"] == stats["equal"] + stats["inclusion"] + stats["incomparable"],
          "unresolved predicate")
    names = {}
    for i in g.order:
        classes[i] = names.setdefault(classes[i], len(names))
    check(len(names) == stats["classes"], "wrong number of classes")
    if path:
        table(path.with_name(path.stem.removesuffix("-quotient") + "-directed.tsv"),
              "mask x y x_only y_only loss_xy loss_yx squared_gap witness_xy witness_yx", witnesses)
    stats["quotient_rules"] = quotient(g, classes, path)
    return stats, details
