"""Discover conflicting tight block events and check their transfer to signed d10 domains.

A row is licensed by the complete projected families, independently of the
price optimizer. The search picks a small library on earlier signed domains.
A fresh affine price certificate is mandatory at each recipient.
"""
import argparse
from collections import Counter
import csv
from functools import lru_cache
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, masks, pin, records, table
from a19_repack_branch import CHILD, ledger
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, canonical, parse_terms, terms

FIELDS = "box piece path panel active numerator denominator strict pivots packing"
INDEX = "rank left right uses total_price"
LIBRARY = 512
SEEDS = 12


def wave8(root):
    pin(root / "leaves-8.tsv", "33fc8ebbbe589d8dbe6dd8cff7c6486a69e568b3a0ba8272fe1e3a1b33d7479e")
    return ledger(root, 8)


class Atlas:
    """An event's tight trees must contain one of the recorded cut sets."""
    def __init__(self, bank):
        self.b = bank
        self.groups = dict(bank.families)
        self.offset = len(bank.rows)

        def encode(trees):
            result = []
            for group in trees:
                for x in sorted(group):
                    if x not in bank.bit:
                        bank.bit[x] = 1 << len(bank.bit)
                result.append(sum(bank.bit[x] for x in group))
            return result

        for i in bank.copies:
            self.groups[-i] = encode(bank.proof.single[i])
        for k, j in bank.upgrade.items():
            self.groups[j] = encode(bank.proof.block[k][-1])
        bank.rule.cache_clear()
        self.masks = {v: x for x, v in bank.bit.items()}
        self.indices = {}
        self.visits = 0

    def event(self, i):
        if i < 0:
            return ((-i, 1),), 0
        return self.b.rows[i]

    def combined(self, i, j):
        check(i in self.groups and j in self.groups and i < j, "foreign projection")
        a, u = self.event(i)
        b, v = self.event(j)
        # Keep a repeated site's multiplicity when supports overlap.
        return canonical(Counter(dict(a)) + Counter(dict(b))), u+v

    @lru_cache(maxsize=65536)
    def decode(self, code):
        result = []
        while code:
            bit = code & -code
            result.append(self.masks[bit])
            code -= bit
        return tuple(result)

    @lru_cache(maxsize=65536)
    def kills(self, group):
        bad = 0
        for x in self.decode(group):
            bad |= self.b.rule(x)
        return bad

    def select(self, cond, point, threshold=1):
        """Floating point affects which joint rows are tried, never their validity."""
        live = []
        for j, choices in self.groups.items():
            if j in cond.raised:
                continue
            body, rhs = self.event(j)
            slack = sum(point[k]*v for k, v in body)-rhs
            if slack >= 1-1e-7:
                continue
            feasible = [x for x in choices if not (x & cond.drop)]
            if feasible:
                live.append((slack, j, feasible))
        live.sort()
        result = []
        for index, (s, i, left) in enumerate(live):
            if s >= threshold/2:
                break
            reject = [self.kills(y) for y in left]
            for t, j, right in live[index+1:]:
                if s+t >= threshold-1e-7:
                    break
                self.visits += 1
                if all(x & z for x in reject for z in right):
                    result.append((min(i, j), max(i, j)))
        return sorted(result)

    def transfer(self, cond):
        """Recompute every conflict in the new domain. Unknown stays uncharged."""
        options, bad = {}, {}
        for j in self.sources:
            options[j] = [x for x in self.groups[j] if not (x & cond.drop)]
        active = []
        for ordinal, (i, j) in self.indices.items():
            if not options[i] or not options[j]:
                continue  # the unary row suffices
            if i not in bad:
                bad[i] = [self.kills(g) for g in options[i]]
            if all(x & z for x in bad[i] for z in options[j]):
                active.append(ordinal)
        cond.raised.update(active)
        return len(active)

    def install(self, root):
        for rank, r in enumerate(records(root / "pool.tsv", INDEX.split())):
            i, j = int(r["left"]), int(r["right"])
            check(rank == int(r["rank"]) < LIBRARY and (i, j) not in self.indices.values(),
                  "invalid joint library")
            self.indices[len(self.b.rows)] = (i, j)
            self.b.rows.append(self.combined(i, j))
        self.sources = sorted({i for pair in self.indices.values() for i in pair})

    def prove(self, cond, ordinal):
        """Literal clade proof for a paid term, without the discovery bitsets."""
        return self.conflict(cond, *self.indices[ordinal])

    def conflict(self, cond, i, j):
        # A clade can occur in hundreds of spanning trees. Cache only the
        # literal comparisons, separately from the discovery bitsets.
        return self._literal(i, j, frozenset(cond.need), frozenset(cond.ban))

    @lru_cache(maxsize=16384)
    def _literal(self, i, j, need, ban):
        def feasible(k):
            return [self.decode(x) for x in self.groups[k]
                    if all(z not in ban and self._compatible(z, need) for z in self.decode(x))]

        left, right = feasible(i), feasible(j)
        return bool(left and right and all(any(not self._compatible(x, b) for x in a)
                                          for a in left for b in right))

    @staticmethod
    @lru_cache(maxsize=262144)
    def _compatible(x, clades):
        return not any(crosses(x, y) for y in clades)


def discover(atlas, panel, root):
    """Reuse only positively priced rows on the largest previous domains."""
    from a19_repack_fit import Fit
    usage, prices = Counter(), Counter()
    b = atlas.b
    output = []
    for key in sorted(panel, key=lambda x: (-panel[x][2], x))[:SEEDS]:
        n, a, _, _ = panel[key]
        cond = Conditions(b, n, a)
        cond.strengthen()
        f = Fit(b, "trees")
        added = []
        for step in range(3):
            num, den, weights = f.fit(cond)
            output.append((*key, step, len(added), atlas.visits, f.moves, num, den))
            if num > CAP*den or step == 2:
                break
            extra = sorted(set(atlas.select(cond, f.point))-set(added))
            if not extra:
                break
            f.add([(body, rhs+1) for body, rhs in (atlas.combined(*e) for e in extra)])
            added.extend(extra)
        for k, value in weights.items():
            if k >= atlas.offset:
                edge = added[k-atlas.offset]
                prices[edge] += value
                usage[edge] += 1
        print("discovery", key, num/den, len(added), len(prices), flush=True)
    order = sorted(prices, key=lambda x: (-usage[x], -prices[x], x))[:LIBRARY]
    table(root / "discovery.tsv", "box piece path step rows candidate_pairs pivots numerator denominator", output)
    table(root / "pool.tsv", INDEX, [(k, *x, usage[x], prices[x]) for k, x in enumerate(order)])


def apply(atlas, data, root, validate, cap):
    b = atlas.b
    if not validate:
        from a19_repack_fit import Fit
        baseline = Fit(b, "trees")
    atlas.install(root)
    if not validate:
        # The old 'trees' level ends before installation of this library.
        joint = Fit(b, "trees", rows=list(b.rows))
        check(joint.size == len(b.rows) > baseline.size == atlas.offset, "missing joint rows")
        out = (root / "transfer.tsv").open("w", newline="")
        writer = csv.writer(out, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS.split())
    else:
        source = records(root / "transfer.tsv", FIELDS.split())
    survivors = dict(data)
    scores = Counter()
    keys = sorted(data, key=lambda x: (-data[x][2], x))[:cap]
    for index, key in enumerate(keys, 1):
        need, ban, mass, cells = data[key]
        cond = Conditions(b, need, ban)
        cond.strengthen()
        active = 0
        decisions = []
        for arm in ("base", "joint"):
            if arm == "joint":
                active = atlas.transfer(cond)
            head = (*key, arm, active)
            if validate:
                r = next(source)
                check(list(r.values())[:5] == list(map(str, head)), "wrong transfer address or activation")
                weights = parse_terms(r["packing"])
                for ordinal in weights.keys() & atlas.indices.keys():
                    check(arm == "joint", "library used by direct control")
                    check((ordinal in cond.raised) == atlas.prove(cond, ordinal), "unproved projection pair")
                strict = verify(b, cond, r, atlas.offset if arm == "base" else len(b.rows))
                moves = int(r["pivots"])
                check(moves >= 0, "negative work")
            else:
                fit = baseline if arm == "base" else joint
                num, den, weights = fit.fit(cond)
                strict = num > CAP*den
                moves = fit.moves
                writer.writerow((*head, num, den, int(strict), moves, terms(weights)))
            decisions.append(strict)
            scores[arm, "work"] += moves
            scores[arm, "strict"] += strict
            if strict:
                scores[arm, "mass"] += mass
        if any(decisions):
            del survivors[key]
        if index % 100 == 0:
            print("priced", index, "direct", scores["base","strict"], "joint", scores["joint","strict"],
                  "remaining", len(survivors), flush=True)
    if validate:
        check(next(source, None) is None, "foreign transfer rows")
        table(root / "survivors.tsv", CHILD, ((*k, m, c, masks(need), masks(ban))
              for k, (need, ban, m, c) in sorted(survivors.items())))
        prior = sum(t[2] for t in data.values())
        table(root / "d10-coupled.tsv", "method tried rows pivots strict mass", [
            (arm, len(keys), atlas.offset if arm=="base" else len(b.rows), scores[arm,"work"],
             scores[arm,"strict"], prior-scores[arm,"mass"]) for arm in ("base", "joint")])
        total = sum(v[2] for v in survivors.values())
        table(root / "d10-survivors.tsv", "incoming tried excluded retained boxes mass max_cells", [
            (len(data), len(keys), len(data)-len(survivors), len(survivors), len({k[0] for k in survivors}),
             total, max((t[3] for t in survivors.values()), default=0))])
        print("retained", len(survivors), total/prior)
    else:
        out.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--mode", choices=["learn","fit","verify"], required=True)
    parser.add_argument("--limit", type=int, default=2048)
    args = parser.parse_args()
    check(args.limit > 0, "invalid limit")
    atlas = Atlas(Bank(args.data))
    if args.mode == "learn":
        source = args.data / "larch3-A19-B19.eMcgLgLA/preserve"
        pin(source / "leaves-7.tsv", "1ccadd7b672f0b34bf2eb8e59444f9e7c69eb32a2aa31fb9bc9525e6e5dab27e")
        discover(atlas, ledger(source, 7), args.work)
    else:
        apply(atlas, wave8(args.work), args.work, args.mode == "verify", args.limit)


if __name__ == "__main__":
    main()
