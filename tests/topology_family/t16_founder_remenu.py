"""Reopen the frozen menu policies on the ten exploratory bridge interventions.

Retain the original random seed per case. The proposed edits can still
change with the topology. Nominated prefixes receive full
third scans before a separate exhaustive replay. These cases are exploratory.
"""

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table
from a15_founder_native import read
from t16_founder_fit import TRAIN
from t16_founder_paid import ACTIONS, ORDERS, prefix
from t16_founder_predict import check_lock, score_case


def decode(header, rows):
    return [dict(zip(header.split(), (str(v) if v is not None else "" for v in row), strict=True))
            for row in rows]


def main(source, out, publish):
    check_lock(out)
    e = Experiment(source)
    controls = {r["start"]: r for r in read(out / "starts.tsv")}
    names = [r for r in read(source / TRAIN / "actions.tsv")
             if r["start"] == "34-menu-distant-0-22-6"]
    motif = [(names[k]["cut"], names[k]["graft"]) for k in (4, 10, 3)]
    weights = json.loads((out / "weights.json").read_bytes())
    folder = out / "bridge-replay"
    (folder / "menus").mkdir(exist_ok=True, parents=True)
    frozen = []
    details = []
    states = []
    totals = Counter()
    for change in read(out / "bridge-changes.tsv"):
        n = change["start"]
        t = e.read(parse(change["clades"]))
        s = dict(controls[n], clades=change["clades"], key=t.key.hex())
        check(e.score(t) == int(s["score"]), "context changed price")
        states.append([n, s["lineage"], s["group"], s["radius"], s["rep"], change["displaced"],
                       s["score"], s["key"], s["clades"]])
        totals.update(e.work)
        acts, pairs, _ = prefix(e, s, folder)
        totals.update(e.work)
        e.work.clear()
        acts = decode(ACTIONS, acts)
        pairs = {(int(r["a"]), int(r["b"])): r for r in decode(ORDERS, pairs) if r["after_ab"]}
        ids = {(r["cut"], r["graft"]): int(r["id"]) for r in acts}
        nominations = [ids.get(k, -1) for k in motif]
        choices, _, _, _, _, _ = score_case((n, s, acts, pairs, {}), weights)
        details.extend(choices)
        frozen.append((n, t, acts, choices, nominations))
    table(folder / "starts.tsv", "start lineage group radius rep distance score key clades", states)
    table(folder / "decisions.tsv", "start lineage radius floor policy a b quote key", details)
    records, verify = [], defaultdict(set)
    for n, t, acts, choices, nominated in frozen:
        labels, scores = {}, {}

        def edit(tree, i):
            return e.move(tree, (int(acts[i]["cut"], 16), int(acts[i]["graft"], 16)))

        floor = choices[0][3]
        for _, _, _, _, mode, a, b, _, key in choices:
            if (a, b) not in labels:
                two = edit(edit(t, a), b)
                check(two.key.hex() == key, "wrong bridge prefix")
                best = (e.score(two), two)
                for c in range(len(acts)):
                    if c != a and c != b:
                        trial = edit(two, c)
                        if trial:
                            value = e.score(trial)
                            if value < best[0]:
                                best = (value, trial)
                verify[best[0]].add(proper(best[1]))
                labels[a, b] = min(floor, best[0])
            scores[mode] = labels[a, b]
        records.append([n, floor, *nominated, len(labels), *scores.values()])
    e.verify(verify)
    totals.update(e.work)
    table(folder / "cost.tsv", "metric count", sorted(totals.items()))
    table(publish / "t16-founders-bridge-replay.tsv", "start floor A B C distinct_prefixes " +
          " ".join(scores), records)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    main(args.source, args.out, args.publish)
