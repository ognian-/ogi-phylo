"""Minimum literal donors under a union of physical products.

One parent partition per problem. Companion choices are independent across
slots of a fixed physical realization. Values are slot-local unsigned IDs.
Targets are complete tracebacks, each of which needs one common label.
Each request needs exposure under at least one of its permitted labels.
The output includes actual donor masks and checked assignment witnesses.
"""

import argparse
import json
from dataclasses import asdict, dataclass
from pathlib import Path


def check(ok, why):
    if not ok:
        raise ValueError(why)


@dataclass(frozen=True)
class Problem:
    installed: tuple  # [label][slot] sorted, nonempty tuple of choices
    requests: tuple = ()  # (slot, value, permitted labels)
    targets: tuple = ()  # (one value per slot, permitted labels)
    # Optional permission mask for writing *additional* edges. Historical
    # choices at each label remain usable as fillers in every donor.
    writable: tuple = ()  # [label][slot] sorted tuple of allowed additional values

    def validate(self):
        check(bool(self.installed) and bool(self.installed[0]), "empty parent")
        n = len(self.installed[0])
        L = len(self.installed)

        def unique(row):
            return (
                all(type(k) is int and 0 <= k < 2**32 for k in row)
                and tuple(sorted(set(row))) == row
            )

        def labels(row):
            check(unique(row) and (not row or row[-1] < L), "bad label list")

        universe = [set() for _ in range(n)]
        for row in self.installed:
            check(len(row) == n, "ragged installation")
            for j, values in enumerate(row):
                check(values and unique(values), "empty or noncanonical slot")
                universe[j].update(values)
        for j, k, h in self.requests:
            check(
                type(j) is int and 0 <= j < n and unique((k,)) and k not in universe[j],
                "bad request",
            )
            universe[j].add(k)
            labels(h)
        for row, h in self.targets:
            check(
                len(row) == n
                and all(type(v) is int and v in universe[j] for j, v in enumerate(row)),
                "unknown target",
            )
            labels(h)
        if self.writable:
            check(len(self.writable) == L, "permission labels")
            for row in self.writable:
                check(
                    len(row) == n
                    and all(
                        unique(v) and set(v) <= universe[j] for j, v in enumerate(row)
                    ),
                    "bad permission",
                )
        return universe

    def wire(self, version=None):
        self.validate()
        check(not self.writable, "wire format has no write restrictions")
        restricted = any(h for _, _, h in self.requests) or any(
            h for _, h in self.targets
        )
        v = version or ("c2" if restricted else "c1")
        check(v == "c2" or (v == "c1" and not restricted), "invalid version")
        rows = [
            (
                v,
                len(self.installed[0]),
                len(self.installed),
                len(self.targets),
                len(self.requests),
            )
        ]
        for label in self.installed:
            rows.extend((len(vs), *vs) for vs in label)

        def suffix(h):
            return (len(h), *h) if v == "c2" else ()

        rows.extend((j, k, *suffix(h)) for j, k, h in self.requests)
        rows.extend((*trace, *suffix(h)) for trace, h in self.targets)
        return "".join(" ".join(map(str, row)) + "\n" for row in rows)


def parse(text):
    words = iter(text.split())

    def natural():
        w = next(words)
        check(w.isascii() and w.isdigit(), "bad number")
        return int(w)

    def vector():
        return tuple(natural() for _ in range(natural()))

    try:
        version = next(words)
        check(version in ("c1", "c2"), "bad version")
        n, L, T, R = [natural() for _ in range(4)]
        check(n and L, "empty problem")
        installed = tuple(tuple(vector() for _ in range(n)) for _ in range(L))

        def labels():
            return vector() if version == "c2" else ()

        requests = tuple((natural(), natural(), labels()) for _ in range(R))
        targets = tuple(
            (tuple(natural() for _ in range(n)), labels()) for _ in range(T)
        )
    except (StopIteration, RuntimeError) as exc:
        raise ValueError("short input") from exc
    check(next(words, None) is None, "trailing input")
    p = Problem(installed, requests, targets)
    p.validate()
    return p


@dataclass(frozen=True)
class Result:
    status: str
    lower: int | None
    upper: int | None
    nodes: int
    donors: tuple = ()
    assignments: tuple = ()
    request_labels: tuple = ()


def verify(p, donors, assignments=None, request_labels=None):
    """Check plan feasibility independently. No claim about its minimality."""
    universe = p.validate()
    active = [[set(v) for v in rows] for rows in p.installed]
    for h, *bits in donors:
        check(
            type(h) is int and 0 <= h < len(active) and len(bits) == len(universe),
            "donor shape",
        )
        for j, k in enumerate(bits):
            check(type(k) is int and k in universe[j], "unknown donor branch")
            check(
                not p.writable or k in p.installed[h][j] or k in p.writable[h][j],
                "forbidden donor branch",
            )
            active[h][j].add(k)

    def witness(items, labels):
        choices = labels or range(len(active))
        candidates = [h for h in choices if all(k in active[h][j] for j, k in items)]
        check(bool(candidates), "no common label")
        return candidates

    a = [witness(tuple(enumerate(t)), hs) for t, hs in p.targets]
    b = [witness(((j, k),), hs) for j, k, hs in p.requests]
    for claimed, eligible in ((assignments, a), (request_labels, b)):
        if claimed is not None:
            check(
                len(claimed) == len(eligible)
                and all(
                    type(h) is int and h in v
                    for h, v in zip(claimed, eligible, strict=True)
                ),
                "bad assignment",
            )
    return tuple(min(v) for v in a), tuple(min(v) for v in b)


def solve(p, node_limit=100000):
    """Bounded branch-and-bound on label choices. At cutoff the greedy
    plan remains a verified upper bound. node_limit=0 is the fast fallback.
    """
    check(type(node_limit) is int and node_limit >= 0, "invalid limit")
    universe = p.validate()
    L, n = len(p.installed), len(universe)
    old = [[set(v) for v in row] for row in p.installed]
    free = [set() for _ in range(n)]
    demands = []

    def add(items, labels):
        options = []
        for h in labels or range(L):
            need = tuple((j, k) for j, k in items if k not in old[h][j])
            if not need:
                return True
            if p.writable and any(k not in p.writable[h][j] for j, k in need):
                continue
            options.append((h, need))
        if not options:
            return False
        demands.append(tuple(options))
        return True

    for target, labels in p.targets:
        if not add(tuple(enumerate(target)), labels):
            return Result("infeasible", None, None, 0)
    for j, k, labels in p.requests:
        if not labels and (not p.writable or all(k in row[j] for row in p.writable)):
            free[j].add(k)
        elif not add(((j, k),), labels):
            return Result("infeasible", None, None, 0)
    demands = sorted(
        set(demands), key=lambda q: (len(q), -min(len(x) for h, x in q), q)
    )
    base = [set() for _ in range(L * n)]

    # Assignment states track only missing obligations. One donor writes one
    # choice per slot. Max label load and per-slot total load give two
    # simultaneous lower bounds, tight after all label assignments.
    def cost(state):
        widths = [0] * L
        aggregate = 0
        for j in range(n):
            residual = free[j].copy()
            filled = 0
            for h in range(L):
                v = state[h * n + j]
                widths[h] = max(widths[h], len(v))
                residual.difference_update(v)
                filled += len(v)
            aggregate = max(aggregate, filled + len(residual))
        return max(aggregate, sum(widths)), widths

    def extend(state, h, items):
        next_state = state.copy()
        for j, k in items:
            idx = h * n + j
            if k not in state[idx]:
                next_state[idx] = state[idx] | {k}
        return next_state

    def branches(state, row):
        for h, need in row:
            if all(k in state[h * n + j] for j, k in need):
                return [(cost(state)[0], 0, h, state)]
        candidates = []
        for h, need in row:
            nxt = extend(state, h, need)
            candidates.append(
                (cost(nxt)[0], sum(k not in state[h * n + j] for j, k in need), h, nxt)
            )
        return sorted(candidates)

    # Every feasible new request needs its own donor at the requested slot.
    lower = max([0] + [sum(j == s for j, _, _ in p.requests) for s in range(n)])
    state = base
    variable = []
    for d in demands:
        if len(d) == 1:
            state = extend(state, *d[0])
        else:
            variable.append(d)
    root = state
    lower = max(lower, cost(root)[0])
    for d in variable:
        state = branches(state, d)[0][-1]
    best = state
    upper = cost(best)[0]
    nodes = 0
    stack = [(0, root)] if lower < upper else []
    while stack and upper > lower and nodes < node_limit:
        i, state = stack.pop()
        nodes += 1
        value = cost(state)[0]
        if value >= upper:
            continue
        if i == len(variable):
            best, upper = state, value
            continue
        for v, _, _, child in reversed(branches(state, variable[i])):
            if v < upper:
                stack.append((i + 1, child))
    if not stack:
        lower = upper
    # Fill remaining free requests in unused coordinates of the paid rows.
    _, widths = cost(best)
    widths[0] += upper - sum(widths)
    writers = [
        [[h] + [p.installed[h][j][0] for j in range(n)] for _ in range(k)]
        for h, k in enumerate(widths)
    ]
    for j in range(n):
        remaining = free[j].copy()
        room = []
        for h in range(L):
            chosen = sorted(best[h * n + j])
            remaining.difference_update(chosen)
            for i, k in enumerate(chosen):
                writers[h][i][j + 1] = k
            room.extend(writers[h][len(chosen) :])
        check(len(remaining) <= len(room), "construction capacity")
        for i, k in enumerate(sorted(remaining)):
            room[i][j + 1] = k
    donors = tuple(tuple(d) for rows in writers for d in rows)
    a, b = verify(p, donors)
    return Result(
        "exact" if lower == upper else "bounded", lower, upper, nodes, donors, a, b
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--nodes", type=int, default=100000)
    args = parser.parse_args()
    print(json.dumps(asdict(solve(parse(args.input.read_text()), args.nodes))))
