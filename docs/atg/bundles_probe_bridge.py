"""Construct an interaction whose value depends on a newly available interior context."""

import argparse
import hashlib
import time
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
import frontier_trials as ft
from bundles_panel_starts import install
from bundles_probe import SEED, compressed, evaluate, native, rights, snapshot
from bundles_probe_pay import pay
from construct_panel_donors import seal
from construct_spectral_graph import Landscape
from foundry_policy import assign, encode_source
from frontier_actions import digest, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from next_paid_quartet import replace
from reach_panel_runs import pin
from survive_predict import read_rows


def search(w, g):
    """NNIs deep enough to leave two intact ancestors and a nontrivial exterior."""
    start = g.score(w)

    def visit(t, path):
        if isinstance(t, str):
            return
        require(len(t) == 2, "binary witness")
        for a, b in (t, t[::-1]):
            if not isinstance(a, str) and len(path) >= 4:
                for c, d in (a, a[::-1]):
                    new = (c, (b, d))
                    gain = start - g.score(replace(w, t, new))
                    if gain > 0:
                        yield gain, path[-2], path[-1], t, new
            yield from visit(a, [*path, t])

    return max(visit(w, []), key=lambda v: v[0], default=None)


def leafset(t):
    return {t} if isinstance(t, str) else set.union(*(leafset(c) for c in t))


def tag(old, neighbors):
    """Two novel letters absent from the neighbors give equal incident edge cost."""
    for k in range(len(old)):
        choices = sorted(set(range(4)) - {old[k], *(v[k] for v in neighbors)})
        if len(choices) >= 2:
            return k, *[old[:k] + [c] + old[k + 1 :] for c in choices[:2]]
    raise ValueError("no one-site equal-cost tag")


def sample(spec, prefix, out, check):
    case = spec["case"]
    x = ft.data(f"literal-{SEED}/{case}")
    g = Landscape(x)
    path = Path(prefix["snapshot"])
    w, basis, price = snapshot(path / "witness.pb")
    require(price == int(prefix["score"]) == g.score(w), "prefix mismatch")
    found = search(w, g)
    if found is None:
        return []
    gain, p, n, t, new = found
    alt = replace(n, t, new)
    direct = replace(w, t, new)

    def exterior(u):
        return (u, *sorted(set(x["leaves"]) - leafset(u)))

    a, b = exterior(p), exterior(alt)
    sa, _ = assign(x, a)
    sb, _ = assign(x, b)
    sd, _ = assign(x, direct)
    tips, tip, weights = compressed(x)
    founder = rights(native(Path(spec["snapshot"]) / "source.pb"), tips)
    prefix_edges = rights(native(path / "source.pb"), tips)
    witness = rights(native(path / "witness.pb"), tips)
    require(witness <= prefix_edges, "prefix did not preserve the literal")

    def key(u):
        bits = sum(tips[v] for v in leafset(u))
        keys = {v for v, _, _ in witness if v is not None and sum(v[1]) == bits}
        require(len(keys) == 1, "unknown occurrence")
        return keys.pop()

    def states(u):
        return [b"ACGT".index(c) for c in key(u)[0]]

    sa[p] = states(p)
    site, match, miss = tag(states(n), [sb[b], *[sb[c] for c in alt]])
    sa[n] = sb[alt] = match
    paths = {}
    rows = []
    for name, shape, state in (
        ("A", a, sa),
        ("B", b, sb),
        ("miss", b, {**sb, alt: miss}),
        ("direct", direct, sd),
    ):
        src = out / "files" / case / (name + ".pb")
        if not check:
            src.parent.mkdir(parents=True, exist_ok=True)
            encode_source(src, x["reference"].encode(), [(shape, state)])
        _, obs, plain = snapshot(src)
        require(obs == basis, "unmatched observations")
        paths[name] = (src, rights(native(src), tips), plain)
    require(
        paths["B"][2] == paths["miss"][2] and paths["direct"][2] == price - gain,
        "literal contrast",
    )
    for parent, first, second in (
        ("match", "A", "B"),
        ("miss", "A", "miss"),
        ("direct", "direct", "A"),
    ):
        f, aa, c1 = paths[first]
        s, bb, c2 = paths[second]
        info = evaluate(tip, weights, founder, prefix_edges, aa, bb)
        rows.append(
            {
                "case": case,
                "parent": parent,
                "method": parent,
                "file1": str(f),
                "file2": str(s),
                "sha1": digest(f),
                "sha2": digest(s),
                "literal1": c1,
                "literal2": c2,
                "gain": gain,
                "tag_site": site,
                "context_tips": len(leafset(p)),
                "bridge_tips": len(leafset(n)),
                **info,
            }
        )
    return rows


def gather(root):
    specs = {r["case"]: r for r in read_rows(root / "panel/roster.tsv")}
    prefixes = {r["case"]: r for r in read_rows(root / "panel/none.tsv")}
    require(len(specs) == len(prefixes) == 64, "incomplete prefixes")
    return specs, prefixes


def propose(root, check):
    start = time.process_time()
    out = root / "probe/bridge"
    specs, prefixes = gather(root)
    rows = []
    for case, spec in specs.items():
        rows.extend(sample(spec, prefixes[case], out, check))
        print(case, len(rows), round(time.process_time() - start, 4), flush=True)
    order = sorted(
        {r["case"] for r in rows},
        key=lambda c: hashlib.sha256(f"{SEED}/bridge/{c}".encode()).digest(),
    )
    chosen = [r for c in order[:8] for r in rows if r["case"] == c]
    pins = [
        Path(__file__),
        out / "plan.json",
        root / "probe/freeze.json",
        Path(__file__).with_name("bundles_probe.py"),
    ]
    for name, data in (("prices", rows), ("selected", chosen)):
        dst = out / f"{name}.tsv"
        table(dst, data, check=check or dst.exists())
        pins.append(dst)
    seal(out / "freeze.json", pins, check)
    print("done", len(rows), len(chosen), time.process_time() - start, flush=True)


def purchase(root, cpus, check):
    out = root / "probe/bridge"
    pin(out / "freeze.json")
    specs, prefixes = gather(root)
    arms = {
        "match": ("both", "left", "right"),
        "miss": ("both", "right"),
        "direct": ("left",),
    }
    tasks = [(r, k) for r in read_rows(out / "selected.tsv") for k in arms[r["parent"]]]
    seal(
        out / "dispatch.json",
        [out / "freeze.json", root / "probe/dispatch.json", Path(__file__)],
        check or (out / "dispatch.json").exists(),
    )

    def job(task, cpu):
        row, arm = task
        c = row["case"]
        return pay(root, out, specs[c], prefixes[c], row, arm, cpu, check)

    with patch.object(runs, "install", install):
        records = [item for group in lanes(tasks, cpus, job) for item in group]
    target = out / "calls.tsv"
    table(target, records, check=check or target.exists())
    print(target, len(records), digest(target), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--pay", action="store_true")
    cli.add_argument("--cpus", default="15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    if args.pay:
        purchase(args.root.resolve(), affinity(args.cpus), args.check)
    else:
        propose(args.root.resolve(), args.check)
