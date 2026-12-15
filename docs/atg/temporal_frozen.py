"""Re-run the archived 47-contact histories and a paired live d4 trajectory."""

import argparse
import csv
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from math import comb
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import CASES, SEED, history, sources
from qualify_joint import REPLAY, digest, ledger, read, require, table, write

OLD = ARCHIVE / "atg-expand.Ys1Rjz5f/frozen"
MANIFEST = "2d37cac53cabf4054ad727f44fc9548bc0c2046cdc17eb6d5643f3869d38b7c2"
PANEL = [*CASES, "cross"]
ARMS = ("direct", "measured", "ordered")
ORDER = ["FHB", "FBH", "FH", "cross", "Startmat", "FB", *CASES[5:]]


def command(binary, folder, paths, arm, live):
    cmd = [
        binary,
        "joint",
        "--shared-grammar" if live else "--root-repair",
        "--source",
        paths[0],
        "--out",
        folder / "run",
        "--seconds",
        120 if live else 300,
        "--memory-mib",
        4096,
        "--root-work",
        60_000_000_000,
        "--root-expand",
        47,
        "--seed",
        SEED,
        "--root-order",
        "temporal" if arm == "ordered" else "direct",
    ]
    for donor in paths[1:]:
        cmd += ["--donor", donor]
    if arm != "direct":
        cmd += ["--temporal", "--root-probes", 256]
    if live:
        cmd += [
            "--search-seconds",
            16,
            "--slice-jobs",
            1,
            "--rounds",
            3,
            "--proof-work",
            500_000_000,
            "--proof-candidates",
            0,
        ]
        if arm == "ordered":
            cmd += ["--root-gate", "temporal"]
    return cmd


def invoke(folder, cmd, cpu, name, accepted):
    # wait4 accounts for exactly this process tree even with simultaneous lanes.
    argv = list(map(str, ["taskset", "-c", cpu, "timeout", "-k", 5, 360, *cmd]))
    with (
        (folder / f"{name}.stdout").open("xb") as out,
        (folder / f"{name}.stderr").open("xb") as err,
    ):
        start = time.monotonic_ns()
        with subprocess.Popen(argv, cwd=folder, stdout=out, stderr=err) as proc:
            _, status, usage = os.wait4(proc.pid, 0)
            proc.returncode = os.waitstatus_to_exitcode(status)
        record = {
            "argv": argv,
            "wall_ns": time.monotonic_ns() - start,
            "cpu_s": usage.ru_utime + usage.ru_stime,
            "rss_kib": usage.ru_maxrss,
            "returncode": proc.returncode,
        }
    write(folder / f"{name}.json", record)
    require(proc.returncode in accepted, f"{name} exited {proc.returncode} in {folder}")
    return record


def run(out, binary, cpus):
    require(set(cpus) <= os.sched_getaffinity(0) and len(set(cpus)) == 2, "two CPUs")
    require(sorted(PANEL) == sorted(ORDER), "incomplete panel")
    files = {case: sources(case) for case in PANEL}
    inputs = {p for paths in files.values() for p in paths}
    pins = {str(p): digest(p) for p in [binary, REPLAY, *sorted(inputs)]}
    out.mkdir(parents=True)
    write(
        out / "PLAN.json",
        {
            "argv": sys.argv,
            "pins": pins,
            "driver": digest(Path(__file__)),
            "cases": ORDER,
            "arms": ARMS,
            "controls": MANIFEST,
            "seed": SEED,
        },
    )

    def solve(case, arm, cpu, live=False):
        folder = out / ("live" if live else "native") / case / arm
        folder.mkdir(parents=True)
        cmd = command(binary, folder, files[case], arm, live)
        t = invoke(folder, cmd, cpu, "solve", (0, 3) if live else (0,))
        summary = read(folder / "run/RESULT.json")
        if live:
            invoke(
                folder,
                [sys.executable, "-B", REPLAY, folder / "run", "--larch3", binary],
                cpu,
                "replay",
                (0,),
            )
        print(
            cpu,
            case,
            arm,
            summary.get("total", summary.get("upper_bound")),
            round(t["cpu_s"], 3),
            flush=True,
        )

    def lane(i):
        # Pin every matched triple to one CPU. Counterbalance instrumentation
        # order across cases, then test temporal ordering after both measurements.
        for j in range(i, len(ORDER), 2):
            a, b, c = ARMS
            for arm in (b, a, c) if (j + j // 2) % 2 else (a, b, c):
                solve(ORDER[j], arm, cpus[i])
        solve("d4", ("direct", "ordered")[i], cpus[i], live=True)

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, (0, 1)))
    require(all(digest(Path(p)) == h for p, h in pins.items()), "input changed")


def prefix(out, binary, cpus, branch=False):
    """Expose history on matching d4 material even when the ordinary slice stalls."""
    require(set(cpus) <= os.sched_getaffinity(0) and len(set(cpus)) == 2, "two CPUs")
    base_inputs = sources("d4-combined" if branch else "d4")
    extra = sources("d4" if branch else "d4-combined")
    paths = [*base_inputs, *extra]
    pins = read(out / "PLAN.json")["pins"]
    require(
        all(pins[str(p)] == digest(p) for p in (binary, REPLAY, *paths)), "changed pins"
    )
    base = out / ("live/d4-branch" if branch else "live/d4-plus")
    base.mkdir(parents=True)
    write(
        base / "PLAN.json",
        {
            "argv": sys.argv,
            "driver": digest(Path(__file__)),
            "files": list(map(str, paths)),
        },
    )

    def lane(i):
        d = base / (f"extra-{i}" if branch else ("prefix" if i else "cold"))
        d.mkdir()
        cmd = command(
            binary, d, [*base_inputs, extra[i if branch else 0]], "ordered", True
        )
        if branch or i:
            cmd.extend(("--root-prefix-work", 60_000_000_000))
        invoke(d, cmd, cpus[i], "solve", (0, 3))
        invoke(
            d,
            [sys.executable, "-B", REPLAY, d / "run", "--larch3", binary],
            cpus[i],
            "replay",
            (0,),
        )

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, (0, 1)))


def controls():
    manifest = OLD / "SHA256SUMS"
    require(digest(manifest) == MANIFEST, "changed control manifest")
    pins = {
        OLD / name: h
        for h, name in (
            line.split("  ", 1) for line in manifest.read_text().splitlines()
        )
    }
    for case in PANEL:
        run = OLD / "native" / case / "direct-47/run"
        for file in ("trace.json", "RESULT.json", "witness.pb"):
            require(digest(run / file) == pins[run / file], f"changed control {case}")
        yield case, run


def check_prices(p, scores):
    """Reconstruct inclusion-exclusion from independent archived frontiers."""
    n, base = p["marks"], p["baseline"]
    require(
        p["degree"] == 2 and p["limit"] == 256 and p["available"] == comb(n, 2),
        "pair domain",
    )
    require(p["sampled"] == len(p["pairs"]) == min(256, comb(n, 2)), "bounded sample")
    require(
        p["available"] == sum(p[k] for k in ("positive", "negative", "neutral")),
        "signs",
    )
    require(
        len({(a, b) for a, b, *_ in p["pairs"]}) == p["sampled"], "duplicate sample"
    )
    for a, b, ca, cb, cab in p["pairs"]:
        require(
            0 <= a < b < n and cab <= min(ca, cb) <= max(ca, cb) <= base, "monotonicity"
        )
    sample = [row[2:] for row in p["pairs"]]
    require(
        p["sample_positive"] == sum(x + y > z + base for x, y, z in sample)
        and p["sample_negative"] == sum(x + y < z + base for x, y, z in sample)
        and p["sample_strict"] == sum(z < min(x, y) for x, y, z in sample)
        and p["sample_joint_only"] == sum(z < base == x == y for x, y, z in sample),
        "incorrect sample counters",
    )
    if scores is None:
        return
    require(base == scores[()], "changed frontier baseline")
    singles = {s[0]: c for s, c in scores.items() if len(s) == 1 and c < base}

    def price(a, b):
        ca, cb = singles.get(a, base), singles.get(b, base)
        return ca, cb, min(ca, cb, scores.get((a, b), base))

    for a, b, ca, cb, cab in p["pairs"]:
        require(
            (ca, cb, cab) == price(a, b), "sample disagrees with archived derivation"
        )
    # With no archived pair row and at most one improving singleton, an
    # optional pair has zero interaction and cannot improve on both singles.
    pairs = {s for s in scores if len(s) == 2} | set(combinations(sorted(singles), 2))
    exact = {
        "singles": len(singles),
        "strict": 0,
        "joint_only": 0,
        "positive": 0,
        "negative": 0,
    }
    effects = {}
    for a, b in pairs:
        ca, cb, cab = price(a, b)
        gain = ca + cb - cab - base
        exact["strict"] += cab < min(ca, cb)
        exact["joint_only"] += cab < base == ca == cb
        exact["positive"] += gain > 0
        exact["negative"] += gain < 0
        if gain:
            for i in (a, b):
                e = effects.setdefault(i, [0, 0, n - 1])
                e[0] = max(e[0], gain)
                e[1] = max(e[1], -gain)
    require(all(p[k] == v for k, v in exact.items()), f"expected {exact}")
    require(
        p["effects"] == [[i, *effects[i]] for i in sorted(effects)], "contact extrema"
    )


def lineage(t):
    edges = t["lineage"]["edges"]
    keys = {(h, l): mark for mark, h, l in edges}
    require(len(keys) == len(edges), "duplicate fingerprint")
    require(
        sorted(m for m in keys.values() if m is not None)
        == list(range(t["probes"]["marks"])),
        "missing mark",
    )
    return keys


def transitions(a, b, old, new):
    missing = {k for k, m in old.items() if m is not None}
    now = {k for k, m in new.items() if m is not None}
    common = missing & now
    return {
        "previous": a,
        "current": b,
        "old_missing": len(missing),
        "new_missing": len(now),
        "both_missing": len(common),
        "renumbered": sum(old[k] != new[k] for k in common),
        "now_present": len((missing & new.keys()) - now),
        "gone": len(missing - new.keys()),
        "now_missing": len((now & old.keys()) - missing),
        "novel": len(now - old.keys()),
    }


def standalone(out):
    scores = history()[0]
    panel, prices, catalogs = [], [], {}
    for case, control in controls():
        ref = read(control / "RESULT.json")
        old = read(control / "trace.json")
        sha = digest(control / "witness.pb")
        p = keys = None
        for arm in ARMS:
            d = out / "native" / case / arm
            r = read(d / "run/RESULT.json")
            t = read(d / "run/trace.json")
            meta = read(d / "solve.json")
            settings = r["settings"]
            require(
                settings["root_degree"] == 2
                and settings["root_expand"] == 47
                and settings.get("temporal", False) == (arm != "direct")
                and settings["root_order"]
                == ("temporal" if arm == "ordered" else "direct"),
                "unexpected standalone policy",
            )
            require(r["verified"] and r["scope"] == "witness_only", "scope")
            require(digest(d / "run/witness.pb") == sha, f"witness {case} {arm}")
            require(
                all(
                    r[k] == ref[k]
                    for k in ("total", "ua", "baseline", "marks", "actions", "priced")
                ),
                "price",
            )
            require(
                all(t[k] == old[k] for k in old if k != "expansion"), "repair trace"
            )
            x, prior = t["expansion"], old["expansion"]
            require(
                all(
                    x[k] == prior[k]
                    for k in prior
                    if not k.endswith("_work") and k != "order"
                ),
                f"expansion {case} {arm}",
            )
            panel.append(
                {
                    "case": case,
                    "arm": arm,
                    "total": r["total"],
                    "ua": r["ua"],
                    "baseline": r["baseline"],
                    "marks": r["marks"],
                    "actions": r["actions"],
                    "priced": r["priced"],
                    "work": r["work"],
                    "peak_bytes": r["peak_bytes"],
                    "trace_bytes": (d / "run/trace.json").stat().st_size,
                    "cpu_s": round(meta["cpu_s"], 6),
                    "wall_s": meta["wall_ns"] / 1e9,
                    "rss_kib": meta["rss_kib"],
                    "witness_sha256": sha,
                }
            )
            if arm == "direct":
                require("temporal" not in t, "unplanned instrumentation")
                continue
            require(
                not any(any(mark) for mark in t["history"]["marks"]),
                "nonempty standalone history",
            )
            if arm == "ordered":
                require(
                    p == t["probes"] and keys == lineage(t),
                    "cold order changed diagnostic",
                )
                continue
            p = t["probes"]
            keys = lineage(t)
            check_prices(p, None if case == "cross" else scores[case][0])
            prices.append(
                dict(
                    case=case,
                    independent=case != "cross",
                    edges=len(keys),
                    extrema=len(p["effects"]),
                    **{k: v for k, v in p.items() if not isinstance(v, list)},
                )
            )
            if case in ("FHB", "FBH", "FH", "FB", "cross", "d4-combined", "d4-native"):
                catalogs[case] = keys
    moves = []
    for a, b in (
        ("FBH", "FHB"),
        ("d4-combined", "d4-native"),
        ("FH", "FHB"),
        ("FB", "FHB"),
        ("FHB", "cross"),
    ):
        if a in ("FBH", "d4-combined"):
            require(catalogs[a] == catalogs[b], "donor permutation changed keys")
        moves.append(transitions(a, b, catalogs[a], catalogs[b]))
    pairs = [
        row
        for a in ("FH", "FB")
        for row in transport(
            a, "FHB", catalogs[a], catalogs["FHB"], scores[a][0], scores["FHB"][0]
        )
    ]
    return panel, prices, moves, pairs


def transport(a, b, old, new, before, after):
    """What happens to every strict or signed pair when a donor is added?"""
    inverse = {i: k for k, i in old.items() if i is not None}

    def values(scores, i, j):
        base = scores[()]
        one, two = (base - min(base, scores.get((m,), base)) for m in (i, j))
        both = max(one, two, base - scores.get(tuple(sorted((i, j))), base))
        return one, two, both, both - one - two

    improved = sorted(s[0] for s, c in before.items() if len(s) == 1 and c < before[()])
    candidates = {s for s in before if len(s) == 2} | set(combinations(improved, 2))
    for i, j in sorted(candidates):
        x, y, z, d = values(before, i, j)
        if z <= max(x, y) and not d:
            continue
        ii, jj = (new[inverse[m]] for m in (i, j))
        u, v, w, e = values(after, ii, jj) if None not in (ii, jj) else (None,) * 4
        yield {
            "previous": a,
            "current": b,
            "i": i,
            "j": j,
            "gain_i": x,
            "gain_j": y,
            "gain_ij": z,
            "interaction": d,
            "new_i": ii,
            "new_j": jj,
            "new_gain_i": u,
            "new_gain_j": v,
            "new_gain_ij": w,
            "new_interaction": e,
        }


def live(out):
    rows, visits = [], []
    for case, arms in (
        ("d4", ("direct", "ordered")),
        ("d4-plus", ("cold", "prefix")),
        ("d4-branch", ("extra-0", "extra-1")),
    ):
        for arm in arms:
            d = out / "live" / case / arm
            r = read(d / "run/RESULT.json")
            audit = read(d / "replay.stdout")
            fields = (
                "lower_bound",
                "upper_bound",
                "gap",
                "status",
                "globally_optimal",
                "observations_sha256",
                "reference_sha256",
            )
            require(
                audit["proofs"] == len(r["proofs"]) > 0
                and all(audit[k] == r[k] for k in fields),
                "independent replay",
            )
            b = audit["best_checked"]
            require(
                all(
                    b[k] == r["best_checked"][k]
                    for k in ("TOTAL", "actual_UA", "literal_sha256")
                ),
                "literal replay",
            )
            rows.append(
                {
                    "case": case,
                    "arm": arm,
                    "total": b["TOTAL"],
                    "ua": b["actual_UA"],
                    "lower": r["lower_bound"],
                    "upper": r["upper_bound"],
                    "proofs": audit["proofs"],
                    "searches": r["searches"],
                    "roots": r["root_requests"],
                    "work": r["root_work"],
                    "cpu_s": round(read(d / "solve.json")["cpu_s"], 6),
                    "wall_s": r["wall_ns"] / 1e9,
                    "replay_cpu_s": round(read(d / "replay.json")["cpu_s"], 6),
                    "literal_sha256": b["literal_sha256"],
                }
            )
            previous = None
            for event in ledger(d / "run"):
                kind = event["event"]
                if kind not in ("root_prefix", "root_repair"):
                    continue
                q = event.get("temporal", {})
                moved = {}
                if q:
                    name = (
                        "root-prefix.json"
                        if kind == "root_prefix"
                        else f"root-{event['id']:06}.json"
                    )
                    trace = read(d / "run" / name)
                    keys = lineage(trace)
                    check_prices(trace["probes"], None)
                    h = trace["history"]
                    require(
                        h["matched"] == sum(mark[0] != 0 for mark in h["marks"]),
                        "lookup coverage",
                    )
                    if previous is not None:
                        moved = transitions("prior", "now", previous, keys)
                        require(
                            moved["both_missing"] == h["matched"]
                            and moved["now_present"] == h["present"],
                            "incorrect history join",
                        )
                        for k, i in keys.items():
                            if i is not None:
                                require(
                                    (previous.get(k) is not None)
                                    == bool(h["marks"][i][0]),
                                    "mismatched mark",
                                )
                    previous = keys
                visits.append(
                    dict(
                        case=case,
                        arm=arm,
                        event=kind,
                        generation=event["generation"],
                        baseline=event["baseline"],
                        marks=event["marks"],
                        actions=event["actions"],
                        stop=event["stop"],
                        work=event["work"],
                        renumbered=moved.get("renumbered"),
                        novel=moved.get("novel"),
                        **{
                            k: q.get(k)
                            for k in (
                                "matched",
                                "adopted",
                                "changed",
                                "positive",
                                "negative",
                                "nominated",
                                "preview_work",
                                "lookup_work",
                                "update_work",
                                "evaluated",
                                "chosen",
                            )
                        },
                    )
                )
    return rows, visits


def grade(out):
    panel, prices, moves, pairs = standalone(out)
    runs, visits = live(out)
    reports = {
        "panel": panel,
        "prices": prices,
        "lineage": moves,
        "transport": pairs,
        "live": runs,
        "visits": visits,
    }
    for name, rows in reports.items():
        path = out / f"{name}.tsv"
        if not path.exists():
            table(path, rows)
            continue
        expected = [
            {k: "" if v is None else str(v) for k, v in row.items()} for row in rows
        ]
        with path.open(newline="") as stream:
            require(
                list(csv.DictReader(stream, delimiter="\t")) == expected,
                f"changed {name}",
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("run", "prefix", "branch", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpus", default="9,11")
    a = parser.parse_args()
    if a.stage != "grade":
        if not a.binary:
            parser.error("--binary is required for run")
        args = (
            a.out.resolve(),
            a.binary.resolve(strict=True),
            tuple(map(int, a.cpus.split(","))),
        )
        if a.stage == "run":
            run(*args)
        else:
            prefix(*args, branch=a.stage == "branch")
    else:
        grade(a.out.resolve())


if __name__ == "__main__":
    main()
