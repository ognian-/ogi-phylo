"""Prospective T29 cutoff-14 fallback. Seal choices before paired controls."""

from argparse import ArgumentParser
import os
from pathlib import Path

from a15_founder import Experiment, check, parse, table
from a15_founder_native import digest, read
from t18_founder_addresses import Shape
from t19_replan import merged
from t23_live import State
from t25_install import dictionary
from t26_acquire import GROUPS, TOOL
from t26_live import EMPTY, timeline
from t28_founders import HERE, PHASES, depth, manifest, seal
import t26_acquire
import t26_continue
import t26_live
import t28_founders as prior

START = 54101
SEEDS = range(START, START + 4*GROUPS)
CUTOFF = 14
T28 = "larch3-A28-B28.6yV6R34x/temporal"
SCRIPTS = (*prior.SCRIPTS, "t29_founders.txt", "t29_founders.py", "t29_founders.sh")
GATE = "seed group donor source action scanned destination reads cutoff admit"
NATIVE = t26_live.prefix


def select(tool=None):
    """Use the T29 seed map and chosen histories for T26 timeline readers."""
    t26_acquire.START = t26_live.START = START
    t26_live.prefix = prefix
    if tool is not None:
        t26_live.BINARY = t26_continue.BINARY = tool


def history():
    yield from prior.history()
    yield T28, [f"{T28}/prefix-{g}/native.tsv" for g in range(GROUPS)]


def overlap(root, records):
    seeds = {int(r["seed"]) for r in records}
    keys = {r["key"] for r in records}
    check(seeds == set(SEEDS) and len(keys) == len(records), "repeated T29 ancestry")
    for path, names in history():
        past = [r for name in names for r in read(root/name)]
        labels = {int(r.get("seed") or r["lineage"].split("-")[0]) for r in past}
        known = {r["key"] for r in past}
        check(not seeds & labels and not keys & known, "cohort collision with " + path)
        yield [path, len(labels), len(known), 0, 0]


def inputs(root):
    # T28 is the development panel. Pin its published fallback decision too.
    names = [name for _, paths in history() for name in paths]
    held = (root/T28/"t28-founder-inputs.sha256").read_text()
    check(prior.inputs(root) == held, "T28 premise drift")
    names.extend(row.split("  ", 1)[1] for row in held.splitlines())
    name = T28 + "/founder-release/t28-founder-fallback.tsv"
    check(digest(root/name) == digest(HERE/"../../publication/A28-B28/t28-founder-fallback.tsv"),
          "T28 cutoff development table")
    return manifest(root, [*names, name])


def gate(e, r, rank):
    tree = Shape(e, parse(r["clades"]))
    for scan, (_, idx, action) in enumerate(rank, 1):
        if tree.legal(action):
            value = depth(tree, action[1])
            break
    else:
        scan, idx, value = len(rank), -1, 0
    return [r["seed"], r["group"], r["donor"], r["key"], idx, scan, value,
            int(idx >= 0), CUTOFF, int(idx >= 0 and value <= CUTOFF)]


def prefix(e, folder, g, mode="shortcut"):
    """Build the live history from actual chosen sources and paid work."""
    if mode == "native":
        return NATIVE(e, folder, g, mode)
    check(mode == "shortcut", "unknown arm")
    base = folder/f"prefix-{g}"
    choices = {int(r["seed"]): r for r in read(base/"gate.tsv")}
    acts = {int(r["seed"]): r for r in read(base/"actions.tsv")}
    donors = {r["source"]: r for r in read(base/"donors.tsv")}
    s, history = State(EMPTY), []
    for n in sorted(read(base/"native.tsv"), key=lambda x: (int(x["step"]), int(x["donor"]))):
        seed, step = int(n["seed"]), int(n["step"])
        check(seed == START+4*g+int(n["donor"]) and int(n["group"]) == g, "prefix mismatch")
        lock, a = choices[seed], acts[seed]
        r = n
        if not step:
            check(lock["source"] == n["key"] and lock["action"] == a["id"] and
                  lock["scanned"] == a["scanned"], "wrong gated source")
            s.screen += int(lock["scanned"])*((e.n+63)//64)
        elif lock["admit"] == "1":
            if step == 1:
                r = a
                s.screen += (1 + int(a["joins"]))*len(e.columns)
            else:
                r = donors[a["key"]]
                s.profile += int(r["profile"])
                s.tbr += int(r["tbr"])
        else:
            s.profile += int(n["work"])
            s.tbr += int(n["tbr"])
        tree = e.read(parse(r["clades"]))
        check(tree.key.hex() == r["key"] and e.score(tree) == int(r.get("score", r.get("after"))),
              "wrong selected tree")
        history.append(tree)
    check(len(history) == 12, "incomplete quartet")
    s.free = merged(history[-4:-2])
    return s, history


def price_lock(folder):
    files = [f"prefix-{g}/{k}.tsv" for g in range(GROUPS) for k in ("direct", "pledges", "gate")]
    return manifest(folder, files + ["t29-founder-protocol.sha256", "t29-founder-inputs.sha256"])


def probe_lock(folder):
    names = [p.relative_to(folder) for phase in PHASES for g in range(GROUPS)
             for p in (folder/f"{phase}-{g}").glob("*.tsv")]
    return manifest(folder, names + ["t29-founder-decisions.sha256", "opening.sha256"])


def run(tool, folder, root):
    check(digest(tool) == TOOL, "tool drift")
    check(not folder.exists() or not any(folder.iterdir()), "need an empty output directory")
    folder.mkdir(parents=True, exist_ok=True)
    os.environ["TMPDIR"] = str(folder)
    seal(folder/"t29-founder-protocol.sha256", manifest(HERE, SCRIPTS))
    seal(folder/"t29-founder-inputs.sha256", inputs(root))
    select(tool)
    args = [(tool, root, folder, g) for g in range(GROUPS)]
    rank = dictionary(root)
    e = Experiment(root)
    records = []
    for job in args:
        original = prior.START
        try:
            prior.START = START
            prior.direct(job)
        finally:
            prior.START = original
        base = folder/f"prefix-{job[-1]}"
        rows = read(base/"direct.tsv")
        table(base/"gate.tsv", GATE, [gate(e, r, rank) for r in rows])
        records.extend(rows)
    list(overlap(root, records))
    seal(folder/"t29-founder-decisions.sha256", price_lock(folder))
    print("sealed before any quote", digest(folder/"t29-founder-decisions.sha256"), flush=True)
    for job in args:
        prior.acquire(job)
    check((folder/"t29-founder-decisions.sha256").read_text() == price_lock(folder), "decision drift")
    for job in args:
        t26_live.opening(job[1:])
    seal(folder/"opening.sha256", t26_live.seal(folder))
    for job in args:
        t26_continue.main_group(job[1:])
    for job in args:
        prior.probes(job)
    seal(folder/"t29-founder-probes.sha256", probe_lock(folder))
    print("all probes sealed", digest(folder/"t29-founder-probes.sha256"), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("tool", "folder", "root"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args()
    run(a.tool.resolve(), a.folder.resolve(), a.root.resolve())
