"""Measure checked continuation gains by founder and account for all representative branches."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np

from construct_panel_donors import MODES, seal
from construct_panel_fresh import SEED
from construct_panel_snapshots import representatives
from frontier_actions import digest, read, require, table
from next_fresh import CASES
from response_schedule import save
from survive_predict import ALL, read_rows


def contrast(deltas):
    d = np.asarray(deltas, dtype=np.int64)
    require(d.ndim == 1 and d.size, "empty comparison")
    sample = np.random.default_rng(SEED).choice(d, size=(5000, d.size)).sum(axis=1)
    return {
        "n": len(d),
        "saving": int(d.sum()),
        "wins": int(sum(d > 0)),
        "ties": int(sum(d == 0)),
        "losses": int(sum(d < 0)),
        "percentile_95": np.percentile(sample, [2.5, 97.5]).tolist(),
    }


def coverage(snapshots, donors, admissions, references):
    key = lambda r: (r["case"], r["candidate_id"])
    names = {(case, name) for case in CASES for name in ALL}
    for rows in (snapshots, references):
        require(
            len(rows) == len(names) and set(map(key, rows)) == names,
            "incomplete trajectories",
        )
    trajectories = {key(r): r for r in references}
    reps = representatives(snapshots)
    expected = [(*key(r), m) for r in reps for m in MODES[r["kind"]]]
    require(expected == [(*key(r), r["mode"]) for r in donors], "incomplete proposals")
    for s in snapshots:
        require(s["job4"] == trajectories[key(s)]["search2"], "wrong branch checkpoint")
    for d, a in zip(donors, admissions, strict=True):
        require(
            all(
                d[k] == a[k]
                for k in (
                    "case",
                    "candidate_id",
                    "mode",
                    "shape",
                    "status",
                    "start",
                    "sixth",
                    "terminal",
                    "kind",
                )
            ),
            "changed branch",
        )
    return trajectories


def founder(case, refs, arms):
    binary = MODES["binary"]
    rows = [r for r in arms if r["mode"] in binary]
    top = [r for r in arms if r["kind"] == "ternary"]
    out = {
        "case": case,
        "binary": len(rows) // 3,
        "ternary": len(top) // 3,
        "menu4": min(int(r["search2"]) for r in refs),
        "menu8": min(int(r["score"]) for r in refs),
        "menu_floor": max((int(r["floor"]) for r in refs if r["floor"]), default=None),
    }
    for mode in binary:
        s = [r for r in rows if r["mode"] == mode]
        if s:
            out[mode] = min(int(r["score"]) for r in s)
            out[mode + "_donor"] = min(int(r["terminal"]) for r in s)
            out[mode + "_floor"] = max(
                (int(r["floor"]) for r in s if r["floor"]), default=None
            )
    for mode in MODES["ternary"]:
        s = [r for r in top if r["mode"] == mode]
        if s:
            out[mode] = min(int(r["score"]) for r in s)
    out["best"] = min([out["menu8"], *(int(r["score"]) for r in arms)])
    out["best_floor"] = max(
        (int(r["floor"]) for r in [*refs, *arms] if r["floor"]), default=None
    )
    require(
        out["best_floor"] is None or out["best_floor"] <= out["best"], "crossed bracket"
    )
    return out


def describe(rows):
    return {
        "branches": len(rows),
        "status": dict(Counter(r["status"] for r in rows)),
        "improved_charts": sum(int(r["chart_gain"]) > 0 for r in rows),
        **{
            k: sum(int(r[k]) for r in rows)
            for k in (
                "start",
                "terminal",
                "score",
                "chart_gain",
                "work",
                "proof_work",
                "verify_work",
                "construct_work",
                "construct_ns",
                "proofs",
                "edges_added",
            )
        },
        **{
            k: round(sum(float(r[k]) for r in rows), 6)
            for k in ("solve_cpu_s", "check_cpu_s")
        },
        **{
            k: max(int(r[k]) for r in rows)
            for k in (
                "solve_rss_kib",
                "check_rss_kib",
                "proof_peak",
                "verify_peak",
                "construct_peak",
            )
        },
    }


def floors(rows, a, b):
    # Missing proof endpoints never become zero or enter paired comparisons.
    paired = [r for r in rows if r[a] is not None and r[b] is not None]
    return {
        "paired": len(paired),
        "missing_a": sum(r[a] is None for r in rows),
        "missing_b": sum(r[b] is None for r in rows),
        "a_sum": sum(r[a] for r in paired),
        "b_sum": sum(r[b] for r in paired),
        "b_minus_a": contrast([r[b] - r[a] for r in paired]) if paired else None,
    }


def reach(donors):
    ordered, lookahead, wide = (
        [r for r in donors if r["mode"] == m] for m in MODES["binary"]
    )
    # Coverage establishes that each of the three per-mode lists has
    # identical order, including unchanged branches after a skipped quote.
    counts = Counter()
    for a, b, c in zip(ordered, lookahead, wide, strict=True):
        counts["tied"] += int(a["ties"]) > 1
        counts["lookahead_lower"] += int(b["terminal"]) < int(a["terminal"])
        counts["wide_lower"] += int(c["terminal"]) < int(a["terminal"])
        gain = int(b["terminal"]) - int(c["terminal"])
        if gain > 0:
            timing = (
                "costlier"
                if int(c["sixth"]) > int(b["sixth"])
                else "cheaper"
                if int(c["sixth"]) < int(b["sixth"])
                else "equal"
            )
            counts["wide_vs_lookahead_" + timing] += 1
            counts["saving_" + timing] += gain
            counts["wide_without_tie"] += int(a["ties"]) <= 1
    return dict(counts)


def grouped_reference(snapshots, refs):
    """Retrospective audit only. Literal equality does not imply grammar equality."""
    groups = defaultdict(list)
    for r in snapshots:
        reference = refs[r["case"], r["candidate_id"]]
        groups[r["case"], r["shape"]].append(
            (
                digest(Path(r["snapshot"]) / "source.pb"),
                reference["score"],
                reference["floor"],
            )
        )
    repeated = [rows for rows in groups.values() if len(rows) > 1]
    return {
        "distinct_source_files": sum(
            len({r[0] for r in rows}) for rows in groups.values()
        ),
        "repeated_shapes": len(repeated),
        "varying_sources": sum(len({r[0] for r in rows}) > 1 for rows in repeated),
        "varying_job8": sum(len({r[1] for r in rows}) > 1 for rows in repeated),
        "varying_available_floors": sum(
            len({r[2] for r in rows if r[2]}) > 1 for rows in repeated
        ),
    }


def report(founders, admissions, refs, donors):
    binary = [r for r in founders if r["binary"]]
    result = {
        "cases": len(founders),
        "binary_cases": len(binary),
        "modes": {
            mode: describe([r for r in admissions if r["mode"] == mode])
            for mode in sorted({r["mode"] for r in admissions})
        },
        "probe_cpu_s": round(sum(float(r["proposal_cpu"]) for r in donors), 6),
        "menu_and_all": {
            name: sum(r[name] for r in founders) for name in ("menu4", "menu8", "best")
        },
        "floors_menu_to_all": floors(founders, "menu_floor", "best_floor"),
        "reach": reach(donors),
        "augmented": contrast([r["menu8"] - r["best"] for r in founders]),
    }
    for mode in MODES["binary"]:
        result[mode] = {
            "score": sum(r[mode] for r in binary),
            "donor": sum(r[mode + "_donor"] for r in binary),
            "menu8": sum(r["menu8"] for r in binary),
            "menu8_minus_arm": contrast([r["menu8"] - r[mode] for r in binary]),
            "menu8_positive_only": sum(max(0, r["menu8"] - r[mode]) for r in binary),
            "ordered_minus_arm": contrast([r["ordered"] - r[mode] for r in binary]),
            "floors_ordered_to_arm": floors(binary, "ordered_floor", mode + "_floor"),
        }
    paid = [r for r in admissions if r["mode"] == "ordered"]
    end = [int(refs[r["case"], r["candidate_id"]]["score"]) for r in paid]
    result["ordered_matches_job6"] = sum(
        r["sixth"] == refs[r["case"], r["candidate_id"]]["search3"] for r in paid
    )
    result["ordered_donor_matches_job8"] = sum(
        int(r["terminal"]) == t for r, t in zip(paid, end, strict=True)
    )
    result["ordered_chart_matches_job8"] = sum(
        int(r["score"]) == t for r, t in zip(paid, end, strict=True)
    )
    return result


def main(q, check):
    root = q / "panel"
    paths = [root / (f + ".tsv") for f in ("snapshots", "donors", "admissions")] + [
        q / "schedule/producer/actions/held.tsv"
    ]
    for path in [
        q / "schedule/producer/start.json",
        root / "propose.json",
        root / "admit.json",
    ]:
        for name, value in read(path).items():
            require(digest(Path(name)) == value, ("pin", name))
    seal(root / "grade.json", [Path(__file__), *paths], check)
    snapshots, donors, admissions, refs = map(read_rows, paths)
    trajectories = coverage(snapshots, donors, admissions, refs)
    founders = [
        founder(
            c,
            [r for r in refs if r["case"] == c],
            [r for r in admissions if r["case"] == c],
        )
        for c in CASES
    ]
    path = root / "founders.tsv"
    table(path, founders, check=check or path.exists())
    summary = report(founders, admissions, trajectories, donors)
    summary["post_hoc_reference_groups"] = grouped_reference(snapshots, trajectories)
    save(root / "summary.json", summary, check)
    print(
        summary["menu_and_all"],
        summary["lookahead"]["ordered_minus_arm"],
        summary["wide"]["ordered_minus_arm"],
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
