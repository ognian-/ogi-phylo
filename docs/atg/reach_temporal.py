"""Enumerate literal neutral parents and strict continuation profiles before dispatch."""

import argparse
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from hashlib import sha256
from pathlib import Path

import frontier_trials as ft
from construct_spectral_graph import Landscape
from frontier_actions import digest, read, require, table, write
from phase_tie_repair import materialize, rooted, snapshot
from resume_spectral_broad import neighbors
from resume_spectral_geometry import binary
from survive_predict import read_rows

sys.path.insert(0, str(ft.TESTS))
OLD = "atg-resume.GAZBbePV"


def enumerate_case(args):
    spec, folder, check = args
    start = time.process_time_ns()
    delivery = 0
    case = spec["case"]
    path = Path(spec["snapshot"]) / "witness.pb"
    require(digest(path) == spec["literal"], "literal drift")
    t, basis, before = snapshot(path)
    require(before == int(spec["admission"]), "price")
    parents, arcs, replies = [], [], []
    status = {
        "case": case,
        "before": before,
        "status": "nonbinary",
        "ties": 0,
        "eligible": 0,
        "distinct": 0,
        "paths": 0,
    }

    def finish():
        return (
            status,
            parents,
            arcs,
            replies,
            time.process_time_ns() - start - delivery,
            delivery,
        )

    if not binary(t):
        return finish()
    x = ft.data(f"literal-{spec['seed']}/{case}")
    g = Landscape(x)
    require(g.score(t) == before, "incumbent")

    @cache
    def names(u):
        return g.names[u] if isinstance(u, str) else names(u[0]) | names(u[1])

    def masks(u, k=None):
        if k is not None:
            while names(u) != k:
                u = u[0] if names(u[0]) & k else u[1]
        ref, alt, _ = g.calc(u)
        return g.full ^ alt, g.full ^ ref

    def flip(a, b):
        return (a[0] ^ b[0]) | (a[1] ^ b[1])

    near = sorted({rooted(u) for u in neighbors(t) if g.score(u) == before}, key=repr)
    direct = g.moves(t)
    terminals = set()
    for i, neutral in enumerate(near):
        firsts = g.moves(neutral)
        if not firsts:
            continue
        parent = f"p{i:03d}"
        base = {"case": case, "parent": parent}
        roots = masks(neutral)
        paths = []
        nreply = 0
        for split, (gain, first) in sorted(firsts.items()):
            r, a = masks(first, split)
            changes = flip(roots, masks(first))
            continuations = []
            for key, (extra, end) in sorted(g.moves(first).items()):
                er, ea = masks(end, key)
                reply = {
                    "reply_split": key,
                    "reply_gain": extra,
                    "reply_mask_ref": er,
                    "reply_mask_alt": ea,
                }
                replies.append(dict(**base, split=split, **reply))
                tree = rooted(end)
                item = (before - gain - extra, repr(tree), tree)
                paths.append(item)
                continuations.append((item, reply))
            if continuations:
                _, best = min(continuations, key=lambda z: z[0][:2])
            else:
                tree = rooted(first)
                paths.append((before - gain, repr(tree), tree))
                best = {
                    "reply_split": 0,
                    "reply_gain": 0,
                    "reply_mask_ref": 0,
                    "reply_mask_alt": 0,
                }
            nreply += len(continuations)
            arcs.append(
                dict(
                    **base,
                    split=split,
                    gain=gain,
                    novel=int(split not in direct),
                    mask_ref=r,
                    mask_alt=a,
                    ambiguity=(r & a).bit_count(),
                    parent_flip=changes.bit_count(),
                    reply_count=len(continuations),
                    **best,
                    child_flip=changes,
                )
            )
        price, rep, child = min(paths, key=lambda z: z[:2])
        unique = {p[2] for p in paths}
        terminals.update(unique)
        row = dict(
            **base,
            before=before,
            price=price,
            ties=len(near),
            paths=len(paths),
            distinct=len(unique),
            firsts=len(firsts),
            replies=nreply,
            mask_changed=flip(roots, masks(t)).bit_count(),
            mask_ambiguous=(roots[0] & roots[1]).bit_count(),
            signature=sha256(rep.encode()).hexdigest(),
            method=parent,
            status="offer",
            sites=len(x["reference"]),
            neutral_ref=roots[0],
            neutral_alt=roots[1],
        )
        tick = time.process_time_ns()
        for name, tree, expected in [
            ("neutral", neutral, before),
            ("child", child, price),
        ]:
            f = folder / "files" / case / parent / f"{name}.pb"
            if not check:
                f.parent.mkdir(parents=True, exist_ok=True)
            require(f.exists() or not check, "missing file")
            require(
                materialize(x, tree, f) == expected
                and snapshot(f) == (tree, basis, expected),
                "physical readback",
            )
            row[name] = str(f)
            row[name + "_sha"] = digest(f)
        delivery += time.process_time_ns() - tick
        parents.append(row)
    status.update(
        status="offer" if parents else "empty",
        ties=len(near),
        eligible=len(parents),
        distinct=len(terminals),
        paths=sum(p["paths"] for p in parents),
    )
    return finish()


def run(q, fresh, check):
    root = q / "temporal"
    folder = root / ("fresh" if fresh else "prior")
    old = q.parent / OLD
    roster = (q if fresh else old) / "policy/roster.tsv"
    rows = read_rows(roster)
    require(
        len(rows) == len({r["case"] for r in rows}) == 64
        and {int(r["seed"]) for r in rows} == {7719316 + fresh},
        "cohort",
    )
    if not check:
        folder.mkdir()
    t = time.monotonic_ns()
    with ProcessPoolExecutor(2) as pool:
        results = list(pool.map(enumerate_case, [(row, folder, check) for row in rows]))
    cases, parents, arcs, replies, compute, delivery = zip(*results, strict=True)
    records = {
        k: [x for subset in seq for x in subset]
        for k, seq in [("parents", parents), ("arcs", arcs), ("replies", replies)]
    }
    records["cases"] = cases
    if not fresh:
        links = {(p["case"], p["neutral_sha"]): p for p in records["parents"]}
        records["link"] = []
        for r in read_rows(old / "spectral/unseen.tsv"):
            if r["status"] == "offer":
                p = links[r["case"], r["neutral_sha"]]
                records["link"].append(
                    {
                        "case": p["case"],
                        "parent": p["parent"],
                        "neutral_sha": p["neutral_sha"],
                        "child_sha": p["child_sha"],
                        "price": p["price"],
                        "observed_child_sha": r["child_sha"],
                        "observed_price": r["price"],
                        "child_match": int(p["child_sha"] == r["child_sha"]),
                    }
                )
    for k, data in records.items():
        table(folder / f"{k}.tsv", data, check)
    cost = {
        "compute_ns": sum(compute),
        "delivery_ns": sum(delivery),
        "wall_ns": time.monotonic_ns() - t,
    }
    if not check:
        write(folder / "cost.json", cost)
    print(folder, {k: len(v) for k, v in records.items()}, cost, flush=True)
    if fresh:
        paths = [
            Path(__file__).resolve(),
            root / "plan.json",
            roster,
            old / "policy/roster.tsv",
            old / "spectral/unseen.tsv",
        ]
        for d in ["prior", "fresh"]:
            paths.extend(sorted((root / d).glob("*.tsv")))
            paths.append(root / d / "cost.json")
        for s in [
            "phase_tie_repair",
            "response_intervene_bits",
            "resume_spectral_broad",
            "resume_spectral_geometry",
            "construct_spectral_graph",
            "next_paid_quartet",
            "frontier_trials",
            "frontier_actions",
            "survive_predict",
        ]:
            paths.append(Path(__file__).resolve().with_name(s + ".py"))
        paths.append(Path(ft.TESTS) / "repl.py")
        pins = {str(p): digest(p) for p in paths}
        lock = root / "lock.json"
        if check:
            require(read(lock) == pins, "pins")
        else:
            write(lock, pins)
        print(digest(lock))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("q", type=Path)
    ap.add_argument("--fresh", action="store_true")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    run(args.q.resolve(), args.fresh, args.check)
