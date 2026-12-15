"""Prefix-only fingerprints for the three paid decision snapshots.

Current packages are replayed hypothetically at earlier stages. Presence
and measured prices come from that stage. Root A and B have separate axes.
"""

import math

import frontier_trials as ft
import geo_hull as hull
import numpy as np
from geo_hull import ALL, BITS, IDS, require

SITE = (
    "saved_sites",
    "lost_sites",
    "saving",
    "loss",
    "norm",
    "paired_signal",
    "single_angle",
    "same_sign",
    "opposite_sign",
    "support_retained",
    "past_nonzero",
    "lag_angle",
)
GRAMMAR = (
    "debit",
    "losing",
    "x",
    "y",
    "x_installed",
    "y_installed",
    "gx",
    "gy",
    "gain",
    "joint",
    "mixed",
    "strict",
    "hidden",
    "breadth",
    "agreement",
    "thirds",
    "signed_angle",
    "pair_signal",
    "retained",
    "prior_breadth",
    "eligibility",
    "joint_price_margin",
    "matched",
    "lag_signal",
    "lag_angle",
)
PHYSICAL = (
    "debit",
    "gain",
    "after_debit",
    "key_matches",
    "new_keys",
    "joint_key",
    "volume_change",
    "added_words",
    "added_retained",
    "prior_added",
    "direction_gain",
    "direction_hits",
    "direction_loss",
    "direction_kept",
    "prior_hits",
    "route_covered",
    "direction_count",
    "prior_winning_keys",
    "winning_keys",
    "keys_kept",
)


def names(fields):
    return tuple(f"{r}_{field}" for r in ft.ROOTS for field in fields)


NAMES = {
    "site": names(SITE),
    "grammar": names(GRAMMAR)
    + (
        "has_partner",
        "global_gain",
        "global_joint",
        "breadth_roots",
        "losing_roots",
        "gaussian_joint",
    ),
    "physical": names(PHYSICAL)
    + ("total_gain", "winner_switch", "exterior_gain", "exterior_hit"),
}


def angle(a, b):
    """Angle in radians when both vectors carry a signal, else zero."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    norm = float(a @ a) * float(b @ b)
    if not norm:
        return 0.0
    return math.acos(max(-1.0, min(1.0, float(a @ b) / math.sqrt(norm))))


def maximum(a, b):
    """Mean of the maximum of N(a,1) and N(b,1), independently perturbed."""
    d = abs(a - b)
    return (
        max(a, b) + math.exp(-d * d / 4) / math.sqrt(math.pi) - d * math.erfc(d / 2) / 2
    )


class Folded:
    def __init__(self, stage, price):
        self.base = price["B"]
        self.root = price["root"]
        self.debit = self.base - stage["B"]
        labels = stage["contacts"]
        self.gain = {
            s: self.base - v
            for s, v in zip(labels, price["single"], strict=True)
            if v is not None
        }
        self.pair = {}
        for i, j, c in price["pairs"]:
            a, b = labels[i], labels[j]
            self.pair[a, b] = self.pair[b, a] = self.base - c

    def summary(self, x, y, installed, prior, previous):
        first, second = x in self.gain, y in self.gain
        a, b = self.gain.get(x, 0), self.gain.get(y, 0)
        pair = first and second
        gain = self.pair[x, y] if pair else max(a, b)
        joint = gain - max(a, b)
        partners = sorted(self.gain.keys() - {x, y})

        def profile(s):
            if s not in self.gain:
                return set(), np.zeros(len(partners))
            strict = {
                u for u in partners if self.pair[s, u] > max(self.gain[s], self.gain[u])
            }
            signed = np.array(
                [self.pair[s, u] - self.gain[s] - self.gain[u] for u in partners]
            )
            return strict, signed

        sx, vx = profile(x)
        sy, vy = profile(y)
        shared = sx & sy
        active = sx | sy
        # A partner active under a different endpoint is a different
        # comparison. Never assign a zero to an unmeasured coordinate.
        signed = {
            (s, u): v
            for s, vs in ((x, vx), (y, vy))
            if s in self.gain
            for u, v in zip(partners, vs, strict=True)
        }
        common = sorted(previous.keys() & signed.keys())
        old = [previous[k] for k in common]
        now = [signed[k] for k in common]
        summary = (
            self.debit,
            self.debit > 0,
            first,
            second,
            x in installed and x.startswith(self.root + "/"),
            y in installed and y.startswith(self.root + "/"),
            a,
            b,
            gain,
            joint,
            gain - a - b,
            joint > 0,
            joint > 0 and self.debit > 0,
            len(active),
            len(shared),
            len(shared) if joint > 0 else 0,
            angle(vx, vy),
            np.any(vx) and np.any(vy),
            len(prior & active),
            len(prior),
            len(partners),
            gain - self.debit,
            len(common),
            any(now) and any(old),
            angle(old, now),
        )
        return summary, active, signed, (a, b, gain)


def grammar_summary(folds, action, assigned, memory):
    x, y = action["anchor"], action["partner"]
    values = []
    prices = []
    for r, f in enumerate(folds):
        vals, support, signed, quote = f.summary(
            x, y, assigned, memory.get(("g", r), set()), memory.get(("p", r), {})
        )
        memory["g", r] = support
        memory["p", r] = signed
        prices.append((quote[0] - f.debit, quote[1] - f.debit, quote[2] - f.debit))
        values.extend(vals)
    a, b, p = zip(*prices, strict=True)
    rivals = [max(u, v) for u, v in zip(a, b, strict=True)]
    votes = [u > v for u, v in zip(p, rivals, strict=True)]
    uplift = maximum(*p) - maximum(*rivals)
    values.extend(
        [
            y is not None,
            max(p),
            max(p) - max(rivals),
            sum(votes),
            sum(v and f.debit > 0 for v, f in zip(votes, folds, strict=True)),
            max(0.0, uplift),
        ]
    )
    return values


def site_prices(bank):
    """One Sankoff price per original column for each complete joint word."""
    body = sum(block[BITS[:, i]] for i, block in enumerate(bank.msg))
    return (body[None] + bank.outside[:, None]).min(axis=-1)


def changes(bank, root, groups, topology):
    """Folded optional singleton at this root, preferring baseline on ties."""

    def best(lo, hi):
        ids = hull.indices(lo, hi)
        return int(ids[bank.cost[root, ids].argmin()])

    lo, hi = topology
    baseline = best(lo, hi)
    output = {}
    for s, (r, i, v) in groups.items():
        if r == root:
            other = best(lo & ~((1 - v) << i), hi | (v << i))
            if bank.cost[root, other] < bank.cost[root, baseline]:
                output[s] = (baseline, other)
    return output


def site_summary(site, root, before, after, actions, single, prior):
    old = before.best[root]
    new = after.best[root] if after.costs[root] < before.costs[root] else old
    delta = site[old] - site[new]

    def endpoint(s):
        if s not in single:
            return np.zeros_like(delta)
        i, j = single[s]
        return site[i] - site[j]

    a, b = map(endpoint, actions)
    signs = a * b
    stats = (
        (delta > 0).sum(),
        (delta < 0).sum(),
        delta.clip(min=0).sum(),
        (-delta).clip(min=0).sum(),
        np.linalg.norm(delta),
        np.any(a) and np.any(b),
        angle(a, b),
        (signs > 0).sum(),
        (signs < 0).sum(),
        np.count_nonzero((delta != 0) & (prior != 0)),
        np.any(prior),
        angle(prior, delta),
    )
    return stats, delta


def probes(bank, old, menu):
    words = {bank.reference.tobytes(): bank.reference}
    for t in old:
        word = BITS[np.frombuffer(t.genome, np.uint8), :4].argmax(axis=1)
        for z in (word, bank.states[t.r, t.bits]):
            words[z.tobytes()] = z
    for r in range(2):
        ids = hull.indices(*menu.outer[r][0])
        for bits in (menu.best[r], ids[bank.cost[r, ids].argmin()]):
            z = bank.states[r, bits]
            words[z.tobytes()] = z
    slot, ext = bank.probes(list(words.values()))
    return list(words), slot, ext


def physical(bank, before, after, donors, targets, queries, prior_cost, memory):
    words, slot, ext = queries
    prices = after.root_prices(slot, ext)
    folded = after.root_prices(slot, ext, folded=True)
    directions = prior_cost - prices
    output = []
    for r in range(2):
        was, now = before.by[r], after.by[r]
        given = {t.genome for t in donors if t.r == r}
        prior = memory.get(("k", r), set())
        hit = memory.get(("w", r), set())
        # Preserve physical label identity even when two labels supply the same tuple.
        fresh = {
            (g, int(b))
            for g, mask in now.items()
            for b in hull.indices(*mask)
            if g not in was or b not in hull.indices(*was[g])
        }
        active = {words[j] for j in np.flatnonzero(directions[:, r] > 0)}
        winners = {
            g
            for g, mask in now.items()
            if bank.cost[r, hull.indices(*mask)].min() == after.costs[r]
        }
        label_history = memory.get(("h", r), set())
        covered = sum(
            all(
                root == r and ((mask[1] >> i) & 1 if bit else not (mask[0] >> i) & 1)
                for root, i, bit in targets
            )
            for mask in now.values()
        )
        output.extend(
            (
                before.costs[r] - before.price,
                before.costs[r] - after.costs[r],
                after.costs[r] - after.price,
                len(given & was.keys()),
                len(given - was.keys()),
                covered if len(targets) == 2 else 0,
                len(fresh),
                len(after.legal[r]) - len(before.legal[r]),
                len(prior & fresh),
                len(prior),
                directions[:, r].mean(),
                len(active) / len(words),
                (prices[:, r] - folded[:, r]).mean(),
                len(hit & active),
                len(hit),
                len(active),
                len(words),
                len(label_history),
                len(winners),
                len(winners & label_history),
            )
        )
        memory["k", r] = fresh
        memory["w", r] = active
        memory["h", r] = winners
    movement = prior_cost.min(axis=1) - prices.min(axis=1)
    output.extend(
        (
            before.price - after.price,
            before.root != after.root,
            movement.mean(),
            (movement > 0).mean(),
        )
    )
    return output


def series(row, x, prefix, offers):
    """Three paid stages by eleven present-day actions by channel."""
    items = {c["id"]: c for c in row["candidates"]}
    require(set(items) == set(offers) == set(ALL) and len(row["stages"]) == 3, "slate")
    bank = hull.Messages(x)
    site = site_prices(bank)
    catalogue = ft.names(x)
    output = {k: [] for k in NAMES}
    memory = {key: {} for key in IDS}
    for stage in row["stages"]:
        old = [prefix[i] for i in stage["input"]]
        before = hull.Menu(old, bank)
        folds = [
            Folded(stage, next(p for p in stage["roots"] if p["root"] == r))
            for r in ft.ROOTS
        ]
        installed = set(stage["installed"])
        singles = [
            changes(
                bank,
                r,
                {s: catalogue[s] for s in stage["contacts"]},
                before.outer[r][0],
            )
            for r in range(2)
        ]
        queries = probes(bank, old, before)
        prior_cost = before.root_prices(*queries[1:])
        channels = {k: [] for k in NAMES}
        for key in IDS:
            f = items[key]
            mem = memory[key]
            after = hull.Menu([*old, *offers[key]], bank)
            rights = [catalogue[s] for s in f["installed"]]
            channels["grammar"].append(grammar_summary(folds, f, installed, mem))
            channels["physical"].append(
                physical(
                    bank, before, after, offers[key], rights, queries, prior_cost, mem
                )
            )
            values = []
            for r in range(2):
                previous = mem.get(("s", r), np.zeros(site.shape[-1], int))
                d, change = site_summary(
                    site[r],
                    r,
                    before,
                    after,
                    (f["anchor"], f["partner"]),
                    singles[r],
                    previous,
                )
                mem["s", r] = change
                values.extend(d)
            channels["site"].append(values)
        for k, vals in channels.items():
            output[k].append(vals)
    result = {k: np.asarray(v, float) for k, v in output.items()}
    for k, data in result.items():
        require(
            data.shape == (3, len(IDS), len(NAMES[k])) and np.isfinite(data).all(), k
        )
    return result
