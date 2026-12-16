"""Measure donor information under the frozen finite prior without outcomes."""

import argparse
import csv
from collections import Counter, defaultdict
from math import log2
from pathlib import Path
from statistics import mean

from frontier_actions import digest, read, require
from frontier_trials import data
from next_fresh import SEED
from next_slots import slot_signal


def info(q):
    p = q / "policy/prefix.json"
    frozen = read(q / "policy/freeze.json")
    seed = SEED
    if "next_confirm_fresh" in frozen["source"]:
        from next_confirm_fresh import SEED as confirm_seed

        seed = confirm_seed
    require(digest(p) == frozen["inputs"][str(p)], "changed prefix")
    with (q / "slots/native.tsv").open() as f:
        actual = {
            (r["case"], r["candidate_id"]): int(r["slot_signal"])
            for r in csv.DictReader(f, delimiter="\t")
        }
    channels = defaultdict(list)
    variation = Counter()
    retained = []
    differences = []
    for case in read(p)["rows"]:
        rows = case["rows"]
        name = case["case"]
        x = data(f"literal-{seed}/{name}")
        code = {
            (r, mask): slot_signal(x, r, [i for i in range(8) if mask & (1 << i)])
            for r in range(2)
            for mask in range(256)
        }
        require(len(set(code.values())) == 512 and min(code.values()), "collision")
        variation[len({actual[name, a] for a in frozen["actions"]})] += 1
        entropies = []
        for j, action in enumerate(frozen["actions"]):
            laws = defaultdict(Counter)
            for row in rows:
                r, mask = row["part"], row["slots"][j]
                for label, key in [
                    ("partition", r),
                    ("count", (r, mask.bit_count())),
                    ("slots", code[r, mask]),
                    ("literal", row["key"]),
                ]:
                    laws[label][key] += row["mass"]
            for label, law in laws.items():
                probs = [x / 120 for x in law.values()]
                value = -sum(x * log2(x) for x in probs)
                channels[label].append(value)
                if label == "slots":
                    entropies.append(value)
                    retained.append(law[actual[name, action]] / 120)
            require(retained[-1] > 0, "observed unseen slot signal")
        differences.append(max(entropies) - min(entropies))
    print("founders by observed distinct codes across the menu", dict(variation))
    for label, vals in channels.items():
        print(label, "prior mean bits", round(mean(vals), 5))
    print("mean within-founder slot information range", round(mean(differences), 5))
    print("mean prior mass matching observed code", round(mean(retained), 5))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    opt = cli.parse_args()
    info(opt.archive.resolve())
