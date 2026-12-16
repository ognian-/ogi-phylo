"""Recompute the sealed two-hop menus by repricing *all* NNI neighbors.

Also describe the overlap between proposals, independently of any suffix jobs.
"""

import argparse
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

import frontier_trials as ft
from frontier_actions import digest, read, require, table
from phase_refine import neighbors, score_function
from phase_tie_repair import rooted, snapshot
from survive_predict import read_rows


def encode(v):
    return sha256(repr(v).encode()).hexdigest()


def fuse(a, b, full):
    """Fitch sets as possible states on each side, including ties on a conflict."""
    r = a[0] & b[0]
    t = a[1] & b[1]
    d = full ^ (r | t)
    return r | d, t | d, d.bit_count()


def clash(a, b):
    return ((a[0] | a[1]) & ~((a[0] & b[0]) | (a[1] & b[1]))).bit_count()


class Check:
    def __init__(self, x):
        self.full = (1 << len(x["reference"])) - 1
        columns = zip(x["reference"], *x["leaves"].values(), strict=True)
        require(
            all(len(set(col)) <= 2 and set(col) <= set("ACGT") for col in columns),
            "expected complete biallelic observations",
        )
        self.names = {name: 1 << i for i, name in enumerate(sorted(x["leaves"]))}
        self.base = {}
        for name, row in x["leaves"].items():
            alt = sum(
                1 << j
                for j, (a, b) in enumerate(zip(row, x["reference"], strict=True))
                if a != b
            )
            self.base[name] = (self.full ^ alt, alt, 0)
        self.call = cache(self.subtree)
        self.bits = cache(self.nameset)
        self.four = score_function(x)

    def subtree(self, t):
        if isinstance(t, str):
            return self.base[t]
        a, b = map(self.call, t)
        r, m, d = fuse(a, b, self.full)
        return r, m, a[2] + b[2] + d

    def nameset(self, t):
        if isinstance(t, str):
            return self.names[t]
        return self.bits(t[0]) | self.bits(t[1])

    def groups(self, t):
        if not isinstance(t, str):
            yield self.bits(t)
            for x in t:
                yield from self.groups(x)

    def quote(self, t):
        ref, _, n = self.call(t)
        return n + (self.full ^ ref).bit_count()

    def strict(self, t):
        price = self.quote(t)
        old = set(self.groups(t))
        for w in neighbors(t):
            gain = price - self.quote(w)
            if gain > 0:
                (key,) = set(self.groups(w)) - old
                yield key, gain, w

    def boundary(self, t, key):
        require(key and (self.bits(t) & key) == key, "outside tips")
        out = self.full, 0
        while self.bits(t) != key:
            require(not isinstance(t, str), "not a clade")
            t, other = t if self.bits(t[0]) & key else t[::-1]
            out = fuse(out, self.call(other), self.full)[:2]
        return self.call(t)[:2], out


def differs(a, b):
    return (a[0] ^ b[0]) | (a[1] ^ b[1])


def matches(row, **vals):
    for k, v in vals.items():
        require(str(v) == row[k], (row["case"], k, v, row[k]))


def unique(data, *fields):
    keys = {tuple(row[k] for k in fields): row for row in data}
    require(len(keys) == len(data), "duplicate key")
    return keys


def audit_case(spec, status, p, a, r):
    case = spec["case"]
    src = Path(spec["snapshot"]) / "witness.pb"
    require(digest(src) == spec["literal"], "founder drift")
    t, basis, start = snapshot(src)
    matches(status, before=start)
    x = ft.data(f"literal-{spec['seed']}/{case}")
    expected = {
        tip.encode(): tuple(
            (i + 1, 1 << "ACGT".index(a))
            for i, (a, b) in enumerate(zip(sequence, x["reference"], strict=True))
            if a != b
        )
        for tip, sequence in x["leaves"].items()
    }
    require(basis == (x["reference"].encode(), expected), "alignment mismatch")

    def binary(x):
        return isinstance(x, str) or (len(x) == 2 and all(map(binary, x)))

    if not binary(t):
        matches(status, status="nonbinary", ties=0, eligible=0, paths=0, distinct=0)
        return [], []
    c = Check(x)
    require(start == c.quote(t) == c.four(t), "source price")
    direct = {k: gain for k, gain, _ in c.strict(t)}
    neutral = sorted({rooted(w) for w in neighbors(t) if c.quote(w) == start}, key=repr)
    total = 0
    terminals = set()
    pairs = defaultdict(list)
    records = []
    for i, base in enumerate(neutral):
        parent = f"p{i:03d}"
        first = sorted(c.strict(base))
        if not first:
            continue
        row = p.pop((case, parent))
        morph = differs(c.call(base), c.call(t))
        b0, b1, _ = c.call(base)
        matches(
            row,
            before=start,
            ties=len(neutral),
            status="offer",
            method=parent,
            firsts=len(first),
            neutral_ref=b0,
            neutral_alt=b1,
            mask_changed=morph.bit_count(),
            mask_ambiguous=(b0 & b1).bit_count(),
            sites=c.full.bit_length(),
        )
        ends = []
        count = 0
        novel = 0
        changed = 0
        signatures = []
        for key, gain, u in first:
            branch = a.pop((case, parent, str(key)))
            inside, outside = c.boundary(u, key)
            flip = differs(c.call(base), c.call(u))
            successors = []
            features = []
            for k, extra, w in sorted(c.strict(u)):
                inner, outer = c.boundary(w, k)
                data = r.pop((case, parent, str(key), str(k)))
                matches(
                    data,
                    reply_gain=extra,
                    reply_mask_ref=inner[0],
                    reply_mask_alt=inner[1],
                )
                tree = rooted(w)
                successors.append(
                    (start - gain - extra, repr(tree), tree, k, extra, inner)
                )
                features.append((k, extra, inner, outer))
            count += len(successors)
            if not successors:
                tree = rooted(u)
                successors.append((start - gain, repr(tree), tree, 0, 0, (0, 0)))
            _, _, _, k2, g2, mask2 = min(successors)
            ends.extend((cost, rep, tree) for cost, rep, tree, *_ in successors)
            matches(
                branch,
                gain=gain,
                novel=int(key not in direct),
                mask_ref=inside[0],
                mask_alt=inside[1],
                ambiguity=(inside[0] & inside[1]).bit_count(),
                parent_flip=flip.bit_count(),
                child_flip=flip,
                reply_count=len(features),
                reply_gain=g2,
                reply_split=k2,
                reply_mask_ref=mask2[0],
                reply_mask_alt=mask2[1],
            )
            novel += int(key not in direct)
            changed += int(key in direct and direct[key] != gain)
            pairs[key].append(
                (
                    inside,
                    outside,
                    gain,
                    gain + g2,
                    tuple((f[0], f[1]) for f in features),
                )
            )
            signatures.append(
                (
                    key,
                    gain,
                    gain + g2,
                    len(features),
                    inside,
                    flip,
                    outside,
                    tuple(features),
                )
            )
        best, _, winner = min(ends)
        unique_ends = {end[2] for end in ends}
        terminals.update(unique_ends)
        total += len(ends)
        matches(
            row,
            paths=len(ends),
            distinct=len(unique_ends),
            price=best,
            signature=encode(winner),
            replies=count,
        )
        for tag, tree, price in [("neutral", base, start), ("child", winner, best)]:
            file = Path(row[tag])
            require(
                digest(file) == row[tag + "_sha"]
                and snapshot(file) == (tree, basis, price)
                and c.four(tree) == price,
                "literal or four-state price",
            )
        records.append(
            {
                "case": case,
                "parent": parent,
                "firsts": len(first),
                "novel": novel,
                "changed_gain": changed,
                "price": best,
                "child": encode(winner),
                **{
                    name: encode([s[:n] for s in signatures])
                    for name, n in [
                        ("split", 1),
                        ("priced", 3),
                        ("count", 4),
                        ("inside", 5),
                        ("flip", 6),
                        ("outside", 7),
                        ("full", 8),
                    ]
                },
            }
        )
    matches(
        status,
        status="offer" if records else "empty",
        ties=len(neutral),
        eligible=len(records),
        distinct=len(terminals),
        paths=total,
    )
    profiles = []
    for key, vals in sorted(pairs.items()):
        stats = Counter()
        for (u, v, g, h, e), (x, y, j, k, f) in combinations(vals, 2):
            stats["pairs"] += 1
            stats["inside"] += u != x
            stats["outside"] += v != y
            stats["hard_in"] += clash(u, x) > 0
            stats["hard_out"] += clash(v, y) > 0
            stats["first_gain"] += g != j
            stats["best_gain"] += h != k
            stats["reply_keys"] += tuple(i[0] for i in e) != tuple(i[0] for i in f)
            stats["reply_costs"] += e != f
        profiles.append(
            {
                "case": case,
                "split": key,
                "count": len(vals),
                "novel": int(key not in direct),
                **{
                    name: stats[name]
                    for name in (
                        "pairs",
                        "inside",
                        "outside",
                        "hard_in",
                        "hard_out",
                        "first_gain",
                        "best_gain",
                        "reply_keys",
                        "reply_costs",
                    )
                },
            }
        )
    return records, profiles


def process(q, phase, check):
    root = q / "temporal"
    panel = q if phase == "fresh" else q.parent / "atg-resume.GAZBbePV"
    cases = read_rows(panel / "policy/roster.tsv")

    def key(name, *fields):
        return unique(read_rows(root / phase / f"{name}.tsv"), "case", *fields)

    status = key("cases")
    p = key("parents", "parent")
    a = key("arcs", "parent", "split")
    r = key("replies", "parent", "split", "reply_split")
    profiles = []
    records = []
    for row in cases:
        ids, geometry = audit_case(row, status.pop((row["case"],)), p, a, r)
        records.extend(ids)
        profiles.extend(geometry)
    require(not any((status, p, a, r)), "unreachable entries")
    for name, rows in [("signatures", records), ("overlap", profiles)]:
        table(root / f"{phase}-{name}.tsv", rows, check)
    print(phase, "parents", len(records), "columns", len(profiles), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("q", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for path, pin in read(args.q / "temporal/lock.json").items():
        require(digest(Path(path)) == pin, "changed " + path)
    for cohort in ["prior", "fresh"]:
        process(args.q, cohort, args.check)
