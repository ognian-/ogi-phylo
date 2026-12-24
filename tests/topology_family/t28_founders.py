"""Fresh T28 founders, blind admission and a hard stop after two probes."""

from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import os

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import digest, inspect, optimize, read
from t16_founder_starts import average_linkage
from t18_founder_addresses import Shape, encode
from t20_live import argmax
from t21_acquire import donor, literal
from t21_live import get_donor
from t25_install import A18, DONORS, dictionary
from t26_acquire import ACTIONS, HISTORY, GROUPS, TOOL, intervention
from t26_collect import OLD
from t27_search import ROLLOUT
import t26_acquire
import t26_branches
import t26_continue
import t26_live

HERE = Path(__file__).resolve().parent
START = 53101
SEEDS = range(START, START + 4*GROUPS)
# Reward, threshold, first depth index, free choice. Fixed on the T27 cohort.
POLICY = ((6, 8, 1, 0), (10, 17, 1, 1), (12, 96, 1, 1))
T26 = "larch3-A26-B26.aSa3Lwr5"
T27 = "larch3-A27-B27.vrbzyRru"
PHASES = ("prefix", "open", "main", "branches")
PLEDGE = ("seed group donor source action scanned m d x moved destination reward h k "
          "free first second one two")
SCRIPTS = ("t28_founders.txt", "t28_founders.py", "t28_founders.sh", "a15_founder.py",
           "a15_founder_native.py", "t16_founder_starts.py", "t18_founder_addresses.py",
           "t20_live.py", "t21_acquire.py", "t21_live.py", "t23_live.py", "t24_predict.py",
           "t25_install.py", "t26_acquire.py", "t26_live.py", "t26_packets.py",
           "t26_continue.py", "t26_branches.py", "t27_search.py")


def select(tool=None):
    """Use the T28 seed map for T26 timeline readers, including spawned workers."""
    t26_acquire.START = t26_live.START = START
    if tool is not None:
        t26_live.BINARY = t26_continue.BINARY = tool


def history():
    for path in (A18, "larch3-A19-B19.eMcgLgLA/temporal", "larch3-A20-B20.Y4qyDlQF/temporal"):
        yield path, [path + "/direct.tsv"]
    for path in OLD:
        yield path, [path + "/lineages.tsv"]
    for path in (T26 + "/temporal", T26 + "/confirmation", T27 + "/temporal",
                 T27 + "/response/extra/temporal", T27 + "/response/confirmation/temporal"):
        yield path, [f"{path}/prefix-{g}/native.tsv" for g in range(GROUPS)]


def overlap(root, records):
    seeds = {int(r["seed"]) for r in records}
    keys = {r["key"] for r in records}
    check(seeds == set(SEEDS) and len(keys) == len(records), "repeated T28 ancestry")
    for path, names in history():
        prior = [r for name in names for r in read(root/name)]
        labels = {int(r.get("seed") or r["lineage"].split("-")[0]) for r in prior}
        known = {r["key"] for r in prior}
        check(not seeds & labels and not keys & known, "cohort collision with " + path)
        yield [path, len(labels), len(known), len(seeds & labels), len(keys & known)]


def manifest(base, names):
    return "".join(f"{digest(base/name)}  {name}\n" for name in sorted(set(map(str, names))))


def seal(path, text):
    if path.exists():
        check(path.read_text() == text, "changed lock " + str(path))
    else:
        with path.open("x") as f:
            f.write(text)


def inputs(root):
    # Reuse the published T27 common pins, including A18's exact ranking.
    data = (HERE / "../../publication/A27-B27/t27-inputs.sha256").read_text().splitlines()
    items = []
    for line in data[:9]:
        sha, name = line.split("  ")
        check(digest(root/name) == sha, "changed common premise " + name)
        items.append(name)
    items += [A18 + "/training.tsv", A18 + "/prior.tsv", A18 + "/dictionary.tsv"]
    return manifest(root, items + [k for _, names in history() for k in names])


def depth(shape, mask):
    """XLVII reads the original tree, including for a post-deletion address."""
    if not mask or mask not in shape.all:
        return 0
    distance = 0
    while mask != shape.full:
        mask |= shape.sister[mask]
        distance += 1
    return max(0, distance - 1)


def pledge(e, row, rank):
    shape = Shape(e, parse(row["clades"]))
    for scanned, (_, idx, action) in enumerate(rank, 1):
        if shape.legal(action):
            bounds = [depth(shape, m) for m in action[:2]]
            break
    else:
        scanned, idx, action, bounds = len(rank), -1, (0, 0, 0), [0, 0]
    for reward, h, k, free in POLICY:
        first = int(idx >= 0)
        second = int(first and bounds[k] <= h)
        both = int(second and bounds[1-k] <= h)
        yield [row["seed"], row["group"], row["donor"], row["key"], idx, scanned, *encode(action),
               *bounds, reward, h, k, free * first, first, second, second, both]


def direct(args):
    tool, root, folder, g = args
    base = folder/f"prefix-{g}"
    base.mkdir()
    e = Experiment(root)
    e.memo = {}
    records = []
    for j in range(4):
        seed = START + 4*g + j
        path = base/"parents"/str(seed)
        path.mkdir(parents=True)
        start = average_linkage(e, seed)
        first = path/"initial.pb"
        e.export(start, first)
        target = path/"direct"
        stats, _ = inspect(e, optimize(e, tool, first, target), str(seed), target)
        src = target/"witness.pb"
        tree = literal(e, src)
        records.append([seed, g, j, 0, e.score(start), e.score(tree), stats[-4]+stats[-3], 0,
                        tree.key.hex(), digest(src), tags(proper(tree))])
    table(base/"direct.tsv", HISTORY, records)
    rank = dictionary(root)
    table(base/"pledges.tsv", PLEDGE, [v for r in read(base/"direct.tsv") for v in pledge(e, r, rank)])
    print("locked admission rows", g, flush=True)


def quote(e, r, rank):
    shape = Shape(e, parse(r["clades"]))
    if any(shape.legal(act) for _, _, act in rank):
        return intervention(e, r, rank)
    # A missing offer is an observed abstention. Still pay for the native scan.
    work = len(rank) * ((e.n+63)//64)
    return shape.render(e), [r["seed"], -1, len(rank), 0, work, 0, 0, r["key"], r["score"], r["clades"]]


def acquire(args):
    tool, root, folder, g = args
    base = folder/f"prefix-{g}"
    e = Experiment(root)
    rank = dictionary(root)
    src = read(base/"direct.tsv")
    frozen = [v for row in src for v in pledge(e, row, rank)]
    check([dict(zip(PLEDGE.split(), map(str, v), strict=True)) for v in frozen] ==
          read(base/"pledges.tsv"), "changed admission")
    records, actions, donors, memo, samples = [], [], [], {}, defaultdict(set)
    for row in src:
        p = base/"parents"/row["seed"]
        native = p/"direct"/"witness.pb"
        records.append([row[k] for k in HISTORY.split()])
        action, item = quote(e, row, rank)
        actions.append(item)
        u, _, _ = get_donor(e, tool, action, base, memo, donors)
        for t in (action, u):
            samples[e.score(t)].add(proper(t))
        for step in (1, 2):
            path = p/str(step)
            tree, work, tbr = donor(e, tool, native, path)
            native = path/"witness.pb"
            records.append([row["seed"], g, row["donor"], step, row["entry"], e.score(tree),
                            work, tbr, tree.key.hex(), digest(native), tags(proper(tree))])
            samples[e.score(tree)].add(proper(tree))
    e.verify(samples)
    table(base/"native.tsv", HISTORY, records)
    table(base/"actions.tsv", ACTIONS, actions)
    seal(base/"actions.sha256", manifest(base, ["actions.tsv"]))
    table(base/"donors.tsv", DONORS, donors)
    print("founders and controls", g, flush=True)


def probes(args):
    tool, root, folder, g = args
    out = folder/f"branches-{g}"
    out.mkdir()
    e = Experiment(root)
    x = t26_live.timeline(e, folder, g)[-1]
    check(x["row"]["stall"] == "1", "missing canonical stop")
    # Truncate the draw loop itself. No later ranks or donors are generated.
    t26_branches.DEPTH = 2
    pool, _ = t26_branches.draws(e, g, x)
    table(out/"draw.tsv", t26_branches.DRAW, pool)
    seal(out/"draw.sha256", manifest(out, ["draw.tsv"]))
    state = t26_continue.from_frame(x)
    memo, donors, runs, log, samples = {}, [], [], [], defaultdict(set)
    for _, i, _, key, p, fee, clades in pool:
        anchor = e.read(parse(clades))
        check(anchor.key.hex() == key, "draw key")
        old = e.score(state.tree)
        u, fresh, released = t26_continue.donor(e, tool, state, anchor, out, memo, donors)
        menu = state.free | state.held
        state.tree, q, n, _, work, _ = argmax(tool, out, f"retry-{i}", e, {"job": menu})["job"]
        state.chart += work
        check(q <= min(old, e.score(u)), "lost probe")
        for t in (anchor, u, state.tree):
            samples[e.score(t)].add(proper(t))
        log.append([g, i, old, e.score(u), old-q, len(fresh), len(released), int(old < p)])
        runs.append(t26_live.record(g, "retry", i, state, key, u.key.hex(), q, n, e.score(u), fee))
    e.verify(samples)
    table(out/"runs.tsv", t26_live.RUNS, runs)
    table(out/"donors.tsv", DONORS, donors)
    table(out/"probes.tsv", ROLLOUT, log)
    print("sealed probes", g, len(pool), flush=True)


def price_lock(folder):
    names = [f"prefix-{g}/{k}.tsv" for g in range(GROUPS) for k in ("direct", "pledges")]
    return manifest(folder, names + ["t28-founder-protocol.sha256", "t28-founder-inputs.sha256"])


def probe_lock(folder):
    names = [p.relative_to(folder) for phase in PHASES for g in range(GROUPS)
             for p in (folder/f"{phase}-{g}").glob("*.tsv")]
    return manifest(folder, names + ["t28-founder-decisions.sha256", "opening.sha256"])


def run(tool, folder, root, workers):
    check(1 <= workers <= 2 and digest(tool) == TOOL, "tool or worker limit")
    check(not folder.exists() or not any(folder.iterdir()), "need an empty output directory")
    folder.mkdir(parents=True, exist_ok=True)
    os.environ["TMPDIR"] = str(folder)
    seal(folder/"t28-founder-protocol.sha256", manifest(HERE, SCRIPTS))
    seal(folder/"t28-founder-inputs.sha256", inputs(root))
    all_args = [(tool, root, folder, g) for g in range(GROUPS)]
    histories = [args[1:] for args in all_args]
    with ProcessPoolExecutor(max_workers=workers, initializer=select, initargs=(tool,)) as pool:
        list(pool.map(direct, all_args))
        records = [r for g in range(GROUPS) for r in read(folder/f"prefix-{g}/direct.tsv")]
        list(overlap(root, records))
        seal(folder/"t28-founder-decisions.sha256", price_lock(folder))
        print("all decisions sealed before any quote", digest(folder/"t28-founder-decisions.sha256"), flush=True)
        list(pool.map(acquire, all_args))
        list(pool.map(t26_live.opening, histories))
        seal(folder/"opening.sha256", t26_live.seal(folder))
        list(pool.map(t26_continue.main_group, histories))
        list(pool.map(probes, all_args))
    seal(folder/"t28-founder-probes.sha256", probe_lock(folder))
    print("all probes sealed", digest(folder/"t28-founder-probes.sha256"), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("folder", type=Path)
    cli.add_argument("root", type=Path)
    cli.add_argument("--workers", type=int, default=2)
    a = cli.parse_args()
    run(a.tool.resolve(), a.folder.resolve(), a.root.resolve(), a.workers)
