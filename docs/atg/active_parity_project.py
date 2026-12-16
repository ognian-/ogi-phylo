"""Price d10 projection contacts, exchange coordinates and probe networks.

The bundled helpers are advisory only. Every publication is independently
checked by the ordinary native verifier using the complete source.
"""

import ctypes as ct
import json
import subprocess
from collections import Counter

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
import reach_records as rr
from scipy.sparse import csr_matrix, vstack


def price(library, raw, keys):
    """Count distinct vertices, unit components and the connector debit."""
    fn = ct.CDLL(str(library.resolve())).projected_contacts
    fn.argtypes = [ct.c_int, ct.c_int, ct.c_void_p, ct.c_int, ct.c_void_p, ct.c_void_p]
    fn.restype = ct.c_int
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.zeros((len(keys), 33), dtype=np.int32)
    for i, row in enumerate(keys):
        rows[i, : len(row) + 1] = len(row), *row
    terms = np.zeros((len(rows), 3), dtype=np.int32)
    wire.require(
        fn(
            raw.shape[1],
            raw.shape[0],
            raw.ctypes.data,
            len(rows),
            rows.ctypes.data,
            terms.ctypes.data,
        ),
        "bad projected block",
    )
    return terms


def query(helper, raw, keys, work, metric_only=False):
    """Ask the current packed solver for completed additional floors."""
    data = []
    for row in keys:
        words = np.unique(
            (
                raw[list(row)].astype(np.uint64)
                << (np.arange(len(row), dtype=np.uint64)[:, None] * 2)
            ).sum(axis=0)
        )
        data.append(" ".join(map(str, (len(row), len(words), work, *words))))
    z = subprocess.run(
        [helper.resolve()] + (["--metric"] if metric_only else []),
        input="\n".join(data) + "\n",
        text=True,
        capture_output=True,
        timeout=240,
        check=True,
    )
    return np.fromstring(z.stdout, sep=" ", dtype=np.int64).reshape((len(keys), 5))


def trials(codes, paid, x, swap):
    choices = {}
    for i, c in enumerate(codes):
        if max(c) and (c not in choices or x[i] < x[choices[c]]):
            choices[c] = i
    choices = sorted(choices.values())
    for seed in paid:
        for i in range(-1, len(seed)):
            core = seed if i < 0 else seed[:i] + seed[i + 1 :]
            if len(core) > 1:
                yield core
            if len(core) == 32 or (not swap and i >= 0):
                continue
            for j in choices:
                if j not in core:
                    yield tuple(sorted((*core, j)))


def incidence(rows, cols):
    ind = np.cumsum([0] + [len(r) for r in rows])
    return csr_matrix(
        (np.ones(ind[-1], dtype=np.int64), np.array([j for r in rows for j in r]), ind),
        shape=(len(rows), cols),
    )


class Study:
    def __init__(self, a):
        self.a = a
        self.q = a.work
        self.codes = rr.columns(*rr.data(ap.inputs(a.results) / "source.pb"))
        self.raw = np.array(self.codes, dtype=np.uint8)
        self.single = self.raw.max(axis=1).astype(int)
        self.path = self.q / "step1.bank"
        self.bank = banks.load(self.path)
        self.A = self.bank.rows
        self.B = self.bank.rhs.copy()
        _, primitives, _ = wire.parse(self.path)
        self.keys = {
            i: tuple(map(int, r.split()[4::2]))
            for i, (r, t) in enumerate(primitives)
            if t.startswith(b"P 5 ")
        }
        self.extras = []

    def price(self, rows):
        return price(self.q / "contacts.so", self.raw, rows)

    def transfer(self, name, active, y):
        ap.publish(
            self.a, name, self.path, self.B.copy(), active, y, extras=self.extras
        )

    def lift(self):
        chosen = np.array(list(self.keys))
        rows = list(self.keys.values())
        result = self.price(rows)
        old = self.B[chosen]
        fresh = result[:, 0] - 1 - incidence(rows, self.bank.sites) @ self.single
        wire.require((fresh >= old).all(), "underpriced diversity")
        print("restored", sum(fresh > old), "components", Counter(result[:, 1]))
        self.B[chosen] = fresh + result[:, 2]
        np.save(self.q / "step1.npy", self.B - self.bank.rhs)
        one = np.load(self.q / "step1.npz")
        active = one["active"][one["y"] > 1.0e-9]
        _, x, y, active = ap.restore(self.bank, self.A, self.B, active, trace=True)
        np.savez(self.q / "step1-lift.npz", x=x, y=y, active=active)
        self.transfer("contact", active, y)

    def append(self, rows, rhs):
        for row, v in zip(rows, rhs, strict=True):
            self.keys[len(self.bank.rhs) + len(self.extras)] = row
            self.extras.append((row, int(v)))
        self.A = vstack([self.A, incidence(rows, self.bank.columns)], format="csr")
        self.B = np.r_[self.B, rhs]

    def snapshot(self, label, active, x, y):
        np.savez(self.q / (label + ".npz"), x=x, y=y, active=active, B=self.B)
        (self.q / (label + ".json")).write_text(json.dumps(self.extras))

    def resume(self, label):
        one = np.load(self.q / (label + ".npz"))
        extra = json.loads((self.q / (label + ".json")).read_text())
        self.B += np.load(self.q / "step1.npy")
        if extra:
            self.append([tuple(k) for k, v in extra], np.array([v for k, v in extra]))
        if "B" in one:
            self.B = one["B"].copy()
        return one

    def network(self, second):
        label = "network2" if second else "network"
        one = self.resume("enrich-merge" if second else "enrich-fixed")
        active = one["active"][one["y"] > 1.0e-9]
        x = one["x"]
        y = one["y"][one["y"] > 1.0e-9]
        known = set()
        if second:
            old = np.load(self.q / "network-fit.npz")["B"]
            known = set(np.flatnonzero(self.B[: len(old)] < old))
            self.B[: len(old)] = old
        best = 619
        for step in range(80 if second else 30):
            seeds = [i for i in active[y > 1e-9] if i in self.keys and i not in known]
            if not seeds:
                slacks = self.A @ x - self.B
                seeds = [i for i in self.keys if i not in known and slacks[i] < 0.9]
                seeds = sorted(seeds, key=lambda i: slacks[i])[:700]
            if not seeds:
                break
            known.update(seeds)
            rows = [self.keys[i] for i in seeds]
            res = self.price(rows)
            subset = np.flatnonzero((res[:, 1] >= 3) & (res[:, 2] <= 10))
            if not len(subset):
                continue
            r = query(
                self.q / "network",
                self.raw,
                [rows[i] for i in subset],
                work=6_000_000 if second else 2_000_000,
            )
            delta = r[:, 2] - (res[subset, 0] + res[subset, 2] - 1)
            print(
                "network",
                step,
                len(known),
                len(seeds),
                len(subset),
                Counter(delta),
                Counter(r[:, 4]),
                flush=True,
            )
            for ii in np.flatnonzero(delta > 0):
                j = seeds[subset[ii]]
                self.B[j] += delta[ii]
            if max(delta) <= 0:
                continue
            v, x, y, active = ap.restore(self.bank, self.A, self.B, active[y > 1e-9])
            self.snapshot(label + "-fit", active, x, y)
            if v > best + 0.00001:
                best = int(v) + 1
                self.transfer(label + "-" + str(best), active, y)

    def challenge(self):
        """Check candidate integer costs on the loaded rows, then on the archive."""
        state = self.resume("network2-fit")
        active = state["active"]
        b = self.bank
        full = banks.Bank(b.sites, b.base, self.A, self.B, b.labels)
        for goal in [620, 621, 624, 629]:
            subset = banks.Bank(
                b.sites, b.base, self.A[active], self.B[active], b.labels
            )
            x, st = banks.feasibility(subset, banks.groups(subset), goal, seconds=8)
            print(
                "attempt", goal, len(active), st, "survival", x is not None, flush=True
            )
            if x is None:
                continue
            wire.require(subset.verify(x[None, :])[0] == goal, "objective")
            (self.q / f"challenge-{goal}.point").write_bytes(banks.wire(x[None, :]))
            slack = full.evaluate(x[None, :])[:, 0]
            print(
                "missed", int((slack < 0).sum()), "worst", int(slack.min()), flush=True
            )
            if (slack >= 0).all():
                break

    def expand(self, joint):
        if joint:
            label = "joint"
            one = self.resume("network2-fit")
        else:
            label = "enrich"
            one = np.load(self.q / "step1-lift.npz")
            self.B += np.load(self.q / "step1.npy")
        active = one["active"][one["y"] > 1.0e-9]
        x = one["x"]
        y = one["y"][one["y"] > 1.0e-9]
        known = set(self.keys.values())
        tried = set()
        h = ap.model(self.bank)
        ap.add(h, self.A[active], self.B[active])
        best = 620 if joint else 614
        for step in range(22 if joint else self.a.rounds):
            seeds = [self.keys[i] for i in active[y > 1e-9] if i in self.keys]
            subset = []
            for full in [False] if joint else [False, True]:
                proposals = [
                    r
                    for r in dict.fromkeys(trials(self.codes, seeds, x, full))
                    if r not in known
                ]
                if not proposals:
                    continue
                result = self.price(proposals)
                mat = incidence(proposals, self.bank.columns)
                rhs = (
                    result[:, 0]
                    - 1
                    + result[:, 2]
                    - mat[:, : self.bank.sites] @ self.single
                )
                violations = rhs - mat @ x
                if joint:
                    subset = [
                        i
                        for i in np.flatnonzero(
                            (violations > -0.91)
                            & (result[:, 1] >= 3)
                            & (result[:, 2] <= 10)
                        )
                        if proposals[i] not in tried
                    ]
                    if subset:
                        subset = sorted(subset, key=lambda i: -violations[i])[:800]
                        tried.update(proposals[i] for i in subset)
                        r = query(
                            self.q / "network",
                            self.raw,
                            [proposals[i] for i in subset],
                            work=2_000_000,
                        )
                        delta = np.maximum(
                            0, r[:, 2] - (result[subset, 0] + result[subset, 2] - 1)
                        )
                        print("probes", len(subset), Counter(delta), flush=True)
                        violations[subset] += delta
                        rhs[subset] += delta
                keep = np.flatnonzero(violations > 1.0e-6)
                print(
                    "price",
                    len(seeds),
                    full,
                    len(proposals),
                    len(keep),
                    np.max(violations),
                    flush=True,
                )
                if len(keep):
                    rows = [proposals[i] for i in keep]
                    known.update(rows)
                    self.append(rows, rhs[keep])
                del proposals, result, mat
                if len(keep) >= 20:
                    break
            residual = self.B - self.A @ x
            ids = np.flatnonzero(residual > 1e-6)
            if not len(ids):
                if subset:
                    continue
                break
            sample = ids[np.argsort(-residual[ids], kind="stable")[:256]]
            ap.add(h, self.A[sample], self.B[sample])
            active = np.r_[active, sample]
            v, x, y, active = ap.restore(self.bank, self.A, self.B, active, h)
            print("iteration", step, "extra", len(self.extras), flush=True)
            self.snapshot(label + "-fit", active, x, y)
            if not joint and step in (12, 14):
                self.snapshot(
                    "enrich-fixed" if step == 12 else "enrich-merge", active, x, y
                )
            if v > best + 0.00001:
                best = int(v) + 1
                self.transfer(label + "-" + str(best), active, y)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument(
        "stage", choices=["lift", "expand", "network", "network2", "joint", "challenge"]
    )
    cli.add_argument("--rounds", type=int, default=15)
    a = cli.parse_args()
    study = Study(a)
    if a.stage == "lift":
        study.lift()
    elif a.stage == "challenge":
        study.challenge()
    elif a.stage.startswith("network"):
        study.network(a.stage == "network2")
    else:
        study.expand(a.stage == "joint")
