"""Finite donor portfolios with deterministic, action-dependent feedback.

Spend at most k calls. Minimize the expected best terminal score, breaking
ties by expected calls and then given action order. Both expectations are
unnormalized integers with denominator equal to the sum of input weights.
"""

from dataclasses import dataclass
from functools import cache
from itertools import combinations
from operator import index


@dataclass(frozen=True)
class Plan:
    loss: int
    calls: int
    action: int | None = None
    children: tuple = ()


def groups(rows):
    masks = {}
    for i, trace in enumerate(rows):
        masks[trace] = masks.get(trace, 0) | (1 << i)
    return tuple(masks.items())


def indices(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


class Portfolio:
    def __init__(self, weights, rows):
        """rows[scenario][action] is a trajectory ending at the terminal score."""
        weights = tuple(map(index, weights))
        rows = tuple(tuple(tuple(map(index, x)) for x in row) for row in rows)
        if (
            not weights
            or min(weights) <= 0
            or len(weights) != len(rows)
            or not rows[0]
            or any(len(row) != len(rows[0]) for row in rows)
            or any(not x or len(x) != len(rows[0][0]) for row in rows for x in row)
        ):
            raise ValueError("invalid donor menu")
        # Contract scenarios only when their observations on every action
        # agree. A terminal tie can still convey information through its path.
        merged = {}
        for w, row in zip(weights, rows, strict=True):
            merged[row] = merged.get(row, 0) + w
        self.rows = tuple(merged)
        self.w = tuple(merged.values())
        self.mass = sum(self.w)
        self.all = (1 << len(self.rows)) - 1
        self.columns = tuple(zip(*self.rows, strict=True))
        self.terminal = tuple(tuple(x[-1] for x in col) for col in self.columns)
        self.winners = tuple(map(min, zip(*self.terminal, strict=True)))
        self.floor = self.expected(self.winners)
        # Exceed every possible score so stopping without any call loses.
        self.start = 1 + max(map(max, self.terminal))
        self.actions = tuple(
            self.columns.index(col) for col in dict.fromkeys(self.columns)
        )

    def expected(self, values):
        return sum(w * v for w, v in zip(self.w, values, strict=True))

    def fixed(self, cap, greedy=False):
        """Exact open-loop optimum or successive marginal improvement."""
        if cap < 1:
            raise ValueError("call cap")
        if greedy:
            chosen = ()
            best = (self.start,) * len(self.w)
            while len(chosen) < cap:
                candidates = (
                    (tuple(map(min, best, self.terminal[j])), j) for j in self.actions
                )
                nxt, action = min(candidates, key=lambda x: self.expected(x[0]))
                if nxt == best:
                    break
                chosen += (action,)
                best = nxt
            return self.expected(best), self.mass * len(chosen), chosen
        return min(
            (
                self.expected(
                    map(min, zip(*(self.terminal[j] for j in picks), strict=True))
                ),
                self.mass * size,
                picks,
            )
            for size in range(1, min(len(self.actions), cap) + 1)
            for picks in combinations(self.actions, size)
        )

    def adaptive(self, cap, *, terminal=False, greedy=False):
        """Return the contingent policy and number of unique decision states."""
        if cap < 1:
            raise ValueError("call cap")
        split = {
            j: groups(tuple(x[-1:] if terminal else x for x in self.columns[j]))
            for j in self.actions
        }

        @cache
        def weight(mask):
            return sum(self.w[i] for i in indices(mask))

        @cache
        def solve(mask, current, left):
            mass = weight(mask)
            stop = Plan(current * mass, 0)
            if not left or all(current <= self.winners[i] for i in indices(mask)):
                return stop
            # A tried action has one known observation and cannot improve
            # on current. Repeating it is dominated by keeping the call.
            best = stop
            choices = self.actions
            if greedy:

                def immediate(j):
                    return sum(
                        weight(mask & cell) * min(current, key[-1])
                        for key, cell in split[j]
                    )

                choices = (min(choices, key=immediate),)
            for j in choices:
                children = tuple(
                    (key, solve(sub, min(current, key[-1]), left - 1))
                    for key, cell in split[j]
                    if (sub := mask & cell)
                )
                loss = sum(child.loss for _, child in children)
                calls = mass + sum(child.calls for _, child in children)
                if (loss, calls) < (best.loss, best.calls):
                    best = Plan(loss, calls, j, children)
            return best

        plan = solve(self.all, self.start, cap)
        states = solve.cache_info().currsize
        solve.cache_clear()
        weight.cache_clear()
        return plan, states


def dispatch(plan, read, *, terminal=False):
    """Observe one completed action at a time. Reject unpredicted feedback."""
    history = []
    while plan.action is not None:
        if plan.action in history:
            raise ValueError("repeated action")
        trajectory = tuple(read(plan.action))
        history.append(plan.action)
        key = trajectory[-1:] if terminal else trajectory
        try:
            plan = dict(plan.children)[key]
        except KeyError as exc:
            raise ValueError("off-support trajectory") from exc
    return tuple(history)
