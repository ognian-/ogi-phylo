"""Audit coherent forecasts on paid physical grammars and trace named reply use."""

import argparse
import time
from collections import defaultdict
from functools import cache
from pathlib import Path

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import Landscape
from directed_oracle import native
from frontier_actions import digest, ledger, require, table
from memory_temporal import CLOCKS
from memory_temporal_profiles import Blocks
from phase_tie_repair import rooted, snapshot
from survive_predict import read_rows


def exact(graph, h):
    """Minimize over actual child IDs in each physical parent slot."""
    arcs = defaultdict(lambda: defaultdict(set))
    incoming = set()
    for parent, slot, child, _ in graph.edges:
        arcs[parent][slot].add(child)
        incoming.add(child)
    (ua,) = set(graph.names) - incoming

    @cache
    def cost(u):
        if not arcs[u]:
            return h.leaves[h.tips[graph.names[u].decode()]]
        state = sum(
            np.minimum.reduce([cost(v) for v in group]) for group in arcs[u].values()
        )
        if u == ua:
            return state[:, 0]
        return (state[:, :, None] + h.dist).min(axis=1)

    result = cost(ua)
    joint = result[: h.width]
    single = result[h.width :].reshape(h.width, 3).sum(1)
    require((joint >= single).all(), "negative physical gap")
    return joint, single


def audit_profile(k, base, paths, trees, features):
    out = []
    bank = base.base
    for i, path in enumerate(paths):
        if i:
            bank = base.extend(bank, trees[i - 1])
        a, b = base.profile(bank)
        p, s = exact(native(path), base)
        require(int(features[f"gap{i}"]) == int((a - b).sum()), "sealed profile")
        out.append(
            {
                "case": k[0],
                "parent": k[1],
                "stage": i,
                "source": digest(path),
                "blocks": len(a),
                "joint": int(p.sum()),
                "single": int(s.sum()),
                "gap": int((p - s).sum()),
                "projected_joint": int(a.sum()),
                "projected_single": int(b.sum()),
                "changed_joint": int((p != a).sum()),
                "changed_single": int((s != b).sum()),
                "projected_blocks": ",".join(map(str, a)),
                "physical_blocks": ",".join(map(str, p)),
            }
        )
    return out


def splits(t, names):
    groups = set()

    def visit(u):
        if isinstance(u, str):
            return names[u]
        k = sum(map(visit, u))
        groups.add(k)
        return k

    visit(t)
    return groups


def track(candidates, observed):
    return {k: len(v & observed) for k, v in candidates.items()}


def uptake(run, k, clock, g, first, replies):
    initial = snapshot(run / "grammar-000002/witness.pb")[0]
    old = splits(initial, g.names)
    strict = g.moves(initial)
    legal = {rooted(t) for _, t in strict.values()}
    available = {
        "reply": {r for f, r in replies} - old,
        "conditioned": {r for f, r in replies if f in old} - old,
        "first": first - old,
        "strict": set(strict),
    }
    available["reply_only"] = available["reply"] - available["strict"] - first
    seen = set()
    active = []
    jobs = []
    stages = []
    for j in range(4):
        folder = run / f"search-{j:06}"
        for e in ledger(folder):
            if e["event"] == "enrichment-offer" and e["admitted"] and "path" in e:
                active.append(snapshot(Path(e["path"]))[0])
            if e["event"] != "enrichment-job":
                continue
            present = set().union(*(splits(t, g.names) for t in active)) - old
            fresh = present - seen
            seen.update(present)
            jobs.append(
                {
                    "case": k[0],
                    "parent": k[1],
                    "schedule": clock,
                    "job": len(jobs) + 1,
                    "kind": e["kind"],
                    "offers": len(active),
                    "exact": sum(t in legal for t in active),
                    "added": len(fresh),
                    "new_ids": ",".join(map(str, sorted(fresh))),
                    **track(available, fresh),
                }
            )
            active = []
        require(not active and len(jobs) == 2 * (j + 1), "paired jobs")
        shape = snapshot(folder / "witness.pb")[0]
        end = splits(shape, g.names) - old
        stages.append(
            {
                "case": k[0],
                "parent": k[1],
                "schedule": clock,
                "jobs": 2 * (j + 1),
                "added": len(end),
                "ids": ",".join(map(str, sorted(end))),
                **{f"all_{tag}": len(v) for tag, v in available.items()},
                **{f"seen_{tag}": n for tag, n in track(available, seen).items()},
                **track(available, end),
            }
        )
    return jobs, stages


def analyze(m, check=False, watch=False, pilot=False):
    d = m / "temporal"
    selected = sorted(
        {
            (r["case"], r["parent"])
            for r in read_rows(d / "decisions.tsv")
            if r["parent"] != "ordinary"
        }
    )
    roster = {r["case"]: r for r in read_rows(m / "policy/roster.tsv")}
    features = {(r["case"], r["parent"]): r for r in read_rows(d / "features.tsv")}
    props = {(r["case"], r["parent"]): r for r in read_rows(d / "fresh/parents.tsv")}
    first = defaultdict(set)
    second = defaultdict(set)
    for r in read_rows(d / "fresh/arcs.tsv"):
        first[r["case"], r["parent"]].add(int(r["split"]))
    for r in read_rows(d / "fresh/replies.tsv"):
        second[r["case"], r["parent"]].add((int(r["split"]), int(r["reply_split"])))
    profiles, jobs, stages = [], [], []
    last = None
    t = time.monotonic()
    for i, k in enumerate(selected):
        if pilot and i == 5:
            break
        c, p = k
        paths = {s: m / "panel/branches" / c / p / s / "run" for s in CLOCKS}
        while watch and not all(
            (folder / "RESULT.json").exists() for folder in paths.values()
        ):
            require(time.monotonic() - t < 1500, "missing paid run")
            time.sleep(2)

        def common(relative, paths=paths):
            files = [folder / relative for folder in paths.values()]
            require(len(set(map(digest, files))) == 1, "different admission")
            return files[0]

        src = [common(f"grammar-{j:06}/source.pb") for j in range(3)]
        common("grammar-000002/witness.pb")
        if c != last:
            x = ft.data(f"literal-7719318/{c}")
            g = Landscape(x)
            h = Blocks(x, Path(roster[c]["snapshot"]) / "source.pb")
            last = c
        trees = [snapshot(Path(props[k][tag]))[0] for tag in ("neutral", "child")]
        profiles.extend(audit_profile(k, h, src, trees, features[k]))
        for clock, run in paths.items():
            a, b = uptake(run, k, clock, g, first[k], second[k])
            jobs.extend(a)
            stages.extend(b)
        if i % 20 == 0:
            print(i, c, p, len(jobs), flush=True)
    print(
        len(jobs), len(stages), len(profiles), sum(z["changed_joint"] for z in profiles)
    )
    if not pilot:
        for name, rows in [
            ("admissions", profiles),
            ("offers", jobs),
            ("retention", stages),
        ]:
            table(d / f"{name}.tsv", rows, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("m", type=Path)
    for key in ("check", "watch", "pilot"):
        cli.add_argument("--" + key, action="store_true")
    a = cli.parse_args()
    analyze(a.m, a.check, a.watch, a.pilot)
