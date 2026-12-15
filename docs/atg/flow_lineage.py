"""E3 paired branch reconstruction and retrospective paid checkpoints.

Plan reads the historical slate only. Grade requires independently sealed choices
and completed grading of every branch. Check regenerates and compares all rows.
"""

import argparse
import hashlib
import json
import sys
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

import geo_work as g
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from larch3_shared.geometry import _fields, _mutation

STAGES = ("action", "arrival", *(f"search{i}" for i in range(1, 5)))
PINS = ("source", "witness", "trace", "commit")
OLD = Path("../ogi-phylo-results/atg-geometry.ymScrxGV/fresh")
DIMS = (
    "source",
    "witness",
    "topology",
    "root_partition",
    "root_label",
    "literal",
    "ua",
)
require = g.require


def lock(old, points):
    plan = {
        "primary": "temporal_tie vs direct at four jobs. Positive saving favors temporal_tie.",
        "secondary": "Exact mean literal savings from Q25(job1) to Q75(job4), plus pooled Q25 to Q75. Costs sampled from historical four-job runs only.",
        "meter": g.PLAN["meters"],
        "fallback": g.PLAN["fallback"],
        "prior": g.digest(old / "actions/held.tsv"),
        "runs": len(points),
        "episodes": "All nonholds vs hold. All nonhold pairs within a founder tied on immediate score. Also packed vs graft and packed vs split within a partner.",
        "meters": {},
    }

    def q(v):
        return (
            np.quantile(v, [0.25, 0.5, 0.75], method="inverted_cdf")
            .astype(int)
            .tolist()
        )

    for m in g.METERS:
        costs = np.array([[p[m] for p in path[1:]] for path in points.values()])
        plan["meters"][m] = {
            **{f"job{i + 1}": q(col) for i, col in enumerate(costs.T)},
            "pooled": q(costs.ravel()),
        }
    return plan


def sha(data):
    return hashlib.sha256(data).hexdigest()


def topology(raw):
    """Read only TREE adjacency and names. Each child cover is canonical."""
    labels = {}
    children = defaultdict(list)
    attached = set()
    for tag, w, blob in _fields(raw):
        if w != 2 or tag not in (1, 2):
            continue
        if tag == 1:
            parent = child = 0
            for k, wire, v in _fields(blob):
                if wire == 0 and k == 2:
                    parent = v
                if wire == 0 and k == 4:
                    child = v
            children[parent].append(child)
            require(child not in attached, "multiple incoming TREE edges")
            attached.add(child)
        else:
            node = 0
            names = []
            for k, wire, v in _fields(blob):
                if wire == 0 and k == 1:
                    node = v
                if wire == 2 and k == 2:
                    names.append(v.decode())
            labels[node] = names
    (ua,) = labels.keys() - attached
    (root,) = children[ua]
    clades = []

    def visit(v):
        if v not in children:
            (label,) = labels[v]
            return (label,)
        clade = tuple(sorted(y for u in children[v] for y in visit(u)))
        clades.append(clade)
        return clade

    partition = sorted(visit(u) for u in children[root])
    require(len({x for p in partition for x in p}) == 28, "leaf roster")
    return sha(g.encode(partition)), sha(g.encode(sorted(clades))), frozenset(clades)


def physical(raw, trace):
    """Identify the physical edge leaving UA via the witness derivation."""
    stream = iter(trace.splitlines())
    meta = json.loads(next(stream))
    target = meta["witness_trace"]
    require(meta["source_sha256"] == sha(raw), "trace source")
    if target is None:
        return None, None, None
    for line in stream:
        r = json.loads(line)
        if r.get("id") == target:
            (star,) = [s for s in r["stars"] if s[1] is None]
            (edge,) = star[2]
            parent, child = star[0], edge[2]
            break
    else:
        raise ValueError("absent witness derivation")
    for tag, w, blob in _fields(raw):
        if w != 2 or tag != 1:
            continue
        p = v = 0
        writes = []
        for k, wire, value in _fields(blob):
            if k == 2 and wire == 0:
                p = value
            if k == 4 and wire == 0:
                v = value
            if k == 5 and wire == 2 and p == parent and v == child:
                writes.append(_mutation(value))
        if p == parent and v == child:
            return sha(g.encode(sorted(writes))), child, target
    raise ValueError("missing selected edge")


def matches(mark, root, clades, footprint=False):
    if not mark:
        return None
    r, a, b, c, k = mark.split("/")
    return int(
        (footprint or r == root)
        and tuple(sorted((a, b, c))) in clades
        and tuple(sorted((a, (b, c)[int(k)]))) in clades
    )


def branch(run, row, points, cache):
    case, a = row["case"], row["candidate_id"]
    key = {"case": case, "candidate_id": a}
    obs = g.read(run.parent / "check.stdout")
    basis = {t: obs[t + "_sha256"] for t in ("observations", "reference")}
    n = int(row["donors"])
    stages = (
        ["bootstrap", "history1", "history2", "prefix"]
        + (["install1"] if n == 2 else [])
        + (["action"] if n else [])
        + list(STAGES[1:])
    )
    clock = Counter()
    roots = {
        topology((run / f).read_bytes())[0]: r
        for r, f in zip("AB", ("source.pb", "donor-000000.pb"), strict=True)
    }
    require(len(roots) == 2, "ambiguous parent roots")
    path = {}
    rows = []
    events = []
    seen = defaultdict(set)
    prev = {}
    production = replay = intake = session = prev_total = 0
    lower = upper = None
    for seq, line in enumerate((run / "LEDGER.jsonl").read_text().splitlines()):
        e = json.loads(line)
        kind = e["event"]
        clock[kind] += 1
        if kind == "profile":
            require(
                all(e.get(t + "_sha256") == v for t, v in basis.items()),
                "unmatched intake",
            )
            intake += e["work"]
        elif kind == "commit":
            stage = stages[len(rows)]
            snapshot = run / e["snapshot"]
            blobs = {
                k: (snapshot / (k + ext)).read_bytes()
                for k, ext in [
                    ("source", ".pb"),
                    ("witness", ".pb"),
                    ("trace", ".jsonl"),
                ]
            }
            hashes = {k: e[k + "_sha256"] for k in PINS}
            require(all(sha(x) == hashes[k] for k, x in blobs.items()), "snapshot pin")
            intake += sum(map(len, blobs.values()))
            session = sum(e[t] for t in g.SESSION)
            if hashes["witness"] not in cache:
                cache[hashes["witness"]] = topology(blobs["witness"])
            part, tree, clades = cache[hashes["witness"]]
            root = roots.get(part, "other")
            label, node, wtrace = physical(blobs["source"], blobs["trace"])
            current = {
                **key,
                "seq": seq,
                "stage": stage,
                "snapshot": e["snapshot"],
                "generation": e["generation"],
                "epoch": e["epoch"],
                "accepted": int(e["accepted"]),
                "donor": e["donor"],
                "jobs": e["jobs"],
                "rounds": e["rounds"],
                "nodes": e["nodes"],
                "edges": e["edges"],
                "literal": e["total"],
                "ua": e["ua"],
                **hashes,
                "topology": tree,
                "root_partition": part,
                "root": root,
                "root_label": label,
                "native_root": node,
                "witness_trace": wtrace,
                "x": matches(row["anchor"], root, clades),
                "y": matches(row["partner"], root, clades),
                "x_local": matches(row["anchor"], root, clades, True),
                "y_local": matches(row["partner"], root, clades, True),
                **{k: e[k] for k in g.SESSION},
            }
            for k in DIMS:
                current[k + "_repeat"] = int(current[k] in seen[k])
                current[k + "_changed"] = (
                    int(prev and prev[k] != current[k]) if prev else None
                )
                seen[k].add(current[k])
            current["gain"] = prev["literal"] - current["literal"] if prev else None
            rows.append(current)
            path[stage] = current
            prev = current
        elif kind == "proof":
            production += e["work"] + e["guide_work"]
            replay += e["verify_work"]
            if e["verified"]:
                lower = (
                    e["lower_bound"] if lower is None else max(lower, e["lower_bound"])
                )
                upper = (
                    e["upper_bound"] if upper is None else min(upper, e["upper_bound"])
                )
        else:
            require(
                kind == "search" and e["seed"] == 788038 + clock["search"],
                "search schedule",
            )
        total = intake + session + production + replay
        require(total >= prev_total, "meter rollback")
        events.append(
            {
                **key,
                "seq": seq,
                "event": kind,
                "reason": e.get("reason", e.get("kind")),
                "ordinal": clock[kind],
                "owner": prev.get("snapshot"),
                "generation": prev.get("generation"),
                "literal": prev.get("literal"),
                "profile": intake,
                "session": session,
                "production": production,
                "replay": replay,
                "paid": total,
                "delta": total - prev_total,
                "lower": lower,
                "upper": upper,
                "receipt": e.get("dir") if kind == "proof" else None,
                "verified": e.get("verified"),
                "seed": e.get("seed"),
                "elapsed_ns": e.get("elapsed_ns"),
                "production_ns": e.get("production_ns"),
                "verification_ns": e.get("verification_ns"),
            }
        )
        prev_total = total
    require(len(rows) == len(stages), "missing commit")
    if n == 0:
        path["action"] = path["prefix"]
    for i, stage in enumerate(STAGES):
        v = path[stage]
        require(v["literal"] == int(row[stage]), "stage price")
        if i:
            paid = next(
                ev
                for ev in reversed(events)
                if ev["owner"] == v["snapshot"] and ev["event"] != "profile"
            )
            require(paid["paid"] == points[i - 1]["total"], "independent receipt bill")
    pins = {
        "founder": g.digest(run / "source.pb"),
        "external": g.digest(run / f"donor-{3 + n:06}.pb"),
        **basis,
        **{f"prefix_{k}": path["prefix"][k] for k in ("witness", "source", "trace")},
    }
    return events, rows, path, pins


def details(run, case, arm, path):
    """Nested producers are already paid in session work."""
    for j in range(1, 5):
        a, b = path[STAGES[j]], path[STAGES[j + 1]]
        ledger = run / b["snapshot"] / "LEDGER.jsonl"
        inner = [json.loads(line) for line in ledger.read_text().splitlines()]
        (job,) = [e for e in inner if e["event"] == "enrichment-job"]
        require(
            job["input_TOTAL"] == a["literal"] and job["complete"], "inner job mismatch"
        )
        require(job["work"] == b["producer_work"] - a["producer_work"], "job charge")
        require(job["generation"] == a["generation"], "job source generation")
        yield {
            "case": case,
            "candidate_id": arm,
            "stage": STAGES[j + 1],
            "ledger": g.digest(ledger),
            **{
                k: job[k]
                for k in (
                    "kind",
                    "stop",
                    "depth",
                    "work",
                    "offers",
                    "input_TOTAL",
                    "wall_ns",
                )
            },
            "gain": a["literal"] - b["literal"],
            "x_local_changed": int(a["x_local"] != b["x_local"]),
            "y_local_changed": int(a["y_local"] != b["y_local"]),
        }


def contrast(case, name, a, b, paths):
    ref, arm = paths[a], paths[b]
    x, y = ref["action"], arm["action"]

    def different(stage, k):
        return ref[stage][k] != arm[stage][k]

    def first(k):
        return next((t for t in STAGES if different(t, k)), "never")

    saved = {t: ref[t]["literal"] - arm[t]["literal"] for t in STAGES}
    return {
        "case": case,
        "pair": name,
        "ref": a,
        "arm": b,
        "distinct": int(a != b),
        "same_witness": int(x["witness"] == y["witness"]),
        "same_topology": int(x["topology"] == y["topology"]),
        "same_root": int(x["root_partition"] == y["root_partition"]),
        "same_label": int(x["root_label"] == y["root_label"]),
        "same_source": int(x["source"] == y["source"]),
        "same_arrival_witness": int(not different("arrival", "witness")),
        "same_arrival_topology": int(not different("arrival", "topology")),
        **{f"first_{k}": first(k) for k in DIMS},
        **{f"saved_{t}": v for t, v in saved.items()},
        "first_advantage": next((t for t, v in saved.items() if v > 0), "never"),
        "reversal": int(saved["action"] * saved["search4"] < 0),
        "split_after_arrival": int(
            saved["action"] == saved["arrival"] == 0 and saved["search4"] != 0
        ),
        "terminal_changed": int(saved["search4"] != 0),
    }


def comparisons(case, paths, picks):
    def item(name, a, b):
        return contrast(case, name, a, b, paths)

    for a in g.ACTION[1:]:
        yield item("vs_hold", "hold", a)
    for i in range(3):
        for pack in ("graft", "split"):
            yield item(pack, f"{i}-packed", f"{i}-{pack}")
    for a, b in combinations(g.ACTION[1:], 2):
        if paths[a]["action"]["literal"] == paths[b]["action"]["literal"]:
            yield item("tied", a, b)
    if picks:
        yield item("primary", picks[case, "direct"], picks[case, "temporal_tie"])


def reports(events, commits, pairs):
    counts = Counter(r["event"] for r in events)
    proofs = [e for e in events if e["event"] == "proof"]
    verified = sum(e["verified"] for e in proofs)
    stages = []
    for t in dict.fromkeys(v["stage"] for v in commits):
        rows = [r for r in commits if r["stage"] == t]
        stages.append(
            {
                "stage": t,
                "n": len(rows),
                "accepted": sum(r["accepted"] for r in rows),
                "gain": sum(r["gain"] or 0 for r in rows),
                "improve": sum((r["gain"] or 0) > 0 for r in rows),
                "other": sum(r["root"] == "other" for r in rows),
                "root_missing": sum(r["root_label"] is None for r in rows),
                "n_y": sum(r["y"] is not None for r in rows),
                **{
                    k: sum(r[k] or 0 for r in rows)
                    for k in ("x", "y", "x_local", "y_local")
                },
                **{
                    k + s: sum(r[k + s] or 0 for r in rows)
                    for k in DIMS
                    for s in ("_changed", "_repeat")
                },
            }
        )
    strata = defaultdict(list)
    for r in pairs:
        tag = r["pair"]
        strata[tag, "all"].append(r)
        if tag == "tied":
            strata[
                tag, "same_witness" if r["same_witness"] else "different_witness"
            ].append(r)
            if r["saved_arrival"] == 0:
                strata[
                    tag,
                    "arrival_tie_same_witness"
                    if r["same_arrival_witness"]
                    else "arrival_tie_different_witness",
                ].append(r)
            if r["same_witness"] and not r["same_source"]:
                strata[tag, "same_witness_changed_source"].append(r)
        else:
            strata[
                tag,
                (
                    "better"
                    if r["saved_action"] > 0
                    else "worse"
                    if r["saved_action"] < 0
                    else "tie"
                ),
            ].append(r)
    conditional = []
    for (tag, subset), rows in sorted(strata.items()):
        conditional.append(
            {
                "pair": tag,
                "subset": subset,
                "n": len(rows),
                "founders": len({r["case"] for r in rows}),
                **{
                    k: sum(r[k] for r in rows)
                    for k in (
                        "distinct",
                        "same_witness",
                        "same_source",
                        "terminal_changed",
                        "split_after_arrival",
                        "reversal",
                    )
                },
                **{
                    t: sum(r["first_literal"] == t for r in rows)
                    for t in (*STAGES, "never")
                },
                "wins": sum(r["saved_search4"] > 0 for r in rows),
                "losses": sum(r["saved_search4"] < 0 for r in rows),
                **{"saved_" + t: sum(r["saved_" + t] for r in rows) for t in STAGES},
            }
        )
    audit = {
        "counts": {**counts, "request": counts["request"]},
        "proofs_verified": verified,
        "full_records": len(events),
        "total": sum(e["delta"] for e in events),
        "proof_charge": sum(e["delta"] for e in proofs),
    }
    return {"stages": stages, "conditional": conditional}, audit


def evaluate(base, out, plan, panel, check, fresh):
    cases, by, points = panel
    folder = base / "actions/held"
    pins = g.read(folder / "SUMMARY.json")
    require(pins["plan"] == g.digest(folder / "PLAN.json"), "pin plan")
    picks = {}
    if fresh:
        file = base / "predict/choices.tsv"
        require(
            g.digest(file)
            == g.read(file.with_name("freeze.json"))["choices_sha256"]
            == pins["choices"],
            "prediction lock",
        )
        for r in g.tsv(file):
            k = r["case"], r["model"]
            require(
                k not in picks and (r["case"], r["candidate_id"]) in by, "nomination"
            )
            picks[k] = r["candidate_id"]
    events = []
    commits = []
    pairs = []
    roster = []
    nested = []
    for case in cases:
        cache = {}
        paths = {}
        common = {}
        for a in g.ACTION:
            v, u, paths[a], basis = branch(
                folder / "runs" / case / a / "run", by[case, a], points[case, a], cache
            )
            nested.extend(
                details(folder / "runs" / case / a / "run", case, a, paths[a])
            )
            events.extend(v)
            commits.extend(u)
            for k, value in basis.items():
                require(value == common.setdefault(k, value), "different branch " + k)
        roster.append({"case": case, **common})
        pairs.extend(comparisons(case, paths, picks))
    tables, audit = reports(events, commits, pairs)
    tables["jobs"] = nested
    audit["producers"] = dict(Counter(r["kind"] + "/" + r["stop"] for r in nested))
    audit["local_changes"] = {
        m: sum(r[m + "_local_changed"] for r in nested) for m in "xy"
    }
    tables.update(
        {"events": events, "commits": commits, "branches": roster, "episodes": pairs}
    )
    require(
        audit["total"] == sum(int(r["work"]) for r in by.values()), "aggregate meter"
    )
    if fresh:
        # Keep the older numerical implementation and substitute the frozen
        # challenger in its internal comparison slot. All outputs name the arm.
        selected = {
            m: [
                (
                    c,
                    "hold"
                    if m == "hold"
                    else picks[c, "temporal_tie" if m == "combined" else m],
                )
                for c in cases
            ]
            for m in ("hold", "direct", "combined")
        }
        work = g.summaries(cases, by, points, selected, plan)
        for rows in work.values():
            for r in rows:
                for k in ("base", "arm", "model"):
                    if r.get(k) == "combined":
                        r[k] = "temporal_tie"
        tables.update(work)
    if not check:
        out.mkdir(exist_ok=True)
    for k, v in tables.items():
        g.store(out / (k + ".tsv"), g.table(v), check)
    audit.update(
        {
            "pins": pins,
            "cases": len(cases),
            "branches": len(by),
            "tables": {k: g.digest(out / (k + ".tsv")) for k in tables},
        }
    )
    g.store(out / "audit.json", g.encode(audit), check)
    print(out, audit["counts"], audit["proofs_verified"], audit["total"], flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("op", choices=("plan", "grade", "check"))
    parser.add_argument("archive", type=Path)
    parser.add_argument("--old", type=Path, default=OLD)
    parser.add_argument("--fresh", type=Path)
    args = parser.parse_args()
    out = args.archive / "lineage"
    check = args.op == "check"
    if args.op != "grade":
        out.mkdir(exist_ok=True)
        prior = g.cohort(args.old, "held", 60, 4)
        plan = lock(args.old, prior[2])
        g.store(out / "plan.json", g.encode(plan), check)
        evaluate(args.old, out / "old", plan, prior, check, False)
    if args.op != "plan":
        base = args.fresh or args.archive / "fresh"
        prediction = g.read(args.archive / "lock.json")["predictions"]
        require(
            g.digest(base / "predict/freeze.json")
            == prediction["fresh/predict/freeze.json"],
            "forecast commitment",
        )
        plan = g.read(out / "plan.json")
        require(g.digest(args.old / "actions/held.tsv") == plan["prior"], "prior lock")
        require(
            g.digest(base / "predict/choices.tsv")
            == g.read(base / "actions/held/SUMMARY.json")["choices"],
            "sealed grades required",
        )
        evaluate(base, out / "fresh", plan, g.cohort(base, "held", 120, 4), check, True)


if __name__ == "__main__":
    main()
