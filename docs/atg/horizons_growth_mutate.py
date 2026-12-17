"""Mutation checks on every supplied d10 class certificate, after full replay."""

import json
from argparse import ArgumentParser
from pathlib import Path

from horizons_growth_verify import columns, data, extract, partitions, replay, require
from stitches_growth_grade import chunks


def check(bundle, reversals):
    proofs = json.loads((bundle / "classes.json").read_bytes())
    raw = columns(*data(bundle / "source.pb"))
    ids = list(map(int, proofs))
    costs = chunks(reversals / "branch/live")[ids, :667].astype(int).tolist()
    trials = 0
    for vector, labels, proof in zip(
        costs, partitions(raw, extract([bundle]), costs), proofs.values(), strict=True
    ):
        replay(raw, vector, labels.copy(), proof)
        for k, step in enumerate(proof):
            broken = proof.copy()
            broken[k] = {**step, "paths": step["paths"][:-1]}
            mutations = [broken]
            if step["links"]:
                link = step["links"][0]
                empty = [*link[:-1], []]
                broken = proof.copy()
                broken[k] = {**step, "links": [empty, *step["links"][1:]]}
                mutations.append(broken)
            for changed in mutations:
                try:
                    replay(raw, vector, labels.copy(), changed)
                except ValueError:
                    trials += 1
                else:
                    raise ValueError("damaged certificate accepted")
    require(len(proofs) == 14 and trials > 100, "mutation coverage")
    print("rejected", trials, "mutations on", len(proofs), "witnesses")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("bundle", type=Path)
    cli.add_argument("reversals", type=Path)
    check(**vars(cli.parse_args()))
