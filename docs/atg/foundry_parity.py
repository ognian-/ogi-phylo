"""Reproduce the two offline d10 searches with ordinary native verification.

Use the end of the earlier independent exchange sweep as a fixed numerical
start. All coordinates retain the 667-site, 774-occurrence bank ordering.
"""

import itertools
import json
import random
from collections import Counter
from time import monotonic
from types import SimpleNamespace

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import Study, incidence, price, query, trials
from active_parity_survivor import nearby

ARCHIVE = "atg-active.yHXtlBEJ"


def load(a, label=None):
    """Reuse the old projection layout without writing to that archive."""
    src = a.results / ARCHIVE / "parity/retest-follow"
    args = SimpleNamespace(work=src, results=a.results, binary=a.binary)
    s = Study(args)
    s.original = src
    s.a = a
    a.work.mkdir(parents=True, exist_ok=True)
    if label is not None:
        s.q = a.work
        origin = src / "step1.npy"
        target = s.q / "step1.npy"
        if not target.exists():
            target.write_bytes(origin.read_bytes())
        wire.require(target.read_bytes() == origin.read_bytes(), "wrong baseline")
    d = s.resume(label or "allfull")
    s.q = a.work
    wire.require(
        s.A.shape == (len(s.B), 1441) and s.bank.base == 375 and s.bank.sites == 667,
        "d10 bank shape",
    )
    if not label:
        wire.require(len(s.B) == 155308, "unexpected previous exchange endpoint")
    wire.require((s.A @ d["x"] - s.B).min() > -1e-6, "invalid saved LP state")
    return s, d


def alias(s, x):
    """One distinct cheapest name per canonical character. Keep the same debit."""
    code = {}
    for j, k in enumerate(s.codes):
        code.setdefault(k, []).append(j)
    rows = {}
    best = {j: min(code[k], key=lambda t: (x[t], t)) for j, k in enumerate(s.codes)}
    print(
        "unequal",
        [
            (k[0], round(min(x[k]), 4), round(max(x[k]), 4))
            for k in code.values()
            if max(x[k]) - min(x[k]) >= 1e-6
        ],
        flush=True,
    )
    for i, row in s.keys.items():
        lower = tuple(sorted(best[j] for j in row))
        if lower == row or len(set(lower)) != len(lower):
            continue
        if s.B[i] > sum(x[j] for j in lower) + 1.0e-6:
            rows[lower] = max(rows.get(lower, 0), int(s.B[i]))
    return rows


def grow(s, x, cores, rng, jitter):
    """Score all extensions before advancing each seed's perturbed winner."""
    choices = {}
    for i, c in enumerate(s.codes):
        if len(c) - max(Counter(c).values()) > max(c) and (
            c not in choices or x[i] < x[choices[c]]
        ):
            choices[c] = i
    choices = sorted(choices.values())
    t = monotonic()
    out = {}
    for k in range(31):
        candidates = []
        starts = [0]
        for c in cores:
            if len(c) < 32:
                candidates.extend(tuple(sorted((*c, j))) for j in choices if j not in c)
            starts.append(len(candidates))
        if not candidates:
            break
        result = price(s.original / "contacts.so", s.raw, candidates)
        mat = incidence(candidates, s.bank.columns)
        rhs = result[:, 0] - 1 + result[:, 2] - mat[:, : s.bank.sites] @ s.single
        gap = rhs - mat @ x
        for i in np.flatnonzero(gap > 1e-6):
            out[candidates[i]] = int(rhs[i])
        if k % 4 == 0:
            print(
                "grow",
                k,
                len(candidates),
                len(out),
                round(max(gap), 4),
                round(monotonic() - t, 3),
                flush=True,
            )
        major = gap + rng.random(len(candidates)) * jitter
        cores = [
            candidates[i + int(np.argmax(major[i:j]))]
            for i, j in itertools.pairwise(starts)
            if i < j
        ]
    return out


def regrow(a):
    s, d = load(a)
    b = s.bank
    x = d["x"]
    y = d["y"]
    act = d["active"]
    rng = np.random.default_rng(42)
    known = set(s.keys.values())
    best = 621
    for step in range(a.rounds):
        t = monotonic()
        mass = np.zeros(len(s.B))
        mass[act] = y
        choose = [
            (i,)
            for i, c in enumerate(s.codes)
            if len(c) - max(Counter(c).values()) > max(c)
        ]
        if step % 4:
            choose = [s.keys[i] for i in act if mass[i] > 1.0e-9 and i in s.keys]
            size = [0, 0.5, 0.75, 0.9][step % 4]
            choose = [
                tuple(
                    sorted(
                        rng.choice(
                            c, max(1, int(len(c) * size)), replace=False
                        ).tolist()
                    )
                )
                for c in choose
            ]
        additions = alias(s, x)
        print("alias", len(additions), flush=True)
        for row, rhs in grow(
            s, x, choose, rng, [0.3, 0.25, 0.5, 1.05][step % 4]
        ).items():
            additions[row] = max(additions.get(row, 0), rhs)
        rows = [r for r in additions if r not in known]
        if not rows:
            continue
        known.update(rows)
        s.append(rows, np.array([additions[r] for r in rows]))
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("iter", step, v, len(s.B), round(monotonic() - t, 2), flush=True)
        s.snapshot("grow", act, x, y)
        if step in (3, 11):
            (s.q / ("frozen.json" if step == 3 else "frozen2.json")).write_text(
                json.dumps(s.extras)
            )
        if v > best + 0.00001:
            best = int(v) + 1
            s.transfer("grow-" + str(best), act, y)


def seeds(s, x, mass, rng, limit=850):
    gap = s.A @ x - s.B
    ids = [i for i in s.keys if gap[i] < 0.06]
    rng.shuffle(ids)
    ids.sort(key=lambda i: (round(gap[i], 4), -mass[i]))
    order = []
    shapes = Counter()
    for i in ids:
        key = tuple(sorted(s.codes[j] for j in s.keys[i]))
        if not shapes[key]:
            order.append(i)
        shapes[key] += 1
    print("seed", len(ids), len(order), flush=True)
    return [s.keys[i] for i in order[:limit]]


def dormant(a):
    s, d = load(a)
    b = s.bank
    x = d["x"]
    y = d["y"]
    act = d["active"]
    rng = random.Random(3107)
    known = set(s.keys.values())
    best = 621
    done = set()
    for step in range(16):
        t = monotonic()
        mass = np.zeros(len(s.B))
        mass[act] = y
        choose = seeds(s, x, mass, rng, 1100)
        keys = [
            row
            for row in dict.fromkeys(trials(s.codes, choose, x, False))
            if row not in known
        ]
        if not len(keys):
            break
        est = price(s.original / "contacts.so", s.raw, keys)
        mat = incidence(keys, b.columns)
        rhs = est[:, 0] - 1 + est[:, 2] - mat[:, : b.sites] @ s.single
        gap = rhs - mat @ x
        print(
            "count",
            step,
            len(keys),
            sum(gap > 1e-6),
            round(gap.max(), 5),
            round(monotonic() - t, 2),
            flush=True,
        )
        cands = [
            i
            for i in np.flatnonzero((gap > -0.83) & (est[:, 1] >= 4) & (est[:, 2] <= 8))
            if keys[i] not in done
        ]
        rng.shuffle(cands)
        cands = sorted(cands, key=lambda i: -gap[i])[:400]
        if cands:
            r = query(
                s.original / "network", s.raw, [keys[i] for i in cands], work=2_000_000
            )
            done.update(keys[i] for i in cands)
            bonus = np.maximum(0, r[:, 2] - est[cands, 0] + 1 - est[cands, 2])
            rhs[cands] += bonus
            gap[cands] += bonus
            print(
                "net",
                len(cands),
                Counter(bonus),
                Counter(r[:, 4]),
                round(monotonic() - t, 2),
                flush=True,
            )
        keep = np.flatnonzero(gap > 1.0e-6)
        if not len(keep):
            continue
        rows = [keys[i] for i in keep]
        known.update(rows)
        s.append(rows, rhs[keep])
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("iter", step, v, len(s.B), round(monotonic() - t, 2), flush=True)
        s.snapshot("lazy", act, x, y)
        if v > best + 0.00001:
            best = int(v) + 1
            s.transfer("lazy-" + str(best), act, y)


def native(s):
    known = set(s.keys.values())
    rows = {}
    for path in [
        "bench/1024",
        "bench/full",
        "connect/finish",
        "connect/direct",
        "connect/sampled",
        "connect/first",
    ]:
        _, pr, _rest = wire.parse(s.original.parents[1] / path / "bank.txt")
        count = 0
        for r, recipe in pr:
            if not recipe.startswith((b"P 5 ", b"P 6 ")):
                continue
            key = tuple(map(int, r.split()[4::2]))
            if key not in known:
                count += 1
                rows[key] = max(int(r.split()[1]), rows.get(key, 0))
        print("dormant", path, count, len(rows), flush=True)
    if rows:
        keys = list(rows)
        est = price(s.original / "contacts.so", s.raw, keys)
        rhs = est[:, 0] - 1 + est[:, 2] - incidence(keys, s.bank.sites) @ s.single
        for i, key in enumerate(keys):
            rows[key] = max(int(rhs[i]), rows[key])
    return rows


def combine(s, rows):
    idx = {r: i for i, r in s.keys.items()}
    updates = []
    add = {}
    for r, v in rows.items():
        if r not in idx:
            add[r] = v
        elif s.B[idx[r]] < v:
            s.B[idx[r]] = v
            updates.append(r)
    if add:
        s.append(list(add), np.array(list(add.values())))
    print("add", len(add), "lift", len(updates), flush=True)
    return len(add) + len(updates)


def merge(a):
    q = a.work
    s, d = load(a)
    b = s.bank
    x = d["x"]
    y = d["y"]
    act = d["active"]
    best = 621
    for tag in ["native", "lazy", "frozen", "alias"]:
        if tag == "native":
            rows = native(s)
        elif tag == "alias":
            rows = alias(s, x)
        else:
            rows = {
                tuple(k): int(v)
                for k, v in json.loads((q / (tag + ".json")).read_text())
            }
        if not combine(s, rows):
            continue
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("iter", tag, v, len(s.B), flush=True)
        s.snapshot("merge", act, x, y)
        if v > best + 0.00001:
            best = int(v) + 1
            s.transfer("merge-" + str(best), act, y)
    p = nearby(s, x, act)
    if p is not None:
        f = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
        goal = f.verify(p[None, :])[0]
        (q / f"merge-{goal}.point").write_bytes(banks.wire(p[None, :]))


def challenge(a):
    q = a.work
    s, d = load(a, "merge")
    b = s.bank
    p = banks.decode((q / "merge-622.point").read_bytes(), b"POINTS2")[0]
    x = d["x"]
    y = d["y"]
    act = d["active"]
    rng = np.random.default_rng(998)
    best = 622
    for step in range(12):
        t = monotonic()
        costs = p if p is not None else x
        if step == 0:
            additions = {
                tuple(k): int(v)
                for k, v in json.loads((q / "frozen2.json").read_text())
            }
        else:
            weights = costs.copy().astype(float)
            if p is not None and step % 3:
                alpha = 0.25 if step % 3 == 1 else 0.6
                weights = (1 - alpha) * x + alpha * p
            if step % 2 == 0:
                weights = np.maximum(0, weights + rng.normal(0, 0.1, len(x)))
            pool = [s.keys[i] for i in act[y > 1e-9] if i in s.keys]
            if step % 4 == 0:
                slack = s.A @ costs - s.B
                eligible = [i for i in s.keys if slack[i] <= 0.1]
                pool.extend(s.keys[i] for i in rng.choice(eligible, 60, replace=False))
            size = 0.6 + 0.3 * rng.random()
            seeds = [
                tuple(
                    sorted(
                        rng.choice(
                            c, max(1, int(len(c) * size)), replace=False
                        ).tolist()
                    )
                )
                for c in pool
            ]
            new = grow(s, weights, seeds, rng, 0.65 * rng.random())
            additions = alias(s, costs)
            for r, rhs in new.items():
                jj = list(r)
                if rhs > sum(x[jj]) + 1e-6 or (p is not None and rhs > sum(p[jj])):
                    additions[r] = max(additions.get(r, 0), rhs)
        if not combine(s, additions):
            continue
        if p is not None:
            slack = s.A @ p - s.B
            print("challenged", sum(slack < 0), slack.min(), flush=True)
            if np.min(slack) < 0:
                p = None
        v, x, y, act = ap.restore(b, s.A, s.B, act[y > 1e-9])
        print("iter", step, v, len(s.B), round(monotonic() - t, 2), flush=True)
        s.snapshot("rescue", act, x, y)
        if v > best + 0.00001:
            best = int(v) + 1
            s.transfer("rescue-" + str(best), act, y)
        if p is None and (step == 0 or step % 3 == 2):
            p = nearby(s, x, act)
            if p is not None:
                f = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
                goal = f.verify(p[None, :])[0]
                print("survives", goal, flush=True)
                s.snapshot("rescue-" + str(step), act, x, y)
                (q / f"rescue-{step}-{goal}.point").write_bytes(banks.wire(p[None, :]))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["regrow", "dormant", "merge", "challenge"])
    cli.add_argument("--rounds", type=int, default=14)
    a = cli.parse_args()
    {"regrow": regrow, "dormant": dormant, "merge": merge, "challenge": challenge}[
        a.stage
    ](a)
