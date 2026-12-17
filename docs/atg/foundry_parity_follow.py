"""Price random fragments, shared supports and crossovers after importing native discoveries."""

from time import monotonic

import active_parity as ap
import numpy as np
from foundry_parity import alias, combine, grow, load


def run(a):
    s, d = load(a, "native-probe")
    act, x, y = d["active"], d["x"], d["y"]
    rng = np.random.default_rng(411)
    for k in range(a.rounds):
        t = monotonic()
        paid = [s.keys[i] for i in act[y > 1e-9] if i in s.keys]
        seeds = []
        for row in paid:
            r = set(row)
            others = [j for j in paid if j != row]
            overlap = np.array([len(r.intersection(other)) for other in others])
            # Choose among nearby distinct projections with preference for
            # larger overlap and without requiring that they share a debit.
            j = int(np.argmax(overlap + rng.uniform(0, 5, len(overlap))))
            alt = others[j]
            if k % 3 == 0:
                cut = sorted(r.intersection(alt))
                if not cut:
                    cut = [row[0]]
            elif k % 3 == 1:
                cut = rng.choice(
                    row, max(1, int(len(row) * 0.67)), replace=False
                ).tolist()
            else:
                cut = list(r.intersection(alt))
                choices = sorted(r.symmetric_difference(alt))
                n = min(len(choices) // 2, max(0, 29 - len(cut)))
                cut += rng.choice(choices, n, replace=False).tolist()
            if 0 < len(cut) < 32:
                seeds.append(tuple(sorted(cut)))
        offers = alias(s, x)
        for row, rhs in grow(s, x, seeds, rng, [0.45, 0.65, 0.25][k % 3]).items():
            offers[row] = max(offers.get(row, 0), rhs)
        if not combine(s, offers):
            continue
        v, x, y, act = ap.restore(s.bank, s.A, s.B, act[y > 1e-9])
        s.snapshot("follow", act, x, y)
        print(
            "follow", k, len(seeds), v, len(s.B), round(monotonic() - t, 2), flush=True
        )
        if v > 622.00001:
            s.transfer("follow-" + str(int(v) + 1), act, y)
            break


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("--rounds", type=int, default=9)
    run(cli.parse_args())
