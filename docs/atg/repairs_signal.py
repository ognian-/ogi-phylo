"""Directed-mask TBR audit and targeted reconstruction over previous repaired costs."""

import argparse
import gc
import json
from collections import Counter
from pathlib import Path
from resource import RUSAGE_CHILDREN, getrusage
from subprocess import run
from time import process_time_ns

import numpy as np
from construct_panel_donors import call
from cursors_signal import Forest, require
from cursors_signal_attach import serialize
from cursors_signal_native import encode
from frontier_actions import digest, table
from survive_predict import read_rows

D = "atg-turns.jvVVmx1v"
W = "atg-cursors.dIplKHsI"
HEAD = [
    "idx",
    "step",
    "initial",
    "excess",
    "pairs",
    "opened",
    "internal",
    "profiles",
    "tested",
    "cap4",
    "cap16",
    "strict",
    "both",
    "ties",
    "u",
    "v",
    "selected",
    "delta",
    "low",
    "closest",
]
WINS = [
    "idx",
    "step",
    "u",
    "v",
    "price",
    "budget",
    "left",
    "right",
    "nleft",
    "nright",
    "admissibleL",
    "admissibleR",
    "costL",
    "costR",
    "boundL",
    "boundR",
    "conflictL",
    "conflictR",
]
CASES = [f"d{i}" for i in range(1, 11)]
SPECIAL = ["old", "second", "direct", "prefix", "size"]
SPECS = {
    r["case"]: r for r in read_rows(Path(__file__).with_name("turns_intervals.tsv"))
}


def location(root, case):
    w = root.parent / W
    d = root.parent / D
    if case == "d4":
        return d / "signal/walk/d4/winner.pb"
    if case == "second":
        return d / "signal/tbr-trials/d4/winner.pb"
    if case in ["prefix", "direct", "size"]:
        return w / "signal/paid/d10" / case / "run/search-000003/witness.pb"
    return (
        w
        / "signal/late"
        / ("d4" if case == "old" else case)
        / "run/grammar-000000/witness.pb"
    )


def host(case):
    return case if case in CASES else ("d4" if case in ("old", "second") else "d10")


def forest(root, case, check):
    path = location(root, case)
    folder = root / "signal" / "inputs" / case
    folder.mkdir(exist_ok=True, parents=True)
    for name in ("source.pb", "witness.pb"):
        f = folder / name
        if not check and not f.exists():
            f.symlink_to(path)
        require(f.resolve() == path and f.is_file(), "wrong input")
    spec = SPECS[host(case)]
    anchor = root.parent / spec["tree_owner"] / "source.pb"
    require(digest(anchor) == spec["tree_source_file_sha256"], "owner drift")
    g = Forest(folder)
    if case in CASES:
        require(g.literal == g.start == int(spec["upper"]), "upper mismatch")
    return g


def vectors(g, branch):
    # Extract minimum changes and verify every point matches the constant columns.
    observed = list(g.profiles[: g.n]) + [g.ref]
    indices = np.array(list(g.active))
    minimum = np.array(
        [
            sum(any((p[k] >> j) & 1 for p in observed) for k in range(4)) - 1
            for j in range(len(indices))
        ]
    )
    present = Counter(k - 1 for _, _, _, changes in g.raw.edges for k, _ in changes)
    cost = np.asarray([present[i] for i in indices], dtype=int)
    require(minimum.sum() == 375 and cost.sum() == g.start == 629, "cost convention")
    panel = json.loads((branch / "next.json").read_text())
    rows = []
    for name, pin in panel["panels"]:
        path = branch / name
        require(digest(path) == pin, "source vector")
        q = np.loadtxt(path, skiprows=1, ndmin=2, dtype=int)[:, :667]
        rows.extend(q[:, indices])
    targets = np.asarray(rows, dtype=int) + minimum
    require(
        len(targets) == 1226
        and np.all(targets.sum(1) == 628)
        and len(np.unique(targets, axis=0)) == len(targets),
        "target costs",
    )
    distances = np.maximum(cost - targets, 0).sum(1)
    return cost, minimum, targets, distances


def requests(root, g, arm):
    if arm not in ("target", "shuffle", "descent", "control"):
        return [(-1, [0] * len(g.active))]
    cost, minimum, targets, distances = vectors(g, root.parent / D / "branch")
    rng = np.random.default_rng(1527)
    ids = [int(i) for i in np.flatnonzero(distances == distances.min())]
    ids += list(
        map(
            int,
            rng.choice(np.flatnonzero(distances > distances.min()), 8, replace=False),
        )
    )
    rows = []
    for i in ids:
        q = targets[i]
        if arm == "shuffle":
            q = cost.copy()
            for v in np.unique(minimum):
                support = np.flatnonzero(minimum == v)
                diff = targets[i, support] - cost[support]
                decrements = rng.permutation([int(x) for x in diff if x < 0])
                positions = []
                for x in sorted(decrements):
                    options = [
                        k
                        for k in support
                        if q[k] + x >= minimum[k] and k not in positions
                    ]
                    k = int(rng.choice(options))
                    positions.append(k)
                    q[k] += x
                for x in diff[diff > 0]:
                    k = int(rng.choice([z for z in support if z not in positions]))
                    positions.append(k)
                    q[k] += x
            require(
                q.sum() == 628 and np.maximum(cost - q, 0).sum() == distances[i],
                "changed shuffle radius",
            )
        rows.append((i, q))
    return rows


def report(g, log, proposals, starts=None):
    rows = []
    wins = []
    final = []
    for line in log.splitlines():
        tag, *values = line.split()
        ids = list(map(int, values))
        if tag == "tree":
            i, p, *joins = ids
            index = list(range(g.n))
            for a, b in zip(joins[::2], joins[1::2], strict=True):
                index.append(g.combine(index[a], index[b]))
            t = index[-1]
            require(
                i == len(final)
                and g.score(t) == p
                and len(index) == 2 * g.n - 1
                and g.tax[t] == (1 << g.n) - 1,
                "tree export",
            )
            final.append(t)
        elif tag == "win":
            wins.append(dict(zip(WINS, ids, strict=True)))
        else:
            require(tag == "pass", "format")
            r = dict(zip(HEAD, ids, strict=True))
            if r["step"] == 0:
                require(
                    r["initial"] == (g.start if starts is None else starts[r["idx"]]),
                    "start",
                )
            else:
                q = rows[-1]
                require(
                    q["selected"] == r["initial"]
                    and q["excess"] + q["delta"] == r["excess"],
                    "transition",
                )
            require(r["both"] <= r["strict"] <= r["tested"] <= r["pairs"], "counts")
            rows.append(dict(target=proposals[r["idx"]][0], **r))
    require(len(final) == len(proposals), "missing terminal")
    return rows, wins, final


def apply(root, case, arm, horizon, check):
    before = process_time_ns()
    g = forest(root, case, check)
    folder = root / "signal" / arm / case
    folder.mkdir(exist_ok=True, parents=True)
    proposals = requests(root, g, arm)
    k = len(proposals)
    text = serialize(g, [g.witness] * k, horizon, 554013).splitlines()
    prefix = text[:-k]
    for (_, q), t in zip(proposals, text[-k:], strict=True):
        prefix.extend([t, " ".join(str(i) for i in q)])
    mode = {
        "audit": 0,
        "target": 1,
        "descent": 2,
        "shuffle": 1,
        "control": 5,
        "walk": 3,
        "tax": 4,
        "kick": 5,
    }[arm]
    exe = root / "signal/lab"
    last = getrusage(RUSAGE_CHILDREN).ru_utime
    trace = run(
        [exe, str(mode)],
        input="\n".join(prefix) + "\n",
        text=True,
        capture_output=True,
        check=True,
    )
    elapsed = getrusage(RUSAGE_CHILDREN).ru_utime - last
    log = folder / "walk.log"
    if check or log.exists():
        require(log.read_text() == trace.stdout, "changed trace")
    else:
        log.write_text(trace.stdout)
    rows, wins, final = report(g, trace.stdout, proposals)
    for label, records in [("passes", rows), ("wins", wins)]:
        path = folder / (label + ".tsv")
        if records:
            table(path, records, check=check or path.exists())
    winner = min(final, key=g.score)
    price = g.score(winner)
    print(
        case,
        arm,
        len(rows),
        g.start,
        price,
        sum(r["tested"] for r in rows),
        sum(r["strict"] for r in rows),
        min(r["excess"] for r in rows),
        round(elapsed, 4),
        flush=True,
    )
    path = folder / "winner.pb"
    val, ua = encode(g, winner, path, check)
    require(val == price, "wrong literal")
    stat = folder / "cpu.json"
    if not stat.exists() and not check:
        stat.write_text(
            json.dumps(
                {"scan_cpu": elapsed, "python_cpu_ns": process_time_ns() - before}
            )
            + "\n"
        )
    summary = []
    for i, t in enumerate(final):
        s = [r for r in rows if r["idx"] == i]
        outprice = g.score(t)
        best = min(
            [r["excess"] for r in s]
            + [r["excess"] + r["delta"] for r in s if r["u"] >= 0]
        )
        last = s[-1]
        summary.append(
            {
                "case": case,
                "arm": arm,
                "idx": i,
                "target": proposals[i][0],
                "initial": g.start,
                "best": outprice,
                "excess": s[0]["excess"],
                "closest": best,
                "closest_at_best": min(
                    last["closest"],
                    last["excess"] + last["delta"]
                    if last["selected"] == outprice
                    else last["closest"],
                ),
                "steps": len(s),
                "pairs": sum(r["pairs"] for r in s),
                "tested": sum(r["tested"] for r in s),
                "strict": sum(r["strict"] for r in s),
                "ties": sum(r["ties"] for r in s),
            }
        )
    out = folder / "summary.tsv"
    table(out, summary, check=check or out.exists())
    if price < int(SPECS[host(case)]["upper"]):
        pre = root.parent / D / "release/install/bin/larch3"
        cmd = [
            pre,
            "joint",
            "--alternative-nni",
            g.path / "source.pb",
            path,
            folder / "next.pb",
            "incumbent",
            0,
            4,
            128,
            788039,
            500000000,
            536870912,
            120000,
        ]
        call(folder, cmd, 15, "price", (0,), check)
        quote = dict(
            k.split("=", 1) for k in (folder / "price.stdout").read_text().split()[1:]
        )
        require(int(quote["literal"]) == int(quote["start"]) == price, "quote")
        print("RECORD", case, path, digest(path), quote["best"], ua, flush=True)
    del g
    gc.collect()


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("arm")
    cli.add_argument("cases")
    cli.add_argument("rounds", type=int)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for c in CASES + SPECIAL if args.cases == "all" else args.cases.split(","):
        apply(args.archive.resolve(), c, args.arm, args.rounds, args.check)
