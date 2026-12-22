"""Freeze topology-only rankings, later-event and named bundle forecasts."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, parse, table
from a15_founder_native import digest, read
from t17_founder_starts import assignments, motif
from t17_founder_transfer import actions
from t18_founder_acquire import PIN
from t18_founder_addresses import Shape, decode, encode

PROTOCOL = "2c02dc83ccb596d15116bbaa1b0231d59c0524598fe7969ee86ac8fdab66cff5"
FIT = ("44177bc4431209bca3a1526d2d43eb1c9bd7d0e45905ee3de8ed1823e07f55cf",
       "59abf2ae669355fe119e4ef31e2f3ae68dd36ad5e109ace47336f1bbecadd6f5")
MODES = ("history", "conditional", "nearby", "context", "early", "ridge", "shuffle", "rewire")
FILES = ("seeds.txt", "protocol.txt", "prior.tsv", "training.tsv", "direct.tsv", "dictionary.tsv",
         "forecasts.tsv", "reservations.tsv", "ranking.tsv", "predict-work.tsv")


def kernels(training, query):
    """Spectral filter K/(K+32I) over shared direct clades.

    K=CC^T for the donor-by-clade incidence matrix C. A query uses
    k_i=<C_query,C_i>. Solve the 36-dimensional system by elimination.
    """
    rows = [[float(len(a & b) + 32 * (i == j)) for j, b in enumerate(training)] +
            [float(len(a & query))] for i, a in enumerate(training)]
    n = len(rows)
    for i, row in enumerate(rows):
        pivot = row[i]
        check(pivot > 0, "nonpositive pivot")
        for j in range(i, n + 1):
            row[j] /= pivot
        for k, other in enumerate(rows):
            if k != i:
                factor = other[i]
                for j in range(i, n + 1):
                    other[j] -= row[j] * factor
    return [r[-1] for r in rows]


class Bank:
    def __init__(self, root, e):
        self.events = defaultdict(list)
        for r in read(root / "training.tsv"):
            check(r["m"], "unrecovered prior move")
            context = tuple(int(r[k], 16) for k in ("sister", "split", "target"))
            self.events[decode(r)].append((r["lineage"], int(r["step"]), int(r["gain"]), context))
        self.known = sorted(self.events)
        self.x, self.y = actions(e)
        self.abc = motif(e)[0]
        self.xy, = [a for a in self.known if a[:2] == self.y and a[2]]
        self.h, = [a for a in self.known if a[0].bit_count() == 68 and a[1] and a[2]]
        self.training = {r["lineage"]: Shape(e, parse(r["clades"])) for r in read(root / "prior.tsv")}
        self.support = {a: {n for n, t in self.training.items() if t.legal(a)} for a in self.known}
        self.work = Counter()

    def priorities(self, t, key):
        """Topology-only ranking. No tree pricing is performed."""
        overlap = {n: len(u.clades & t.clades) for n, u in self.training.items()}
        weights = dict(zip(overlap, kernels([u.clades for u in self.training.values()], t.clades), strict=True))
        near = set(sorted(overlap, key=lambda n: (-overlap[n], n))[:6])
        priors = {}
        self.work["legality"] += len(self.known)
        self.work["clade_intersections"] += len(overlap) ** 2 + 2 * len(overlap)
        for act in self.known:
            if not t.legal(act):
                continue
            m, d, x = act
            local = t.sister[m], t.inside(m), t.inside(d)
            gains, count = 0, 0
            active = self.support[act]
            conditional, nearby, context, early, ridge = 0, 0, 0, 0, 0
            for n, i, gain, old in self.events[act]:
                self.work["examples"] += 1
                gains += gain
                count += 1
                conditional += gain * (n in active)
                nearby += gain * (n in near)
                # Change in receiving sister matters even on a tip.
                exact = int(old == local)
                match = int(old[0] == local[0]) + sum(a == b != 0 for a, b in zip(old[1:], local[1:]))
                context += gain * (1 + match + 4 * exact)
                early += gain * (i < 5)
                ridge += gain * weights[n]
            priors[act] = (gains, round(conditional / (1 + len(active)), 10), nearby, context, early,
                           round(ridge, 10))
        order = {mode: sorted(priors, key=lambda a: (-priors[a][i], -priors[a][0], a))
                 for i, mode in enumerate(MODES[:6])}
        rng = Random(int(key[:16], 16) + 18212)
        order["shuffle"] = order["history"].copy()
        rng.shuffle(order["shuffle"])
        # Match the empirical ranking, retaining the moving component
        # and root edge while changing only the destination if possible.
        order["rewire"] = []
        for act in order["history"]:
            m, d, x = act
            if d:
                options = ((m, b, x) for b in sorted(t.all) if not b & m)
            else:
                options = ((m, 0, min(b, b ^ m)) for b in sorted(t.all) if b != m and b & m == b)
            available = []
            for alt in options:
                self.work["control_tests"] += 1
                if alt not in self.events and alt not in order["rewire"] and t.legal(alt):
                    difference = abs((d or x).bit_count() - (alt[1] or alt[2]).bit_count())
                    available.append((difference, rng.getrandbits(64), alt))
            if available:
                order["rewire"].append(min(available)[2])
            else:
                self.work["control_missing"] += 1
        return priors, order


def check_pins(out):
    check(tuple(digest(out / k) for k in FILES[:4]) == (PIN, PROTOCOL, *FIT), "training or protocol mismatch")


def attest(out):
    check_pins(out)
    check((out / "sealed.sha256").read_text() == assignments(out, FILES), "forecast mismatch")


def freeze(source, out):
    check(not (out / "sealed.sha256").exists(), "use a fresh directory")
    protocol = out / "protocol.txt"
    if not protocol.exists():
        protocol.write_bytes(Path(__file__).with_name("t18_founder_protocol.txt").read_bytes())
    check_pins(out)
    e = Experiment(source)
    bank = Bank(out, e)
    table(out / "dictionary.tsv", "id m d x moved destination edge events support gain active",
          [[i, *encode(a), *(b.bit_count() for b in a), len(bank.events[a]),
            len({r[0] for r in bank.events[a]}), sum(r[2] for r in bank.events[a]), len(bank.support[a])]
           for i, a in enumerate(bank.known)])
    decisions, reservations, ranking = [], [], []
    direct = read(out / "direct.tsv")
    check([int(r["lineage"][:5]) for r in direct] == list(range(34101, 34143)), "held cohort")
    observed = {t.clades for t in bank.training.values()}
    for r in direct:
        check(set(r) == {"lineage", "key", "clades"}, "exposed outcomes")
        t = Shape(e, parse(r["clades"]))
        check(t.clades not in observed, "repeated donor topology")
        observed.add(t.clades)
        n = r["lineage"]
        priors, schedules = bank.priorities(t, r["key"])
        for a, vals in priors.items():
            decisions.append([n, bank.known.index(a), *vals])
        for mode, panel in schedules.items():
            for i, a in enumerate(panel):
                ranking.append([n, mode, i + 1, *encode(a)])
        xy = all(t.legal((*a, 0)) for a in (bank.x, bank.y))
        check(xy == t.legal(bank.xy), "XY trigger disagreement")
        abc = [int(t.legal((*a, 0))) for a in bank.abc]
        reservations.append([n, len(priors), len(schedules["rewire"]), int(xy), int(t.legal(bank.h)), *abc])
    table(out / "forecasts.tsv", "lineage id " + " ".join(MODES[:6]), decisions)
    table(out / "reservations.tsv", "lineage active control XY H68 A B C", reservations)
    table(out / "ranking.tsv", "lineage method rank m d x", ranking)
    table(out / "predict-work.tsv", "metric count", sorted(bank.work.items()))
    (out / "sealed.sha256").write_text(assignments(out, FILES))
    attest(out)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    if a.check:
        attest(a.out)
    else:
        freeze(a.source, a.out)
