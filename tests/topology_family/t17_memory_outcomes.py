"""Independent evaluation of fixed archive choices at t+12."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from statistics import fmean

import t17_memory
import t17_retention as model
from a15_founder import Experiment, check, table
from a15_founder_grammar import chart
from a15_temporal import rows
from t17_outcomes import restricted_count


def evaluate(e, rights):
    pool = model.solve(e, rights)
    rules = defaultdict(set)
    for m, ab in rights:
        rules[m].add(ab)
    price, count, tree, _, joins, _ = chart(e, rules, limit=5000000)
    check((price, count, joins) == (pool.price, pool.count, pool.joins)
          and e.score(e.read(tree)) == price, "incorrect memory chart")
    return pool


def grade(e, root):
    files = [Path(t17_memory.__file__), root/"lock.tsv", root/"archives.tsv"]
    check([(f.name, model.digest(f)) for f in files] ==
          [(r["file"], r["sha256"]) for r in rows(root/"archive-lock.tsv")], "modified archives")
    records = rows(root/"archives.tsv")
    choices = {(int(r["group"]), int(r["step"]), r["selection"], r["arm"]): r for r in records}
    check(len(records) == len(choices) == 300, "wrong panel")
    measured, outcomes = [], defaultdict(list)
    for g, group in enumerate(model.panels(root/"parent-history.tsv", 33201, 3)):
        for t in model.TIMES:
            target = min(t+12, max(map(len, group))-1)
            future, _ = model.frame(e, group, target)
            current, _ = model.frame(e, group, t)
            old = model.union(current, range(6))
            whole = model.union(future, range(6))
            population = evaluate(e, whole)
            for policy in t17_memory.ACTIONS:
                active = model.members(int(choices[g, t, policy, "none"]["keep"]))
                advancing = model.union(future, active)
                baseline = None
                for arm in t17_memory.MEMORY:
                    r = choices[g, t, policy, arm]
                    memory = t17_memory.decode(r["rights"])
                    check(model.members(int(r["keep"])) == active and memory <= old and
                          len(memory) == int(r["size"]), "unavailable right")
                    proposal = advancing | memory
                    pool = evaluate(e, proposal)
                    if arm == "none":
                        baseline = pool
                    check(pool.price <= baseline.price and
                          (pool.price != baseline.price or pool.count >= baseline.count), "lost a feasible tree")
                    overlap = 0
                    if pool.price == population.price:
                        overlap = restricted_count(pool, whole)
                        check(overlap == restricted_count(population, proposal), "asymmetric language")
                    delta = baseline.price-pool.price
                    reach = int(pool.price <= population.price)
                    same = pool.price == baseline.price
                    record = [g, t, target, policy, arm, r["keep"], r["size"], len(memory-advancing),
                              pool.joins, baseline.joins, population.joins, baseline.price, population.price,
                              pool.price, baseline.count, population.count, pool.count, overlap, pool.count-overlap]
                    measured.append(record)
                    for key in ("all", g):
                        outcomes[key, policy, arm].append([
                            int(delta > 0), delta, reach, int(pool.price < population.price),
                            int(same and pool.count > baseline.count), int(same), overlap/population.count,
                            int(pool.count > overlap), len(memory), len(memory-advancing), pool.joins,
                            pool.joins-baseline.joins])
            print(g, t, "checked", len(measured), flush=True)
    table(root/"graded.tsv", "group step target selection arm keep stored added joins direct_joins full_joins "
          "direct_price population_price score direct_count full_count count retained exclusive", measured)
    fields = ("improved saved reached beat expanded tied fraction outside stored added joins extra_joins")
    totals = []
    for key, records in outcomes.items():
        vals = [sum(col) for col in zip(*records, strict=True)]
        vals[6] /= len(records)
        totals.append([*key, len(records), *vals])
    table(root/"memory.tsv", "group selection arm cases " + fields, totals)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("work", type=Path)
    args = cli.parse_args()
    grade(Experiment(args.source), args.work)
