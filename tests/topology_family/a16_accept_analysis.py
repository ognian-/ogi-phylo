"""One-hole acceptance and price loss on the complete panel of 105 starts.

python3 -B tests/topology_family/a16_accept_analysis.py RESULTS_ROOT SECOND_OUTPUT NEW_WORK_DIR
"""

from argparse import ArgumentParser
from pathlib import Path

from a15_founder import Experiment, check, table
from a15_founder_native import digest
from a16_accept_grammar import A15, Grammar, NESTED, decisions
from a16_accept_repeat import differences
from a16_accept_second import overlap


def main(source, panel, out):
    out.mkdir()
    e = Experiment(source)
    heading = ("states rules classes quotient_rules internal_clades compulsory_internal contexts steps "
               "pairs equal inclusion incomparable same_price same_accept_diff_price same_price_diff_accept "
               "false_inclusion rejected omitted_ties cheaper")
    ledger, nested, passes, examples = [], [], [], []
    original = source / A15 / "founder/expanded"

    def analyze(name, g, capture=False):
        file = out / (name + "-quotient.tsv")
        trial = [] if capture else None
        stats, rows = decisions(g, file, trial)
        stats["states"] = len(g.rows)
        stats["rules"] = sum(map(len, g.rules))
        stats["internal_clades"] = len(g.groups) - e.n
        stats["compulsory_internal"] = stats["universal"] - e.n
        check(not stats["cheaper"], "literal swap under 629, investigate")
        if name in ("wave-1", "wave-2", "reprice"):
            check(not stats["omitted_ties"], "incomplete optimal grammar")
        if trial:
            a, b = trial
            for suffix, tree in (("included", a), ("excluded", b)):
                e.export(tree, out / f"{name}-{suffix}.pb")
            examples.append((name, b))
        ledger.append([name, g.total, *(stats[k] for k in heading.split()), g.canonical(), digest(file)])
        table(out / "acceptance.tsv", "case count " + heading + " canonical quotient_sha256", ledger)
        for mask, r in rows:
            if mask in NESTED:
                nested.append([name, mask.bit_count(), r["trees"], r["universal"], r["width"], r["classes"],
                               r["contexts"], r["pairs"], r["equal"], r["inclusion"], r["incomparable"],
                               r["false_inclusion"]])
        print(*ledger[-1][:-2], flush=True)

    for name in ("wave-1", "splice"):
        g = Grammar(e, panel / (name + ".tsv"))
        old = Grammar(e, original / (name + ".tsv"))
        check(g.canonical() == old.canonical(), "native and research grammars differ")
        del old
        analyze(name, g, capture=name == "splice")
        before = g.total
        tried, delta = g.saturate()
        if name == "wave-1":
            check(not any(delta) and g.total == before, "wave-1 closure incomplete")
            continue
        newly_accepted = int(g.contains(examples[0][1]))
        novel = g.materialize(e, out / "saturated.pb", delta)
        passes.append([name, before, tried, sum(map(len, delta)), g.total, novel, newly_accepted])
        analyze("saturated", g, capture=True)
    table(out / "saturation.tsv", "case before tested added count novel accepted_example", passes)

    h = Grammar(e, panel / "reprice.tsv")
    check(overlap(g, h) == g.total and all(h.contains(t) for _, t in examples), "projected losses")
    novel = h.materialize(e, out / "extra.pb", differences(g, h))
    check(novel > 0, "missing repriced witness")
    analyze("reprice", h)
    analyze("wave-2", Grammar(e, panel / "wave-2.tsv"))
    table(out / "nested.tsv", "case tips trees universal states classes contexts pairs equal inclusion "
          "incomparable false_inclusion", nested)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("source", "panel", "out"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.source, args.panel, args.out)
