"""E4 post-lock score diagnostics and fixed-order rollout compression."""

import argparse
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from time import process_time_ns

import geo_work as g
from diverge_labels_lock import ACTIONS

PRIORITY = ["hold", *ACTIONS[:-1]]
DEPTH = ("arrival", "search1", "search2", "search3", "search4")
BILLS = ("work", "search_work", "proof_work", "verify_work")


def forecast(folder, split):
    """Derive every representative from prefix-only frozen tables."""
    pins = g.read(folder / "scenarios.json")
    g.require(
        pins["prefix"] == g.digest(folder / "prefix_lock.json"),
        "unsealed scenario input",
    )
    spec = g.read(folder / "prefix_lock.json")

    def read(name):
        p = folder / f"{split}_{name}.tsv"
        g.require(
            g.digest(p) == {**pins["files"], **spec["files"]}[p.name], "forecast pin"
        )
        return g.tsv(p)

    words = {(r["uid"], r["code"]): r["topology"] for r in read("words")}
    actions = {(r["uid"], r["candidate_id"]): r for r in read("prefix")}
    cases = defaultdict(list)
    for r in read("cases"):
        cases[r["uid"]].append(r)
    contexts = {}
    for c, rows in cases.items():
        g.require(
            len(rows) == 50
            and abs(sum(float(x["probability"]) for x in rows) - 1) < 1e-10,
            "mass",
        )
        signature = {a: tuple(words[c, r[a]] for r in rows) for a in ACTIONS}
        groups = {
            "current": {a: actions[c, a]["topology"] for a in ACTIONS},
            "scenario": signature,
        }
        representatives = {}
        for mode, cls in groups.items():
            first = {}
            representatives[mode] = {a: first.setdefault(cls[a], a) for a in PRIORITY}
        contexts[c] = (signature, representatives)
    return actions, contexts


def clock_prediction(root):
    """Time one complete fresh prefix pass. Report CPU separately from work."""
    from diverge_exact import outcomes
    from diverge_labels_lock import fresh

    p = root / "labels"
    pin = g.read(p / "scenarios.json")
    g.require(
        g.digest(p / "test_cases.tsv") == pin["files"]["test_cases.tsv"], "case digest"
    )
    expected = defaultdict(list)
    for r in g.tsv(p / "test_cases.tsv"):
        expected[r["uid"]].append(tuple(int(r[a]) for a in ACTIONS))
    costs = []
    iterator = iter(fresh(root))
    for _ in range(len(expected)):
        before = process_time_ns()
        rec = next(iterator)
        loaded = process_time_ns()
        _, codes = outcomes(rec)
        done = process_time_ns()
        g.require(
            codes.tolist() == [list(t) for t in expected[rec["uid"]]],
            "scenario timing drift",
        )
        costs.append((loaded - before, done - loaded))
    print(
        g.encode(
            {
                "founders": len(costs),
                "capture_ns": sum(x for x, y in costs),
                "prediction_ns": sum(y for x, y in costs),
                "cases": pin["files"]["test_cases.tsv"],
            }
        ).decode(),
        end="",
    )


def analyze(root, split, check):
    p = root / "labels"
    guesses, contexts = forecast(p, split)
    fn = p / f"{split}.tsv"
    g.require(
        g.digest(fn) == g.read(fn.with_suffix(".json"))["sha256"], "grade changed"
    )
    actual = {(r["uid"], r["candidate_id"]): r for r in g.tsv(fn)}
    g.require(set(guesses) == set(actual), "coverage")
    detail = []
    groups = []
    summary = {}
    for c, (signature, maps) in contexts.items():
        labels = {a: actual[c, a] for a in ACTIONS}
        correct = [
            k
            for k in range(50)
            if all(labels[a]["topology"] == signature[a][k] for a in ACTIONS)
        ]
        for a, row in labels.items():
            y = guesses[c, a]
            detail.append(
                {
                    "uid": c,
                    "action": a,
                    "count": int(y["count"]),
                    "rule": y["rule"],
                    "cost_ok": int(y["action"] == row["action"]),
                    "topology_ok": int(y["topology"] == row["action_topology"]),
                    "covered": int(
                        row["action_topology"] in y["optimal_topologies"].split(",")
                    ),
                    "arrival_covered": int(row["topology"] in signature[a]),
                    "joint_scenarios": len(correct),
                }
            )

        def rollout(a, labels=labels):
            r = labels[a]
            return tuple(r[t] for t in DEPTH)

        for mode, reps in [
            ("all", {a: a for a in ACTIONS}),
            *maps.items(),
            ("observed_arrival", {a: labels[a]["topology"] for a in ACTIONS}),
        ]:
            chosen = {}
            for a in PRIORITY:
                chosen.setdefault(reps[a], a)
            keep = list(chosen.values())
            pairs = [(a, b) for a, b in combinations(ACTIONS, 2) if reps[a] == reps[b]]

            def count(key, labels=labels, pairs=pairs):
                return sum(labels[a][key] != labels[b][key] for a, b in pairs)

            regret = min(int(labels[a]["literal"]) for a in keep) - min(
                int(r["literal"]) for r in labels.values()
            )
            groups.append(
                {
                    "uid": c,
                    "mode": mode,
                    "kept": ",".join(keep),
                    "runs": len(keep),
                    "pairs": len(pairs),
                    "different_arrival": count("topology"),
                    "different_scores": sum(rollout(a) != rollout(b) for a, b in pairs),
                    "different_final": count("literal"),
                    "different_bills": count("work"),
                    "missed": int(regret > 0),
                    "regret": regret,
                    **{k: sum(int(labels[a][k]) for a in keep) for k in BILLS},
                }
            )
    for mode in ("all", "current", "scenario", "observed_arrival"):
        rows = [r for r in groups if r["mode"] == mode]
        summary[mode] = {
            k: sum(r[k] for r in rows)
            for k in rows[0]
            if k not in ("uid", "mode", "kept")
        }
    report = {
        "founders": len(contexts),
        "actions": len(detail),
        "ambiguous": sum(r["count"] > 1 for r in detail),
        "support_misses": sum(not r["covered"] for r in detail),
        "topology_misses": sum(not r["topology_ok"] for r in detail),
        "cost_misses": sum(not r["cost_ok"] for r in detail),
        "arrival_misses": sum(not r["arrival_covered"] for r in detail),
        "joint_misses": len({r["uid"] for r in detail if not r["joint_scenarios"]}),
        "rollouts": summary,
    }
    for key, rows in (("selection", detail), ("compression", groups)):
        g.store(p / f"{split}_{key}.tsv", g.table(rows), check)
    g.store(p / f"{split}_audit.json", g.encode(report), check)
    if split == "test":
        file = root / "fresh/actions/held.tsv"
        pin = g.read(fn.with_suffix(".json"))["tables"]["7719306"]
        g.require(g.digest(file) == pin["table"], "process record mismatch")
        cpu = {(r["case"], r["candidate_id"]): r for r in g.tsv(file)}
        bills = {}
        for mode in summary:
            ids = [
                (row["uid"].split("/")[1], a)
                for row in groups
                if row["mode"] == mode
                for a in row["kept"].split(",")
            ]
            bills[mode] = {
                k: round(sum(float(cpu[t][k]) for t in ids), 6)
                for k in ("solve_cpu", "check_cpu")
            }
        g.store(p / "test_cpu.json", g.encode(bills), check)
    print(g.encode(report).decode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("split", choices=["train", "test", "time"])
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    if a.split == "time":
        clock_prediction(a.archive.resolve())
    else:
        analyze(a.archive.resolve(), a.split, a.check)
