"""Exploratory one-column continuation from native A19 discovery offers."""
from argparse import ArgumentParser
from pathlib import Path

from a19_chai import METRICS, SEEDS, check, digest, execute, read, result, table
from a19_chai_audit import audit, tree


def run(tool, scope, out, pivots, verify=False):
    if not verify:
        pivots.mkdir(exist_ok=False)
    panel, metrics, verified = [], [], []
    for p in range(2, 12):
        sample = f"p{p}"
        source = scope/"chai"/sample/"founder.pb"
        obs = tree(source)
        for seed in SEEDS:
            label = f"pivot-{seed}"
            prior = out/f"search-{seed}"/sample
            folder = pivots/label/sample
            short = pivots/"core"/label/sample
            if not verify:
                for directory, args in [(folder, ["--pivot-partitions", "--seed", str(seed)]),
                                        (short, ["--partitions", folder/"partition-core.tsv"])]:
                    directory.parent.mkdir(parents=True, exist_ok=True)
                    for t in (execute(tool, source, directory, ["--equal-partitions", *args]) +
                              execute(tool, directory/"sample.pb", directory/"count", counts=True)):
                        metrics.append((("core-" if directory == short else "") + label, sample, *t))
            v = result(folder)
            offers = [int(x["left_hex"], 16) for x in read(folder/"partitions.tsv")]
            chosen = [int(x["left_hex"], 16) for x in read(folder/"partition-core.tsv")]
            check(v["seed"] == seed and not v["supplied"] and v["source_sha256"] == digest(source) and
                  result(short)["partitions_sha256"] == digest(folder/"partition-core.tsv"), "changed pivot input")
            check(v["pivot_proposals"] == result(prior)["partitions"], "different ascent history")
            original = [int(r["left_hex"], 16) for r in read(prior/"partitions.tsv")]
            extra = {row["index"]: row for row in v["pivots"]}
            full = (1 << v["sites"]) - 1
            cursor = 0
            for j, mask in enumerate(offers):
                if j in extra:
                    a, b = extra[j]["anchor"], extra[j]["column"]
                    check(a < j and 1 <= b <= v["sites"], "noncausal offer")
                    m = offers[a] ^ (1 << (b-1))
                    check(min(m, m ^ full) == mask, "wrong pivot")
                else:
                    while cursor < len(original) and original[cursor] in offers[:j]:
                        cursor += 1
                    check(cursor < len(original) and original[cursor] == mask, "missing base offer")
                    cursor += 1
            if verify:
                prices, winners = audit(obs, folder)
                check((prices, winners) == audit(obs, short, chosen), "reduced pivot domain")
                check(len(winners) == 1 and tree(prior/"sample.pb")[-1] in winners, "different rooted topology")
                verified.append((label, sample, len(winners), digest(folder/"sample.pb")))
            distance = min((chosen[0] ^ chosen[1]).bit_count(), (chosen[0] ^ chosen[1] ^ full).bit_count()) if len(chosen) == 2 else "-"
            panel.append((label, sample, v["pivot_proposals"], v["pivot_anchors"], v["pivot_flips"],
                          len(v["pivots"]), len(offers), v["bridge_clades"], int(v["pivot_stop"]),
                          len(chosen), distance, v["minimum_changes"], v["represented_trees"],
                          ",".join(map(hex, chosen))))
            print(*panel[-1], flush=True)
            if not verify:
                table(pivots/"chai-pivot-metrics.tsv", METRICS, metrics)
                table(pivots/"chai-pivots.tsv", "arm sample proposals anchors flips new kept bridges early "
                      "core distance minimum count left_masks", panel)
    if verify:
        check([list(map(str, row)) for row in panel] == [list(row.values()) for row in read(pivots/"chai-pivots.tsv")],
              "mismatched pivot summary")
        table(pivots/"chai-pivot-witnesses.tsv", "arm sample winners sample_sha256", verified)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("scope", type=Path)
    cli.add_argument("baseline", type=Path)
    cli.add_argument("pivots", type=Path)
    cli.add_argument("--audit", action="store_true")
    args = cli.parse_args()
    run(args.tool, args.scope, args.baseline, args.pivots, args.audit)
