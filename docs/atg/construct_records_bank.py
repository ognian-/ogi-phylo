"""Read the native integer bank and construct advisory points by exact substitution."""

import json
import warnings
from collections import defaultdict
from dataclasses import dataclass

import numpy as np
from construct_records import require
from scipy.optimize import LinearConstraint, milp
from scipy.sparse import csr_matrix

WIRE_MAX = 2**32 - 1
SEARCH_LIMIT = 7


def pairs(words, count):
    require(len(words) == 2 * count, "pair count")
    return zip(words[::2], words[1::2], strict=True)


@dataclass
class Bank:
    sites: int
    base: int
    rows: csr_matrix
    rhs: np.ndarray
    labels: dict

    @property
    def columns(self):
        return self.rows.shape[1]

    def evaluate(self, points):
        require(
            points.ndim == 2
            and points.shape[1] == self.columns
            and points.dtype == np.int64
            and 1 <= points.shape[0] <= 64
            and 0 <= points.min() <= points.max() <= WIRE_MAX,
            "invalid point array",
        )
        # Bound each accumulation and subtraction before native-width products.
        weights = int(np.abs(self.rows.data).max(initial=0))
        width = int(np.diff(self.rows.indptr).max(initial=0))
        require(
            weights * width * int(points.max()) + int(self.rhs.max(initial=0)) < 2**63,
            "integer dot-product range",
        )
        return self.rows @ points.T - self.rhs[:, None]

    def objective(self, points):
        return self.base + points[:, : self.sites].sum(axis=1)

    def verify(self, points):
        slack = self.evaluate(points)
        missed = np.count_nonzero(slack < 0, axis=0)
        require(not missed.any(), f"incorrect full-bank point {missed.tolist()}")
        return self.objective(points)


def load(path):
    with path.open("rb") as stream:
        tag, *counts = stream.readline().split()
        sites, columns, base, n, k = map(int, counts)
        require(tag == b"BANK1" and 0 < sites <= columns and n > 0, "bank shape")
        offsets, indices, values, costs = [0], [], [], []
        for _ in range(n + k):
            tag, *fields = stream.readline().split()
            rhs, divisor, count, *rest = map(int, fields)
            require(tag == b"R" and rhs >= 0 and divisor > 0, "bad integer row")
            for c, v in pairs(rest, count):
                require(0 <= c < columns and -(2**63) < v < 2**63, "bank entry")
                indices.append(c)
                values.append(v)
            offsets.append(len(indices))
            costs.append(rhs)
        labels = {}
        for i in range(n):
            tag, *fields = stream.readline().split()
            kind, _, count, *rest = map(int, fields)
            require(tag == b"P" and len(rest) == 2 * count, "primitive labels")
            if kind == 3:
                start, end = offsets[i : i + 2]
                for label, c in zip(
                    pairs(rest, count), indices[start:end], strict=True
                ):
                    require(
                        c >= sites and labels.setdefault(label, c) == c, "incidence map"
                    )
        require(len(set(labels.values())) == len(labels), "incidence alias")
        for _ in range(k):
            require(stream.readline().startswith(b"K "), "cut labels")
        require(not stream.read().strip(), "bank suffix")
    a = csr_matrix((values, indices, offsets), shape=(n + k, columns), dtype=np.int64)
    a.sort_indices()
    require(a.has_canonical_format, "repeated row coordinate")
    return Bank(sites, base, a, np.array(costs, dtype=np.int64), labels)


def decode(raw, version):
    header, *fields = raw.split()
    count, width = map(int, fields[:2])
    require(header == version and 1 <= count <= 64, "unknown points")
    return np.array(fields[2:], dtype=np.int64).reshape(count, width)


def wire(points):
    return (
        "\n".join(
            [
                f"POINTS2 {len(points)} {points.shape[1]}",
                *(" ".join(map(str, row.tolist())) for row in points),
            ]
        )
        + "\n"
    ).encode()


def seed(bank, folder, target):
    raw = decode((folder / "points.txt").read_bytes(), b"POINTS1")
    require(raw.shape == (16, bank.sites), "historical dimensions")
    p = np.zeros((len(raw), bank.columns), dtype=np.int64)
    p[:, : bank.sites] = raw
    for i, t, v in json.loads((folder / "labels.json").read_bytes()):
        p[:, bank.labels[i, t]] = v
    require(np.all(bank.verify(p) == target), "historical objective")
    return p


def groups(bank):
    """Combine interchangeable site columns and eliminate unused occurrences."""
    t = bank.rows.tocsc()
    classes = defaultdict(list)
    for i in range(bank.columns):
        lo, hi = t.indptr[i : i + 2]
        vals = t.data[lo:hi]
        if not (vals > 0).any():
            continue
        key = (i < bank.sites, t.indices[lo:hi].tobytes(), vals.tobytes())
        classes[key].append(i)
    return list(classes.values())


def feasibility(bank, classes, target, seconds=SEARCH_LIMIT):
    # All rows are integer-scaled. Keep one representative for each identical
    # column of the same role. Numerical conclusions are never accepted as proof.
    reps = np.array([group[0] for group in classes], dtype=np.int32)
    sites = (reps < bank.sites).astype(float)
    goal = target - bank.base
    require(0 <= goal <= WIRE_MAX, "site budget")
    constraints = [
        LinearConstraint(bank.rows[:, reps], bank.rhs, np.inf),
        LinearConstraint(sites, goal, goal),
    ]
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = milp(
            np.zeros(len(reps)),
            integrality=1,
            constraints=constraints,
            options={"threads": 1, "time_limit": seconds},
        )
    if result.x is not None:
        p = np.zeros(bank.columns, dtype=np.int64)
        p[reps] = np.rint(result.x).astype(np.int64)
        if (
            np.all(p >= 0)
            and bank.objective(p[None, :])[0] == target
            and np.all(bank.evaluate(p[None, :]) >= 0)
        ):
            return p, int(result.status)
    return None, int(result.status)


def repair(bank, p):
    """Construct a feasible advisory assignment, possibly at increased cost.

    Incidence rows are monotone on occurrences. Bridge rows can have negative
    occurrences. Restore those last with nonnegative site increments, then
    remove any site mass that is unnecessary. Always recheck the full bank.
    """
    x = p.copy()
    a = bank.rows
    t = a.tocsc()
    degree = np.diff(t.indptr)
    for occurrence in (True, False):
        missing = np.flatnonzero(bank.evaluate(x[None, :])[:, 0] < 0)
        for i in missing:
            lo, hi = a.indptr[i : i + 2]
            cols, coeff = a.indices[lo:hi], a.data[lo:hi]
            deficit = int(bank.rhs[i]) - sum(
                int(v) * int(x[j]) for j, v in zip(cols, coeff, strict=True)
            )
            if deficit <= 0:
                continue
            has_site = bool(np.any((cols < bank.sites) & (coeff > 0)))
            if has_site == occurrence:
                continue
            candidates = [
                ((deficit + int(v) - 1) // int(v), -int(degree[c]), c)
                for c, v in zip(cols, coeff, strict=True)
                if v > 0 and (c >= bank.sites) == occurrence
            ]
            if not candidates:
                return None
            delta, _, column = min(candidates)
            x[column] += delta
    slack = bank.evaluate(x[None, :])[:, 0]
    if np.any(slack < 0):
        return None
    for c in sorted(np.flatnonzero(x[: bank.sites]), key=degree.__getitem__):
        lo, hi = t.indptr[c : c + 2]
        rows, coeff = t.indices[lo:hi], t.data[lo:hi]
        require(np.all(coeff > 0), "negative site factor")
        drop = (slack[rows] // coeff).min(initial=x[c])
        x[c] -= drop
        slack[rows] -= drop * coeff
    bank.verify(x[None, :])
    return x


def variants(bank, classes, first, seed_value):
    """Vary site mass only within exact column classes of the current bank."""
    p = first[0]
    rows = {r.tobytes(): r for r in first}
    rng = np.random.default_rng(seed_value)
    active = [
        (group, int(p[group].sum()))
        for group in classes
        if len(group) > 1 and group[0] < bank.sites and p[group].any()
    ]
    for j in range(32):
        if not active or len(rows) >= 16:
            break
        q = p.copy()
        for group, mass in active:
            q[group] = 0
            size = max(1, len(group) >> (j % 4))
            use = rng.permutation(group)[:size]
            quotient, remainder = divmod(mass, size)
            q[use] = quotient
            q[use[:remainder]] += 1
        rows[q.tobytes()] = q
    return np.array(list(rows.values()), dtype=np.int64)


def regenerate(bank, target, incoming, random_seed):
    live = np.all(bank.evaluate(incoming) >= 0, axis=0)
    classes = groups(bank)
    eligible = incoming[live & (bank.objective(incoming) == target)]
    attempt = None
    if len(eligible):
        kind = "survived"
    else:
        solution, attempt = feasibility(bank, classes, target)
        if solution is not None:
            eligible = solution[None, :]
            kind = "regenerated"
        else:
            candidates = [repair(bank, p) for p in incoming[:2]]
            valid = [x for x in candidates if x is not None]
            if not valid:
                return None, {"kind": "unresolved", "solver_status": attempt}
            best = min(valid, key=lambda x: int(x[: bank.sites].sum()))
            eligible = best[None, :]
            kind = "repaired"
    panel = variants(bank, classes, eligible, random_seed)
    values = bank.verify(panel)
    require(min(values) == max(values) >= target, "invalid restored score")
    return panel, {
        "kind": kind,
        "solver_status": attempt,
        "target_status": "found" if values[0] == target else "unresolved",
        "objective": int(values[0]),
        "columns_after_merge": len(classes),
        "count": len(panel),
        "survivors": int(live.sum()),
    }
