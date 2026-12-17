"""Refit matched candidate sets at contact-only and packed prices."""

import active_parity as ap
import numpy as np
from active_parity_project import incidence
from bundles_connect import metric, start
from bundles_connect_fit import attach, read
from foundry_parity import combine


def controls(a):
    s = start(a)
    edit = read(s, "moves")
    pilot = read(s, "pilot")
    base = len(s.B)
    combine(s, edit)
    second = len(s.B)
    combine(s, pilot)
    after = attach(s)
    keys = [s.keys[i] for i in range(base, after)]
    single = incidence(keys, s.bank.sites) @ s.single
    estimates = metric(s.q / "metric.so", s.raw, keys)
    raw = estimates[:, 0] - 1 + estimates[:, 2] - single
    shells = estimates[:, 0] - 1 + np.maximum(estimates[:, 2], estimates[:, 3]) - single
    initial = s.act[s.y > 1e-9]
    paid = np.where(initial < base, initial, initial - base + after)
    full = s.B[base:after]
    print(
        "layout",
        base,
        second,
        after,
        "contact vs packed",
        np.count_nonzero(full > raw),
        "metric vs packed",
        np.count_nonzero(full > shells),
        "truncated",
        np.count_nonzero(full < shells),
        flush=True,
    )
    for name, value in [
        ("moves", full),
        ("pilot", full),
        ("contact", np.minimum(full, raw)),
        ("shells", np.minimum(full, shells)),
        ("packed", full),
    ]:
        prices = s.B.copy()
        prices[base:after] = value
        if name == "moves":
            prices[second:after] = 0
        if name == "pilot":
            prices[base:second] = 0
        v, _, _, _ = ap.restore(s.bank, s.A, prices, paid)
        print(name, v, sum(s.A @ s.pt < prices), flush=True)


if __name__ == "__main__":
    controls(ap.args(__doc__).parse_args())
