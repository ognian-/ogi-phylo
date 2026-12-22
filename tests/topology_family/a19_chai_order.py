"""A19.1 exploratory order controls after the pivot series."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path

from a19_chai import METRICS, check, execute, read, result, table
from a19_chai_audit import audit, replay, tree


def shuffled(values, label):
    return sorted(values, key=lambda x: sha256(f"Chai-A19-{label}-{x}".encode()).digest())


def permute(original, sites, path):
    names, rows, ref = tree(original)[:3]
    ua = "".join(ref[i] for i in sites)
    states = {name: ["ACGT".index(row[i]) for i in sites] for name, row in zip(names, rows, strict=True)}
    level = shuffled(names, "tips")
    while len(level) > 1:
        level = list(zip(level[::2], level[1::2], strict=True))
        for pair in level:
            states[pair] = ["ACGT".index(q) for q in ua]
    replay.bound["encode_source"](path, ua.encode(), [(level[0], states)])
    obs = tree(path)
    check(obs[:3] == (names, tuple("".join(row[i] for i in sites) for row in rows), ua), "permutation failed")
    return obs


def run(tool, scope, panel, out):
    out.mkdir(exist_ok=False)
    results, metrics = [], []
    for p in range(4, 12):
        sample = f"p{p}"
        original = scope/"chai"/sample/"founder.pb"
        width = len(tree(original)[2])
        for arm, sites in [("last", [i for i in range(width) if i != 4] + [4]),
                           ("random", shuffled(range(width), "sites"))]:
            path = out/arm/sample
            path.mkdir(parents=True)
            source, proof = path/"source.pb", path/"proof"
            obs = permute(original, sites, source)
            args = ["--equal-partitions", "--pivot-partitions", "--seed", "3771"]
            for row in (execute(tool, source, proof, args) +
                        execute(tool, proof/"sample.pb", proof/"count", counts=True)):
                metrics.append((arm, sample, *row))
            prices, winners = audit(obs, proof)
            check(tree(panel/"search-3771"/sample/"sample.pb")[-1] in winners and
                  len(winners) == 1, "permutation changed optimum")
            v = result(proof)
            core = [int(x["left_hex"], 16) for x in read(proof/"partition-core.tsv")]
            delta = "-"
            if len(core) == 2:
                diff = core[0] ^ core[1]
                if 2*diff.bit_count() > width:
                    diff ^= (1 << width)-1
                delta = ",".join(str(i) for i in sorted(sites[j]+1 for j in range(width) if diff >> j & 1))
            results.append((arm, sample, sites.index(4)+1, v["pivot_flips"], v["partitions"],
                            v["bridge_clades"], len(core), delta, min(prices), len(winners)))
            table(out/"chai-orders.tsv", "arm sample site5 flips offers bridges core original_delta minimum count", results)
            table(out/"chai-order-metrics.tsv", METRICS, metrics)
            print(*results[-1], flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("scope", type=Path)
    cli.add_argument("baseline", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.tool, args.scope, args.baseline, args.out)
