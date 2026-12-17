"""Generate conditional path packings and repeated monochromaticity inferences."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from reversals_dual_verify import extract
from reversals_growth import observations
from reversals_growth_paths import prepare, probe
from stitches_growth_grade import chunks


def starting(root, input=None):
    raw = observations(root / "branch/issued/source.pb")
    caps = np.array([len(set(row)) - 1 for row in raw], np.int32)
    keys = {(int(s),): int(caps[s]) for s in np.flatnonzero(caps)}
    keys.update(
        {
            s: int(v + caps[list(s)].sum())
            for s, v in extract([root / "branch/issued"]).items()
        }
    )
    M, W = prepare(keys, raw)
    if input is None:
        ids = json.loads((root / "branch/expand.json").read_text())["E4"]
        x = chunks(root / "branch/live")[ids, :667]
    else:
        x = chunks(input)[:, :667]
        ids = list(range(len(x)))
    require((x.sum(axis=1) == 253).all(), "d10 candidate")
    return raw, M, W, ids, x + caps


def profile(root, lib, out, input=None):
    t = monotonic()
    raw, M, W, ids, x = starting(root, input)
    hist = []
    for i, c in zip(ids, x):
        p, _ = probe(lib, M, W, c[None, :], np.array([[0, 1]]), raw, True)
        hist.append(p[0])
        sizes = np.array([len(set(s)) for s in p[0]])
        print(
            i,
            (sizes > c + 1).sum(),
            sizes[[542, 611]],
            c[[542, 611]],
            max(sizes),
            sum(sizes),
            round(monotonic() - t, 1),
            flush=True,
        )
    np.savez(out, p=hist, cost=x, ids=ids, raw=raw)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ["root", "lib", "out"]:
        cli.add_argument(k, type=Path)
    cli.add_argument("--input", type=Path)
    profile(**vars(cli.parse_args()))
