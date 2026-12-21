"""Hold out each numbered d10 lineage when choosing a third-edit scan.

python3 -B tests/topology_family/a15_temporal_actions.py FOUNDER_DIR OUT
"""
import argparse
from collections import defaultdict, Counter
from pathlib import Path
from statistics import fmean

from a15_temporal import MODES, fit, rows, spectral
from campaign import table
from optimal import check


def features(start, actions, orders, task):
    # This function gets only legal, named two-step edits and fields known
    # before the third edit. There are also 18 legal one-step alternatives.
    before = int(start["score"])
    first = {i: int(r["value"]) for i, r in enumerate(actions) if r["value"]}
    floor = min(before, *first.values(), *(int(r["after_ab"]) for r in orders))
    paths = []
    by_action = defaultdict(list)
    for r in orders:
        a, b = int(r["a"]), int(r["b"])
        price = int(r["after_ab"])
        u, v = int(r["cut_b"], 16), int(r["graft_b"], 16)
        p = a if task == "first" else (a, b)
        paths.append((p, u, v, before - first[a], first[a] - price))
        joint = price - first[a] - first[b] + before if b in first else 0
        by_action[p].append([price, int(b not in first), int(r["disjoint"]), joint, u.bit_count(),
                             v.bit_count(), len(r["profiles"].split(",")), len(r["splits"].split(",")),
                             int(price < first[a]), int(price == first[a])])
    info = spectral(paths, sorted(by_action), 1644 + int(start["key"][:8], 16))
    for p, measurements in by_action.items():
        a = p if task == "first" else p[0]
        q = min(t[0] for t in measurements)
        row = info[p]
        row["quote"] = min(first[a], q) if task == "first" else q
        row["direct"] = [before - first[a], before - q, len(measurements),
                         sum(t[0] == q for t in measurements),
                         *(fmean(col) for col in zip(*measurements, strict=True))]
    return info, floor


def dataset(folder, task):
    starts = {s["start"]: s for s in rows(folder / "starts.tsv")}
    check(len(starts) == len({s["key"] for s in starts.values()}) == 105, "duplicate start")
    paid = {s["start"]: s for s in rows(folder / "search.tsv")}
    actions = defaultdict(list)
    paths = defaultdict(list)
    values = defaultdict(dict)
    for r in rows(folder / "actions.tsv"):
        actions[r["start"]].append(r)
    tested = Counter()
    for r in rows(folder / "orders.tsv"):
        case = r["start"]
        a, b = int(r["a"]), int(r["b"])
        p = a if task == "first" else (a, b)
        tested[case] += 1
        check((r["after_a"], r["after_b"]) == (actions[case][a]["value"], actions[case][b]["value"])
              and (r["cut_b"], r["graft_b"]) == (actions[case][b]["cut"], actions[case][b]["graft"]),
              "foreign order")
        if not r["after_ab"]:
            check(not r["best_ab"], "illegal path given credit")
            continue
        prices = {i: int(x) for i, x in enumerate(r["prices"].split(",")) if x.isdigit()}
        prices[-1] = int(r["after_ab"])
        check(int(r["best_ab"]) == min(prices.values()) and
              set(map(int, r["ties"].split(","))) == {k for k, v in prices.items() if v == min(prices.values())},
              "wrong tie set")
        values[case].setdefault(p, []).append(min(prices.values()))
        paths[case].append({k: r[k] for k in ("a", "b", "cut_b", "graft_b", "after_ab",
                                                "disjoint", "profiles", "splits")})
    data = {}
    for case, start in starts.items():
        check(tested[case] == 414 and [int(r["id"]) for r in actions[case]] == list(range(24)),
              "wrong candidate menu")
        features_by_key, floor = features(start, actions[case], paths[case], task)
        labels = {p: min(floor, *ys) for p, ys in values[case].items()}
        probes = {p: 22 * len(ys) for p, ys in values[case].items()}
        check(features_by_key.keys() == labels.keys() and (task == "pair" or len(labels) == 18),
              "missing candidates")
        check(int(paid[case]["best"]) == min(labels.values()) and
              sum(probes.values()) + tested[case] + 590 + 6 == int(paid[case]["probes"]),
              "wrong scan budget or optimum")
        data[case] = (start["lineage"].split("-")[0], start["radius"], features_by_key, labels, floor, probes)
    return data


def decisions(data, task):
    # Each numeric prefix owns every menu/forced history and every perturbation.
    for held in sorted({t[0] for t in data.values()}):
        train, outcomes, groups = [], [], []
        for c, (group, _, features_by_key, labels, baseline, _) in data.items():
            if group != held:
                for p, r in features_by_key.items():
                    train.append(r)
                    outcomes.append(baseline - labels[p])
                    groups.append(c)
        predict = fit(train, outcomes, groups)
        for c, (group, radius, menu, labels, baseline, probes) in data.items():
            if group != held:
                continue
            estimates = {p: {**predict(r), "price": -r["quote"]} for p, r in menu.items()}
            for mode in ["price", "direct", *MODES]:
                ordered = sorted(menu, key=lambda p: (-round(estimates[p][mode], 8), menu[p]["quote"], p))
                choice = ordered[0]
                truth = [labels[p] for p in menu]
                actual = labels[choice]
                # Binary access to a strict improvement, with ties split halfway.
                winners = [p for p in menu if labels[p] < baseline]
                others = [p for p in menu if labels[p] == baseline]
                rank = "-"
                if winners and others:
                    wins = [round(estimates[p][mode], 8) for p in winners]
                    losses = [round(estimates[p][mode], 8) for p in others]
                    rank = round(fmean((u > v) + 0.5 * (u == v) for u in wins for v in losses), 6)
                yield [task, c, held, radius, mode, str(choice).replace(" ", ""), len(menu), len(winners),
                       baseline, actual, min(truth), baseline - actual, actual - min(truth), probes[choice], rank,
                       next((i for i, p in enumerate(ordered, 1) if labels[p] < baseline), 0)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("founders", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    stats = defaultdict(list)
    all_rows = []
    for task in ("first", "pair"):
        for r in decisions(dataset(args.founders, task), task):
            stats[task, r[4]].append(r)
            all_rows.append(r)
    result = []
    for (task, policy), records in stats.items():
        ranks = [r[14] for r in records if r[14] != "-"]
        result.append([task, policy, len(records), sum(r[8] > r[10] for r in records),
                       sum(r[9] < r[8] for r in records), sum(r[11] for r in records),
                       sum(r[12] for r in records), sum(r[13] for r in records),
                       len(ranks), round(fmean(ranks), 6) if ranks else "-",
                       *(sum(0 < r[15] <= k for r in records) for k in (2, 4, 8, 16)),
                       sum(r[15] for r in records)])
    table(args.out / "temporal-d10-choices.tsv",
          "task start held radius method choice candidates productive paid_floor result best gain regret probes auc first_hit",
          all_rows)
    table(args.out / "temporal-d10.tsv",
          "task method starts possible hits gain regret probes informative mean_auc hit2 hit4 hit8 hit16 total_hit_ranks", result)


if __name__ == "__main__":
    main()
