"""Exploratory integer challenges, repeat probes and contact connectivity.

All three tests are advisory. A negative numerical search is not a proof.
The repeated position arm uses a virtual coordinate solely to measure signal.
"""

import ctypes as ct
import warnings
from collections import Counter
from time import monotonic

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence, price, query
from foundry_parity import load
from scipy.optimize import Bounds, LinearConstraint, milp


def probe(s, d, name, goal=621, mode="box", limit=30):
    b = s.bank
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    x = d["x"]
    y = d["y"]
    act = d["active"]
    gap = goal - b.base - x[: b.sites].sum() + 1e-6
    if gap < 0:
        return
    costs = (np.arange(len(x)) < b.sites).astype(float)
    marg = costs - y @ s.A[act]
    ub = np.full(len(x), 1e5)
    ids = np.flatnonzero(marg > 1e-7)
    ub[ids] = np.floor(gap / marg[ids])
    cap = np.full(len(s.B), np.inf)
    ids = np.flatnonzero(y > 1e-7)
    cap[act[ids]] = s.B[act[ids]] + np.floor(gap / y[ids])
    lo = np.zeros(len(x))
    if mode in ("box", "wide"):
        delta = 1 if mode == "wide" else 0
        lo = np.maximum(lo, np.floor(x + 1e-6) - delta)
        ub = np.minimum(ub, np.ceil(x - 1e-6) + delta)
    if mode in ("wide", "priced"):
        ub[s.bank.sites :] = np.minimum(ub[s.bank.sites :], 1)
    if mode == "wide":
        ub[x < 1e-7] = 0
    if mode == "priced":
        t = s.A.tocsc()
        for i in range(len(x)):
            if np.max(t.data[t.indptr[i] : t.indptr[i + 1]], initial=0) <= 0:
                ub[i] = 0
    active = act
    t = monotonic()
    print(name, len(active), sum(ub > lo), round(gap, 7), sum(cap == s.B), flush=True)
    for step in range(50):
        if monotonic() - t > limit:
            break
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            z = milp(
                np.zeros(len(x)),
                integrality=1,
                bounds=Bounds(lo, ub),
                constraints=[
                    LinearConstraint(s.A[active], s.B[active], cap[active]),
                    LinearConstraint(costs, goal - b.base, goal - b.base),
                ],
                options={"threads": 1, "time_limit": max(0.1, limit + t - monotonic())},
            )
        if z.x is None:
            print(
                "none",
                step,
                len(active),
                z.status,
                round(monotonic() - t, 2),
                flush=True,
            )
            break
        p = np.rint(z.x).astype(np.int64)
        slack = full.evaluate(p[None, :])[:, 0]
        ids = np.flatnonzero(slack < 0)
        print(
            "step",
            step,
            len(active),
            z.status,
            len(ids),
            slack.min(),
            round(monotonic() - t, 2),
            flush=True,
        )
        if not len(ids):
            wire.require(full.verify(p[None, :])[0] == goal, "invalid candidate")
            (s.q / (name + ".point")).write_bytes(banks.wire(p[None, :]))
            return p
        add = ids[np.argsort(slack[ids], kind="stable")[:512]]
        active = np.r_[active, add]


def screen(library, rows, raw):
    fn = ct.CDLL(str(library.resolve())).projected_networks
    fn.argtypes = [ct.c_int, ct.c_int, ct.c_void_p, ct.c_int, ct.c_void_p, ct.c_void_p]
    fn.restype = ct.c_int
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    arr = np.zeros((len(rows), 33), dtype=np.int32)
    for i, row in enumerate(rows):
        arr[i, : len(row) + 1] = len(row), *row
    terms = np.zeros((len(rows), 4), dtype=np.int32)
    wire.require(
        fn(
            raw.shape[1],
            raw.shape[0],
            raw.ctypes.data,
            len(arr),
            arr.ctypes.data,
            terms.ctypes.data,
        ),
        "bad network proposal",
    )
    return terms


def network(a):
    q = a.work
    s, d = load(a, a.label)
    dest = "net" if a.label == "rescue-0" else "net-" + a.label
    x = d["x"]
    y = d["y"]
    act = d["active"]
    b = s.bank
    slack = s.A @ x - s.B
    ids = np.array(
        sorted([i for i in s.keys if slack[i] < 1.1], key=lambda i: slack[i])
    )
    rows = [s.keys[i] for i in ids]
    t = monotonic()
    est = screen(q / "net.so", rows, s.raw)
    calc = est[:, 0] - 1 + est[:, 2] - incidence(rows, b.sites) @ s.single
    n = np.flatnonzero((calc >= s.B[ids]) & (est[:, 3] > 0))
    print(
        "loaded",
        len(rows),
        len(n),
        Counter(est[n, 1]),
        Counter(est[n, 2]),
        round(monotonic() - t, 2),
        flush=True,
    )
    if not len(n):
        return
    np.save(q / (dest + "-keep.npy"), ids[n])
    for k in range(0, min(1600, len(n)), 100):
        use = ids[n[k : k + 100]]
        rr = [s.keys[i] for i in use]
        out = query(s.original / "network", s.raw, rr, work=10_000_000)
        delta = np.maximum(0, out[:, 2] - incidence(rr, b.sites) @ s.single - s.B[use])
        print(
            "probe",
            k,
            Counter(delta),
            Counter(out[:, 4]),
            Counter(map(tuple, np.column_stack([delta, out[:, 4]]).tolist())),
            round(monotonic() - t, 1),
            flush=True,
        )
        if not np.max(delta):
            continue
        s.B[use] += delta
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("iter", k, v, len(s.B), round(monotonic() - t, 2), flush=True)
        s.snapshot(dest, act, x, y)
        if v > 622.00001:
            s.transfer("net-" + str(int(v) + 1), act, y)
            break


def repeated(a):
    s, d = load(a, "rescue-0")
    x = d["x"]
    b = s.bank
    slack = s.A @ x - s.B
    ids = sorted(
        [i for i in s.keys if slack[i] < 1 and len(s.keys[i]) < 32],
        key=lambda i: slack[i],
    )
    t = monotonic()
    raw = np.concatenate([s.raw, s.raw])
    offers = []
    for k in range(0, len(ids), 1600):
        use = ids[k : k + 1600]
        pairs = [(i, j) for i in use for j in s.keys[i]]
        rows = [(*s.keys[i], j + b.sites) for i, j in pairs]
        est = price(s.original / "contacts.so", raw, rows)
        rhs = (
            est[:, 0]
            - 1
            + est[:, 2]
            - incidence(rows, b.sites * 2) @ np.tile(s.single, 2)
        )
        diff = rhs - incidence(rows, b.sites * 2) @ np.tile(x[: b.sites], 2)
        ix = np.flatnonzero(diff > 1e-6)
        print(
            "rep",
            k,
            len(rows),
            len(ix),
            diff.max(),
            round(monotonic() - t, 1),
            flush=True,
        )
        offers.extend([(pairs[i], float(diff[i]), int(rhs[i])) for i in ix])
        if len(offers) > 2000:
            break
    print("top", sorted(offers, key=lambda item: -item[1])[:10], flush=True)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["probe", "network", "repeated"])
    cli.add_argument(
        "--label", default="rescue-0", help="snapshot to screen for network exclusions"
    )
    a = cli.parse_args()
    if a.stage == "probe":
        s, d = load(a)
        for mode in ["box", "wide", "priced"]:
            if probe(s, d, "allfull-" + mode, 621, mode, limit=25) is not None:
                break
    elif a.stage == "network":
        network(a)
    else:
        repeated(a)
