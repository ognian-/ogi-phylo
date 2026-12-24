"""T31 shared founders and stalls, then independent physical histories."""

from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
import os
from pathlib import Path
from random import Random
from unittest.mock import patch

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import digest, read
from t19_replan import literal_tree
from t20_live import argmax
from t24_predict import distribution
from t25_install import DONORS, dictionary
from t26_acquire import GROUPS, TOOL
from t26_branches import DRAW
from t27_search import ROLLOUT
from t28_founders import HERE, manifest, seal
from t31_forecast import SOURCES
import t26_acquire
import t26_continue
import t26_live
import t28_founders as paired
import t29_founders as held
import t30_founders as previous_panel

START = 56101
SEEDS = range(START, START + 4*GROUPS)
LANES = (0, 1)
T30 = "larch3-A30-B30.H0IyfLus/temporal"
PHASES = (*held.PHASES, "alt-branches")
SCRIPTS = (*previous_panel.SCRIPTS, "t31_founders.txt", "t31_founders.py", "t31_founders.sh")


def prefix(e, folder, g, mode="shortcut"):
    """Read the exact route with the T29 cutoff and this panel's seed map."""
    with patch.object(held, "START", START):
        return held.prefix(e, folder, g, mode)


def select(tool=None):
    held.select(tool)
    t26_acquire.START = t26_live.START = START
    t26_live.prefix = prefix


def timeline(e, folder, g, lane):
    check(lane in LANES, "invalid stream")
    return t26_live.timeline(e, folder, g)


def branch(folder, g, lane):
    check(lane in LANES, "invalid stream")
    return folder / (("" if not lane else "alt-")+f"branches-{g}")


def history():
    yield from previous_panel.history()
    yield T30, [f"{T30}/prefix-{g}/native.tsv" for g in range(GROUPS)]


def overlap(root, records):
    seeds = {int(r["seed"]) for r in records}
    keys = {r["key"] for r in records}
    check(seeds == set(SEEDS) and len(keys) == len(records), "repeated T31 ancestry")
    for path, names in history():
        past = [r for name in names for r in read(root/name)]
        labels = {int(r.get("seed") or r["lineage"].split("-")[0]) for r in past}
        known = {r["key"] for r in past}
        check(not seeds & labels and not keys & known, "cohort collision with " + path)
        yield [path, len(labels), len(known), 0, 0]


def policy(folder):
    """Recreate the pre-acquisition live lock even in an empty replay folder."""
    spec = manifest(HERE, SOURCES)
    pin = "554dbe882e73786598a1d6ee6fc9b8098bb21a5dd0122e63e28223acd58313ff"
    check(sha256(spec.encode()).hexdigest() == pin, "unfrozen live rule")
    lock = folder.parent/"live"/"protocol.sha256"
    if lock.exists():
        check(lock.read_text() == spec, "different live lock")
    return spec


def inputs(root):
    previous = previous_panel.inputs(root)
    check(previous == (root/T30/"t30-founder-inputs.sha256").read_text(),
          "changed T30 sources")
    name = T30 + "/founder-release/t30-founder-fallback.tsv"
    check(digest(root/name) == digest(HERE/"../../publication/A30-B30/t30-founder-fallback.tsv"),
          "changed T30 control")
    names = [s.split("  ", 1)[1] for s in previous.splitlines()]
    return manifest(root, [name, *names, *(k for _, files in history() for k in files)])


def price_lock(folder):
    files = [f"prefix-{g}/{k}.tsv" for g in range(GROUPS) for k in ("direct", "pledges", "gate")]
    return manifest(folder, files + [f"t31-founder-{k}.sha256" for k in ("protocol", "inputs", "policy")])


def draws_lock(folder):
    files = [f"main-{g}/{k}.tsv" for g in range(GROUPS) for k in ("runs", "events", "donors")]
    files += [(branch(folder, g, lane)/"draw.tsv").relative_to(folder)
              for g in range(GROUPS) for lane in LANES]
    return manifest(folder, [*files, "t31-founder-decisions.sha256", "opening.sha256"])


def probe_lock(folder):
    names = [p.relative_to(folder) for phase in PHASES for g in range(GROUPS)
             for p in (folder/f"{phase}-{g}").glob("*.tsv")]
    return manifest(folder, [*names, "t31-founder-draws.sha256", "t31-founder-decisions.sha256",
                             "opening.sha256"])


def token(g, lane):
    return f"T31/{g}/{lane}/fixed"


def draw(e, g, x, lane):
    """Fixed population. Count every constructed tree, including canonical skips."""
    price, count, build, fee = distribution(e, x["menu"])
    check((price, count) == (x["price"], x["count"]), "different population")
    rng = Random(int.from_bytes(sha256(token(g, lane).encode()).digest(), "big"))
    seen = set()
    rows = []
    while len(rows) < min(2, count-1):
        rank = rng.randrange(count)
        if rank in seen:
            continue
        seen.add(rank)
        tree = build(rank)
        fee += e.n*len(e.columns) + (2*e.n-1)*((e.n+63)//64)
        if tree.key == x["tree"].key:
            continue
        check(e.score(tree) == price and literal_tree(tree) <= x["menu"], "invalid sampled winner")
        rows.append([g, len(rows)+1, rank, tree.key.hex(), price, fee, tags(proper(tree))])
    return rows, fee


def evolve(tool, root, folder, g, lane):
    e = Experiment(root)
    out = branch(folder, g, lane)
    x = timeline(e, folder, g, lane)[-1]
    check(x["row"]["stall"] == "1", "unfinished prefix")
    state = t26_continue.from_frame(x)
    memo, donors, runs, log, samples = {}, [], [], [], defaultdict(set)
    for i, record in enumerate(read(out/"draw.tsv"), 1):
        anchor = e.read(parse(record["clades"]))
        key = anchor.key.hex()
        check(key == record["key"] and int(record["order"]) == i, "wrong sample")
        old = e.score(state.tree)
        u, fresh, released = t26_continue.donor(e, tool, state, anchor, out, memo, donors)
        menu = state.free | state.held
        state.tree, q, n, _, work, _ = argmax(tool, out, f"retry-{i}", e, {"job": menu})["job"]
        state.chart += work
        check(q <= min(old, e.score(u)), "lost probe")
        for t in (anchor, u, state.tree):
            samples[e.score(t)].add(proper(t))
        log.append([g, i, old, e.score(u), old-q, len(fresh), len(released), int(old < e.score(anchor))])
        runs.append(t26_live.record(g, "retry", i, state, key, u.key.hex(), q, n,
                                    e.score(u), int(record["work"])))
    e.verify(samples)
    table(out/"runs.tsv", t26_live.RUNS, runs)
    table(out/"donors.tsv", DONORS, donors)
    table(out/"probes.tsv", ROLLOUT, log)
    print("sealed probes", g, lane, len(runs), flush=True)


def run(tool, folder, root):
    check(digest(tool) == TOOL, "tool drift")
    check(not folder.exists() or not any(folder.iterdir()), "need an empty output directory")
    folder.mkdir(parents=True, exist_ok=True)
    os.environ["TMPDIR"] = str(folder)
    seal(folder/"t31-founder-policy.sha256", policy(folder))
    seal(folder/"t31-founder-protocol.sha256", manifest(HERE, SCRIPTS))
    seal(folder/"t31-founder-inputs.sha256", inputs(root))
    print("live policy locked", digest(folder/"t31-founder-policy.sha256"), flush=True)
    select(tool)
    args = [(tool, root, folder, g) for g in range(GROUPS)]
    rank = dictionary(root)
    e = Experiment(root)
    records = []
    for job in args:
        with patch.object(paired, "START", START):
            paired.direct(job)
        base = folder/f"prefix-{job[-1]}"
        rows = read(base/"direct.tsv")
        table(base/"gate.tsv", held.GATE, [held.gate(e, r, rank) for r in rows])
        records.extend(rows)
    list(overlap(root, records))
    seal(folder/"t31-founder-decisions.sha256", price_lock(folder))
    print("sealed before any quote", digest(folder/"t31-founder-decisions.sha256"), flush=True)
    for job in args:
        paired.acquire(job)
    check((folder/"t31-founder-decisions.sha256").read_text() == price_lock(folder), "decision drift")
    for job in args:
        t26_live.opening(job[1:])
    seal(folder/"opening.sha256", t26_live.seal(folder))
    for job in args:
        t26_continue.main_group(job[1:])
    for g in range(GROUPS):
        x = timeline(e, folder, g, 0)[-1]
        check(x["row"]["stall"] == "1", "unfinished prefix")
        for lane in LANES:
            out = branch(folder, g, lane)
            out.mkdir()
            rows, _ = draw(e, g, x, lane)
            table(out/"draw.tsv", DRAW, rows)
            seal(out/"draw.sha256", manifest(out, ["draw.tsv"]))
    seal(folder/"t31-founder-draws.sha256", draws_lock(folder))
    print("all draws sealed", digest(folder/"t31-founder-draws.sha256"), flush=True)
    for job in args:
        for lane in LANES:
            evolve(*job, lane)
    seal(folder/"t31-founder-probes.sha256", probe_lock(folder))
    print("all probes sealed", digest(folder/"t31-founder-probes.sha256"), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("tool", "folder", "root"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    run(a.tool.resolve(), a.folder.resolve(), a.root.resolve())
