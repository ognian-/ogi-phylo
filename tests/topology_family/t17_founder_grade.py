"""Audit the T17 blinded panel after all third-scan forecasts are sealed."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import permutations
from pathlib import Path

from a15_founder import Experiment, check, named, nodes, parse, proper, table
from a15_founder_native import read
from t16_founder_grade import HYBRID
from t17_founder_seal import attest
from t17_founder_starts import FOLDERS, motif

PATHS = ["".join(w) for k in (1, 2, 3) for w in permutations("ABC", k)]
GROUP = "stratum arm "
SUMMARY = ("starts possible opportunity hits exact gain regret "
           "different prefix_changed witness_changed win loss probes illegal joins reference")
WORK = ("starts probes illegal joins reference verified positive transitions nonzero "
        "guarded_override strict false628 C_legality_checks estimates")


def aggregate(publish, label, keys, columns, totals):
    table(publish / f"t17-founders-{label}.tsv", keys + columns,
          [[*k, *(r[c] for c in columns.split())] for k, r in sorted(totals.items())])


def histories(e, out, publish):
    """Check all acquired clade keys with a second full Sankoff pass."""
    samples, moves = defaultdict(set), []
    for prefix in ("", "warm-"):
        previous = {}
        for r in read(out / (prefix + "parent-history.tsv")):
            name = r["lineage"]
            t = e.read(parse(r["clades"]))
            price = int(r["score"])
            check(t.key.hex() == r["key"] and price == e.score(t), "history replay")
            samples[price].add(proper(t))
            if r["phase"] == "tbr":
                info = (out / r["path"]).with_suffix(".txt").read_text().split()[1:]
                data = dict(t.split("=") for t in info)
                s, cost = previous[name]
                check(data["status"] == "complete" and cost + int(data["work"]) == int(r["work"])
                      and int(data["skipped"]) == 0 and int(data["start"]) == s
                      and int(data["best"]) == price <= s, "incomplete TBR")
                if data["both"] == "1":
                    moves.append([name, r["step"], s, price, data["work"], data["evaluated"],
                                  data["pruned"], data["cut"], data["first"], data["second"]])
                previous[name] = price, int(r["work"])
            if r["phase"] == "direct":
                previous[name] = price, 0
    e.verify(samples)
    table(publish / "t17-founders-two-ended.tsv",
          "lineage step before after work evaluated pruned cut first second", moves)
    table(out / "history-cost.tsv", "metric count", sorted(e.work.items()))


def mechanism(e, out, publish, entries):
    """Replay the same named edits even when an arm's policy omitted them."""
    edits, tip, four = motif(e)
    controls = {entry["lineage"]: entry for entry in entries if entry["arm"] == "base"}
    eligible = {entry["lineage"] for entry in entries if entry["arm"] == "insert"}
    verify = defaultdict(set)
    rows, paths, missing = [], [], []
    e.work.clear()
    for rec in entries:
        name, arm = rec["lineage"], rec["arm"]
        meta = controls[name]
        ref, t = meta["tree"], rec["tree"]
        target = int(rec["target"], 16)
        check(e.labels(proper(t)) == e.labels(proper(ref)) and e.score(t) == e.score(ref)
              and rec["seed"] == meta["seed"] and rec["key"] == t.key.hex(), "unmatched panel")
        if target:
            check(e.move(ref, (tip, target)).key == t.key and
                  e.move(t, (tip, int(rec["inverse"], 16))).key == ref.key, "failed inverse")
        if arm == "base":
            proposal = e.move(ref, (tip, four))
            if name not in eligible:
                sister, = [c.mask ^ tip for c in nodes(t) if c.left and tip in (c.left.mask, c.right.mask)]
                check(proposal is not None, "missing proposal")
                back = e.move(proposal, (tip, sister))
                missing.append([name, e.score(ref), e.score(proposal), *e.labels(proper(proposal)),
                                sister.bit_count(), int(bool(named(proposal, sister))),
                                int(back is not None and back.key == ref.key)])
        states, prices = {"": t}, {"": e.score(t)}
        for path in PATHS:
            if path[:-1] not in states:
                continue
            trial = e.move(states[path[:-1]], edits["ABC".index(path[-1])])
            if not trial:
                continue
            value = e.score(trial)
            prices[path], states[path] = value, trial
            paths.append([name, arm, path, value, trial.key.hex()])
            verify[value].add(proper(trial))
        signature = tuple(rec["actions"].get(act, -1) for act in edits)
        by_action = set(rec["actions"])
        common = by_action & set(meta["actions"])
        estimate = None
        if all(p in prices for p in ("A", "B", "C", "AB", "AC", "BC")):
            estimate = prices[""] + sum(prices[p] for p in ("AB", "AC", "BC")) - sum(prices[p] for p in "ABC")
        rows.append([name, rec["stratum"], arm, rec["distance"], rec["cardinality"], rec["overlap"],
                     int(bool(named(t, four))), int(bool(named(t, tip | four))), len(common),
                     *signature, prices[""], min(v for p, v in prices.items() if len(p) <= 2),
                     min(prices.values()), estimate, *(prices.get(p) for p in PATHS),
                     rec["floor"], rec["best"], rec["best"] - prices["ABC"]])
    e.verify(verify)
    table(publish / "t17-founders-motif.tsv", "lineage stratum arm distance size overlap four five common_actions "
          "id_A id_B id_C price best2 best3 estimate " + " ".join(PATHS) +
          " menu_floor menu_best gain_ABC_over_menu", sorted(rows))
    table(publish / "t17-founders-ineligible.tsv", "lineage start proposal box eight old_sister_size "
          "old_sister_present inverted", missing)
    table(out / "motif-paths.tsv", "lineage arm path price key", paths)
    table(out / "motif-cost.tsv", "metric count", sorted(e.work.items()))


def main(source, out, publish):
    attest(out)
    e = Experiment(source)
    tabs = {(r["folder"], r["start"]): r for r in read(out / "assignment.tsv")}
    cases, totals, work = [], defaultdict(Counter), defaultdict(Counter)
    details, ledger = [], []
    for folder in FOLDERS:
        path = out / folder

        def lookup(file):
            return {r["start"]: r for r in read(path / (file + ".tsv"))}

        states = lookup("starts")
        trials = lookup("search")
        policy = defaultdict(dict)
        acts = defaultdict(dict)
        guard = {r["start"]: r for r in read(path / "projection.tsv") if r["policy"] == "guarded"}
        for r in read(path / "actions.tsv"):
            acts[r["start"]][int(r["cut"], 16), int(r["graft"], 16)] = int(r["id"])
        for r in read(path / "selected.tsv"):
            policy[r["start"]][r["policy"]] = r
        charges = lookup("paid/cost")
        features = lookup("prediction-features")
        marks = {r["metric"]: int(r["count"]) for r in read(path / "audit-work.tsv")}
        estimates = {}
        for r in read(path / "orders.tsv"):
            g = guard[r["start"]]
            if g["c"] and (r["a"], r["b"]) == (g["a"], g["b"]):
                estimates[r["start"]] = int(r["prices"].split(",")[int(g["c"])])
        for name, info in states.items():
            run, methods = trials[name], policy[name]
            order = list(methods)
            direct, hybrid = methods["direct"], methods[HYBRID]
            floor, best = int(direct["baseline"]), int(run["best"])
            check(int(direct["oracle"]) == best and int(charges[name]["probes"]) == 1010
                  and len(methods) == 17, "bad choice ledger")
            if folder == "natural":
                lineage = info["lineage"]
                kind = "raw-de-novo" if lineage.endswith("novo") else "raw-warm"
                arm = info["radius"]
                groups = [(kind, arm), (kind, "all"), ("raw", "all")]
            else:
                ids = tabs[folder, name]
                kind, arm, lineage = ids["stratum"], ids["arm"], ids["lineage"]
                details.append(dict(ids, tree=e.read(parse(info["clades"])), actions=acts[name], seed=run["seed"],
                                    floor=floor, best=best))
                groups = [(kind, arm)]
            g = guard[name]
            value = estimates.get(name)
            cases.append([lineage, kind, arm, folder, name, info["score"], floor, best,
                          direct["a"], direct["b"], hybrid["a"], hybrid["b"],
                          g["estimate"], value, g["override"], *[v["result"] for v in methods.values()]])
            for group in groups:
                w = work[group]
                w["starts"] += 1
                for k in ("probes", "illegal", "joins", "reference", "verified"):
                    w[k] += int(run[k])
                for k in ("positive", "transitions", "nonzero"):
                    w[k] += int(features[name][k])
                for k in ("C_legality_checks", "estimates"):
                    w[k] += int(g[k])
                w["guarded_override"] += int(g["override"])
                if g["override"] == "1":
                    w["strict"] += int(value < floor)
                    w["false628"] += int(int(g["estimate"]) <= 628 < value)
                for mode, r in methods.items():
                    s = totals[(*group, mode)]
                    result = int(r["result"])
                    check(int(r["extra_probes"]) == 22 and best <= result <= floor, "inconsistent regret")
                    s["starts"] += 1
                    s["possible"] += int(best < floor)
                    s["opportunity"] += floor - best
                    s["hits"] += int(result < floor)
                    s["exact"] += int(result == best < floor)
                    s["gain"] += floor - result
                    s["regret"] += result - best
                    s["different"] += int((r["a"], r["b"]) != (direct["a"], direct["b"]))
                    for dst, src in (("prefix_changed", "prefix_key"), ("witness_changed", "witness")):
                        s[dst] += int(r[src] != direct[src])
                    s["win"] += int(result < int(direct["result"]))
                    s["loss"] += int(result > int(direct["result"]))
                    for key in ("probes", "illegal", "joins", "reference"):
                        s[key] += int(charges[name][key]) + int(r["extra_probes" if key == "probes" else key])
        ledger.append([folder, len(states), *(sum(int(r[k]) for r in trials.values())
                                               for k in ("probes", "illegal", "joins", "reference", "verified")),
                       marks["verified"]])
    check(len(details) == len(tabs), "missing slots")
    mechanism(e, out, publish, details)
    table(publish / "t17-founders-cases.tsv", "lineage stratum arm folder start start_score floor best direct_a direct_b "
          "hybrid_a hybrid_b estimate actual override " + " ".join(order), sorted(cases))
    aggregate(publish, "policies", GROUP + "method ", SUMMARY, totals)
    aggregate(publish, "work", GROUP, WORK, work)
    table(publish / "t17-founders-audit.tsv", "folder starts probes illegal joins reference verified audit_verified",
          ledger)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    p.add_argument("--history", action="store_true")
    args = p.parse_args()
    args.publish.mkdir(exist_ok=True, parents=True)
    if args.history:
        attest(args.out)
        histories(Experiment(args.source), args.out, args.publish)
    else:
        main(args.source, args.out, args.publish)
