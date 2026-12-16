"""Reconstruct every price and integer survivor without the search solvers."""

import argparse
import json
from fractions import Fraction
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import construct_points as c
from flow_records import require
from flow_shape_check import sankoff
from response_proof import combine


def canonical(obj):
    return json.loads(c.pack.encode(obj))


def unkey(kind, index):
    if kind == "q":
        ranks, terms = index
        index = tuple(ranks), tuple(map(tuple, terms))
    elif kind == "g":
        div, items = index
        index = div, tuple((unkey(k, j), m) for k, j, m in items)
    elif kind == "m":
        groups, h = index
        index = tuple(sorted((i, r) for i, rs in groups for r in rs)), h
    else:
        require(kind in ("w", "b", "c"), "primitive")
    k = kind, index
    return k


def observations(name):
    spec = c.points.specs(c.ROOT)[name]
    source = c.ROOT / spec["lower_owner"] / "source.pb"
    graph = c.points.native(source)
    raw, *_ = c.points.parse_tree(graph)
    return [dict(row) for _, row in sorted(raw.items())], [
        1 << b"ACGT".index(v) for v in graph.reference.upper()
    ]


def price(k, obs, ref, cache):
    ranks, factors = k[1]
    require(tuple(sorted(set(ranks))) == ranks and 4 <= len(ranks) <= 7, "ranks")
    require(0 <= ranks[0] and ranks[-1] < len(obs), "tip domain")
    a = dict(factors)
    require(tuple(sorted(a.items())) == factors and 2 <= len(a) <= 64, "factors")
    scores = []
    for i, v in factors:
        require(1 <= i <= len(ref) and 0 < v <= 65535, "site domain")
        ids = {}
        code = tuple(obs[r].get(i, ref[i - 1]) for r in ranks) + (ref[i - 1],)
        word = tuple(ids.setdefault(x, len(ids)) for x in code)
        if word not in cache:
            costs = sankoff([[x] for x in word[:-1]], [word[-1]])[:, 0]
            cache[word] = costs.astype("int32") - len(ids) + 1
        scores.append(cache[word] * v)
    rhs = int(sum(scores).min())
    require(rhs > 0, "empty projection")
    return a, rhs


def add(rows, delta, obs, ref, cache):
    new = {}
    for kind, j in delta:
        k = unkey(kind, j)
        require(k not in rows and k not in new, "duplicate delta")
        if kind == "q":
            new[k] = price(k, obs, ref, cache)
        else:
            require(kind == "g", "unexpected new primitive")
            d, terms = k[1]
            require(all(t[0] != "g" for t, _ in terms), "nested cuts")
            new[k] = combine(d, terms, rows | new)
    rows.update(new)
    return new


def check_panel(bank, goal, entries):
    panel = [c.points.decode(row) for row in entries]
    require(len({c.key(p) for p in panel}) == len(panel) <= 64, "duplicate points")
    for p in panel:
        c.check(bank, goal, p)
    return panel


def verify(args, name):
    folder = args.out / name
    sites, base, lower, rows, masses, point = c.restore(name)
    obs, ref = observations(name)
    cache = {}
    start = json.loads((folder / "start.json").read_bytes())
    best = canonical(c.charge(rows, base, masses))
    require(
        start["proof"] == best and lower == best["endpoint"] == start["start"], "start"
    )
    require(
        sites == start["sites"]
        and base == start["base"]
        and len(rows) == start["rows"],
        "start bank",
    )
    bank = c.scaled(rows)
    old = check_panel(bank, lower - base, start["points"])
    require(old and old[0] == point, "start point")
    owner = "start"
    paths = sorted(folder.glob("round-*.json"), key=lambda p: int(p.stem.split("-")[1]))
    for i, path in enumerate(paths):
        require(old, "continued after unresolved step")
        entry = json.loads(path.read_bytes())
        require(entry["round"] == i, "step")
        extra = add(rows, entry["delta"], obs, ref, cache)
        require(
            len(rows) == entry["rows"]
            and len(extra) == entry["chosen"] + entry["cuts"],
            "intake",
        )
        delta = c.scaled(extra)
        bank.update(delta)
        survivors = [p for p in old if all(c.slack(r, p) >= 0 for r in delta.values())]
        panel = check_panel(bank, lower - base, entry["points"])
        stats = entry["repair"]
        require(
            stats["carried"] == len(survivors) and len(panel) == stats["count"],
            "panel count",
        )
        require(all(p in panel for p in survivors), "missing survivor")
        for tag in ("plain", "joint"):
            obj = entry[tag]
            m = {unkey(k, j): Fraction(n, d) for k, j, n, d in obj["terms"]}
            if tag == "plain":
                require(not any(k in extra and k[0] == "g" for k in m), "premature cut")
            require(
                canonical(c.charge(rows, base, m)) == obj
                and entry[tag + "_total"] == obj["total"],
                "cost",
            )
            if c.score(obj) > c.score(best):
                best, owner = obj, f"round-{i}/{tag}"
        require(
            entry["carried_proof"] == owner
            and entry["endpoint"] == entry["joint"]["endpoint"]
            and entry["bonus"] == entry["joint"]["bonus"],
            "proof choice",
        )
        old = panel
        tight_sets = {tuple(c.slack(r, p) == 0 for r in bank.values()) for p in panel}
        print(
            name,
            i,
            len(bank),
            len(panel),
            best["endpoint"],
            "tight sets",
            len(tight_sets),
            flush=True,
        )
    require(paths and owner == (folder / "owner.txt").read_text().strip(), "owner")
    with TemporaryDirectory() as d:
        out = Path(d)
        (out / name).mkdir()
        (out / "logs").mkdir()
        c.publish(SimpleNamespace(out=out, binary=args.binary), name, best)
        for f in ("source.pb", "proof.txt"):
            require((folder / f).read_bytes() == (out / name / f).read_bytes(), f)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--binary", type=Path, default=c.PRIOR / "final/install/bin/larch3"
    )
    parser.add_argument("--cases", nargs="+", choices=c.CASES, default=c.CASES)
    args = parser.parse_args()
    for name in args.cases:
        verify(args, name)


if __name__ == "__main__":
    main()
