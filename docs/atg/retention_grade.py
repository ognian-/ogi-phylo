"""Fit on randomized, matched interventions and grade locked native policies."""

import argparse
import csv
import json
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import retention_sheaf as sheaf
from retention_trials import CONTROLS, POLICIES, SEED, SLOTS, digest, read, save


def tabulate(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, list(rows[0]), delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)


def check(valid, context):
    if not valid:
        raise ValueError(f"mismatch {context}")


def inspect(path, token=None):
    """Use measurements through the decision for features, later evidence only for responses."""
    r = read(path / "RESULT.json")
    receipt = read(path / "replay.json")
    check(
        all(
            receipt[k] == r[k] for k in ("lower_bound", "upper_bound", "status", "gap")
        ),
        path,
    )
    check(receipt["best_checked"]["TOTAL"] == r["best_checked"]["TOTAL"], path)
    events = [
        json.loads(line) for line in (path / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    steps = [e for e in events if e["event"] == "retention"]
    commits = {e["snapshot"]: e for e in events if e["event"] == "commit"}
    admissions = {
        e["retention"]: e for e in commits.values() if e["reason"] == "retention"
    }
    search = [e for e in events if e["event"] == "search"]
    proofs = [e for e in events if e["event"] == "proof"]
    check(len(search) == 4 and r["stop"] == "round_limit" and not r["pending"], path)
    check(len(steps) == (0 if path.name == "off" else SLOTS), path)
    check(sum(e["work"] for e in steps) == r.get("retention_work", 0), path)
    check(r["settings"].get("retain_model") == token, path)
    panels = [read(path / f"retain-{i:06}.json") for i in range(len(steps))]
    reports = sheaf.replay(panels, token=token, seed=SEED)
    parent = []
    unchanged = 0
    for i, (e, panel) in enumerate(zip(steps, panels, strict=True)):
        check(e["id"] == i and e["complete"] and e["mark"] == panel["mark"], path)
        before = commits[e["snapshot"]]
        parent.append((before["source_sha256"], before["witness_sha256"]))
        check(e["verified"] == (i in admissions), path)
        if i in admissions:
            after = admissions[i]
            check(
                after["accepted"] and e["total"] == before["total"] == e["incumbent"],
                path,
            )
            unchanged += int(
                before["witness_sha256"] == after["witness_sha256"]
                and before["source_sha256"] != after["source_sha256"]
            )
        if token:
            order = sheaf.ordered_marks(panel, token=token)
            scores = {a["mark"]: int(a["value"]) for a in panel["rights"]}
            pick = order[0] if order and scores[order[0]] > 0 else None
            check(
                pick == e["mark"]
                or (e["stop"] == "owner_changed" and e["mark"] is None),
                path,
            )
    last = list(commits.values())[-1]
    row = {
        "case": path.parent.name,
        "arm": path.name,
        "observations": r["observations_sha256"],
        "selected": len(admissions),
        "unchanged": unchanged,
        "contested": sum(e["eligible"] >= 2 for e in steps),
        "panels": len(steps),
        "rights": sum(e["panel"] for e in steps),
        "overlap": sum(x["overlap"] for x in reports),
        "energy": sum(x["energy"] for x in reports),
        "sign_flips": sum(x["sign_flips"] for x in reports),
        "pre": search[0]["start_total"],
        **{f"s{i + 1}": e["total"] for i, e in enumerate(search)},
        "checked": r["best_checked"]["TOTAL"],
        "lower": r["lower_bound"],
        "upper": r["upper_bound"],
        "gap": r["gap"],
        "proofs": len(r["proofs"]),
        "wall_ns": r["wall_ns"],
        "retain_work": r.get("retention_work", 0),
        "root_work": r["root_work"],
        "request_work": r["request_work"],
        "profile_work": r["profile_work"],
        "writer_chart": last["chart_work"],
        "writer_membership": last["membership_work"],
        "writer_producer": last["producer_work"],
        "writer_trace": last["trace_work"],
        "proof_work": sum(p["work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
    }
    return row, parent, panels


def examples(folder, cases):
    rows, runs = [], []
    for case in cases:
        path = folder / "runs" / case
        draws = read(path / "draws.json")
        paths = ["hold", *(d["action"] for d in draws)]
        cache = {arm: inspect(path / arm) for arm in paths}
        runs.extend(item[0] for item in cache.values())
        for d in draws:
            y0, before, p0 = cache[d["parent"]]
            y1, after, p1 = cache[d["action"]]
            i = d["slot"]
            check(before[: i + 1] == after[: i + 1] and p0[:i] == p1[:i], path)
            check(
                p0[i]["rights"] == p1[i]["rights"] and p0[i]["pairs"] == p1[i]["pairs"],
                path,
            )
            check(p0[i]["skipped"] and p1[i]["mark"] == d["mark"], path)
            check(all(p["skipped"] for p in p1[i + 1 :] + p0[i + 1 :]), path)
            a = next(x for x in p0[i]["rights"] if x["mark"] == d["mark"])
            rows.append(
                {
                    "case": case,
                    **d,
                    "hi": a["hi"],
                    "lo": a["lo"],
                    **{f"f{j}": v for j, v in enumerate(a["features"])},
                    **{
                        k: y0[k] - y1[k]
                        for k in ("pre", "s1", "s2", "s3", "s4", "checked", "gap")
                    },
                    "lower": y1["lower"] - y0["lower"],
                    "extra_retain": y1["retain_work"] - y0["retain_work"],
                }
            )
    return rows, runs


def design(rows):
    x = [[r[f"f{i}"] for i in range(28)] for r in rows]
    y = [[r[f"s{i}"] for i in range(1, 5)] for r in rows]
    groups = [r["case"] for r in rows]
    # The estimand averages uniformly over the currently available rights
    # at each fork. Uniform draws give a fork mean without multiplying by n.
    weights = [1 / (r["eligible"] * r["inclusion"]) for r in rows]
    return np.array(x), np.array(y), groups, weights


def freeze(folder, plan):
    rows, runs = examples(folder, plan["train"])
    tabulate(folder / "training.tsv", rows)
    tabulate(folder / "train_runs.tsv", runs)
    x, y, groups, weights = design(rows)
    models = {
        k: sheaf.fit(
            x,
            y,
            groups,
            weights=weights,
            control=k,
            rank=plan["rank"],
            ridge=plan["ridge"],
            seed=plan["seed"],
        )
        for k in CONTROLS
    }
    save(
        folder / "frozen.json",
        {
            "models": {k: m.to_dict() for k, m in models.items()},
            "tokens": {k: sheaf.export_model(m) for k, m in models.items()},
            "plan": digest(folder / "PLAN.json"),
            "training": digest(folder / "training.tsv"),
            "operator": digest(Path(sheaf.__file__)),
            "regression": digest(Path(sheaf.op.__file__)),
        },
    )
    print(
        len(rows),
        len(runs),
        len(set(groups)),
        Counter(r["slot"] for r in rows),
        y.sum(axis=0),
    )


def summarize(rows, reference):
    totals = Counter()
    for a, b in zip(rows, reference, strict=True):
        check(
            a["case"] == b["case"] and a["observations"] == b["observations"], a["case"]
        )
        for k in ("pre", "s1", "s2", "s3", "s4", "checked", "gap"):
            totals[k] += b[k] - a[k]
        totals["lower"] += a["lower"] - b["lower"]
        for k in (
            "panels",
            "contested",
            "selected",
            "unchanged",
            "proofs",
            "rights",
            "overlap",
            "energy",
            "sign_flips",
            "retain_work",
            "root_work",
            "request_work",
            "profile_work",
            "writer_chart",
            "writer_trace",
            "writer_membership",
            "writer_producer",
            "proof_work",
            "verify_work",
            "wall_ns",
        ):
            totals[k] += a[k]
        for k in ("checked", "lower"):
            delta = (a[k] - b[k]) * (1 if k == "lower" else -1)
            totals[k + "_better"] += int(delta > 0)
            totals[k + "_tied"] += int(delta == 0)
            totals[k + "_worse"] += int(delta < 0)
    return dict(totals)


def evaluate_forks(folder, plan, frozen):
    rows, runs = examples(folder, plan["held"])
    tabulate(folder / "held_forks.tsv", rows)
    tabulate(folder / "fork_runs.tsv", runs)
    x, y, _, _ = design(rows)
    check(frozen["training"] == digest(folder / "training.tsv"), folder)
    forks = defaultdict(list)
    for i, r in enumerate(rows):
        forks[r["case"], r["slot"]].append(i)
    choices = []
    for name in CONTROLS:
        model = sheaf.from_dict(frozen["models"][name])
        check(sheaf.export_model(model) == frozen["tokens"][name], name)
        scores = sheaf.quantized_scores(frozen["tokens"][name], x)
        pred = sheaf.predict(model, x)
        for (case, slot), ids in forks.items():
            # Ranking diagnostic among sampled actions only. Native policy
            # comparisons reprice the entire menu on their own trajectories.
            top = max(ids, key=lambda i: scores[i])
            take = scores[top] > 0
            choices.append(
                {
                    "case": case,
                    "slot": slot,
                    "control": name,
                    "samples": len(ids),
                    "selected": rows[top]["mark"] if take else None,
                    "prediction": pred[top, -1],
                    "s4": y[top, -1] if take else 0,
                    "oracle": max(0, max(y[i, -1] for i in ids)),
                    "mse": float(np.mean((pred[ids, -1] - y[ids, -1]) ** 2)),
                }
            )
    tabulate(folder / "held_choices.tsv", choices)


def grade(folder, plan, spread):
    frozen = read(folder / "frozen.json")
    check(
        frozen["plan"] == digest(folder / "PLAN.json")
        and frozen["operator"] == digest(Path(sheaf.__file__))
        and frozen["regression"] == digest(Path(sheaf.op.__file__)),
        folder,
    )
    if not spread:
        evaluate_forks(folder, plan, frozen)
    tokens = frozen["tokens"]
    if spread:
        policies = {
            "spread_hold": None,
            "spread_triple": None,
            "spread_rank": tokens["rank"],
        }
    else:
        policies = {
            **dict.fromkeys(("hold", "off", *POLICIES)),
            **{f"fit_{k}": tokens[k] for k in CONTROLS},
        }
    test = defaultdict(list)
    with (folder / "train_runs.tsv").open() as stream:
        training = {
            row["observations"] for row in csv.DictReader(stream, delimiter="\t")
        }
    for case in plan["held"]:
        parent = None
        for arm, token in policies.items():
            row, parents, _ = inspect(folder / "runs" / case / arm, token)
            check(row["observations"] not in training, case)
            if parents:
                parent = parent or parents[0]
                check(parent == parents[0], (case, arm))
            test[arm].append(row)
    prefix = "spread" if spread else "policy"
    control = test[next(iter(policies))]
    tabulate(folder / f"{prefix}.tsv", [r for group in test.values() for r in group])
    summary = []
    for start, end, section in [
        (0, len(control), "all"),
        (0, 48, "fresh5"),
        (48, 96, "fresh7"),
    ]:
        for arm, group in test.items():
            t = summarize(group[start:end], control[start:end])
            summary.append({"panel": section, "arm": arm, **t})
            if section == "all":
                print(
                    arm,
                    *(
                        t[k]
                        for k in (
                            "selected",
                            "pre",
                            "s1",
                            "s4",
                            "checked",
                            "checked_better",
                            "checked_worse",
                            "lower",
                        )
                    ),
                )
    tabulate(folder / f"{prefix}_summary.tsv", summary)


def contrast(folder, plan):
    """Align the first policy disagreement. Later actions see endogenous menus."""
    out = folder / "contrast"
    frozen = read(folder / "frozen.json")
    check(read(out / "PLAN.json")["frozen"] == digest(folder / "frozen.json"), out)
    tokens = frozen["tokens"]
    controls, directs, ranks, decisions = [], [], [], []
    for case in plan["held"]:
        base = folder / "runs" / case
        control, _, _ = inspect(base / "spread_hold")
        direct, parents, p = inspect(
            out / "runs" / case / "spread_direct", tokens["direct"]
        )
        rank, states, q = inspect(base / "spread_rank", tokens["rank"])
        controls.append(control)
        directs.append(direct)
        ranks.append(rank)
        first = None
        for i, (a, b) in enumerate(zip(p, q, strict=True)):
            check(parents[i] == states[i] and a["pairs"] == b["pairs"], case)
            left = {r["mark"]: r["features"] for r in a["rights"]}
            right = {r["mark"]: r["features"] for r in b["rights"]}
            check(left == right and a["baseline"] == b["baseline"], case)
            if a["mark"] != b["mark"]:
                first = i
                break
        if first is None:
            check(
                all(
                    direct[k] == rank[k]
                    for k in ("s1", "s2", "s3", "s4", "checked", "lower")
                ),
                case,
            )
        decisions.append(
            {
                "case": case,
                "first": first,
                "direct": None if first is None else a["mark"],
                "rank": None if first is None else b["mark"],
                "delta": direct["checked"] - rank["checked"],
                "lower": rank["lower"] - direct["lower"],
            }
        )
    tabulate(out / "runs.tsv", directs)
    tabulate(out / "decisions.tsv", decisions)
    save_path = out / "summary.json"
    data = {
        "direct_vs_hold": summarize(directs, controls),
        "rank_vs_direct": summarize(ranks, directs),
        "changed": sum(r["first"] is not None for r in decisions),
    }
    save_path.write_text(json.dumps(data, indent=2) + "\n")
    print(
        data["changed"],
        data["direct_vs_hold"]["checked"],
        data["rank_vs_direct"]["checked"],
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=("freeze", "grade", "spread", "contrast"))
    args = parser.parse_args()
    plan = read(args.folder / "PLAN.json")
    if args.stage == "freeze":
        freeze(args.folder, plan)
    elif args.stage == "contrast":
        contrast(args.folder, plan)
    else:
        grade(args.folder, plan, args.stage == "spread")


if __name__ == "__main__":
    main()
