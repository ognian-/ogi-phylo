"""Reproduce the fixed-donor root comparison from the repository root.

The exchange, bounded repairs, and independent grade are separate processes.
The grader alone uses historical support prices and witness trees.
"""

import argparse
import os
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from d1_contacts import ARCHIVE, DIGESTS, SOURCES, Menu
from paired_clades import Union
from qualify_grammar import ARCHIVE as PAIRED
from qualify_grammar import trial
from qualify_joint import PANEL, ROOT, digest, invoke, read, require, table, write

sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from replay import Work, native, parse_tree, sparse_score

FROZEN = {"FHB": "FHB", "FB": "FB", "FH": "FH", "FBH": "FBH"}
CASES = [*FROZEN, "Startmat", *PANEL]
D1 = ARCHIVE / "atg-bundles.HFoqQ48S/quartets/frontier-4.json"
D2 = ARCHIVE / "atg-d2.oLQh8lMS/frozen"


def inputs(case):
    if case in FROZEN:
        positions = ["FHB".index(k) for k in FROZEN[case]]
        paths = [SOURCES[i] for i in positions]
        expected = [DIGESTS[i] for i in positions]
    else:
        pins = {}
        paths = [Path(p) for p in trial(PAIRED, case, pins)["files"]]
        expected = [pins[str(p)] for p in paths]
    require([digest(p) for p in paths] == expected, "input changed")
    return paths


def exchange(folder, binary, paths):
    out = folder / "witness.pb"
    cmd = [binary, "--out", out, *paths]
    meta = invoke(list(map(str, cmd)), folder, "exchange", 900)
    require(meta["returncode"] == 0, f"exchange failed in {folder}")
    data = dict(t.split("=") for t in (folder / "exchange.stdout").read_text().split())
    require(
        data.pop("stop") == "verified" and data.pop("verified") == "1",
        "exchange unverified",
    )
    return {k: int(v) for k, v in data.items()}


def truth(folder, paths):
    from d1_frontier import frontier

    u = Union()
    for path in paths:
        u.add(path)
    menu = Menu(u)
    state, stats = frontier(menu, 4)
    write(folder / "truth.json", {"rows": sorted(state.items()), "stats": stats})
    return {
        "contacts": len(menu.contact),
        "base": state[()],
        "best": min(state.values()),
        "strict": len(state) - 1,
        "products": stats["products"],
        "peak": stats["peak"],
    }


def oracle(folder, paths, pivot=False, expand=False, binary=None):
    """Run the D2 reattachment control without loading the D1 answer."""
    from d2_frozen import contexts, local
    from d2_frozen_rank import combine, proper
    from d2_frozen_replay import Builder

    union = Union()
    for path in paths:
        union.add(path)
    m = Menu(union)
    if pivot:
        # Select a pivot from degree <=2 offers by positive mixed savings.
        # For this diagnostic retain the old catalog IDs on all other edges.
        from collections import Counter

        prior = read(folder.parent.parent / "oracle" / folder.name / "replay.json")
        known = {
            tuple(row["marks"]): row["total"] for row in prior if len(row["marks"]) <= 2
        }
        base = min(
            read(folder.parent.parent / "oracle" / folder.name / "sealed.json")[
                "roots"
            ].values()
        )
        votes = Counter()
        for s, price in known.items():
            if len(s) == 2 and sum(known.get((v,), base) for v in s) > base + price:
                votes.update(s)
        [(anchor, support)] = votes.most_common(1)
        require(support > votes.most_common(2)[1][1], "ambiguous anchor")
        p, j, c = m.contact[anchor]
        original = m.slots[p][j]
        m.slots[p][j] = [(v, None if v == c else a) for v, a in original]
        write(folder / "pivot.json", {"anchor": anchor, "votes": votes})
        if expand:
            return anchored(m, prior, anchor, folder, binary)
    roots, stats = local(m, range(len(m.ref)), 2)
    rows, traces = contexts(m, roots)
    base = min(row["base"] for row in rows)
    linked = [{**r, "compatible": r["reattach"]} for r in rows]
    best, plans, tests = combine(linked, True, True)
    forecast = []
    for s, gain in sorted(best.items()):
        if (not pivot or len(s) <= 3) and gain > proper(best, s):
            root, changes = plans[s]
            forecast.append(
                {"root": root, "marks": s, "forecast": base - gain, "patches": changes}
            )
    write(
        folder / "sealed.json",
        {"roots": {r["root"]: r["base"] for r in rows}, "offers": forecast},
    )
    if pivot:
        m.slots[p][j] = original
    builder = Builder(m, traces)
    for p in forecast:
        total, ua, t = builder.assemble(p["root"], p["patches"])
        if pivot:
            p["used"] = t[1]
            require(
                tuple(a for a in t[1] if a != anchor) == p["marks"],
                "wrong pivot repair",
            )
        else:
            require(t[1] == p["marks"], "wrong Python repair")
        p.update(total=total, ua=ua)
    write(folder / "replay.json", forecast)
    return {
        "base": base,
        "best": min([base] + [p["total"] for p in forecast]),
        "marks": len(m.contact),
        "roots": len(roots),
        "combinations": tests,
        "forecasts": len(forecast),
        "correct": sum(p["total"] == p["forecast"] for p in forecast),
        **stats,
    }


def anchored(menu, prior, anchor, folder, binary):
    """Keep incident alternatives of observed winners, then price through degree three."""
    from d1_frontier import subsets
    from d2_frozen import local
    from d2_frozen_replay import Builder

    seed = {a for entry in prior for a in entry["marks"]}
    left = {menu.contact[a][:2] for a in seed}
    right = {menu.contact[a][2] for a in seed}
    keep = {
        i for i, (p, j, c) in enumerate(menu.contact) if (p, j) in left or c in right
    }
    require(seed <= keep and anchor in seed, "broken contact expansion")
    for slots in menu.slots.values():
        for slot in slots:
            slot[:] = [(c, a) for c, a in slot if a is None or a in keep]
    # A cached no-mark chart would need updates only on paths to allowed
    # contacts. Count a conservative upper bound while doing a full cold run.
    heads = {menu.contact[a][0] for a in keep}
    dirty = set(heads)
    for p in menu.order:
        if any(c in dirty for slot in menu.slots.get(p, ()) for c, _ in slot):
            dirty.add(p)
    roots, stats = local(menu, range(len(menu.ref)), 3)
    stats.update(
        direct=len(heads),
        ancestors_inclusive=len(dirty),
        join_bound=stats["joins"] - (len(menu.slots) - len(dirty)),
    )
    best = {}
    for p, prices in roots:
        for s, (cost, trace) in prices.items():
            if s not in best or cost < best[s][0]:
                best[s] = (cost, trace)
    winners = {
        s: v
        for s, v in best.items()
        if not any(t != s and t in best and best[t][0] <= v[0] for t in subsets(s))
    }
    write(
        folder / "sealed.json",
        {
            "seed": sorted(seed),
            "keep": sorted(keep),
            "offers": [[s, c] for s, (c, _) in sorted(winners.items())],
        },
    )
    # Restore the original IDs before counting actual uses and pricing each tree.
    p, j, c = menu.contact[anchor]
    slot = menu.slots[p][j]
    slot[slot.index((c, None))] = (c, anchor)
    builder = Builder(menu, {})
    results = []
    previous = {tuple(r["marks"]) for r in prior}
    check = None
    for s, (cost, trace) in sorted(winners.items()):
        masks, internal, t, _ = builder.initial(trace)
        ua = sum(1 for i, b in masks if not b & menu.ref[i])
        require(
            internal + ua == cost and tuple(a for a in t[1] if a != anchor) == s,
            "wrong anchored witness",
        )
        results.append(
            {"marks": s, "used": t[1], "root": menu.rank[t[0]], "total": cost, "ua": ua}
        )
        if t[1] not in previous and check is None:
            check = (t, cost, ua)
    write(folder / "replay.json", results)
    if check and binary:
        # Optional historical assignment REPL, independent of Python Fitch joins.
        from d1_grade import check_witness, emit

        from tools.larch3_shared.adaptive_pairs import verify_tree

        tree, cost, ua = check
        path = folder / "candidate.pb"
        emit(menu, tree, path)
        cpu = min(os.sched_getaffinity(0))
        verification = verify_tree(
            binary,
            path,
            folder / "verify",
            cpus=[cpu],
            seconds=240,
            memory_bytes=6 << 30,
        )
        require(
            verification["status"] == "complete"
            and verification["score"]["TOTAL"] == cost,
            "assignment failed",
        )
        witness = folder / "verify" / "witness.pb"
        check_witness(menu, tree, witness)
        root, used = verify_witness(menu, witness, cost, ua)
        require(
            used == tree[1] and root == menu.rank[tree[0]], "different assigned tree"
        )
        write(
            folder / "checked.json",
            {
                "root": root,
                "used": used,
                "total": cost,
                "ua": ua,
                "sha256": digest(witness),
            },
        )
    return {
        "seed": len(seed),
        "keep": len(keep),
        "base": best[()][0],
        "best": min(v[0] for v in winners.values()),
        "strict": len(winners) - 1,
        **stats,
    }


def grade_expand(folder, case):
    """Compare the second pass to D1, after both new menus have been recorded."""
    from d1_frontier import subsets

    h = folder.parent.parent
    replay = {tuple(t["marks"]): t for t in read(h / "oracle" / case / "replay.json")}
    scores = exact_scores(h, case, replay)
    missing = scores.keys() - replay.keys() - {()}
    result = {"first": len(replay), "strict": len(scores) - 1}
    for arm in ("pivot", "expand"):
        path = h / arm / case
        pivot = read(path / "pivot.json")["anchor"]
        rows = read(path / "replay.json")
        observed = {tuple(t["used"]): t["total"] for t in rows}
        require(
            len(observed) == len(rows) and observed.items() <= scores.items(),
            "wrong actual support price",
        )
        added = observed.keys() - replay.keys()
        result[arm] = len(added)
        write(folder / (arm + ".json"), sorted((s, scores[s]) for s in added))
    require(
        all(
            {t for t in subsets(s) if t != s and t in scores} == {(), (pivot,)}
            for s in missing
        ),
        "missing support has other strict subsets",
    )
    seal = read(h / "expand" / case / "sealed.json")
    path = ARCHIVE / "atg-d1.tuyBgAhJ/pilot/catalog.json"
    require(
        digest(path)
        == "ad9bb4fa703ed3290b2fad219759d3cb9960ea190ef8f1ad1d56361a656868c0",
        "stale catalog",
    )
    catalog = read(path)
    seed = set(seal["seed"])
    left = {tuple(catalog[a][1:3]) for a in seed}
    right = {catalog[a][3] for a in seed}
    slots = {i for i, p, j, *_ in catalog if (p, j) in left}
    children = {i for i, _, _, c, *_ in catalog if c in right}
    require(slots | children == set(seal["keep"]), "archived catalog differs")
    for tag, vocab in (
        ("seed", seed),
        ("slot", slots),
        ("child", children),
        ("both", slots | children),
    ):
        result[tag + "_size"] = len(vocab)
        result[tag + "_possible"] = sum(set(s) <= vocab for s in missing)
    return result


def run_native(args, folder, paths):
    dest = folder / "run"
    mode = "--root-exchange" if args.mode == "full" else "--root-repair"
    cmd = [
        args.binary,
        "joint",
        mode,
        "--source",
        paths[0],
        "--out",
        dest,
        "--root-work",
        60_000_000_000,
        "--memory-mib",
        4096,
        "--seconds",
        300,
    ]
    for path in paths[1:]:
        cmd += ["--donor", path]
    if args.mode == "repair":
        cmd += [
            "--root-degree",
            args.degree,
            "--root-trials",
            args.trials,
            "--root-contacts",
            4,
            "--root-combinations",
            args.combinations,
        ]
    meta = invoke(list(map(str, cmd)), folder, "native", 360)
    require(meta["returncode"] in (0, 3), f"native failed in {folder}")
    data = read(dest / "RESULT.json")
    require(
        data["verified"]
        == (meta["returncode"] == 0)
        == (dest / "witness.pb").is_file(),
        "witness status",
    )
    return {**data, "elapsed_s": meta["elapsed_s"]}


def verify_witness(menu, path, total, ua):
    """Reconstruct named productions and used contacts without the native trace."""
    graph = native(path)
    tree = parse_tree(graph, literal=True)
    observations, children, ua_node, literal, actual_ua = tree
    require((literal, actual_ua) == (total, ua), "wrong literal price")
    require(
        sparse_score(graph, tree, Work(120_000_000_000))[0] == total,
        "wrong optimal assignment",
    )
    u = menu.u
    require(
        (graph.reference_id, graph.reference) == u.identity[:2], "foreign reference"
    )
    expected = {
        name: tuple(sorted((i + 1, b) for i, b in u.states[v].items()))
        for v, name in u.leaves.items()
    }
    require(observations == expected, "foreign leaf basis")
    by_part = {u.partitions[p]: p for p in menu.slots}
    leaves = {name: v for v, name in u.leaves.items()}
    mapped, marks = {}, []
    for v in reversed(children):
        if v == ua_node:
            continue
        if not children[v]:
            mapped[v] = leaves[graph.names[v]]
            continue
        kids = sorted((mapped[c] for c in children[v]), key=u.cover.__getitem__)
        p = by_part[tuple(u.cover[c] for c in kids)]
        mapped[v] = p
        for c, slot in zip(kids, menu.slots[p], strict=True):
            mark = dict(slot)[c]
            if mark is not None:
                marks.append(mark)
    (root,) = children[ua_node]
    require(
        mapped[root] in menu.tops and len(marks) == len(set(marks)),
        "foreign root or duplicate mark",
    )
    return menu.rank[mapped[root]], tuple(sorted(marks))


def exact_scores(history, case, replay):
    """Every exact optimum through four marks is the minimum over retained subsets."""
    from d1_pivots import read as frontier_read

    if case in ("FHB", "FBH"):
        require(
            digest(D1)
            == "16c0e9e61ac44af9d096fb51c5ab276c939fc39abcd672f8d55c5b4c8c168d93",
            "stale D1",
        )
        previous = D2 / "replay.json"
        require(
            digest(previous)
            == "a068a2e0134c9ea0da73eecb1b539d279720446a69d12438f331cfa47d78fbfe",
            "stale D2",
        )
        historical = {tuple(s): (c, a) for s, c, a in read(previous)["prices"]}
        require(
            len(historical) == 415
            and historical == {s: (t["total"], t["ua"]) for s, t in replay.items()},
            "D2 replay changed",
        )
        return frontier_read(D1, 4)
    if case == "FB":
        path = D2 / "donors-02/truth.json"
        require(
            digest(path)
            == "d23ebed232f9eb4e06cbe326d379de2ffb98ed8afa8fba10736f18428b7fd2be",
            "stale FB prices",
        )
    else:
        path = history / "truth" / case / "truth.json"
    return {tuple(s): c for s, c in read(path)["rows"]}


def grade(args, folder, paths, case):
    from d1_contacts import Chart
    from d1_grade import value

    history = args.out.parent
    arms = [args.repairs, "full", "oracle"]
    if case not in ("FHB", "FBH", "FB"):
        arms.append("truth")
    for arm in arms:
        require(
            read(history / arm / case / "inputs.json") == read(folder / "inputs.json"),
            "foreign inputs",
        )
    repaired, full = [history / arm / case / "run" for arm in arms[:2]]
    r, x = [read(run / "RESULT.json") for run in (repaired, full)]
    require(r["verified"] and x["verified"], "capped runs need separate analysis")
    tr = read(repaired / "trace.json")
    roots = {str(row["root"]): row["baseline"] for row in tr["roots"]}
    oracle = history / "oracle" / case
    require(
        roots == read(oracle / "sealed.json")["roots"], "conditional baselines differ"
    )
    replay = {tuple(row["marks"]): row for row in read(oracle / "replay.json")}
    scores = exact_scores(history, case, replay)
    base = scores[()]
    best = min(scores.values())
    require(
        base == min(roots.values()) == r["baseline"] == tr["baseline"],
        "baseline mismatch",
    )
    require(x["total"] <= best <= r["total"] <= base, "invalid optimum ordering")
    u = Union()
    for path in paths:
        u.add(path)
    menu = Menu(u)
    require(
        len(menu.contact) == r["marks"] and len(menu.slots) == r["partitions"],
        "different grammar size",
    )
    witnesses = {}
    for run, data in [(repaired, r), (full, x)]:
        path = run / "witness.pb"
        root, used = verify_witness(menu, path, data["total"], data["ua"])
        witnesses[run.parent.parent.name] = {
            "root": root,
            "marks": used,
            "sha256": digest(path),
        }
    write(folder / "witnesses.json", witnesses)
    winning = witnesses[args.repairs]
    offers = tr["offers"]
    winner = tr["winner"]
    require(winner == r["winner"], "winner mismatch")
    exact = min(
        c for s, c in scores.items() if len(s) <= min(tr["degree"], tr["contacts"])
    )
    if tr.get("exact_row") is not None:
        require(
            winner is None
            and r["exact_row"] == tr["exact_row"]
            and winning["root"] == tr["exact_root"]
            and winning["marks"] == tuple(tr["exact_marks"])
            and r["total"] == exact,
            "wrong fallback",
        )
    elif winner is None:
        require(
            not winning["marks"] and r["total"] == base == roots[str(winning["root"])],
            "wrong baseline",
        )
    else:
        row = offers[winner]
        require(
            winning["marks"] == tuple(row["marks"]) and winning["root"] == row["root"],
            "wrong contacts",
        )
        require((r["total"], r["ua"]) == (row["total"], row["ua"]), "winner mispriced")
    strict = set(scores) - {()}
    flat = {
        s
        for s in strict
        if all(value(scores, s[:i] + s[i + 1 :]) == base for i in range(len(s)))
    }
    seen, priced, hits, agreement = set(), [], set(), set()
    for row in offers:
        s = tuple(row["marks"])
        require(
            0 < len(s) <= 4
            and s == tuple(sorted(set(s)))
            and s not in seen
            and 0 <= s[0] <= s[-1] < len(menu.contact),
            "bad support",
        )
        require(roots[str(row["root"])] == row["baseline"], "wrong conditional price")
        seen.add(s)
        if row["total"] is None:
            continue
        priced.append(row)
        require(row["total"] >= value(scores, s), "better than D1")
        if scores.get(s) == row["total"]:
            hits.add(s)
        if s in replay and all(
            row[k] == replay[s][k] for k in ("root", "forecast", "total", "ua")
        ):
            agreement.add(s)
    require(
        len(priced) == r["priced"] and len(seen) - len(priced) == r["rejected"],
        "lost prices",
    )
    require(
        min([exact] + [row["total"] for row in priced]) == r["total"],
        "skipped better offer",
    )
    write(
        folder / "differences.json",
        {
            "missed_strict": sorted((s, scores[s]) for s in strict - hits),
            "new_vs_oracle": sorted(seen - replay.keys()),
            "missed_oracle": sorted(replay.keys() - seen),
            "disagreement": sorted((seen & replay.keys()) - agreement),
        },
    )
    # Score-only exchange may select many neutral missing adjacencies.
    # Compare against a stronger direct DP with a secondary objective.
    lex = Chart(menu, range(len(menu.ref)))
    cost, trace = lex.minimum()
    require(cost == x["total"], "direct lexicographic value mismatch")
    if cost == best:
        require(
            len(trace[1]) == min(len(s) for s, v in scores.items() if v == best),
            "lexicographic mark count differs from D1",
        )
    write(
        folder / "lex.json",
        {
            "total": cost,
            "root": menu.rank[trace[0]],
            "marks": trace[1],
            **lex.counters(),
        },
    )
    return {
        "source": parse_tree(native(paths[0]), literal=True)[-2],
        "base": base,
        "best_four": best,
        "repair": r["total"],
        "full": x["total"],
        "repair_ua": r["ua"],
        "full_ua": x["ua"],
        "marks": len(menu.contact),
        "repair_root": winning["root"],
        "full_root": witnesses["full"]["root"],
        "repair_used": len(winning["marks"]),
        "full_used": len(witnesses["full"]["marks"]),
        "lex_used": len(trace[1]),
        "lex_products": lex.products,
        "forecasts": r["forecasts"],
        "priced": len(priced),
        "correct": sum(t["total"] == t["forecast"] for t in priced),
        "nested": sum(t["nested"] for t in priced),
        "oracle": len(replay),
        "agree": len(agreement),
        "strict": len(strict),
        "hits": len(hits),
        "optima": sum(scores[s] == best for s in hits),
        **{f"hits_{k}": sum(len(s) == k for s in hits) for k in range(1, 5)},
        **{f"flat_{k}": sum(len(s) == k for s in hits & flat) for k in range(2, 5)},
        "repair_work": r["work"],
        "full_work": x["work"],
        "repair_products": r["products"],
        "full_products": x["products"],
    }


def task(args, case):
    folder = args.out / case
    folder.mkdir()
    paths = inputs(case)
    files = {str(p): digest(p) for p in paths}
    write(folder / "inputs.json", files)
    if args.mode == "exchange":
        row = exchange(folder, args.binary, paths)
    elif args.mode == "truth":
        row = truth(folder, paths)
    elif args.mode == "oracle":
        row = oracle(folder, paths)
    elif args.mode in ("pivot", "expand"):
        require(case == "FHB", "pivot check is for FHB only")
        row = oracle(
            folder, paths, pivot=True, expand=args.mode == "expand", binary=args.binary
        )
    elif args.mode in ("full", "repair"):
        row = run_native(args, folder, paths)
    elif args.mode == "grade":
        row = grade(args, folder, paths, case)
    elif args.mode == "grade-expand":
        require(case == "FHB", "pivot check is for FHB only")
        row = grade_expand(folder, case)
    require(all(digest(Path(p)) == h for p, h in files.items()), "input modified")
    print(case, row, flush=True)
    return {"case": case, **row}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "mode",
        choices=(
            "exchange",
            "truth",
            "oracle",
            "full",
            "repair",
            "grade",
            "pivot",
            "expand",
            "grade-expand",
        ),
    )
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--degree", type=int, choices=(1, 2), default=2)
    parser.add_argument("--trials", type=int, default=512)
    parser.add_argument("--combinations", type=int, default=1_000_000)
    parser.add_argument(
        "--repairs", default="repair", help="sibling directory to grade against full"
    )
    parser.add_argument("--cases", default=",".join(CASES))
    parser.add_argument("--workers", type=int, choices=(1, 2, 3), default=1)
    args = parser.parse_args()
    args.out = args.out.resolve()
    cases = args.cases.split(",")
    require(len(set(cases)) == len(cases) and set(cases) <= set(CASES), "unknown case")
    if args.mode in ("exchange", "full", "repair") and not args.binary:
        parser.error("--binary is required")
    if args.binary:
        args.binary = args.binary.resolve(strict=True)
    args.out.mkdir(parents=True)
    pins = {str(p): digest(p) for p in [Path(__file__).resolve(), args.binary] if p}
    write(
        args.out / "PLAN.json",
        {"pins": pins, "argv": sys.argv, "affinity": sorted(os.sched_getaffinity(0))},
    )
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        rows = list(pool.map(task, [args] * len(cases), cases))
    table(args.out / "summary.tsv", rows)


if __name__ == "__main__":
    main()
