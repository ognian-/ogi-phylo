"""Price reversed order with no memory and with correctly or randomly linked memory."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from bundles_integer import terms
from preserve_dual import ROOT, get_bank
from preserve_dual_shared import reprice, write


def run(root, folder):
    folder.mkdir(parents=True, exist_ok=True)
    t = time.process_time()
    b = get_bank(root, "u6")
    base = json.loads((root / ROOT / "branch/u6.json").read_text())
    ids = np.array(sorted(terms(base)))
    out = {"setup": time.process_time() - t}
    for kind in ["share", "reverse"]:
        for rate, seed in [
            (1, None),
            (8, None),
            (64, None),
            (512, None),
            (64, 74),
            (64, 75),
        ]:
            p = (
                np.random.default_rng(seed).permutation(len(ids))
                if seed is not None
                else None
            )
            name = f"{kind}-{rate}-{seed}"
            obj, meta = reprice(b, base, 624, ids, kind, rate, p)
            print(name, meta, flush=True)
            out[name] = meta
            write(folder, name, obj)
            write(folder, "stats", out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.out)
