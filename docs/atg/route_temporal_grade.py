"""Recompute every prediction, gate, overlap and action from retained panels."""

import argparse
import json
from collections import Counter
from pathlib import Path

import retention_sheaf as sheaf
from retention_aliases import field
from retention_grade import check, tabulate
from retention_trials import digest, read


def verify(p, event, report, tokens, arm):
    """Check all per-contact features and scores, even on vetoed panels."""
    focus = arm.removeprefix("focus_") if arm.startswith("focus_") else None
    token = tokens["rank" if focus else arm.removeprefix("fit_").removeprefix("audit_")]
    rows = {r["mark"]: r for r in p["rights"]}
    f = report["features"]
    value = dict(zip(f, sheaf.quantized_scores(token, f.values()), strict=True))
    direct = dict(
        zip(f, sheaf.quantized_scores(tokens["direct"], f.values()), strict=True)
    )
    leader = sheaf.ordered_marks(p, token=tokens["direct"])
    group = [m for m in leader if f[m][:12] == f[leader[0]][:12]]
    distinct = len({tuple(f[m][12:]) for m in group}) > 1
    motion = moves = flips = 0
    now = field(p)
    for m, r in rows.items():
        check(
            r["features"] == f[m]
            and int(r["temporal"]) == sheaf.temporal(f[m])
            and int(r["value"]) == value[m],
            (arm, m),
        )
        delta = report["motion"][m]
        changed = sum(any(v) for v in delta.values())
        up = sum(v[0] > 0 for v in delta.values())
        down = sum(v[0] < 0 for v in delta.values())
        cross = 0
        for b, v in delta.items():
            d = now[r["hi"], r["lo"]][rows[b]["hi"], rows[b]["lo"]][0]
            cross += d * (d - v[0]) < 0
        if focus:
            check(
                (r["motion"], r["rises"], r["falls"], r["flips"])
                == (changed, up, down, cross),
                m,
            )
        if m in group:
            motion += changed
            moves += up + down
            flips += cross
    gate = distinct and (
        focus == "ties"
        or (focus == "motion" and moves > 0)
        or (focus == "flip" and flips > 0)
    )
    evidence = (
        "none"
        if not distinct
        else "flip"
        if flips
        else "motion"
        if moves
        else "drift"
        if motion
        else "exposure"
    )
    if focus:
        expect = {
            "aliases": len(group),
            "overlap": sum(f[m][14] for m in group),
            "births": sum(f[m][15] for m in group),
            "losses": sum(f[m][16] for m in group),
            "moves": moves,
            "flips": flips,
            "distinct": distinct,
            "intervention": gate,
            "evidence": evidence,
            "focus": focus,
        }
        check(
            all(p[k] == event[k] == v for k, v in expect.items()), (event["id"], expect)
        )
        for m, r in rows.items():
            active = gate and m in group
            check(
                (int(r["direct"]), int(r["effective"]), r["bucket"])
                == (direct[m], value[m] if active else direct[m], int(active)),
                m,
            )
    ordered = sheaf.ordered_marks(p, token=token)
    top = (
        (
            next(m for m in ordered if m in group)
            if gate
            else leader[0]
            if focus
            else ordered[0]
        )
        if ordered
        else None
    )
    valid = event["incumbent"] == p["baseline"]
    pick = (
        top
        if valid and top is not None and (direct if focus else value)[top] > 0
        else None
    )
    check(
        event["mark"] == p["mark"] == pick
        and p["rank"] == (0 if pick is not None else None),
        (arm, pick),
    )
    check(p["skipped"] == (pick is None), arm)
    return {
        "size": len(f),
        "eligible": len(leader),
        "matched": sum(f[m][14] > 0 for m in leader),
        "moved": sum(f[m][24] > 0 for m in leader),
        "group": len(group),
        "distinct": int(distinct),
        "moves": moves,
        "flips": flips,
        "evidence": evidence,
        "gate": int(gate),
        "valid": int(valid),
        "direct": leader[0] if leader else None,
        "top": top,
        "pick": pick,
        "swap": int(pick is not None and pick != leader[0]),
    }


def inspect(folder, case, arm, tokens):
    path = folder / "runs" / case / arm
    r = read(path / "RESULT.json")
    receipt = read(path / "replay.json")
    check(
        all(
            receipt[k] == r[k] for k in ("lower_bound", "upper_bound", "gap", "status")
        ),
        path,
    )
    check(
        all(
            receipt["best_checked"][k] == r["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        ),
        path,
    )
    events = list(map(json.loads, (path / "LEDGER.jsonl").read_bytes().splitlines()))

    def of(name):
        return [e for e in events if e["event"] == name]

    retain = of("retention")
    search = of("search")
    commits = {e["snapshot"]: e for e in of("commit")}
    admitted = {
        e["retention"]: e for e in commits.values() if e["reason"] == "retention"
    }
    check(
        len(retain) == 3
        and len(search) == 4
        and not r["pending"]
        and r["stop"] == "round_limit",
        path,
    )
    check(sum(e["work"] for e in retain) == r["retention_work"], path)
    panels = [read(path / f"retain-{i:06}.json") for i in range(3)]
    reports = sheaf.replay(panels, verify=False)
    checks = []
    for i, (p, e, report) in enumerate(zip(panels, retain, reports, strict=True)):
        check(e["id"] == p["id"] == e["searches"] == i and e["complete"], path)
        prior = commits[e["snapshot"]]
        check(e["verified"] == (i in admitted) == (p["mark"] is not None), path)
        if i in admitted:
            check(
                admitted[i]["accepted"]
                and e["total"] == e["baseline"] == prior["total"],
                path,
            )
        details = verify(p, e, report, tokens, arm)
        checks.append(
            {
                "case": case,
                "arm": arm,
                "slot": i,
                "stop": e["stop"],
                "work": e["work"],
                "alias_work": p.get("alias_work", 0),
                "source": prior["source_sha256"],
                "witness": prior["witness_sha256"],
                **details,
            }
        )
    row = {
        "case": case,
        "arm": arm,
        "observations": r["observations_sha256"],
        "selected": len(admitted),
        "proofs": len(r["proofs"]),
        "source": r["grammar"]["source_sha256"],
        "best_literal": r["best_checked"]["literal_sha256"],
        **{f"s{i + 1}": e["total"] for i, e in enumerate(search)},
        "checked": receipt["best_checked"]["TOTAL"],
        "lower": receipt["lower_bound"],
        "gap": receipt["gap"],
        **{
            k: r[k]
            for k in (
                "retention_work",
                "root_work",
                "request_work",
                "profile_work",
                "wall_ns",
            )
        },
        "writer_chart": list(commits.values())[-1]["chart_work"],
        "proof_work": sum(e["work"] for e in of("proof")),
        "verify_work": sum(e["verify_work"] for e in of("proof")),
        "abstain": sum(e["stop"] == "abstain" for e in retain),
        "veto": sum(e["stop"] == "owner_changed" for e in retain),
        **{
            k: sum(q[k] for q in checks)
            for k in ("distinct", "gate", "swap", "alias_work")
        },
    }
    return row, checks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    folder = args.folder
    arms = []
    for stage in ("fit", "focus"):
        native = read(folder / f"native-{stage}.json")
        check(digest(folder / "frozen.json") == native["frozen"], folder)
        arms.extend(native["arms"])
    tokens = read(folder / "frozen.json")["tokens"]
    runs = []
    panels = []
    scores = {arm: Counter() for arm in arms}
    for case in read(folder / "PLAN.json")["held"]:
        base = read(folder / "runs" / case / "hold" / "RESULT.json")
        for arm in arms:
            row, checks = inspect(folder, case, arm, tokens)
            if arm == "fit_direct":
                ref, parent = row, checks
            check(
                row["observations"]
                == ref["observations"]
                == base["observations_sha256"],
                case,
            )
            same = True
            for a, b in zip(parent, checks, strict=True):
                if same:
                    check(
                        a["source"] == b["source"] and a["witness"] == b["witness"],
                        (case, arm, a["slot"]),
                    )
                b["prefix"] = int(same)
                same = same and a["pick"] == b["pick"]
            if arm == "audit_direct":
                check(
                    same
                    and all(
                        ref[k] == row[k]
                        for k in (
                            "checked",
                            "lower",
                            "gap",
                            "source",
                            "best_literal",
                            "s1",
                            "s2",
                            "s3",
                            "s4",
                        )
                    ),
                    case,
                )
            row["diverged"] = int(not same)
            row["source_changed"] = int(ref["source"] != row["source"])
            row["literal_changed"] = int(ref["best_literal"] != row["best_literal"])
            row["gain_direct"] = ref["checked"] - row["checked"]
            row["gain_hold"] = base["best_checked"]["TOTAL"] - row["checked"]
            runs.append(row)
            panels.extend(checks)
            stats = scores[arm]
            stats.update({k: v for k, v in row.items() if isinstance(v, int)})
            for k in ("gain_direct", "gain_hold"):
                for label, test in (
                    ("win", row[k] > 0),
                    ("tie", row[k] == 0),
                    ("loss", row[k] < 0),
                ):
                    stats[k + "_" + label] += test
    tabulate(folder / "native.tsv", runs)
    tabulate(folder / "panels.tsv", panels)
    tabulate(
        folder / "summary.tsv",
        [{"arm": arm, **counts} for arm, counts in scores.items()],
    )
    print(
        "verified",
        len(runs),
        "panels",
        len(panels),
        "proofs",
        sum(r["proofs"] for r in runs),
    )


if __name__ == "__main__":
    main()
