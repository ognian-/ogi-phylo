"""Check the equality difference and the shared bridge in every p4-p11 pivot pair."""
from argparse import ArgumentParser
from pathlib import Path

from a19_chai import SEEDS, check, read, result, table
from a19_chai_audit import projection, tree
from a19_chai_order import shuffled


def analyze(obs, proof, order):
    names, rows, ref = obs[:3]
    n = len(rows)
    full = (1 << len(ref))-1
    core = [int(x["left_hex"], 16) for x in read(proof/"partition-core.tsv")]
    check(len(core) == 2, "expected two partitions")
    blocks = {m: projection(rows, ref, m)[:2] for v in core for m in (v, full ^ v)}
    high = [m for m in blocks if blocks[m][0] == n]
    check(len(high) == 2 and result(proof)["minimum_changes"] == 2*n-3, "missing tight premise")
    a, b = high
    extra = a & b
    check(a | b == full and extra.bit_count() == 1, "wrong overlap")
    site = extra.bit_length()-1
    charge = [blocks[m][0]-blocks[m ^ extra][0] for m in high]
    check(charge == [1, 1] and all(not blocks[m ^ extra][1] for m in high), "wrong marginal")
    x, y = blocks[a][1], blocks[b][1]
    split = sum(1 << i for i, row in enumerate(rows) if row[site] != ref[site])
    check(x & y == {split} and len(x | y) == n-2 and sorted((len(x), len(y))) == [n//2-1, n//2],
          "unexpected full-block bridge structure")
    return order[site]+1, charge[0], split.bit_count(), len(x), len(y), len(x & y), len(x | y)


def run(scope, root):
    results = []
    for p in range(4, 12):
        sample = f"p{p}"
        obs = tree(scope/"chai"/sample/"founder.pb")
        sites = list(range(len(obs[2])))
        for seed in SEEDS:
            label = f"pivot-{seed}"
            results.append((label, sample, *analyze(obs, root/"pivots"/label/sample, sites)))
        for arm, order in [("last", sites[:4]+sites[5:]+[4]), ("random", shuffled(sites, "sites"))]:
            path = root/"orders"/arm/sample
            results.append((arm, sample, *analyze(tree(path/"source.pb"), path/"proof", order)))
    table(root/"chai-identity.tsv", "arm sample site changes tips left_cuts right_cuts shared union", results)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("scope", type=Path)
    cli.add_argument("root", type=Path)
    args = cli.parse_args()
    run(args.scope, args.root)
