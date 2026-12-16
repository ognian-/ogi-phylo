"""Reprice each proposed clique solution over the three native residual moduli."""

import argparse
import json
from collections import defaultdict
from fractions import Fraction
from math import ceil
from pathlib import Path
from unittest.mock import patch

import adapt_pack as pack
import phase_points as points
from phase_points_cliques import codes, fitch


def restore(root, name):
    folder, pin = pack.prior.COLD[name]
    path = root / folder
    path_proof = path / "certify.stdout"
    h, rows = points.receipt(points.read(path_proof, pin).decode())
    base, bank = points.ordinary(path / "source.pb", path_proof, h, rows)
    native = pack.Native(name, root / "atg-adapt.WyorJsxv/separate/runner")
    original = codes(native)
    by = defaultdict(list)
    for rec in rows["topology_certify_structural_site"]:
        by[rec["block"]].append(rec["site"])
    for k, sites in by.items():
        seen = set()
        for rank, word in enumerate(
            zip(*(original[i - 1] for i in sites), strict=True)
        ):
            if word not in seen:
                bank["b", k][0][k, rank] = -1
                seen.add(word)
    cache = {}

    def decode(kind, j):
        if kind == "q":
            ranks, terms = j
            key = kind, (tuple(ranks), tuple(map(tuple, terms)))
            if key not in bank:
                scores = []
                for site, weight in terms:
                    ids = {}
                    word = tuple(
                        ids.setdefault(original[site - 1][r], 1 << len(ids))
                        for r in (*ranks, -1)
                    )
                    if word not in cache:
                        cache[word] = fitch(word)
                    scores.append(cache[word].astype("int64") * weight)
                bank[key] = dict(terms), int(sum(scores).min())
        elif kind == "m":
            groups, h = j
            labels = tuple(sorted((b, r) for b, ranks in groups for r in ranks))
            key = kind, (labels, h)
            bank[key] = dict.fromkeys(labels, 1), h
        elif kind == "g":
            div, items = j
            terms = tuple((decode(k, i), m) for k, i, m in items)
            key = kind, (div, terms)
            bank[key] = pack.hr.cg(bank, div, terms)
        else:
            key = kind, j
            points.require(key in bank, "missing primitive")
        return key

    return base, bank, decode


def best_charge(base, rows, decode, obj):
    m = {decode(k, index): Fraction(n, d) for k, index, n, d in obj["terms"]}
    z, *state = points.hybrid.exact(base, {k: (*rows[k], v) for k, v in m.items()})
    points.require(z == Fraction(obj["total"]), "exact mass mismatch")
    charges = {}
    for p in (2, 3, 5):
        try:
            charges[p] = points.hybrid.mod_extra(*state, p, cap=4096)[0]
        except OverflowError:
            pass
    bonus, prime = max([(Fraction(0), 0), *((v, p) for p, v in charges.items() if v)])
    return z, bonus, prime


def run(args, name):
    base, bank, decode = restore(points.hybrid.ARCHIVE, name)
    best = None
    for p in sorted((args.source / name).glob("round-*.json")):
        obj = json.loads(p.read_bytes())
        z, bonus, prime = best_charge(base, bank, decode, obj)
        print(name, p.name, z, bonus, prime, ceil(z + bonus), flush=True)
        if best is None or z + bonus > best[0]:
            best = z + bonus, p, prime, bonus
    total, p, prime, bonus = best
    obj = json.loads(p.read_bytes())
    folder = args.out / name
    folder.mkdir(parents=True)
    (args.out / "logs").mkdir(exist_ok=True)
    (folder / "owner.txt").write_text(p.name + "\n")
    attach = pack.native_hybrid.attach

    def add(raw, proof):
        return attach(raw, proof, prime, bonus)

    with patch.object(pack.native_hybrid, "attach", add):
        pack.publish(args, name, obj, ceil(total))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    args = parser.parse_args()
    for name in args.cases:
        run(args, name)


if __name__ == "__main__":
    main()
