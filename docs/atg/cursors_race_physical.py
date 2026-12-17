"""Measure proposals and local productions actually published after the opening."""

import argparse
import hashlib
import json
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from alternatives_race_grade import validate
from cursors_race_grade import plans
from cursors_race_model import ARMS, CASES, METHODS, SEED
from directed_oracle import native, parse_tree
from foundry_time_data import Physical
from frontier_actions import digest, require, table
from survive_predict import read_rows


def literal(g, graph):
    """Canonicalize complete rooted topology, local partitions and physically labeled stars."""
    obs, children, root, total, ua = parse_tree(graph, literal=True)
    branches = {child: changes for parent, slot, child, changes in graph.edges}
    stars, partitions = set(), set()

    def descend(node, live):
        genome = live.copy()
        for site, state in branches[node]:
            ref = 1 << b"ACGT".index(graph.reference[site - 1 : site].upper())
            if state != ref:
                genome[site] = state
            else:
                genome.pop(site, None)
        genotype = tuple(sorted(genome.items()))
        if not children[node]:
            tip = graph.names[node]
            require(obs[tip] == genotype, "leaf observation")
            key = tip.decode()
            return key, (g.names[key], genotype)
        subtrees, states = zip(
            *(descend(i, genome) for i in children[node]), strict=True
        )
        partition = tuple(sorted(k for k, _ in states))
        key = sum(partition), genotype
        partitions.add(partition)
        stars.add((key, tuple(sorted(states))))
        return tuple(sorted(subtrees, key=repr)), key

    shape, _ = descend(children[root][0], {})
    free = g.price(shape)
    require(free <= total, "reassignment exceeds literal")
    return {
        "shape": shape,
        "parts": partitions,
        "stars": stars,
        "free": free,
        "total": total,
        "ua": ua,
        "basis": (obs, graph.reference),
    }


def content(x):
    return hashlib.sha256(repr(x).encode()).hexdigest()


def case_history(w, c, pubs, jobs):
    g = Physical(ft.data(f"literal-{SEED}/{c}"))
    cache = {}
    observed = None

    def load(path):
        nonlocal observed
        key = digest(path)
        if key not in cache:
            rep = literal(g, native(path))
            if observed is None:
                observed = rep["basis"]
            require(rep["basis"] == observed, "non-matching literal")
            cache[key] = {**rep, "sha": key}
        return cache[key]

    prefix = []
    issued = defaultdict(list)
    checked = {}
    offers = []
    for a in ARMS:
        opening = Path(jobs[c, a, 1]["folder"]) / "run"
        inputs = [opening / "source.pb", *sorted(opening.glob("donor-*.pb"))]
        prefix.extend(load(f) for f in inputs)
        for k in (2, 4, 6, 8):
            row = pubs[c, a, k]
            stage = Path(row["folder"]) / "run" / row["snapshot"]
            witness = load(stage / "witness.pb")
            require(
                witness["total"] == witness["free"] == int(row["price"]),
                "witness price",
            )
            checked[a, k] = witness
            if k == 2:
                prefix.append(witness)
            pending = []
            i = k - 2
            for line in (stage / "LEDGER.jsonl").read_text().splitlines():
                e = json.loads(line)
                if e["event"] == "enrichment-offer":
                    pending.append(e)
                if e["event"] != "enrichment-job":
                    continue
                i += 1
                job = jobs[c, a, i]
                require(
                    len(pending) == int(job["offers"]) == e["offers"]
                    and sum(bool(t["admitted"]) for t in pending)
                    == int(job["admitted"]),
                    "wrong job",
                )
                for t in pending:
                    if not t["admitted"]:
                        continue
                    target = Path(t["path"])
                    require(target.parent == stage and t["settled"], "unsettled donor")
                    x = load(target)
                    require(
                        x["total"] == t["TOTAL"] and x["ua"] == t["actual_UA"],
                        "offer price",
                    )
                    issued[a, k].append(x)
                    if k == 2:
                        prefix.append(x)
                    offers.append(
                        {
                            "case": c,
                            "arm": a,
                            "job": i,
                            "checkpoint": k,
                            "producer": job["kind"],
                            "start": t["start_TOTAL"],
                            "literal": x["total"],
                            "free": x["free"],
                            "settled": t["settled_TOTAL"],
                            "shape": content(x["shape"]),
                            "labeled": content(sorted(x["stars"])),
                            "file": str(target),
                            "sha": x["sha"],
                        }
                    )
                pending = []
            require(i == k and not pending, "unfinished ledger")
    return prefix, issued, checked, offers


def ownership(prefix, issued, checked, a, b, end):
    """Compare b's paid proposals through end against every prefix and *all* incumbent proposals."""
    reference = [
        *prefix,
        *[checked[a, k] for k in (4, 6, 8)],
        *[x for k in (4, 6, 8) for x in issued[a, k]],
    ]
    base_shapes = {x["shape"] for x in reference}
    proposals = [x for k in (4, 6, 8) if k <= end for x in issued[b, k]]
    shapes = {x["shape"] for x in proposals} - base_shapes
    out = {
        "offers": len(proposals),
        "novel": len(shapes),
        "strict": sum(x["total"] < checked[a, 8]["free"] for x in proposals),
    }
    for key in ("parts", "stars"):
        known = set().union(*(x[key] for x in reference))
        newly = set().union(*(x[key] for x in proposals)) - known
        out[key] = len(newly)
        out["kept_" + key] = len(newly & checked[b, end][key])
        out["winner_" + key] = (
            len(newly & checked[b, end][key])
            if checked[b, end]["free"] < checked[a, 8]["free"]
            else 0
        )
    return out


def evaluate(w):
    validate(w)
    decisions = plans(w)
    pubs = {
        (r["case"], r["arm"], int(r["pair"])): r
        for r in read_rows(w / "panel/checkpoints.tsv")
        if r["reason"] == "search"
    }
    jobs = {
        (r["case"], r["arm"], int(r["offset"]) + int(r["job"])): r
        for r in read_rows(w / "panel/jobs.tsv")
    }
    require(len(pubs) == 768 and len(jobs) == 1536, "panel support")
    forecasts = {
        (r["case"], r["parent"]): r
        for r in read_rows(w / "race/forecasts.tsv")
        if r["cap"] == "256"
    }
    all_offers = []
    pair_rows = []
    for c in CASES:
        prefix, issued, checked, offers = case_history(w, c, pubs, jobs)
        all_offers.extend(offers)
        a = decisions[c, "leader", 256]["incumbent"]
        for b in ARMS:
            if b == a:
                continue
            row = forecasts[c, b]
            room = int(row["room"])
            end = 2
            for k in (4, 6, 8):
                required = (
                    int(pubs[c, a, 4 if k == 4 else 8]["arm_work"])
                    - int(pubs[c, a, 2]["arm_work"])
                    + int(pubs[c, b, k]["arm_work"])
                    - int(pubs[c, b, 2]["arm_work"])
                )
                if room >= required:
                    end = k
            for at in (4, 6, 8, "paid"):
                used = at if at != "paid" else end
                metrics = ownership(prefix, issued, checked, a, b, used)
                pair_rows.append(
                    {
                        "case": c,
                        "leader": a,
                        "parent": b,
                        "at": at,
                        "jobs": used,
                        "margin": checked[a, 8]["free"] - checked[b, used]["free"],
                        **metrics,
                    }
                )
    require(
        sum(int(row["admitted"]) for row in jobs.values()) == len(all_offers),
        "lost offers",
    )
    totals = []
    for at in (4, 6, 8, "paid"):
        for m in ("both", *METHODS[2:]):
            rows = [
                r
                for r in pair_rows
                if r["at"] == at
                and (
                    m == "both" or r["parent"] == decisions[r["case"], m, 256]["parent"]
                )
            ]
            totals.append(
                {
                    "at": at,
                    "method": m,
                    "pairs": len(rows),
                    "improve": sum(r["margin"] > 0 for r in rows),
                    "new_pair": sum(bool(r["novel"]) for r in rows),
                    "local_pair": sum(bool(r["parts"]) for r in rows),
                    **{key: sum(r[key] for r in rows) for key in metrics},
                }
            )
    return {"offers": all_offers, "unique": pair_rows, "rights": totals}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in evaluate(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(name, len(batch))
