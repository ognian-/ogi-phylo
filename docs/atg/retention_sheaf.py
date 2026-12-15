"""Audit adjacent rights panels and fit a predictor of paired future gains.

Call replay once for each chronological trajectory with a fixed observation
basis. Use only successful snapshots. The reference checks pair coordinates
from optional prices, not from forced singleton charges. Triple summaries
are supplied by the trace. Their independent DP audit is separate.

For training, each row is one sampled alternative to the *same parent* as
its control. Y[t] is control TOTAL minus alternative TOTAL after t jobs,
including the reference edge. Supply only observed, matured training labels.
The caller identifies paired interventions and training founders. A fitted
policy can select only an observed alternative in offline evaluation.
"""

from collections import Counter, defaultdict
from dataclasses import dataclass
from numbers import Integral

import numpy as np
import temporal_operator as op

CAP = 10_000_000
DIRECT = 12
WIDTH = 28
FEATURES = (
    "single_gain",
    "pair_sum",
    "pair_best",
    "pair_count",
    "triple_sum",
    "triple_best",
    "triple_count",
    "forced_debit",
    "positive_D",
    "negative_D",
    "max_positive_D",
    "max_negative_D",
    "seen",
    "age",
    "shared",
    "born",
    "lost",
    "mean_abs_old_D",
    "old_positive_D",
    "old_negative_D",
    "old_positive_G",
    "old_negative_G",
    "old_positive_H",
    "old_negative_H",
    "movement",
    "stable",
    "ema_positive_D",
    "ema_negative_D",
)
# Remove the indicated columns before fitting. Constant columns get zero slopes,
# so the full raw 28-column design and the native v1 token remain usable.
ABLATE = {
    "no_transport": range(14, 26),  # retain only prior presence, age and own EMA
    "no_restriction": range(17, 28),  # retain only presence, age and overlap counts
    "no_direction": range(20, 24),  # drop directed conditional gain summaries
    "no_ema": range(26, 28),
}
CONTROLS = ("rank", "full", "direct", "ridge", "shuffled", *ABLATE)
export_model = op.export_model
from_dict = op.from_dict


def _check(ok, reason):
    if not ok:
        raise ValueError(reason)


def _matrix(values):
    f = np.asarray(values, dtype=float)
    _check(
        f.ndim == 2 and f.shape[1] == WIDTH and np.isfinite(f).all(),
        "expected 28 finite features per right",
    )
    return f


def founder_weights(groups, weights=None):
    """Split one unit of exposure per founder among its sampled alternatives.

    Optional nonnegative relative weights can, for example, divide a fork's
    unit mass among its alternatives before equalizing founder totals.
    """
    g = list(groups)
    w = np.ones(len(g)) if weights is None else np.asarray(weights, dtype=float)
    _check(
        w.shape == (len(g),) and np.isfinite(w).all() and (w >= 0).all(),
        "invalid exposure",
    )
    totals = Counter()
    for key, v in zip(g, w, strict=True):
        totals[key] += v
    _check(
        totals and all(v > 0 and np.isfinite(v) for v in totals.values()),
        "each founder needs positive exposure",
    )
    return w / np.asarray([totals[key] for key in g])


def fit(
    features,
    gains,
    groups,
    *,
    weights=None,
    control="rank",
    rank=2,
    ridge=0.1,
    seed=799403361,
):
    """Fit on training founders only. 'full' leaves all residual axes intact.

    'shuffled' breaks candidate/history pairing in the training data within
    each founder, with no transfer between held and training groups. It
    leaves the within-row history vector intact. Prediction always uses the
    real prior features. This is a negative control, not a deployable shuffle.
    """
    _check(control in CONTROLS, "unknown control")
    f = _matrix(features).copy()
    g = list(groups)
    _check(len(f) == len(g), "unequal founder and feature counts")
    w = founder_weights(g, weights)
    if control in ABLATE:
        f[:, list(ABLATE[control])] = 0
    d, x = f[:, :DIRECT], f[:, DIRECT:]
    if control == "ridge":
        return op.fit_ridge(d, x, gains, g, weights=w, ridge=ridge)
    if control == "shuffled":
        rng = np.random.default_rng(seed)
        members = defaultdict(list)
        for i, k in enumerate(g):
            if w[i] > 0:
                members[k].append(i)
        for ids in members.values():
            x[ids] = x[rng.permutation(ids)]
    if control == "direct":
        rank = 0
    if control == "full":
        rank = None
    return op.fit(d, x, gains, g, weights=w, rank=rank, ridge=ridge)


def predict(model, features):
    f = _matrix(features)
    return op.predict(model, f[:, :DIRECT], f[:, DIRECT:])


def evaluate(
    features, gains, groups, forks, *, held, weights=None, horizon=-1, **kwargs
):
    """Return a trained model and a founder-balanced held-out comparison.

    'held' is a collection of founder IDs. The selected horizon chooses one
    alternative per fork, evaluated on every horizon. A score <=0 selects
    the matched control with zero advantage. Input order breaks exact ties.
    Groups are equal-weighted, with equal fork weights inside each group.
    Training exposures never influence held evaluation. Callers must mask
    ineligible alternatives before supplying these arrays.
    """
    f = _matrix(features)
    y = np.asarray(gains, dtype=float)
    if y.ndim == 1:
        y = y[:, None]
    g = list(groups)
    forks = list(forks)
    _check(
        len(f) == len(g) == len(forks) == len(y)
        and y.ndim == 2
        and np.isfinite(y).all(),
        "incomplete pairs",
    )
    held = set(held)
    _check(held and held < set(g), "held founders must be a strict nonempty subset")
    train = np.array([group not in held for group in g])
    w = None if weights is None else np.asarray(weights)[train]
    model = fit(
        f[train], y[train], [k for k in g if k not in held], weights=w, **kwargs
    )
    rows = defaultdict(list)
    for i, group in enumerate(g):
        if group in held:
            rows[group, forks[i]].append(i)
    choices = []
    achieved = []
    oracle = []
    per_founder = []
    for (group, _), ids in rows.items():
        scores = predict(model, f[ids])[:, horizon]
        j = int(np.argmax(scores))
        chosen = ids[j] if scores[j] > 0 else None
        choices.append(chosen)
        achieved.append(y[chosen] if chosen is not None else np.zeros(y.shape[1]))
        oracle.append(max(0, float(y[ids, horizon].max())))
        per_founder.append(group)
    v = founder_weights(per_founder) / len(held)
    achieved = np.asarray(achieved)
    signed = achieved[:, horizon]
    return model, {
        "founders": len(held),
        "forks": len(rows),
        "chosen_rows": choices,
        "wins": int((signed > 0).sum()),
        "ties": int((signed == 0).sum()),
        "losses": int((signed < 0).sum()),
        "mean_gain": (v @ achieved).tolist(),
        "mean_oracle": float(v @ np.asarray(oracle)),
    }


def _token(token):
    parts = token.split(",")
    _check(len(parts) == WIDTH + 2 and parts[0] == "v1", "invalid v1 token")
    w = tuple(int(s) for s in parts[1:])
    _check(all(abs(v) <= 1_000_000_000 for v in w), "out of range coefficient")
    return w


def quantized_scores(token, features):
    """Exact raw v1 integer scores, with no sign or threshold rescaling."""
    w = _token(token)
    out = []
    for row in features:
        _check(
            len(row) == WIDTH
            and all(isinstance(v, Integral) and 0 <= v <= CAP for v in row),
            "bad native features",
        )
        out.append(w[0] + sum(int(a) * b for a, b in zip(row, w[1:], strict=True)))
    return out


def _mean(x, n):
    return ((-1 if x < 0 else 1) * (1024 * abs(x) // n)) if n else 0


def temporal(f):
    """Independent signed hand rank. Quotients truncate toward zero."""
    s = f[14]
    return (
        1024 * (f[0] + f[2] + f[5])
        + _mean(f[1], f[3])
        + _mean(f[4], f[6])
        + _mean(f[8] - f[9], s + f[15])
        + _mean(f[18] - f[19] + f[20] - f[21] + f[22] - f[23] - f[24], 3 * s)
        + _mean(f[26] - f[27], s + f[16])
    )


def _mix(a):
    mask = (1 << 64) - 1
    a = ((a ^ (a >> 30)) * 0xBF58476D1CE4E5B9) & mask
    a = ((a ^ (a >> 27)) * 0x94D049BB133111EB) & mask
    return a ^ (a >> 31)


def ordered_marks(panel, *, token=None, order=None, seed=None):
    """Order the tied rights as native code does, before abstention or override.

    An explicit token defaults to predictive order. Otherwise use the logged
    order and value. The raw aggregate savings resolve ties before mark ID.
    """
    if order is None:
        order = "predictive" if token is not None else panel["order"]
    _check(
        order in {"direct", "random", "pair", "triple", "temporal", "predictive"},
        "unknown retention order",
    )
    _check(order != "random" or seed is not None, "random order needs a seed")
    rows = {r["mark"]: r for r in panel["rights"] if r["cost"] == panel["baseline"]}

    def key(i):
        r = rows[i]
        if order == "direct":
            return (i,)
        if order == "random":
            priority = _mix(r["lo"] ^ _mix(r["hi"] ^ seed ^ 0x9E3779B97F4A7C15))
            return (priority, i)
        pair = (-r["pair_best"], -r["pair_sum"], i)
        if order == "pair":
            return pair
        triple = (-r["triple_best"], -r["triple_sum"], *pair)
        if order == "triple":
            return triple
        if order == "temporal":
            value = temporal(r["features"])
        elif token is None:
            value = int(r["value"])
        else:
            value = quantized_scores(token, [r["features"]])[0]
        return (-value, *triple)

    return sorted(rows, key=key)


def _reverse(z):
    return z[0], z[2], z[1]


def _edge(a, b):
    return (a, b) if a < b else (b, a)


class _Panel:
    """One local numbering. Both directions exist only for measured pairs."""

    def __init__(self, src):
        _check(src["version"] == 1, "unsupported retention version")
        self.base = src["baseline"]
        self.tick = src["tick"]
        self.rows = {}
        self.keys = {}
        self.field = {}
        self.edge = {}
        for r in src["rights"]:
            i = r["mark"]
            _check(i not in self.rows, "duplicate local mark")
            cost = r["cost"]
            _check(
                r["single"] == (self.base if cost is None else min(cost, self.base)),
                "invalid optional singleton",
            )
            self.rows[i] = r
            self.field[i] = {}
            self.keys[i] = (r["hi"], r["lo"])
        counts = Counter(self.keys.values())
        self.unique = {
            key: i
            for i, key in self.keys.items()
            if counts[key] == 1 and None not in key
        }
        self.ties = {i for i, r in self.rows.items() if r["cost"] == self.base}
        if "eligible" in src:
            _check(len(self.ties) == src["eligible"], "wrong number of eligible rights")
        for a, b, ca, cb, cab in src["pairs"]:
            _check(
                a != b and a in self.rows and b in self.rows and b not in self.field[a],
                "invalid pair endpoints",
            )
            _check(
                ca == self.rows[a]["single"]
                and cb == self.rows[b]["single"]
                and 0 <= cab <= min(ca, cb),
                "invalid optional pair",
            )
            z = (ca + cb - self.base - cab, ca - cab, cb - cab)
            self.field[a][b] = z
            self.field[b][a] = _reverse(z)
            self.edge[_edge(a, b)] = self.field[min(a, b)][max(a, b)]
        for i, r in self.rows.items():
            gains = [
                h for _, _, h in self.field[i].values() if h > 0 and i in self.ties
            ]
            measured = (sum(gains), max(gains, default=0), len(gains))
            reported = (r["pair_sum"], r["pair_best"], r["pair_count"])
            if len(self.field[i]) + 1 == len(self.rows):
                _check(measured == reported, "pair aggregate mismatch")
            else:
                _check(
                    all(a <= b for a, b in zip(measured, reported, strict=True)),
                    "measured pair exceeds aggregate",
                )

    def mapping(self, previous):
        if previous is None:
            return {}
        return {
            i: previous.unique[k]
            for k, i in self.unique.items()
            if k in previous.unique
        }


def _parts(values):
    return [sum(max(0, x) for x in values), sum(max(0, -x) for x in values)]


def replay(panels, *, token=None, verify=True, seed=None):
    """Return one report per panel. Keys are local to the indicated snapshot.

    Reports count an undirected pair once. Energy is the unnormalized squared
    norm of the temporal coboundary per measured unordered pair. The native
    transport uses absolute drift on *both* directed endpoints. Nullity is
    cumulative for the augmented endpoint system returned by geometry().
    Verify chosen rank where logged. Random ordering needs its external seed.
    """
    reports = []
    previous = None
    state = {}
    nullity = 0
    for panel in panels:
        p = _Panel(panel)
        bind = p.mapping(previous)
        f = {}
        motion = {}
        new = {}
        shared = set()
        participants = set()
        energy = drift = flips = 0
        for a, r in p.rows.items():
            now = p.field[a]
            old = previous.field[bind[a]] if a in bind else {}
            seen, birth, positive, negative = state.get(bind.get(a), (0, p.tick, 0, 0))
            common = {b: old[bind[b]] for b in now if b in bind and bind[b] in old}
            delta = {
                b: tuple(x - y for x, y in zip(now[b], v, strict=True))
                for b, v in common.items()
            }
            motion[a] = delta
            for b, diff in delta.items():
                if a < b:
                    shared.add((a, b))
                    participants.update((a, b))
                    energy += sum(v * v for v in diff)
                    drift += sum(map(abs, diff))
                    flips += now[b][0] * common[b][0] < 0
            d = [z[0] for z in now.values()]
            cost = r["cost"]
            direct = [
                p.base - r["single"],
                r["pair_sum"],
                r["pair_best"],
                r["pair_count"],
                r["triple_sum"],
                r["triple_best"],
                r["triple_count"],
                CAP if cost is None else cost - p.base,
                *_parts(d),
                max(d, default=0),
                -min(d, default=0),
            ]
            s = len(common)
            abs_d = sum(abs(z[0]) for z in common.values())
            old_sums = [
                v for j in range(3) for v in _parts([z[j] for z in common.values()])
            ]
            history = [
                seen,
                (p.tick - birth) // 1000,
                s,
                len(now) - s,
                len(old) - s,
                1024 * abs_d // s if s else 0,
                *old_sums,
                sum(abs(x) for v in delta.values() for x in v),
                sum(not any(v) for v in delta.values()),
                positive,
                negative,
            ]
            f[a] = [min(CAP, max(0, x)) for x in direct + history]
            if verify:
                _check(
                    f[a] == list(r["features"]),
                    f"feature mismatch at panel {len(reports)}, mark {a}",
                )
                _check(
                    temporal(f[a]) == int(r["temporal"]),
                    f"temporal score mismatch at mark {a}",
                )
                if token is not None:
                    _check(
                        quantized_scores(token, [f[a]])[0] == int(r["value"]),
                        f"predictive score mismatch at mark {a}",
                    )
            new[a] = (
                min(CAP, seen + 1),
                birth,
                (positive + f[a][8]) // 2 if seen else f[a][8],
                (negative + f[a][9]) // 2 if seen else f[a][9],
            )
        if verify and "skipped" in panel:
            a, rank = panel["mark"], panel["rank"]
            if panel["skipped"]:
                _check(a is None and rank is None, "skipped panel has a choice")
            else:
                _check(
                    a in p.ties and isinstance(rank, int) and 0 <= rank < len(p.ties),
                    "invalid eligible choice",
                )
                if panel["order"] != "random" or seed is not None:
                    order = ordered_marks(
                        panel, token=token, order=panel["order"], seed=seed
                    )
                    _check(order[rank] == a, "selected rank mismatch")
        count = len(p.rows)
        nullity += count + len(p.edge) - len(shared) - len(participants)
        reports.append(
            {
                "features": f,
                "eligible": sorted(p.ties),
                "motion": motion,
                "edges": len(p.edge),
                "unknown": count * (count - 1) // 2 - len(p.edge),
                "overlap": len(shared),
                "births": len(p.edge) - len(shared),
                "deaths": 0 if previous is None else len(previous.edge) - len(shared),
                "sign_flips": flips,
                "energy": energy,
                "drift": drift,
                "nullity": nullity,
            }
        )
        previous = p
        state = new
    return reports


@dataclass
class Restrictions:
    """An integer sparse coboundary B, with one tuple per scalar restriction.

    Entries are (column, sign). The matrix-free Laplacian B.T B and energy
    avoid overflow for native prices by using Python integers. dense() is
    only a small-data audit. Nullity is structural, not a spectral threshold.
    """

    values: tuple
    rows: tuple
    nullity: int

    def restrict(self, values=None):
        x = self.values if values is None else values
        _check(len(x) == len(self.values), "wrong section dimension")
        return [sum(w * x[j] for j, w in row) for row in self.rows]

    def energy(self, values=None):
        return sum(v * v for v in self.restrict(values))

    def laplacian(self, values=None):
        y = [0] * len(self.values)
        for row, value in zip(self.rows, self.restrict(values), strict=True):
            for j, w in row:
                y[j] += w * value
        return y

    def dense(self):
        matrix = np.zeros((len(self.rows), len(self.values)), dtype=float)
        for i, row in enumerate(self.rows):
            for j, w in row:
                matrix[i, j] += w
        return matrix


def geometry(panels, *, endpoints=True):
    """Build the path restrictions independently of feature aggregation.

    With endpoints=False the native directed stalks have three coordinates
    (D,G,H) per ordered partner. Consecutive panels are connected only along
    shared partners with unique endpoint identities. Every channel is a
    disjoint union of paths, hence one null vector per component.

    With endpoints=True each measured edge is represented once, ordered by
    local mark. Append the singleton gains s_a, s_b as shared vertex values.
    The two endpoint restrictions impose H-D=s_a and G-D=s_b. Time links
    compare all three coordinates after aligning orientations. Eliminating
    G,H leaves one free D per observed pair and one free s per right. Each
    matched pair equates two D values and each participating vertex equates
    its singleton values exactly once, even at a high-degree junction.
    These identifications are acyclic because matches are partial bijections.
    """
    values = []
    rows = []
    nullity = 0
    previous = None
    prev_col = {}
    for raw in panels:
        p = _Panel(raw)
        match = p.mapping(previous)
        col = {}
        participants = set()
        if endpoints:
            vertices = {i: len(values) + j for j, i in enumerate(sorted(p.rows))}
            values.extend(p.base - p.rows[i]["single"] for i in vertices)
            nullity += len(vertices)
            keys = sorted(p.edge)
        else:
            keys = sorted((i, j) for i in p.rows for j in p.field[i])
        for a, b in keys:
            k = len(values)
            values.extend(p.field[a][b])
            col[a, b] = (k, k + 1, k + 2)
            if endpoints:
                col[b, a] = (k, k + 2, k + 1)
                rows.append(((k + 2, 1), (k, -1), (vertices[a], -1)))
                rows.append(((k + 1, 1), (k, -1), (vertices[b], -1)))
            old = prev_col.get((match.get(a), match.get(b)))
            if old is None:
                nullity += 1 if endpoints else 3
            else:
                participants.update((a, b))
                for j, u in enumerate(old):
                    rows.append(((k + j, 1), (u, -1)))
        if endpoints:
            nullity -= len(participants)
        previous = p
        prev_col = col
    return Restrictions(tuple(values), tuple(rows), nullity)
