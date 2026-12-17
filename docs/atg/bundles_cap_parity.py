"""Look for primitive-only rank-one parity cuts on the final d10 bank."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from bundles_cap import add, setup, solve
from bundles_cap_pool import FOUND
from foundry_face import require
from foundry_parity_round import round_pairs
from scipy.sparse import load_npz, vstack


def trial(archive, out, steps, batch, mode):
    f = archive / FOUND / "parity"
    d = np.load(f / "join-round.npz")
    root = out.parent / "integer"
    A = load_npz(root / "A.npz")
    B = d["B"]
    n = len(B)
    norig = n - 250
    p = 114195
    old = p + 3365
    with (
        archive / "atg-active.yHXtlBEJ/parity/retest-follow/step1.bank"
    ).open() as stream:
        require(
            list(map(int, stream.readline().split()[-2:])) == [p, old - p],
            "primitive boundaries",
        )
    t = time.process_time()
    active = np.unique(np.r_[d["active"], np.load(root / "probe.npy")]).astype(int)
    primitive = np.r_[np.arange(p), np.arange(old, norig)]
    allowed = np.zeros(n, bool)
    allowed[primitive] = True
    if mode.startswith("bare"):
        active = active[allowed[active]]
    h = setup((np.arange(A.shape[1]) < 667).astype(float))
    add(h, A[active], B[active])
    rng = np.random.default_rng(42)
    history = []
    seen = set()
    for i in range(steps + 1):
        for j in range(120):
            x, y, _it = solve(h)
            obj = 375 + x[:667].sum()
            slack = A @ x - B
            ids = np.flatnonzero(slack < -1e-6)
            if mode.startswith("bare"):
                ids = ids[(ids >= n) | ((ids < p) | ((ids >= old) & (ids < norig)))]
            if not len(ids):
                break
            ids = ids[np.argsort(slack[ids], kind="stable")[:256]]
            active = np.r_[active, ids]
            add(h, A[ids], B[ids])
        else:
            raise ValueError("unrestored")
        print(
            i,
            round(obj, 9),
            len(active),
            int(sum(y > 1e-9)),
            int(sum(x > 1e-8)),
            round(time.process_time() - t, 3),
            flush=True,
        )
        np.savez(out / (mode + ".npz"), active=active, y=y, x=x)
        if i == steps or obj > 622.000001:
            break
        mass = np.zeros(len(B))
        mass[active] = y
        # Order primitive normals by opportunity on the current solution.
        ids = primitive[slack[primitive] < 0.995]
        order = np.argsort(
            np.maximum(slack[ids], 0) + 1e-8 * (1.0 - mass[ids]), kind="stable"
        )
        ids = ids[order]
        support = np.flatnonzero(x > 1e-8)
        words = A[ids][:, support].astype(np.uint8).toarray()
        keys = np.packbits(
            np.column_stack([B[ids] & 1, words & 1]), axis=1, bitorder="little"
        )
        by_key = {}
        for q, a in zip((int.from_bytes(z, "little") for z in keys), ids, strict=True):
            if q:
                by_key.setdefault(q, int(a))
        keys = list(by_key)
        ids = np.array(list(by_key.values()), int)
        sl = np.maximum(slack[ids], 0)
        print(
            " signatures",
            len(ids),
            "cheap",
            sum(sl < 0.05),
            "min",
            np.min(sl),
            flush=True,
        )
        offers = {}
        for k in range(48):
            if k == 0:
                order = np.arange(len(ids))
            elif k == 1:
                order = np.argsort(sl - mass[ids])
            else:
                order = np.argsort(
                    sl + (0.005 if k % 2 else 0.1) * rng.random(len(ids)) ** 4
                )
            base = {}
            stored = []
            cap = len(offers) + batch // 16
            for index in order:
                key = keys[index]
                code = 0
                while key > 1:
                    b = key.bit_length()
                    if b not in base:
                        base[b] = (key, code | (1 << len(stored)))
                        stored.append(int(ids[index]))
                        break
                    row, c = base[b]
                    key ^= row
                    code ^= c
                if key != 1:
                    continue
                selected = [int(ids[index])]
                loss = sl[index]
                while code and loss < 0.99999:
                    bit = code & -code
                    row = stored[bit.bit_length() - 1]
                    selected.append(row)
                    loss += max(slack[row], 0)
                    code -= bit
                if loss >= 0.99999:
                    continue
                row = tuple(sorted(selected))
                if row not in seen:
                    offers[row] = loss
                if len(offers) >= cap:
                    break
            if len(offers) >= batch:
                break
        if not offers:
            break
        recipes = sorted(offers, key=offers.get)[:batch]
        print(
            " offers",
            len(recipes),
            min(offers.values()),
            max(offers.values()),
            flush=True,
        )
        seen.update(recipes)
        history.extend(recipes)
        mat, rhs = round_pairs(A, B, incidence(recipes, len(B)))
        active = np.r_[active, np.arange(len(B), len(B) + len(rhs))]
        add(h, mat, rhs)
        A = vstack([A, mat], format="csr")
        B = np.r_[B, rhs]
        (out / (mode + ".json")).write_text(json.dumps(history))
    return obj


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("mode")
    cli.add_argument("--archive", type=Path, default=Path("../ogi-phylo-results"))
    cli.add_argument("--steps", type=int, default=16)
    cli.add_argument("--batch", type=int, default=512)
    a = cli.parse_args()
    trial(a.archive, a.out, a.steps, a.batch, a.mode)
