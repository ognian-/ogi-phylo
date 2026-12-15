"""Fresh work-matched historical controls, uphill routes and independent grading."""

import argparse
import csv
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path
from queue import Empty, SimpleQueue

from d1_contacts import ARCHIVE
from expand_frozen import HISTORY, SEED, history, sources
from qualify_joint import REPLAY, digest, ledger, read, require, table, write
from retention_frozen import (
    MASK,
    forced,
    identities,
    local_frontier,
    menu_for,
    mix,
    price,
    sample,
)
from root_qualify import verify_witness
from temporal_frozen import OLD, ORDER, PANEL, controls, invoke

WORK = 5_000_000_000
ORDERS = ("residual", "sum", "dedup", "greedy", "shuffle", "best")
BASE = ("repair", "wide", "exchange")
AUTO = ("auto", "hash")
PREFIX = {"first-two": 2, "first-twelve": 12, "first-four-k2": 4}
PRIOR = ARCHIVE / "atg-retain.azY9KPvd/frozen"
MANIFEST = "105db8aaa016f2927767f14ea3acb050b74a6c92f700341e7260a4d1448cf100"
CROSS = "bbd5dd2f265262938d41ea60569d199d5b522a70a4e3ad892d684c7a4549769b"


def compact(case):
    """Include every endpoint of a known small directed gain on the donor pool."""
    manifest = PRIOR / "SHA256SUMS"
    require(digest(manifest) == MANIFEST, "changed orientation manifest")
    pins = {
        PRIOR / p: h
        for h, p in (line.split("  ", 1) for line in manifest.read_text().splitlines())
    }
    path = PRIOR / "orientations.tsv"
    require(digest(path) == pins[path], "changed historical panel")
    ids = set()
    with path.open(newline="") as stream:
        for r in csv.DictReader(stream, delimiter="\t"):
            if (
                r["case"] == case
                and int(r["degree"]) <= 3
                and int(r["penalty"]) == (2 if case == "FH" else 1)
            ):
                ids.add(int(r["mark"]))
                ids.update(map(int, r["partners"].split(",")))
    require(
        (case == "FHB" and len(ids) == 12 and {3371, 10572} <= ids)
        or (case == "FH" and len(ids) == 4 and 7898 in ids),
        "bad historical panel",
    )
    return sorted(ids)


def jobs(stage):
    if stage == "live":
        for arm in ("base", "uphill", "auto"):
            yield "d4", arm
    elif stage == "controls":
        for j, case in enumerate(ORDER):
            for i in range(len(BASE)):
                yield case, BASE[(i + j) % len(BASE)]
    elif stage == "automatic":
        for j, case in enumerate(ORDER):
            for arm in AUTO if j % 2 == 0 else AUTO[::-1]:
                yield case, arm
        for order in ORDERS[1:]:
            yield "FHB", f"auto-{order}"
        yield "FH", "auto-k2"
    elif stage == "targeted":
        for order in ORDERS:
            yield "FHB", f"known-{order}"
        yield "FHB", "hidden"
        yield "FH", "known-k1"
        yield "FH", "known-k2"
        yield "FHB", "first-two"
        yield "FHB", "first-twelve"
        yield "FH", "first-four-k2"


def mode(arm):
    order = next((x for x in ORDERS if arm.endswith("-" + x)), ORDERS[0])
    return order, 2 if arm.endswith("k2") else 1


def command(binary, d, paths, case, arm, stage):
    live = stage == "live"
    cmd = [
        binary,
        "joint",
        "--shared-grammar"
        if live
        else "--root-exchange"
        if arm == "exchange"
        else "--root-repair",
        "--source",
        paths[0],
        "--out",
        d / "run",
        "--seconds",
        180,
        "--memory-mib",
        4096,
    ]
    for path in paths[1:]:
        cmd += ["--donor", path]
    if arm in BASE:
        cmd += ["--root-work", WORK]
        if arm == "wide":
            cmd += ["--root-expand", 47, "--root-order", "direct", "--seed", SEED]
        return cmd
    cmd += ["--seed", SEED]
    if live:
        cmd += [
            "--search-seconds",
            16,
            "--slice-jobs",
            1,
            "--rounds",
            1,
            "--proof-work",
            500_000_000,
            "--proof-candidates",
            0,
            "--route",
            arm,
            "--route-work",
            WORK,
        ]
        if arm == "base":
            return cmd
    else:
        cmd += ["--uphill-work", WORK]
    order, debit = mode(arm)
    cmd += [
        "--uphill",
        debit,
        "--uphill-trials",
        3,
        "--uphill-order",
        order,
        "--uphill-panel",
        PREFIX.get(arm, 8 if stage == "retry" else 16 if live else 32),
    ]
    if stage == "targeted" and arm not in PREFIX:
        marks = compact(case)
        if arm == "hidden":
            marks.remove(10572)
        cmd += ["--uphill-marks", ",".join(map(str, marks))]
    else:
        cmd += ["--uphill-source", "hash" if arm.endswith("hash") else "supports"]
    return cmd


def capture(out, stage, binary, cpus):
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(set(cpus)) == len(cpus) == 2,
        "two CPUs",
    )
    dest = out / stage
    dest.mkdir(parents=True)
    (dest / "runner.py").write_bytes(Path(__file__).read_bytes())
    cases = list(jobs(stage))
    if stage == "retry":
        for case in PANEL:
            for arm in AUTO:
                if read(out / "automatic" / case / arm / "run/RESULT.json")[
                    "stop"
                ].endswith("_cap"):
                    cases.append((case, "short-" + arm))
        cases.extend(("FHB", arm) for arm in BASE)
    inputs = {k: sources(k) for k, _ in cases}
    files = {p for paths in inputs.values() for p in paths} | {binary, REPLAY}
    pins = {str(p): digest(p) for p in sorted(files)}
    todo = SimpleQueue()
    commands = {}
    for case, arm in cases:
        d = dest / case / arm
        argv = command(binary, d, inputs[case], case, arm, stage)
        commands[f"{case}/{arm}"] = list(map(str, argv))
        todo.put((case, arm, d, argv))
    write(
        dest / "PLAN.json",
        {
            "argv": sys.argv,
            "driver": digest(Path(__file__)),
            "jobs": cases,
            "commands": commands,
            "pins": pins,
            "binary": str(binary),
            "seed": SEED,
            "work": WORK,
        },
    )

    def lane(cpu):
        while True:
            try:
                case, arm, d, cmd = todo.get_nowait()
            except Empty:
                return
            d.mkdir(parents=True)
            result = invoke(d, cmd, cpu, "solve", (0, 3))
            r = read(d / "run/RESULT.json")
            print(
                cpu,
                case,
                arm,
                r.get("stop"),
                r.get("total", r.get("upper_bound")),
                r.get("work"),
                round(result["cpu_s"], 3),
                flush=True,
            )
            if stage == "live":
                invoke(
                    d,
                    [sys.executable, "-B", REPLAY, d / "run", "--larch3", binary],
                    cpu,
                    "replay",
                    (0,),
                )

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, cpus))
    require(all(digest(Path(p)) == h for p, h in pins.items()), "input modified")


def shuffled(rows):
    # Independent deterministic row permutations, stratified by context degree.
    columns = set().union(*rows.values())
    result = {}
    for a, row in rows.items():
        state = SEED ^ a
        changed = set()
        for n in (1, 2):
            orig = sorted((u for u in columns if len(u) == n), key=lambda u: u[::-1])
            perm = orig.copy()
            for i in range(len(perm) - 1, 0, -1):
                state = (state + 0x9E3779B97F4A7C15) & MASK
                j = mix(state) % (i + 1)
                perm[i], perm[j] = perm[j], perm[i]
            changed.update(v for u, v in zip(orig, perm, strict=True) if u in row)
        result[a] = changed
    return result


def pivots(rows, order):
    """Direct comparisons and exact Gram-Schmidt on the small anchor matrix."""
    from fractions import Fraction

    raw = sorted(rows, key=lambda a: (-sum(rows[a].values()), a))
    if order == "sum":
        return raw[:3]
    kept = []
    if order == "dedup":
        for a in raw:
            if all(rows[a] != rows[b] for b in kept):
                kept.append(a)
        return kept[:3]
    if order in ("greedy", "shuffle"):
        matrix = (
            shuffled(rows)
            if order == "shuffle"
            else {a: set(r) for a, r in rows.items()}
        )
        covered = set()
        while matrix and len(kept) < 3:
            a = min(matrix, key=lambda b: (-len(matrix[b] - covered), b))
            if not matrix[a] - covered:
                break
            kept.append(a)
            covered.update(matrix.pop(a))
        return kept
    require(order == "residual", "unknown uphill order")

    def dot(u, v):
        return sum(x * y for x, y in zip(u, v, strict=True))

    cols = sorted(set().union(*rows.values()))
    matrix = {a: [Fraction(r.get(u, 0)) for u in cols] for a, r in rows.items()}
    while matrix and len(kept) < 3:
        a = min(matrix, key=lambda b: (-dot(matrix[b], matrix[b]), b))
        p = matrix.pop(a)
        norm = dot(p, p)
        if not norm:
            break
        kept.append(a)
        for b, v in matrix.items():
            coef = dot(v, p) / norm
            matrix[b] = [x - coef * y for x, y in zip(v, p, strict=True)]
    return kept


def oracle(ids, costs, scores, order, debit):
    """The required atom beats every proper subset, hence it must be used."""
    ids = sorted(ids)
    base = scores[()]
    eligible = [a for a in ids if 0 < costs[a] - base <= debit]
    rows = {}
    for a in eligible:
        row = {}
        others = [b for b in ids if b != a]
        for n in (1, 2):
            for u in combinations(others, n):
                if n == 2 and any((b,) in row for b in u):
                    continue
                gain = price(scores, u) - price(scores, (*u, a))
                if gain > 0:
                    row[u] = gain
        if row:
            rows[a] = row
    chosen = list(rows) if order == "best" else pivots(rows, order)
    options = [
        (price(scores, (*u, a)), len(u) + 1, sorted((*u, a)), a, gain)
        for a in chosen
        for u, gain in rows[a].items()
    ]
    total, _, marks, anchor, gain = (
        min(options) if options else (None, None, [], None, None)
    )
    if order == "best" and chosen:
        chosen = [anchor]
    return {
        "order": order,
        "eligible": len(eligible),
        "active": len(rows),
        "pairs": sum(len(u) == 1 for r in rows.values() for u in r),
        "triples": sum(len(u) == 2 for r in rows.values() for u in r),
        "contexts": len(set().union(*rows.values())),
        "covered": len(set().union(*(rows[a] for a in chosen))),
        "anchors": chosen,
        "masses": [sum(rows[a].values()) for a in chosen],
        "selected": bool(chosen),
        "marks": marks,
        "anchor": anchor,
        "cost": total,
        "gain": gain,
        "debit": costs[anchor] - base if chosen else None,
    }


def audit_prior():
    """Only reuse marked-tree decompositions for byte-identical old witnesses."""
    scores = history()[0]
    prior = {}
    manifest = HISTORY / "SHA256SUMS"
    pins = {
        HISTORY / p: h
        for h, p in (line.split("  ", 1) for line in manifest.read_text().splitlines())
    }
    cross = OLD / "verify_cross.json"
    require(digest(cross) == CROSS, "cross decomposition changed")
    for case, wide in controls():
        info = {}
        if case == "cross":
            info = read(cross)
        else:
            report = HISTORY / "final/grade" / case / "witnesses.json"
            require(digest(report) == pins[report], "unrecognized decomposition")
            grade = read(report)
            for tag, key in (("full", "exchange"), ("repair", "repair")):
                path = HISTORY / "final" / tag / case / "run/RESULT.json"
                require(digest(path) == pins[path], "changed result")
                r = read(path)
                info[key] = {**grade[tag], "total": r["total"], "ua": r["ua"]}
        info["wide"] = {**info["repair"]}
        require(
            digest(wide / "witness.pb") == info["wide"]["sha256"],
            "unexpected wide result",
        )
        prior[case] = {
            "scores": scores[case][0],
            "control": info,
            "wide": read(wide / "RESULT.json"),
        }
    return prior


def audit_controls(out, prior):
    data = []
    for case in PANEL:
        for arm in BASE:
            d = out / "controls" / case / arm
            r, t = read(d / "run/RESULT.json"), read(d / "solve.json")
            old = prior[case]["control"][arm]
            require(
                t["returncode"] == 0 and r["verified"] and r["scope"] == "witness_only",
                "unverified control",
            )
            require(r["work"] <= WORK == r["settings"]["root_work"], "control work")
            require(
                (r["total"], r["ua"], digest(d / "run/witness.pb"))
                == (old["total"], old["ua"], old["sha256"]),
                "control witness changed",
            )
            if arm != "exchange":
                require(r["baseline"] == prior[case]["scores"][()], "changed baseline")
            if arm == "wide":
                require(
                    r["expansion"]
                    == {"residual_used": False, **prior[case]["wide"]["expansion"]},
                    "changed expansion",
                )
            marks = old["marks"]
            data.append(
                {
                    "case": case,
                    "arm": arm,
                    "total": r["total"],
                    "ua": r["ua"],
                    "used": len(marks),
                    "support": ",".join(map(str, marks)) if len(marks) <= 4 else "",
                    "work": r["work"],
                    "cpu_s": round(t["cpu_s"], 6),
                    "wall_s": t["wall_ns"] / 1e9,
                    "sha256": old["sha256"],
                }
            )
    return data


def cells(values):
    return ",".join(map(str, values))


def panel(case, arm, t, keys):
    seeds = set(t["seed_ids"])
    require(len(seeds) == len(t["seed_ids"]), "duplicate pilot mark")
    if arm.startswith("known-") or arm == "hidden":
        ids = set(compact(case))
        if arm == "hidden":
            ids.remove(10572)
        require(not seeds and not t["seed_work"], "pilot in explicit run")
    else:
        n = PREFIX.get(arm, 8 if arm.startswith("short-") else 32)
        if arm.endswith("hash") or len(keys) <= n:
            require(not seeds and not t["seed_work"], "pilot in unseeded run")
        require(len(seeds) <= n and seeds <= keys.keys(), "foreign pilot")
        ids = seeds | sample(
            {m: v for m, v in keys.items() if m not in seeds}, SEED, n - len(seeds)
        )
    actual = {v["mark"]: (v["hi"], v["lo"]) for v in t["rights"]}
    require(
        len(actual) == len(t["rights"]) == t["panel"]
        and actual == {m: keys[m] for m in ids},
        "wrong panel",
    )
    return ids


def check_trace(arm, t, r, ids, costs, scores):
    base = scores[()]
    require(
        t["scope"] == "advisory"
        and t["degree"] == 3
        and t["baseline"] == r["baseline"] == costs[None] == base,
        "incorrect scope or baseline",
    )
    require(
        t["uphill"] == r["uphill"] and t["seed_ids"] == r["seed_ids"], "trace differs"
    )
    for v in t["rights"]:
        a = v["mark"]
        require(
            v["cost"] == costs[a]
            and v["single"] == min(base, costs[a]) == price(scores, [a]),
            "incorrect singleton",
        )
    expected = [
        [i, j, price(scores, [i]), price(scores, [j]), price(scores, [i, j])]
        for i, j in combinations(sorted(ids), 2)
    ]
    require(t["pairs"] == expected, "incorrect pair prices")
    result = oracle(ids, costs, scores, *mode(arm))
    for k, v in result.items():
        require(
            r["uphill"][k] == v, f"unexpected {k} in {arm}: {r['uphill'][k]} vs {v}"
        )
    require(
        not r["uphill"]["fallback"]
        and result["selected"] == r["verified"] == (r["uphill"]["row"] is not None),
        "rank or witness mismatch",
    )
    require(r["total"] == result["cost"], "wrong score")
    return result


def uphill_case(out, case, prior):
    jobs_for_case = []
    for stage in ("automatic", "targeted", "retry"):
        plan = read(out / stage / "PLAN.json")
        for label, arm in plan["jobs"]:
            if label == case and arm not in BASE:
                jobs_for_case.append((stage, arm))
    runs = []
    keys = identities(case)
    domain = set()
    for stage, arm in jobs_for_case:
        d = out / stage / case / arm
        timing = read(d / "solve.json")
        r = read(d / "run/RESULT.json")
        witness = d / "run/witness.pb"
        require(
            r["scope"] == "witness_only"
            and r["work"] <= WORK
            and r["marks"] == len(keys),
            "wrong uphill command",
        )
        require(
            (timing["returncode"] == 0) == r["verified"] == witness.is_file(),
            "uphill exit status",
        )
        t = None
        ids = set()
        if (d / "run/trace.json").is_file():
            t = read(d / "run/trace.json")
            ids = panel(case, arm, t, keys)
            domain.update(ids)
        else:
            require(
                not r["verified"] and r["stop"].endswith("_cap"),
                "unexplained missing panel",
            )
        runs.append((stage, arm, timing, r, t, ids, witness))
    # The earlier censuses independently priced every ordinary hash sample.
    # Rebuild on every changed panel and for any actual publication.
    path = PRIOR / "forced.tsv"
    require(
        digest(path)
        == "07e05acbca1050c542a8cc026f0637471a19993e4fcf323fe009e67aab594e55",
        "changed forced prices",
    )
    with path.open(newline="") as stream:
        costs = {
            int(v["mark"]): int(v["cost"])
            for v in csv.DictReader(stream, delimiter="\t")
            if v["case"] == case
        }
    costs[None] = prior["scores"][()]
    if (
        not domain <= costs.keys()
        or case == "cross"
        or any(r["verified"] for _, _, _, r, *_ in runs)
    ):
        menu = menu_for(sources(case))
        require(len(menu.contact) == len(keys), "wrong catalog")
        costs = forced(menu, domain)
    scores = prior["scores"] if case != "cross" else local_frontier(menu, domain)
    require(scores[()] == costs[None] == prior["scores"][()], "wrong empty price")
    by_sha = {}
    records = []
    for stage, arm, timing, r, t, ids, witness in runs:
        proof = {}
        sha = root = None
        if t:
            proof = check_trace(arm, t, r, ids, costs, scores)
            if r["verified"]:
                sha = digest(witness)
                if sha not in by_sha:
                    by_sha[sha] = verify_witness(menu, witness, r["total"], r["ua"])
                root, marks = by_sha[sha]
                require(
                    list(marks) == proof["marks"] and proof["anchor"] in marks,
                    "wrong used support",
                )
        records.append(
            {
                "case": case,
                "stage": stage,
                "arm": arm,
                "order": mode(arm)[0],
                "limit": mode(arm)[1],
                "catalog": len(keys),
                "panel": r["panel"],
                "seed_count": len(r["seed_ids"]),
                "stop": r["stop"],
                **{
                    k: proof.get(k)
                    for k in (
                        "eligible",
                        "active",
                        "pairs",
                        "triples",
                        "contexts",
                        "covered",
                        "anchor",
                        "debit",
                        "gain",
                    )
                },
                "anchors": cells(proof.get("anchors", [])),
                "support": cells(proof.get("marks", [])),
                "baseline": scores[()],
                "total": r["total"],
                "ua": r["ua"],
                "root": root,
                "work": r["work"],
                "seed_work": r["seed_work"],
                "chart_work": r["chart_work"],
                "rank_work": r["uphill"]["rank_work"],
                "peak_bytes": r["peak_bytes"],
                "cpu_s": round(timing["cpu_s"], 6),
                "wall_s": timing["wall_ns"] / 1e9,
                "sha256": sha,
                "ids": cells(sorted(ids)),
                "seeds": cells(r["seed_ids"]),
            }
        )
    print("checked", case, len(runs), flush=True)
    return records


def report(out, name, rows):
    path = out / f"{name}.tsv"
    if not path.exists():
        table(path, rows)
        return
    with path.open(newline="") as stream:
        require(
            list(csv.DictReader(stream, delimiter="\t"))
            == [
                {k: ("" if v is None else str(v)) for k, v in row.items()}
                for row in rows
            ],
            f"changed report {name}",
        )


def conditional(out, scores):
    """Retrospective degree-four test. Use degree-three prices for predictions."""
    from functools import cache

    @cache
    def quote(s):
        return price(scores, s)

    def cost(h, t):
        return quote(tuple(sorted((h, *t))))

    def forecast(h, t):
        return (
            cost(h, ())
            - sum(cost(h, (a,)) for a in t)
            + sum(cost(h, p) for p in combinations(t, 2))
        )

    def active(h):
        used = set()
        for s in scores:
            u = tuple(i for i in s if i != h)
            if 0 < len(u) <= 3 and all(
                cost(h, u) < cost(h, p) for p in combinations(u, len(u) - 1)
            ):
                used.update(u)
        return used

    treatments = []
    choices = {}
    for order in ORDERS:
        arm = "auto" if order == "residual" else "auto-" + order
        run = out / "automatic/FHB" / arm / "run"
        r = read(run / "RESULT.json")
        u = r["uphill"]
        anchors = u["anchors"]
        ids = [t["mark"] for t in read(run / "trace.json")["rights"]]

        # Nominate the singleton context which helps the most chosen rows.
        def incidence(i, anchors=anchors):
            return sum(cost(i, (a,)) < cost(i, ()) for a in anchors if a != i)

        h = min(ids, key=lambda i: (-incidence(i), i))
        require(incidence(h) > 0 and h not in anchors, "no common context")
        choices[order] = h
        treatments.append(
            {
                "order": order,
                "anchors": cells(anchors),
                "hub": h,
                "votes": incidence(h),
                "published": r["total"],
                "predicted": forecast(h, anchors) if len(anchors) == 3 else None,
                "optional_union": cost(h, anchors),
            }
        )
    h = choices["residual"]
    active_ids = active(h)
    require(h == 10572 and all(v == h for v in choices.values()), "changed context")
    compact_ids = set(compact("FHB"))
    cuts = [
        ("common", h, compact_ids - {h}),
        ("pilot", h, set(ids) - {h}),
        ("all_active", h, active_ids),
    ]
    cuts.extend(
        ("alternative", j, compact_ids - {j}) for j in sorted(compact_ids - {h})
    )
    results = []
    errors = []
    missed = {}
    for mode, b, domain in cuts:
        triplets = list(combinations(sorted(domain), 3))
        forecasted = [forecast(b, t) for t in triplets]
        actual = [cost(b, t) for t in triplets]
        best = min(forecasted)
        for t, p, q in zip(triplets, forecasted, actual, strict=True):
            if mode == "all_active" and (p != q or p == best):
                errors.append(
                    {
                        "hub": b,
                        "marks": cells(t),
                        "predicted": p,
                        "actual": q,
                        "error": q - p,
                        "singles": cells(cost(b, (i,)) for i in t),
                        "pairs": cells(cost(b, g) for g in combinations(t, 2)),
                    }
                )
                if q < p:
                    missed[tuple(sorted((*t, b)))] = q
        results.append(
            {
                "pool": mode,
                "hub": b,
                "partners": len(domain),
                "triples": len(triplets),
                "optimistic": sum(
                    p < q for p, q in zip(forecasted, actual, strict=True)
                ),
                "pessimistic": sum(
                    p > q for p, q in zip(forecasted, actual, strict=True)
                ),
                "minimum": best,
                "minimizers": forecasted.count(best),
                "correct_minimizers": sum(
                    p == q == best for p, q in zip(forecasted, actual, strict=True)
                ),
            }
        )
    require(missed == history()[3], "conditional residuals differ from D1 misses")
    report(out, "closure", treatments)
    report(out, "conditional", results)
    report(out, "residuals", errors)


def live(out):
    rows = []
    parents = []
    for case, arm in jobs("live"):
        d = out / "live" / case / arm
        run = d / "run"
        r = read(run / "RESULT.json")
        checked = read(d / "replay.stdout")
        require(
            read(d / "replay.json")["returncode"] == 0
            and len(r["proofs"]) == checked["proofs"],
            "replay failure",
        )
        require(
            all(
                checked[k] == r[k]
                for k in (
                    "lower_bound",
                    "upper_bound",
                    "gap",
                    "status",
                    "globally_optimal",
                    "observations_sha256",
                    "reference_sha256",
                    "grammar",
                )
            ),
            "wrong interval",
        )
        best = checked["best_checked"]
        require(
            all(
                best[k] == r["best_checked"][k]
                for k in ("TOTAL", "actual_UA", "literal_sha256")
            ),
            "wrong witness",
        )
        events = ledger(run)
        (route,) = [e for e in events if e["event"] == "route"]
        (request,) = [e for e in events if e["event"] == "request"]
        (search,) = [e for e in events if e["event"] == "search"]
        parents.append((checked["evidence"][0]["commit_sha256"], route["features"]))
        charged = (
            "decision",
            "uphill",
            "exchange",
            "root",
            "retention",
            "request",
            "conditional",
        )
        require(
            sum(r.get(k + "_work", 0) for k in charged)
            == r["route_work"]
            == WORK - r["route_remaining"],
            "missing charge",
        )
        require(
            route["policy"] == arm
            and route["budget"] == WORK
            and events.index(route) < events.index(request) < events.index(search),
            "wrong route",
        )
        path = [
            e
            for e in events
            if e["event"] in ("root_repair", "uphill", "exchange", "retention")
        ]
        for event in path:
            if event["event"] == "uphill" and event["complete"]:
                t = read(run / f"uphill-{event['id']:06}.json")
                ids = {x["mark"] for x in t["rights"]}
                menu = menu_for(
                    [
                        run / event["snapshot"] / "witness.pb",
                        run / event["snapshot"] / "source.pb",
                        run / "donor-000000.pb",
                    ]
                )
                check_trace(
                    "auto", t, event, ids, forced(menu, ids), local_frontier(menu, ids)
                )
                require(not event["verified"], "unexpected live winner")
        rows.append(
            {
                "policy": arm,
                "selected": route["selected"],
                "reason": route["reason"],
                "producers": cells(r["event"] for r in path),
                "stops": cells(r["stop"] for r in path),
                **{k + "_work": r.get(k + "_work", 0) for k in charged},
                "work": r["route_work"],
                "request_total": request.get("total"),
                "generation": r["grammar"]["generation"],
                "proofs": checked["proofs"],
                "lower": checked["lower_bound"],
                "upper": checked["upper_bound"],
                "ua": best["actual_UA"],
                "literal_sha256": best["literal_sha256"],
            }
        )
    require(all(p == parents[0] for p in parents), "different d4 parents")
    return rows


def grade(out):
    from concurrent.futures import ProcessPoolExecutor

    for stage in ("controls", "automatic", "targeted", "retry", "live"):
        plan = read(out / stage / "PLAN.json")
        require(
            digest(out / stage / "runner.py") == plan["driver"], "detached run plan"
        )
        require(
            all(digest(Path(p)) == h for p, h in plan["pins"].items()), "changed input"
        )
        for case, arm in plan["jobs"]:
            cmd = plan["commands"][f"{case}/{arm}"]
            execution = read(out / stage / case / arm / "solve.json")
            require(execution["argv"][-len(cmd) :] == cmd, "invocation mismatch")
    prior = audit_prior()
    report(out, "controls", audit_controls(out, prior))
    for arm in BASE:
        first = out / "controls/FHB" / arm / "run"
        current = out / "retry/FHB" / arm / "run"
        require(
            digest(first / "witness.pb") == digest(current / "witness.pb"),
            "changed FHB control",
        )
        r = read(first / "RESULT.json")
        z = read(current / "RESULT.json")
        require(
            all(r[k] == z[k] for k in ("work", "total", "ua", "products", "rows")),
            "changed control cost",
        )
    conditional(out, prior["FHB"]["scores"])
    report(out, "live", live(out))
    with ProcessPoolExecutor(max_workers=2) as pool:
        cases = ORDER
        groups = list(
            pool.map(uphill_case, [out] * len(cases), cases, [prior[k] for k in cases])
        )
    report(out, "uphill", [r for group in groups for r in group])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "stage", choices=("controls", "automatic", "targeted", "retry", "live", "grade")
    )
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpus", default="4,6")
    a = parser.parse_args()
    if a.stage == "grade":
        grade(a.out.resolve())
    else:
        if not a.binary:
            parser.error("--binary required for capture")
        capture(
            a.out.resolve(),
            a.stage,
            a.binary.resolve(strict=True),
            tuple(map(int, a.cpus.split(","))),
        )


if __name__ == "__main__":
    main()
