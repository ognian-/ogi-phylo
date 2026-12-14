"""Exact mixed site and genotype certificate replay for the pinned structural panel."""

import argparse
import json
import subprocess
import tempfile
from collections import Counter, defaultdict
from fractions import Fraction as Q
from hashlib import sha256
from itertools import product
from math import ceil, lcm
from pathlib import Path

import incidence
import residue

HERE = Path(__file__).resolve().parent
ARCHIVE = HERE.parents[2] / "ogi-phylo-results"
SUMMARY = "1b5428f648de32ebf040f77d4fcb8356de2c21238c57d7899558c87d04fa5e84"
BINARY = "7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c"
PANEL = ("d1", "d2", "d3", "d4", "d6", "d7", "d8", "d10")


def verify_native(archive, folder, h):
    """Check all the underlying native rows, including unselected weighted rows."""
    binary = archive / "topology-certify.lD1gEaw1/release/larch3"
    assert sha256(binary.read_bytes()).hexdigest() == BINARY
    script = 'load(S,"source.pb");\ntopology_verify(S,"certify.stdout",120000000000,4294967296,120000);\n'
    with tempfile.TemporaryDirectory() as work:
        path = Path(work) / "check.l3"
        path.write_text(script)
        out = subprocess.run(
            [binary, "--workers", "1", "--script-mode", "submission", "--script", path],
            cwd=folder,
            capture_output=True,
            check=True,
            text=True,
        )
    (line,) = [s for s in out.stdout.splitlines() if s.startswith("topology_verify S ")]
    result = dict(x.split("=", 1) for x in line.split()[2:])
    assert result["status"] == "verified" and result["accepted"] == "1"
    for endpoint in ("lower_bound", "upper_bound"):
        assert int(result[endpoint]) == h[endpoint]


class Ledger:
    """A variable is either an original site s, or a pair (block, observed label)."""

    def __init__(self, name, archive=ARCHIVE, native=False):
        if not __debug__:
            raise RuntimeError("Enable assertions for the exact checker")
        panel = (
            archive.resolve() / "topology-native-port.XbBPZMJT/panel-private-qualified"
        )
        raw = (panel / "summary.json").read_bytes()
        assert sha256(raw).hexdigest() == SUMMARY
        (case,) = [c for c in json.loads(raw)["cases"] if c["dataset"] == name]
        folder = panel / name
        h, data, codes, self.pairs, _ = incidence.partition(folder, case)
        self.name = name
        self.header = h
        if native:
            verify_native(archive.resolve(), folder, h)
        _, weights, _, _, digest = residue.read_receipt(folder / "certify.stdout")
        assert digest == case["native"]["receipt"]["sha256"]
        self.cols = list(map(incidence.bits, codes))
        self.owners = defaultdict(list)
        for link in data["topology_certify_structural_site"]:
            self.owners[link["block"]].append(link["site"])
        self.single = {}
        for i, sites in self.owners.items():
            for j, s in enumerate(sites):
                # incidence.partition uses the receipt traversal's lane order.
                self.single[s] = len({(x >> (4 * j)) & 15 for x in codes[i]}) - 1
        self.base = sum(self.single.values())
        assert (
            len(self.single) == h["active_sites"] and self.base == h["distinct_floor"]
        )
        blocks = data["topology_certify_structural_block"]
        self.surplus = {
            i: blocks[i]["lower"] - sum(self.single[s] for s in sites)
            for i, sites in self.owners.items()
        }
        assert min(self.surplus.values()) >= 0
        self.rows = {("w", i): v for i, v in weights.items() if v[1]}
        for k, c in enumerate(data["topology_certify_structural_clause"]):
            # x_i >= a OR x_j >= b implies x_i/a + x_j/b >= 1.
            row, debit = {}, Q(1)
            assert c["left"] != c["right"]
            for tag in ("left", "right"):
                i = c[tag]
                coeff = Q(1, c[tag + "_debit"])
                assert coeff > 0
                debit += self.surplus[i] * coeff
                for s in self.owners[i]:
                    row[s] = coeff
            self.rows["c", k] = row, debit
        for i, excess in self.surplus.items():
            row = dict.fromkeys(self.owners[i], 1)
            row.update({(i, j): -1 for j in range(len(self.cols[i][1]))})
            self.rows["b", i] = row, excess
        self.representatives = []
        for packed, masks in self.cols:
            self.representatives.append([(v & -v).bit_length() - 1 for v in masks])

    def localized(self, groups, debit):
        """Reconstruct the induced tuple support and check an offered nullity."""
        assert type(debit) is int and debit > 0
        ids = {}
        for i, tips in groups:
            assert type(i) is int and 0 <= i < len(self.cols) and i not in ids
            assert tips and sorted(set(tips)) == sorted(tips)
            packed, _ = self.cols[i]
            assert all(
                type(t) is int
                and 0 <= t < len(packed)
                and self.representatives[i][packed[t]] == t
                for t in tips
            )
            ids[i] = {packed[t] for t in tips}
        assert len(ids) >= 2
        keep = [
            t
            for t in range(len(self.cols[0][0]))
            if all(self.cols[i][0][t] in labels for i, labels in ids.items())
        ]
        cols = [[self.cols[i][0][t] for t in keep] for i in ids]
        # Independent sparse GF(2) elimination of one-hot columns, with duplicate
        # named tuples removed. Unused labels only spend additional capacity.
        pivots = {}
        for key in sorted(set(zip(*cols, strict=True))):
            v = set(enumerate(key))
            while v:
                pivot = min(v)
                if pivot not in pivots:
                    pivots[pivot] = v
                    break
                v ^= pivots[pivot]
        assert len(set(zip(*cols, strict=True))) - len(pivots) >= debit
        support = tuple(sorted((i, j) for i, labels in ids.items() for j in labels))
        return support

    def decode(self, proof, allow_round=True):
        selected = {}
        for kind, idx, n, d in proof:
            assert all(type(v) is int and v > 0 for v in (n, d))
            if kind == "m":
                groups, debit = idx
                key = kind, self.localized(groups, debit)
                row = dict.fromkeys(key[1], 1), debit
            elif kind == "g":
                assert allow_round
                divisor, terms = idx
                assert type(divisor) is int and divisor > 1 and terms
                inputs = self.decode(
                    [[k, x, m, 1] for k, x, m in terms], allow_round=False
                )
                # Round each coefficient upward, including negative occurrence
                # coefficients. All site and occurrence variables are integral.
                coeff = Counter()
                target = Q(0)
                for a, r, m in inputs.values():
                    scale = lcm(r.denominator, *(v.denominator for v in a.values()))
                    assert 0 < m < divisor
                    factor = Q(scale, divisor) * m
                    target += factor * r
                    for v, c in a.items():
                        coeff[v] += factor * c
                row = {k: ceil(x) for k, x in coeff.items() if ceil(x)}, ceil(target)
                key = kind, divisor, json.dumps(terms)
            else:
                assert kind in ("b", "c", "w") and type(idx) is int and idx >= 0
                key = kind, idx
                row = self.rows[key]
            assert key not in selected
            selected[key] = *row, Q(n, d)
        return selected


def exact(base, selected):
    """Return exact objective, residual prices, scaled slack prices and congruence rows."""
    loads = Counter()
    cols, target, slacks = defaultdict(dict), {}, []
    total = Q(base)
    for i, (row, rhs, mass) in enumerate(selected.values()):
        assert mass > 0 and row and rhs >= 0
        total += mass * rhs
        scale = lcm(rhs.denominator, *(v.denominator for v in row.values()))
        target[i] = int(scale * rhs)
        for key, coeff in row.items():
            cols[key][i] = int(scale * coeff)
            loads[key] += mass * coeff
        slacks.append(({i: -1}, mass / Q(scale)))
    prices = {key: int(type(key) is int) - value for key, value in loads.items()}
    assert min(prices.values()) >= 0, "site or occurrence capacity exceeded"
    return total, prices, slacks, cols, target


def mod_extra(prices, slacks, cols, target, p, cap=4096):
    def mod(v):
        return {i: x % p for i, x in v.items() if x % p}

    system = [(mod(v), w) for v, w in slacks]
    system.extend((mod(v), prices[key]) for key, v in cols.items())
    return residue.trellis(system, mod(target), p, cap)


def replay(ledger, proof, primes):
    selected = ledger.decode(proof["terms"])
    total, prices, slacks, cols, target = exact(ledger.base, selected)
    assert total == Q(proof["total"])
    remainder = ceil(total) - total
    forced = sum(prices.get(s, 1) > remainder for s in ledger.single)
    occurrences = sum(
        price > remainder for key, price in prices.items() if type(key) is tuple
    )
    tight = sum(price > remainder for _, price in slacks)
    best = total
    result = []
    for p in primes:
        try:
            extra, peak = mod_extra(prices, slacks, cols, target, p)
            best = max(best, total + extra)
            result.append(f"{p}={extra}@{peak}")
        except OverflowError:
            result.append(f"{p}=open")
    assert ceil(best) <= ledger.header["upper_bound"]
    print(
        ledger.name,
        total,
        ceil(total),
        forced,
        occurrences,
        tight,
        *result,
        ceil(best),
        flush=True,
    )


def controls():
    """Exhaust rooted three-tip binary trees and binary ancestral assignments with fixed UA."""
    # B = coordinates {0,1}, C = coordinate {2}. The singleton, block and
    # pair tests are evaluated on every assignment, even nonminimal ones.
    count = 0
    scoped = []
    for leaves in product(range(8), repeat=3):
        data = (0, *leaves)
        base = [len({(v >> s) & 1 for v in data}) - 1 for s in range(3)]
        labels = [{v & mask for v in data} for mask in (3, 4)]
        d = max(0, len(labels[0]) - 1 - sum(base[:2]))
        rank = incidence.nullity(
            [incidence.bits([v & mask for v in data]) for mask in (3, 4)]
        )
        pair = int(len({v & 5 for v in data}) == 4)
        for a in range(3):
            for root, cherry in product(range(8), repeat=2):
                arcs = [(0, root), (root, leaves[a]), (root, cherry)]
                arcs += [(cherry, leaves[j]) for j in range(3) if j != a]
                extra = [
                    sum(((u ^ v) >> s) & 1 for u, v in arcs) - base[s] for s in range(3)
                ]
                assert min(extra) >= 0 and extra[0] + extra[2] >= pair
                observed = []
                for mask, eligible in zip((3, 4), labels, strict=True):
                    arrivals = sum(
                        1 for u, v in arcs if (u ^ v) & mask and v & mask in eligible
                    )
                    observed.append(1 + arrivals - len(eligible))
                assert min(observed) >= 0 and sum(observed) >= rank
                assert sum(extra[:2]) - observed[0] >= d and extra[2] >= observed[1]
                # Half of the site row and half of the two bridges + incidence.
                assert 2 * sum(extra) >= pair + d + rank
                if leaves == (1, 2, 3) and a == 0:
                    scoped.append([base[i] + extra[i] for i in range(2)])
                count += 1
    assert min(map(sum, scoped)) == 3 and sum(map(min, zip(*scoped))) + 1 == 4
    bridge = ({1: 1, (0, 0): -1}, 0, Q(1))
    row = ({1: 1}, 1, Q(1))
    for bad in [{0: bridge, 1: row}, {0: ({(0, 0): 1}, 1, Q(1))}]:
        try:
            exact(0, bad)
        except AssertionError:
            continue
        raise AssertionError("an invalid load was accepted")
    print(
        count, "tiny tree assignments, scoped counterexample and bad capacities checked"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    parser.add_argument("--proof", type=Path, default=HERE / "hybrid.json")
    parser.add_argument(
        "--native", action="store_true", help="also run the archived verifier"
    )
    parser.add_argument("--no-primes", action="store_true")
    parser.add_argument("names", nargs="*")
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError("Enable assertions")
    controls()
    proofs = json.loads(args.proof.read_text())
    print("case rational ceil sites0 occurrences0 tight_rows mod_extra@peak floor")
    for name in args.names or PANEL:
        replay(
            Ledger(name, args.archive, args.native),
            proofs[name],
            () if args.no_primes else (2, 3, 5),
        )


if __name__ == "__main__":
    main()
