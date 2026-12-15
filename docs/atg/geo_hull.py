"""Physical parent hulls on two-root, eight-triplet founder menus.

The public entry point only reads decoded offers, prefix prices and leaves.
No case identity, generator seed, future action or outcome is an input.
"""

from functools import cache, lru_cache
from itertools import combinations, permutations
from math import pi, sqrt

import numpy as np
from survive_predict import ALL, IDS

NAMES = {
    "volume": ("log_volume", "log_folded", "uncovered", "hamming_loss"),
    "isotropic": ("gaussian_width_loss", "gaussian_rms_loss"),
    "conditional": (
        "context_gain",
        "context_hit",
        "context_debt",
        "context_root_change",
        "root_gap",
        "runner_up",
        "context_runner_up",
    ),
    "margin": ("radius", "context_radius", "tilted_radius"),
    "arrival": (
        "graft_mean",
        "free_mean",
        "arrival_hit",
        "arrival_lost",
        "arrival_added",
    ),
}
N = 8
BITS = (np.arange(1 << N)[:, None] >> np.arange(N)) & 1
WORDS = np.arange(1 << N)
BASES = np.frombuffer(b"ACGT", np.uint8)
# Conditional on the winning signs of iid N(0,1) slot entries, absolute
# differences are independent folded normals with variance parameter two.
MAGNITUDES = sqrt(2) * np.abs(np.random.default_rng(108903).standard_normal((4096, N)))


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


class Messages:
    """One conditional message per choice from all original sites, including UA."""

    def __init__(self, x):
        def tip(s):
            v = np.frombuffer(s.encode(), np.uint8)[:, None] == BASES
            require(v.any(axis=1).all(), "ambiguous leaf")
            return (~v).astype(np.int32)

        def send(q):
            return np.minimum(q, q.min(axis=-1, keepdims=True) + 1)

        require(len(x["groups"]) == N and len(x["anchors"]) == 2, "wrong family")
        leaves = {n: tip(s) for n, s in x["leaves"].items()}
        ua = tip(x["reference"])
        self.reference = ua.argmin(axis=1)
        self.sites = np.arange(len(ua))
        blocks = []
        for triple in x["groups"]:
            a, b, c = [leaves[name] for name in triple]
            blocks.append([send(send(a + b) + c), send(send(a + c) + b)])
        self.msg = np.array(blocks)
        self.outside = np.stack(
            [
                ua + sum(send(leaves[a] + leaves[b]) for a, b in anchors)
                for anchors in x["anchors"]
            ]
        )
        # All choices made once for the whole word. Optimize its root base
        # at each site. Prefer the reference, then the earliest DNA letter.
        body = sum(block[BITS[:, i]] for i, block in enumerate(self.msg))
        totals = body[None] + self.outside[:, None]
        self.states = (4 * totals + ua).argmin(axis=-1)
        self.cost = totals.min(axis=-1).sum(axis=-1)

    def probes(self, words):
        """Return slot costs [query,i,v] and exterior costs [query,r]."""
        g = np.asarray(words, int)
        require(
            g.ndim == 2
            and g.shape[1] == len(self.sites)
            and ((0 <= g) & (g < 4)).all(),
            "invalid state word",
        )
        slot = self.msg[:, :, self.sites, g].sum(axis=-1).transpose(2, 0, 1)
        ext = self.outside[:, self.sites, g].sum(axis=-1).T
        return slot, ext


def product(rows):
    """Word constraints as (required_ones, allowed_ones)."""
    lo, hi = (1 << N) - 1, 0
    for b in rows:
        lo &= b
        hi |= b
    require(lo & ~hi == 0, "empty product")
    return lo, hi


def fold(rows):
    return product(v for pair in rows for v in pair)


@lru_cache(maxsize=16384)
def indices(lo, hi):
    return WORDS[((WORDS & lo) == lo) & ((WORDS | hi) == hi)]


def members(rows):
    return np.unique(np.concatenate([indices(*row) for row in rows]))


def support(rows, g):
    """Support of a union of one-hot products at each common slot direction."""
    result = []
    for lo, hi in rows:
        best = np.maximum(g[..., 0], g[..., 1])
        values = np.where(BITS[lo], g[..., 1], np.where(BITS[hi], best, g[..., 0]))
        result.append(values.sum(axis=-1))
    return np.maximum.reduce(result)


def margin(rows, winner, cost):
    """Gap and exact Euclidean distance to a different tuple's winning cone.

    At fixed mismatch count within a label, mandatory changes are fixed
    and the cheapest additional changes are a prefix of sorted losses.
    The second output is infinite for a singleton product union.
    """
    base = BITS[winner]
    losses = (cost[:, 1] - cost[:, 0]) * (1 - 2 * base)
    gap = radius = np.inf
    for lo, hi in rows:
        must = (base < BITS[lo]) | (base > BITS[hi])
        k = int(must.sum())
        total = losses[must].sum()
        if k:
            gap = min(gap, total)
            radius = min(radius, total / sqrt(2 * k))
        for a in sorted(losses[BITS[lo] != BITS[hi]]):
            total += a
            k += 1
            gap = min(gap, total)
            radius = min(radius, total / sqrt(2 * k))
    require(gap >= 0, "nonoptimal center")
    return gap, radius


def canonical(sets):
    """Unlabelled incidence of irredundant mismatch sets, up to slot order."""
    if 0 in sets:
        return ()
    masks = [q for q in sets if not any((p & q) == p for p in sets if q != p)]
    # At most two prefix plus two additional physical labels per root.
    require(1 <= len(masks) <= 4, "unexpected alias count")
    return min(
        tuple(
            sorted(
                v
                for i in range(N)
                if (v := sum(((q >> i) & 1) << j for j, q in enumerate(order)))
            )
        )
        for order in permutations(masks)
    )


@lru_cache(maxsize=4096)
def moments(pattern):
    """First and second moments of the Gaussian deficit for one sign pattern."""
    if not pattern:
        return 0.0, 0.0
    incidence = BITS[list(pattern), : max(pattern).bit_length()]
    values = (MAGNITUDES[:, : len(pattern)] @ incidence).min(axis=1)
    return float(values.mean()), float(values @ values / len(values))


@lru_cache(maxsize=4096)
def product_stats(rows):
    """Average over all possible winners of the folded product, exactly."""
    outer = indices(*fold(rows))
    total = sum(len(indices(lo, hi)) for lo, hi in rows)
    first = second = missed = distance = 0
    for w in map(int, outer):
        bad = {(w & ~hi) | (~w & lo) for lo, hi in rows}
        if 0 not in bad:
            missed += 1
            distance += min(m.bit_count() for m in bad)
            a, b = moments(canonical(bad))
            first += a
            second += b
    n = len(outer)
    return total, n, missed / n, distance / n, first / n, second / n


class Menu:
    """Physical products grouped by exact stored genome AND named root."""

    def __init__(self, trees, bank):
        self.by = []
        rows = []
        for r in range(2):
            by = {}
            for t in trees:
                if t.r == r:
                    by.setdefault(t.genome, set()).add(t.bits)
            require(by, "missing root")
            self.by.append({key: product(bits) for key, bits in by.items()})
            # Keep one product per distinct physical label for volume.
            rows.append(tuple(sorted(self.by[r].values())))
        self.rows = tuple(rows)
        self.outer = [(fold(a),) for a in rows]
        self.legal = [members(a) for a in rows]
        self.best = [
            int(ids[bank.cost[r, ids].argmin()]) for r, ids in enumerate(self.legal)
        ]
        self.costs = bank.cost[np.arange(2), self.best]
        self.price = int(self.costs.min())
        self.root = int(self.costs.argmin())

    def root_prices(self, slot, ext, *, folded=False):
        rows = self.outer if folded else self.rows
        return ext - np.stack([support(a, -slot) for a in rows], axis=1)


def contexts(bank, prefix, hold):
    """One common query set, constructed before attaching the slate."""
    states = [bank.reference]
    for t in prefix:
        stored = np.frombuffer(t.genome, np.uint8)
        require(np.isin(stored, [1, 2, 4, 8]).all(), "non-singleton parent")
        states.extend((BITS[stored, :4].argmax(axis=1), bank.states[t.r, t.bits]))
    for r in (0, 1):
        ids = indices(*hold.outer[r][0])
        b = ids[bank.cost[r, ids].argmin()]
        states.extend((bank.states[r, b], bank.states[r, hold.best[r]]))
    return bank.probes(np.unique(states, axis=0))


def exposure(bank, menu, slot, ext, before):
    """Use matched exteriors. Radius uses a fixed winning root and exterior."""
    actual = menu.root_prices(slot, ext)
    relaxed = menu.root_prices(slot, ext, folded=True)
    gain = before.min(axis=1) - actual.min(axis=1)
    require((actual >= relaxed).all() and (gain >= 0).all(), "unsupported proposal")
    r = menu.root
    winner = menu.best[r]
    center, offset = bank.probes([bank.states[r, winner]])
    check = menu.root_prices(center, offset)
    require(check.min() == check[0, r] == menu.price, "incorrect common parent")
    gap, rho = margin(menu.rows[r], winner, center[0])

    # Explicit masks are cheap here. The optional tilted metric changes the
    # Euclidean geometry by adding the differences of common context prices.
    def delta(costs, root):
        x = BITS[menu.legal[root]]
        return (costs[..., 1] - costs[..., 0]) @ x.T

    ids = menu.legal[r]
    valid = ids != winner
    require(valid.any(), "singleton root menu")
    idx = np.flatnonzero(~valid)[0]
    distance = np.count_nonzero(BITS[ids[valid]] != BITS[winner], axis=1)
    prices = delta(center, r)[0]
    slack = prices[valid] - prices[idx]
    probes = delta(slot, r)
    motion = probes[:, valid] - probes[:, [idx]] - slack
    scale = np.sqrt(2 * distance + (motion.astype(float) ** 2).mean(axis=0))
    tilted = (slack / scale).min()
    # Ordinary and unit-Euclidean radii at each matched z. Ties give zero.
    probes_gap, probes_radius = [], []
    for root in (0, 1):
        ids = menu.legal[root]
        matrix = delta(slot, root)
        cheap = matrix.argmin(axis=1)
        diff = matrix - matrix.min(axis=1, keepdims=True)
        mismatches = np.count_nonzero(BITS[ids[cheap], None] != BITS[ids], axis=-1)
        keep = mismatches > 0
        near = np.where(keep, diff, np.inf)
        probes_gap.append(near.min(axis=1))
        probes_radius.append(
            (near / np.sqrt(2 * np.maximum(1, mismatches))).min(axis=1)
        )
    conditional = (
        gain.mean(),
        (gain > 0).mean(),
        (actual - relaxed).mean(),
        (before.argmin(axis=1) != actual.argmin(axis=1)).mean(),
        np.ptp(menu.costs),
        gap,
        np.mean(probes_gap),
    )
    return conditional, (rho, np.mean(probes_radius), tilted)


def arrivals(bank, prefix, menus):
    """Synthetic arrivals. Integrate both roots, all current templates, every
    exposed missing singleton and pair, and both parent labeling modes.
    """
    hold = menus[-1]

    @cache
    def minimum(r, lo, hi):
        return bank.cost[r, indices(lo, hi)].min()

    out = []
    initial = np.array([m.price for m in menus])
    immediate = initial[-1] - initial[:-1]
    for r in (0, 1):
        lo, hi = hold.outer[r][0]
        other_lo, other_hi = hold.outer[1 - r][0]
        missing = [
            i for i in range(N) if ((other_hi & ~hi) | (lo & ~other_lo)) >> i & 1
        ]
        templates = sorted({(t.bits, t.genome) for t in prefix if t.r == r})
        for degree in (1, 2):
            scenarios = []
            for group in combinations(missing, degree):
                for source, genome in templates:
                    bits = source ^ sum(1 << i for i in group)
                    optimal = (1 << bank.states[r, bits]).astype(np.uint8).tobytes()
                    scenario = []
                    for key in (genome, optimal):
                        price = []
                        for m in menus:
                            a, b = m.by[r].get(key, (bits, bits))
                            price.append(minimum(r, a & bits, b | bits))
                        changed = np.minimum(price, initial)
                        gain = changed[-1] - changed[:-1]
                        require((gain >= 0).all(), "non-monotone scenario")
                        scenario.append(gain)
                    scenarios.append(scenario)
            require(scenarios, "no synthetic arrival in family")
            z = np.asarray(scenarios)
            out.append(
                np.column_stack(
                    (
                        z[:, 0].mean(axis=0),
                        z[:, 1].mean(axis=0),
                        (z > 0).mean(axis=(0, 1)),
                        np.maximum(immediate - z, 0).mean(axis=(0, 1)),
                        np.maximum(z - immediate, 0).mean(axis=(0, 1)),
                    )
                )
            )
    return np.mean(out, axis=0)


def features(row, x, prefix, offers):
    """Return one (11,k) float array per ablation, in survive_predict.IDS order."""
    items = {d["id"]: d for d in row["candidates"]}
    require(set(offers) == set(items) == set(ALL) and not offers["hold"], "slate")
    bank = Messages(x)
    menus = [Menu([*prefix, *offers[key]], bank) for key in ALL]
    hold = menus[-1]
    for key, menu in zip(ALL, menus, strict=True):
        price = items[key]["physical"]
        require(menu.price == price["after"] and hold.price == price["before"], "chart")
        folded = min(bank.cost[r, indices(*menu.outer[r][0])].min() for r in (0, 1))
        require(folded == price["folded"], "folded")
    slot, ext = contexts(bank, prefix, hold)
    before = hold.root_prices(slot, ext)
    d = {k: [] for k in NAMES}
    for menu in menus[:-1]:
        a, b = (np.array(product_stats(t)) for t in menu.rows)
        stat = (a + b) / 2
        d["volume"].append((np.log2(2 * stat[0]), np.log2(2 * stat[1]), *stat[2:4]))
        d["isotropic"].append((sqrt(2 * pi) * stat[4], sqrt(stat[5])))
        c, m = exposure(bank, menu, slot, ext, before)
        d["conditional"].append(c)
        d["margin"].append(m)
    d["arrival"] = arrivals(bank, prefix, menus)
    result = {k: np.asarray(v, float) for k, v in d.items()}
    for key, arr in result.items():
        require(
            arr.shape == (len(IDS), len(NAMES[key])) and np.isfinite(arr).all(), key
        )
    return result
