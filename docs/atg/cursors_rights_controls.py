"""Reconcile short-session cuts and compare original versus relabeled offers."""

import argparse
from pathlib import Path

from alternatives_rights import digest, read
from alternatives_rights_pay import ledger
from cursors_rights import read_rows, require, table, verify_pins
from cursors_rights_grade import CAPS, account, get_arms, points
from cursors_rights_run import sources


def controls(archive, check):
    root = archive / "rights"
    for path in [
        "short/finished.json",
        "bridge/finished.json",
        "bridge/hold-finished.json",
        "grade/audit.json",
    ]:
        verify_pins(root / path)
    src = sources(archive)
    arms = get_arms(root)
    rows = read_rows(root / "short/paired.tsv")
    comparisons = []
    for group, case, policy in dict.fromkeys(
        (r["group"], r["case"], r["policy"]) for r in rows
    ):
        pair = arms[group, case]
        short = pair.copy()
        delta = 0
        for r in rows:
            if (r["group"], r["case"], r["policy"]) != (group, case, policy):
                continue
            base = pair[r["method"]]
            folder = Path(r["folder"])
            n = int(r["jobs"])
            result = read(folder / "run/RESULT.json")
            prior = 0
            jobs = 0
            for event in ledger(Path(base["folder"]) / "run"):
                if event["event"] == "commit":
                    jobs = event["jobs"]
                if jobs <= n and event["event"] == "proof":
                    prior += event["verify_work"]
            d = int(r["work_diff"])
            require(
                result["fresh_verify_work"] - prior == d
                and int(r["same_snapshot"])
                and not int(r["score_diff"])
                and not int(r["floor_diff"]),
                "unexpected prefix change",
            )
            work = next(
                e["paid"]
                for e in reversed(points(base["folder"], base["receipt"], base["work"]))
                if e["jobs"] == n
            )
            short[r["method"]] = {
                **base,
                "folder": str(folder),
                "receipt": r["receipt"],
                "work": work + d,
            }
            delta += d
        left = account(src[group, case], pair, policy)
        right = account(src[group, case], short, policy)
        require(
            all(
                left[k][v] == right[k][v]
                for k in left
                for v in ("floor", "score", "jobs")
            ),
            "price or cap changed",
        )
        comparisons.append(
            {
                "group": group,
                "case": case,
                "policy": policy,
                "extra_work": delta,
                "caps": len(CAPS),
                "final": right["job8"]["score"],
            }
        )
    path = root / "short/comparisons.tsv"
    table(path, comparisons, check=check or path.exists())


def bridge(archive, check):
    root = archive / "rights/bridge"
    index = {}
    for mode, name in [("ordinary", "receipts"), ("pinned", "pinned")]:
        for row in read_rows(root / f"{name}.tsv"):
            k = tuple(row[f] for f in ("group", "case", "method", "jobs"))
            index.setdefault(k, {})[mode, row["arm"]] = row
    output = []
    seen = set()
    for (g, c, m, n), z in index.items():
        fix = z["ordinary", "donor"]
        base = z["ordinary", "none"]
        original = z["ordinary", "source"]
        require(original["final"] == base["final"], "duplicate control drift")
        key = (g, c, n, digest(Path(base["folder"]) / "run/import/source.pb"))
        row = {
            "group": g,
            "case": c,
            "method": m,
            "jobs": n,
            "distinct": int(key not in seen),
            "immediate": int(base["delivery"]) - int(fix["delivery"]),
            "final_gain": int(base["final"]) - int(fix["final"]),
            "extra_work": int(fix["work"]) - int(base["work"]),
            "proof_gain": int(fix["lower"] or 0) - int(base["lower"] or 0),
        }
        if int(n) < 8:
            held = z["pinned", "donor"]
            control = z["pinned", "none"]
            row.update(
                held_gain=int(control["final"]) - int(held["final"]),
                held_vs_ordinary=int(base["final"]) - int(held["final"]),
                held_vs_repaired=int(fix["final"]) - int(held["final"]),
                held_extra_work=int(held["work"]) - int(control["work"]),
            )
        seen.add(key)
        output.append(row)
    path = root / "comparisons.tsv"
    table(path, output, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    bridge(args.archive.resolve(), args.check)
    controls(args.archive.resolve(), args.check)
