"""Audit directed changes on successive, measured Larch3 opportunities.

Run with --test for independent local-block and missingness checks, or
STUDY OUT to extract access histories and conditional discovery diagnostics.
The directed graph uses ordinary regular paths, unit metric and ONE marked
vertex. Its paths are descriptions of quotes, never scored derivations.

Read the stages and curves by ledger ID. A(k) allows up to k missing
alternatives, and margin(k) subtracts the all-root minimum. Motion aligns
advisory named hashes within one receipt. A censored root retains A(0)
but has no response measurements. Contrasts gives the sparse signed prices,
including unavailable transitions. Only shared pairs contribute to motion.
Filters gives late minus early W, its first correction L2, and K at tau=1.
Contexts describes the separate hub-conditioned trial on its own menu.

The summary reports sums within each group. Suffixes _measured and
_nonzero give the available denominator and the count of nonzero values.
A missing denominator means every row has a value. None of these repeated
observations are treated as independent experimental replicates.
"""

import argparse
import csv
import hashlib
import json
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import combinations, permutations
from pathlib import Path

import numpy as np

TAU = 1.0
MAX_CONTACTS = 64
MAX_DEGREE = 24
MAX_PATHS = 1024
MAX_BLOCKS = 32


def check(ok, context):
    if not ok:
        raise ValueError(context)


def reverse(edges):
    return {(y, x) for x, y in edges}


class Graph:
    def __init__(self, arcs):
        self.adj = defaultdict(set)
        self.rev = defaultdict(set)
        for x, y in arcs:
            check(x != y, "nonregular self-loop")
            self.adj[x].add(y)
            self.rev[y].add(x)

    def products(self, v):
        # Upper bound on paths through the marked vertex and on the two
        # same-side fans touched by the radius-two construction.
        inc, out = self.rev[v], self.adj[v]
        return (
            len(inc) * len(out)
            + sum(len(self.rev[x]) for x in inc)
            + sum(len(self.adj[y]) for y in out)
        )


@dataclass
class Block:
    incoming: list
    outgoing: list
    lap: np.ndarray
    raw: np.ndarray
    first: np.ndarray
    filtered: np.ndarray | None

    def entry(self, x, y):
        """From x→v to v→y. Only a *known* absent path may be padded by zero."""
        if x not in self.incoming or y not in self.outgoing:
            return np.zeros(2 + (self.filtered is not None))
        i, j = self.incoming.index(x), self.outgoing.index(y)
        return np.array(
            [a[j, i] for a in (self.raw, self.first, self.filtered) if a is not None]
        )


def side(matrix, adj, v, neighbors):
    # Same-side shortcut faces and the zero-sum subspace for a missing
    # shortcut. Adapted from atg-directed.myNed8cQ/local_blocks.py.
    index = {x: i for i, x in enumerate(neighbors)}
    groups = defaultdict(list)
    for i, x in enumerate(neighbors):
        for z in adj[x]:
            if z != v:
                groups[z].append(i)
    for z, ids in groups.items():
        matrix[ids, ids] += 1
        if z in index:
            j = index[z]
            matrix[j, j] += len(ids)
            matrix[ids, j] -= 1
            matrix[j, ids] -= 1
        else:
            matrix[np.ix_(ids, ids)] -= 1 / len(ids)


def block(g, v, tau=TAU):
    """Build the quotient edge Laplacian and the outgoing/incoming block.

    first is the coefficient of tau. No approximation at tau=1 is assumed.
    Pass tau=None for the raw and first-order controls only.
    """
    incoming, outgoing = sorted(g.rev[v]), sorted(g.adj[v])
    n, k = len(incoming), len(outgoing)
    A, D = np.ones((n, n)), np.ones((k, k))
    W = np.zeros((k, n))
    for i, x in enumerate(incoming):
        for j, y in enumerate(outgoing):
            if x == y:
                weight = -1.0
            elif y in g.adj[x]:
                weight = 0.0
            else:
                weight = 1 / len(g.adj[x] & g.rev[y])
            W[j, i] = weight
            A[i, i] += 1 - weight
            D[j, j] += 1 - weight
    side(A, g.rev, v, incoming)
    side(D, g.adj, v, outgoing)
    L = np.block([[A, -W.T], [-W, D]])
    first = -(D @ W + W @ A)
    filtered = None
    if tau is not None:
        check(tau > 0 and np.isfinite(tau), "bad tau")
        eye = np.eye(n + k)
        filtered = np.linalg.solve(eye + tau * L, eye[:, :n])[n:] / tau
    return Block(incoming, outgoing, L, W, first, filtered)


def projection(vertices, edges, v):
    """Test oracle only. Project path boundaries, independently of the block formula."""
    incident = [(x, v) for x in vertices if (x, v) in edges] + [
        (v, y) for y in vertices if (v, y) in edges
    ]
    index = {e: i for i, e in enumerate(incident)}
    d = np.array([1 if y == v else -1 for _, y in incident], dtype=float)
    lap = np.outer(d, d)
    groups = defaultdict(list)
    for x, z in edges:
        for y in vertices:
            if (z, y) in edges:
                row = np.zeros(len(d))
                for edge, sign in (((z, y), 1), ((x, y), -1), ((x, z), 1)):
                    if edge in index:
                        row[index[edge]] += sign
                groups[x, y].append(row)
    for (x, y), rows in groups.items():
        matrix = np.array(rows)
        if x != y and (x, y) not in edges:
            matrix -= matrix.mean(axis=0)
        lap += matrix.T @ matrix
    return lap


@dataclass
class Prices:
    """Optional prices in one fixed envelope, root or optional hub context."""

    base: int
    gains: dict
    status: dict
    interactions: dict

    @property
    def open(self):
        return {key for key in self.gains if self.status[key] == "missing"}

    def arrows(self):
        eligible = self.open
        return {
            (x, y)
            for (a, b), i in self.interactions.items()
            if i > 0 and a in eligible and b in eligible
            for x, y in ((a, b), (b, a))
            if self.gains[y] == 0
        }


def key(contact):
    return f"{contact['hi']:016x}{contact['lo']:016x}"


def frame(contacts, data):
    """Ignore local marks when matching. A null quote is never a measured zero."""
    check(len(contacts) == len(data["single"]) <= MAX_CONTACTS, "access panel size")
    names = [key(c) for c in contacts]
    count = Counter(names)
    status = {
        u: c["status"] if count[u] == 1 else "ambiguous"
        for u, c in zip(names, contacts, strict=True)
    }
    base = data["curve"][0]
    gains = {}
    for u, price in zip(names, data["single"], strict=True):
        if price is None or status[u] not in ("missing", "present"):
            continue
        check(
            price <= base and (status[u] == "missing" or price == base),
            "invalid optional price",
        )
        gains[u] = base - price
    values = {}
    check(data["priced"] == len(data["pairs"]), "incomplete pair counter")
    for a, b, cost, raw, ab, ba in data["pairs"]:
        check(0 <= a < b < len(names), "pair indices")
        x, y = names[a], names[b]
        if x not in gains or y not in gains:
            continue
        pair = tuple(sorted((x, y)))
        value = base - gains[x] - gains[y] - cost
        check(
            pair not in values
            and int(raw) == value
            and ab == base - gains[x] - cost
            and ba == base - gains[y] - cost
            and min(ab, ba) >= 0,
            "invalid pair quote",
        )
        values[pair] = value
    return Prices(base, gains, status, values)


def contrasts(before, after):
    """Sparse directed audit. Keep every observed arrow or nonzero interaction.

    Each row covers an unordered pair. The two orientations use fixed named
    roles, so ab0 means a→b at the earlier stage. Blanks denote unavailable
    prices. Only rows with shared=true are used for matched differences.
    """
    common = before.open & after.open
    keys = {p for d in (before, after) for p, v in d.interactions.items() if v}
    early, late = before.arrows(), after.arrows()
    for a, b in sorted(keys):
        p = (a, b)
        shared = (
            a in common
            and b in common
            and p in before.interactions
            and p in after.interactions
        )
        fields = {"a": a, "b": b, "shared": shared}
        for t, (data, edges) in enumerate(((before, early), (after, late))):
            i = data.interactions.get(p)
            fields[f"I{t}"] = i
            fields[f"s_a{t}"] = data.gains.get(a)
            fields[f"s_b{t}"] = data.gains.get(b)
            fields[f"ab{t}"] = int(p in edges) if i is not None else None
            fields[f"ba{t}"] = int(p[::-1] in edges) if i is not None else None
        fields["delta_I"] = fields["I1"] - fields["I0"] if shared else None
        yield fields


def motion(before, after):
    """Compare only open, measured endpoints on a common one-to-one basis."""
    common = before.open & after.open
    observed = before.interactions.keys() & after.interactions.keys()
    pairs = {p for p in observed if p[0] in common and p[1] in common}
    previous, current = before.arrows(), after.arrows()
    old = {e for e in previous if tuple(sorted(e)) in pairs}
    new = {e for e in current if tuple(sorted(e)) in pairs}
    known = before.gains.keys() & after.gains.keys()
    rows = {
        "base_change": after.base - before.base,
        "open0": len(before.open),
        "open1": len(after.open),
        "common": len(common),
        "installed": sum(after.status.get(u) == "present" for u in before.open),
        "newly_measured": len(after.gains.keys() - known),
        "lost_measurement": len(before.gains.keys() - known),
        "measured_pairs": len(observed),
        "common_pairs": len(pairs),
        "pair_mask": len(common) * (len(common) - 1) // 2 - len(pairs),
        "single_changes": sum(before.gains[u] != after.gains[u] for u in common),
        "single_abs": sum(abs(after.gains[u] - before.gains[u]) for u in common),
        "single_delta": sum(after.gains[u] - before.gains[u] for u in common),
        "arrows0": len(previous),
        "arrows1": len(current),
        "masked0": len(previous - old),
        "masked1": len(current - new),
        "born": len(new - old),
        "died": len(old - new),
        "persist": len(old & new),
        "absent_both": 2 * len(pairs) - len(old | new),
    }
    # The signed interaction and two conditional gains are the three
    # aligned coordinates of the existing contact comparison. Record all
    # displacements, even on pairs whose arrow indicator never changes.
    changes = set()
    count = fixed = delta = variation = energy = 0
    for p in pairs:
        a, b = p
        d = after.interactions[p] - before.interactions[p]
        ds = after.gains[a] - before.gains[a]
        dt = after.gains[b] - before.gains[b]
        delta += d
        variation += abs(d)
        energy += d * d + (d + ds) ** 2 + (d + dt) ** 2
        if d:
            count += 1
            fixed += not ds and not dt
        if d or ds or dt:
            changes.add(p)
    rows.update(
        interaction_changes=count,
        interaction_only=fixed,
        interaction_delta=delta,
        interaction_abs=variation,
        price_energy=energy,
    )
    return rows, old, new, changes


def layers(common, old, new):
    arcs = {((0, u), (1, u)) for u in common}
    for t, spatial in enumerate((old, new)):
        arcs.update(((t, x), (t, y)) for x, y in spatial)
    return arcs


def square(g, early, late, a, b, cache, tau):
    """Late minus early with unit input at a0 and unit target at b1."""
    values = []
    for active, via in ((early, (0, b)), (late, (1, a))):
        if not active:
            values.append(np.zeros(2 + (tau is not None)))
            continue
        if via not in cache:
            cache[via] = block(g, via, tau)
        values.append(cache[via].entry((0, a), (1, b)))
    return values[1] - values[0]


def temporal(before, after, tau=TAU):
    stats, old, new, changes = motion(before, after)
    common = before.open & after.open
    union = old | new
    neighbors = defaultdict(set)
    for x, y in union:
        neighbors[x].add(y)
        neighbors[y].add(x)
    diff = {e for e in union if tuple(sorted(e)) in changes}
    # A persistent unchanged edge can still see a neighboring change.
    # A changed spatial arc can enter a local block only if at least
    # one endpoint is the marked vertex or adjacent to it.
    altered = {u for e in old ^ new for u in e}
    nearby = altered | {v for u in altered for v in neighbors[u]}
    active = diff | {e for e in union if e[0] in nearby or e[1] in nearby}
    # An isolated unidirectional square already has a closed form.
    # Return edges count separately from extra spatial neighbors.
    multi = {e for e in active if any(len(neighbors[u]) > 1 for u in e)}
    reciprocal = {e for e in active if e[::-1] in union}
    overlap = multi | reciprocal
    stats.update(
        changed=len(diff),
        neighbor_only=len(active - diff),
        overlap=len(overlap),
        multi=len(multi),
        reciprocal=len(reciprocal),
        masked_overlap=len(overlap) if stats["pair_mask"] else 0,
        capped=0,
        evaluated=0,
        blocks=0,
        products=0,
    )
    detail = []
    if not overlap or stats["pair_mask"]:
        return stats, detail
    g = Graph(layers(common, old, new))
    blocks = {}
    for a, b in sorted(overlap):
        early, late = (a, b) in old, (a, b) in new
        mids = set()
        if early:
            mids.add((0, b))
        if late:
            mids.add((1, a))
        fresh = mids - blocks.keys()
        if len(blocks) + len(fresh) > MAX_BLOCKS or any(
            len(g.adj[v]) + len(g.rev[v]) > MAX_DEGREE or g.products(v) > MAX_PATHS
            for v in fresh
        ):
            stats["capped"] += 1
            continue
        values = square(g, early, late, a, b, blocks, tau)
        check(values[0] == int(late) - int(early), "temporal birth/death mismatch")
        stats["evaluated"] += 1
        stats["products"] += sum(g.products(v) for v in fresh)
        # Reversing all edges swaps the roles of the intermediates and
        # transposes each block, so the signed contrast changes sign.
        p = tuple(sorted((a, b)))
        detail.append(
            {
                "a": a,
                "b": b,
                "early": int(early),
                "late": int(late),
                "reverse0": int((b, a) in old),
                "reverse1": int((b, a) in new),
                "neighbors": len(neighbors[a] | neighbors[b]) - 2,
                "delta_I": after.interactions[p] - before.interactions[p],
                "W": float(values[0]),
                "L2": float(values[1]),
                "K": None if tau is None else round(float(values[2]), 12),
            }
        )
    stats["blocks"] = len(blocks)
    return stats, detail


def test():
    """Compare direct and projected blocks and verify signs after reversal."""
    vertices = range(4)
    possible = list(permutations(vertices, 2))
    for mask in range(1 << len(possible)):
        arcs = {e for i, e in enumerate(possible) if mask & (1 << i)}
        forward = block(Graph(arcs), 0)
        back = block(Graph(reverse(arcs)), 0)
        lap = projection(vertices, arcs, 0)
        n = len(forward.incoming)
        order = [*range(n, len(lap)), *range(n)]
        for actual, expected in (
            (forward.lap, lap),
            (back.lap, lap[np.ix_(order, order)]),
            (forward.raw, back.raw.T),
            (forward.filtered, back.filtered.T),
            (forward.first, (lap @ lap)[n:, :n]),
            (forward.first, back.first.T),
        ):
            check(np.allclose(actual, expected, rtol=0, atol=1e-10), mask)
    squares = {}
    for early in (0, 1):
        for late in (0, 1):
            old = {("a", "b")} if early else set()
            new = {("a", "b")} if late else set()
            arcs = layers("ab", old, new)
            blocks = {}
            values = square(Graph(arcs), early, late, "a", "b", blocks, TAU)
            raw = [
                blocks[v].raw.item() if v in blocks else 0 for v in ((0, "b"), (1, "a"))
            ]
            filtered = [
                blocks[v].filtered.item() if v in blocks else 0
                for v in ((0, "b"), (1, "a"))
            ]
            check(values[0] == late - early and sum(raw) == min(early + late, 1), raw)
            check(
                np.isclose(3 * values[2], late - early)
                and np.isclose(
                    sum(filtered), 1 / 6 if early + late == 2 else (early + late) / 3
                ),
                filtered,
            )
            squares[f"{early}{late}"] = {"W": raw, "K": filtered}
    for y, pairs, expected in (
        ("A", ("ab", "cd"), (-4, -1 / 15)),
        ("B", ("ac", "bd"), (-3, -3 / 170)),
    ):
        edges = {("x", u) for u in "vab"}
        for u, others in zip("vut", ("abcd", *pairs), strict=True):
            for a in others:
                edges.update(((a, u), (u, a)))
        normal = block(Graph(edges), "v")
        swapped = block(Graph(reverse(edges)), "v")
        signed = normal.entry("x", "a") - normal.entry("a", "x")
        flipped = swapped.entry("x", "a") - swapped.entry("a", "x")
        check(np.allclose(signed, (0, *expected)) and np.allclose(flipped, -signed), y)
    # A new observation, an installation and a zero price are distinct.
    status = dict.fromkeys("abc", "missing")
    zero = Prices(
        10, {"a": 1, "b": 0, "c": 0}, status, {p: 0 for p in combinations("abc", 2)}
    )
    other = Prices(
        10, zero.gains, status, {("a", "b"): 1, ("a", "c"): 0, ("b", "c"): 2}
    )
    stats, items = temporal(zero, other)
    check(
        stats["born"] == 3 and stats["interaction_only"] == 2 and len(items) == 3, stats
    )
    shadow = Prices(10, other.gains, status, {("a", "b"): 0, ("a", "c"): 0})
    counts, masked = temporal(other, shadow)
    check(counts["died"] == 1 and counts["masked0"] == 2 and not masked, counts)
    installed = Prices(10, zero.gains, {**status, "b": "present"}, zero.interactions)
    counts, _ = temporal(other, installed)
    check(
        counts["died"] == 0 and counts["masked0"] == 3 and counts["installed"] == 1,
        counts,
    )
    counts, items = temporal(other, other)
    check(counts["persist"] == 3 and not items, counts)
    flat = dict.fromkeys(status, 0)
    partial = Prices(10, flat, status, {**zero.interactions, ("b", "c"): 1})
    both = Prices(10, flat, status, {**partial.interactions, ("a", "c"): 1})
    counts, items = temporal(partial, both)
    check(counts["neighbor_only"] == 2 and len(items) == 4, "adjacent persistence")
    check(
        any(not d["W"] and np.isclose(d["K"], -1 / 12) for d in items),
        "filtered response on a persistent edge",
    )
    # Reversal exchanges source with target and also reverses time.
    old = {("b", "a"), ("c", "b")}
    new = {("a", "b"), ("b", "a"), ("b", "c")}
    g = Graph(layers("abc", old, new))
    backwards = Graph(layers("abc", reverse(new), reverse(old)))
    for a, b in old | new:
        early, late = (a, b) in old, (a, b) in new
        forward = square(g, early, late, a, b, {}, TAU)
        backward = square(backwards, late, early, b, a, {}, TAU)
        check(np.allclose(forward, -backward), "temporal reversal")
    # Identical observations with permuted local coordinates.
    contacts = [{"hi": 0, "lo": i, "status": "missing", "mark": i} for i in range(2)]
    data = {
        "curve": [10, 9, 7],
        "single": [9, 10],
        "pairs": [[0, 1, 7, "2", 2, 3]],
        "priced": 1,
    }
    first = frame(contacts, data)
    second = frame(
        contacts[::-1], dict(data, single=[10, 9], pairs=[[0, 1, 7, "2", 3, 2]])
    )
    check(first == second and len(first.arrows()) == 1, "remapped identity")
    # Caps must leave raw birth and death counts intact.
    n = MAX_DEGREE + 1
    neutral = Prices(
        10,
        dict.fromkeys(range(n), 0),
        dict.fromkeys(range(n), "missing"),
        dict.fromkeys(combinations(range(n), 2), 0),
    )
    dense = Prices(
        10, neutral.gains, neutral.status, dict.fromkeys(neutral.interactions, 1)
    )
    row, items = temporal(neutral, dense)
    check(row["capped"] == row["born"] == n * (n - 1) and not items, "degree cap")
    print(json.dumps({"graphs": 4096, "squares": squares, "wiring": 2, "masks": "ok"}))


def static(g):
    """Count opportunity paths on the observed graph without claiming co-use."""
    nodes = set(g.adj) | set(g.rev)
    indeg = Counter({v: len(g.rev[v]) for v in nodes})
    outdeg = Counter({v: len(g.adj[v]) for v in nodes})
    two = returns = overlap = one_way = 0
    for v in nodes:
        shared = len(g.rev[v] & g.adj[v])
        two += indeg[v] * outdeg[v] - shared
        returns += shared
        one_way += outdeg[v] - shared
        overlap += len(g.rev[v] | g.adj[v]) >= 2
    return {
        "one_way": one_way,
        "returns": returns,
        "overlap_vertices": overlap,
        "paths": two,
        "max_in": max(indeg.values(), default=0),
        "max_out": max(outdeg.values(), default=0),
    }


def context(event, tau):
    """Local mark IDs do not authorize any temporal matching."""
    q = event["neutral"]
    out = {
        "id": event["id"],
        "snapshot": event["snapshot"],
        "complete": q["complete"],
        "stage_work": event["work"],
        "hub": q["hub"],
        "context_work": q["context_work"],
        "checks": q["checks"],
        "distinct": q["distinct"],
        "local": q["local"],
        "arrows": q["arrow_count"],
        "targets": len(q["targets"]),
        "fallback": q["fallback_total"],
        "total": q["total"],
        "no_hub": q["hub"] is None,
        "winner": q["winner"],
        "improvement": q["fallback_total"] - q["total"]
        if q["complete"] and q["fallback_total"] is not None
        else None,
    }
    out["censored"] = not q["complete"] or q["arrow_count"] != len(q["arrows"])
    out["bounded_menu"] = q["local"] > 24
    if out["censored"] or not q["checks"]:
        return out
    # Positive targets are excluded by definition. Every positive/neutral
    # and neutral/neutral combination on the retained menu was considered.
    edges = set()
    needed = 0
    for a, b, hi, ij, hij in q["arrows"]:
        check(hij < hi and hij <= ij and b in q["targets"] and (a, b) not in edges, q)
        edges.add((a, b))
        needed += hij < ij
    check({b for a, b in edges} == set(q["targets"]), q)
    g = Graph(edges)
    out.update(static(g))
    out.update(hub_required=needed, blocks=0, skips=0)
    # Spatial diagnostic only, evaluated on nonreturn two-step paths.
    for v in sorted(set(g.adj) & set(g.rev)):
        if not g.adj[v] or not g.rev[v] or len(g.adj[v] | g.rev[v]) <= 1:
            continue
        if (
            len(g.adj[v]) + len(g.rev[v]) > MAX_DEGREE
            or g.products(v) > MAX_PATHS
            or out["blocks"] >= MAX_BLOCKS
        ):
            out["skips"] += 1
            continue
        out["blocks"] += 1
        local = block(g, v, tau)
        for x in local.incoming:
            for y in local.outgoing:
                if x == y:
                    continue
                contrast = local.entry(x, y) - local.entry(y, x)
                for name, val in zip(
                    ("W_abs", "L2_abs", "K_abs"), contrast, strict=False
                ):
                    out[name] = out.get(name, 0) + abs(float(val))
    return out


def root_map(snapshot):
    roots = snapshot["roots"]
    counts = Counter(map(key, roots))
    return {key(r): r for r in roots if not r["ambiguous"] and counts[key(r)] == 1}


def winners(snapshot):
    unique = root_map(snapshot)
    ids = {r["root"]: name for name, r in unique.items()}
    return [ids.get(i) for i in snapshot["envelope"]["winners"]]


def catalog(snapshot):
    counts = Counter((hi, lo) for _, hi, lo in snapshot["catalog"])
    return {
        (hi, lo): m is not None
        for m, hi, lo in snapshot["catalog"]
        if counts[hi, lo] == 1
    }


def stage_rows(event, snapshot):
    row = {
        k: event[k]
        for k in (
            "id",
            "stage",
            "round",
            "epoch",
            "generation",
            "snapshot",
            "candidate",
            "work",
            "complete",
            "stop",
            "eligible",
            "prior",
            "marks",
            "roots",
            "screened",
        )
    }
    if not snapshot:
        return row, []
    contacts = snapshot["contacts"]
    envelope = snapshot["envelope"]
    unique = root_map(snapshot)
    winner = winners(snapshot)
    check(
        event["curve"] == envelope["curve"]
        and len(snapshot["roots"]) == event["roots"],
        event,
    )
    states = Counter(c["status"] for c in contacts)
    row.update(
        panel=len(contacts),
        newly=snapshot["newly"],
        ambiguous_roots=len(snapshot["roots"]) - len(unique),
        censored=sum(r["censored"] for r in snapshot["roots"]),
        panel_new=sum(c["new"] is True for c in contacts),
        **{k: states[k] for k in ("present", "missing", "absent", "ambiguous")},
    )
    roots = []
    envelope_positive = set()
    root_positive = set()
    for name, data in [("envelope", envelope), *sorted(unique.items())]:
        prices = frame(contacts, data)
        graph = Graph(prices.arrows())
        positive = {p for p, v in prices.interactions.items() if v > 0}
        if name == "envelope":
            envelope_positive = positive
        else:
            root_positive.update(positive)
        flags = dict(
            scope=name,
            censored=data.get("censored", False),
            new=data.get("new"),
            measured=len(prices.gains),
            open=len(prices.open),
            priced=len(prices.interactions),
            arrows=len(prices.arrows()),
            positive=len(positive),
            interacting=sum(bool(v) for v in prices.interactions.values()),
            **static(graph),
        )
        if data.get("censored", False):
            for name_ in (*static(graph), "arrows", "interacting", "positive"):
                flags[name_] = None
        if "reachable" in data:
            flags.update(
                bound=data["bound"], reachable=sum(r is True for r in data["reachable"])
            )
        curve = data["curve"]
        for k, c in enumerate(curve):
            if k and c is not None:
                check(c <= curve[k - 1], data)
            flags[f"a{k}"] = c
            flags[f"margin{k}"] = c - envelope["curve"][k] if c is not None else None
            if name == "envelope":
                row[f"a{k}"] = c
                row[f"winner{k}"] = winner[k]
                row[f"ties{k}"] = envelope["ties"][k]
        flags["remaining"] = curve[0] - curve[2] if curve[2] is not None else None
        roots.append(flags)
    # Compare only observed positive interactions. Do not assign prices to
    # roots with absent endpoints. The screen may mask otherwise valid roots.
    row["positive"] = len(envelope_positive)
    row["positive_in_root"] = len(envelope_positive & root_positive)
    row["positive_root_only"] = len(root_positive - envelope_positive)
    return row, roots


def transitions(prior, current, tau):
    """Pair only consecutive successful snapshots in one ledger."""
    r0, r1 = root_map(prior), root_map(current)
    u, v = winners(prior), winners(current)
    before, after = catalog(prior), catalog(current)
    names0, names1 = prior["contacts"], current["contacts"]
    base = {
        "root_new": len(r1.keys() - r0.keys()),
        "root_lost": len(r0.keys() - r1.keys()),
        "root_match": len(r0.keys() & r1.keys()),
        "edge_added": len(after.keys() - before.keys()),
        "edge_lost": len(before.keys() - after.keys()),
        "edge_installed": sum(
            before[k] and not after[k] for k in before.keys() & after.keys()
        ),
    }
    for k in range(3):
        base[f"switch{k}"] = (
            int(u[k] != v[k]) if u[k] is not None and v[k] is not None else None
        )
        base[f"novel{k}"] = r1[v[k]]["new"] if v[k] is not None else None
    channels = [("envelope", prior["envelope"], current["envelope"])]
    channels.extend((k, r0[k], r1[k]) for k in sorted(r0.keys() & r1.keys()))
    for name, a, b in channels:
        p0, p1 = frame(names0, a), frame(names1, b)
        suppressed = a.get("censored", False) or b.get("censored", False)
        if suppressed:
            # Unknown is a blank, not an empty graph.
            row, extra, details = {}, [], []
        else:
            row, extra = temporal(p0, p1, tau)
            details = contrasts(p0, p1)
        row.update(scope=name, censored=suppressed)
        if name == "envelope":
            row.update(base)
        for k, (x, y) in enumerate(zip(a["curve"], b["curve"], strict=True)):
            if x is None or y is None:
                continue
            row[f"delta{k}"] = y - x
            row[f"margin_delta{k}"] = (
                y - x - current["envelope"]["curve"][k] + prior["envelope"]["curve"][k]
            )
        yield row, extra, details


def summarize(rows, groups):
    """Report each stage separately. Never pool repeated arms as independent founders."""
    table = defaultdict(list)
    for row in rows:
        key = "/".join(str(row[g]) for g in groups)
        table[key].append(row)
    result = {}
    for key, items in table.items():
        fields = sorted(
            {
                k
                for d in items
                for k, v in d.items()
                if k
                not in {
                    *groups,
                    "id",
                    "from_id",
                    "round",
                    "generation",
                    "epoch",
                    "candidate",
                    "hub",
                }
                and isinstance(v, (int, float))
            }
        )
        agg = {"n": len(items), "founders": len({d["case"] for d in items})}
        for k in fields:
            values = [d[k] for d in items if d.get(k) is not None]
            agg[k] = round(sum(values), 10)
            if len(values) != len(items):
                agg[k + "_measured"] = len(values)
            if k.startswith(("delta", "margin_delta")) or k in (
                "single_changes",
                "interaction_changes",
                "born",
                "died",
                "overlap",
                "interaction_only",
                "overlap_vertices",
                "arrows",
                "paths",
                "remaining",
                "improvement",
                "multi",
                "reciprocal",
            ):
                agg[k + "_nonzero"] = sum(v != 0 for v in values)
        result[key] = agg
    return result


def collect(study, tau, partial=False):
    from directed_trials import ACCESS, digest, read, receipt, validate

    lock = read(study / "run.json")
    plan = validate(study)
    check(
        lock["plan"] == digest(study / "PLAN.json") and lock["cases"] == plan["cases"],
        "study plan",
    )
    arms = ("context", *ACCESS)
    check(set(arms) <= set(lock["arms"]), "missing planned arm")
    tables = {
        k: []
        for k in ("stages", "curves", "motion", "filters", "contexts", "contrasts")
    }
    inputs = hashlib.sha256()

    def pin(path):
        inputs.update(
            (str(path.relative_to(study)) + " " + digest(path) + "\n").encode()
        )

    pin(study / "run.json")
    done = 0
    for case in lock["cases"]:
        for arm in arms:
            dest = study / "runs" / case / arm
            if partial and not (dest / "replay.json").exists():
                continue
            _, events = receipt(dest)
            done += 1
            for name in ("RESULT.json", "LEDGER.jsonl", "replay.json"):
                pin(dest / name)
            ids = {"case": case, "arm": arm}
            prev = None
            for event in events:
                if (
                    arm == "context"
                    and event.get("neutral", {}).get("mode") == "context"
                ):
                    tables["contexts"].append({**ids, **context(event, tau)})
                if event["event"] != "access":
                    continue
                snap = None
                if event["complete"]:
                    trace = event["trace"]
                    check(Path(trace).name == trace, trace)
                    pin(dest / trace)
                    snap = read(dest / trace)
                    check(
                        snap["version"] == 1
                        and snap["scope"] == "advisory"
                        and all(
                            event[k] == snap[k]
                            for k in ("prior", "marks", "screened", "newly")
                        ),
                        dest,
                    )
                stage, roots = stage_rows(event, snap)
                tables["stages"].append({**ids, **stage})
                if not snap:
                    prev = None
                    continue
                base = dict(**ids, id=event["id"], stage=event["stage"])
                for row in roots:
                    channel = "envelope" if row["scope"] == "envelope" else "root"
                    tables["curves"].append({**base, "channel": channel, **row})
                if event["prior"]:
                    check(prev is not None, "missing predecessor")
                    previous, old = prev
                    label = previous["stage"] + "-" + event["stage"]
                    for row, extra, details in transitions(old, snap, tau):
                        channel = "envelope" if row["scope"] == "envelope" else "root"
                        fields = {
                            **base,
                            "from_id": previous["id"],
                            "step": label,
                            "channel": channel,
                        }
                        tables["motion"].append({**fields, **row})
                        for table, values in (
                            ("filters", extra),
                            ("contrasts", details),
                        ):
                            for item in values:
                                tables[table].append(
                                    {**fields, "scope": row["scope"], **item}
                                )
                prev = event, snap
    summary = {
        "study": lock["plan"],
        "binary": lock["tools"]["binary"],
        "inputs": inputs.hexdigest(),
        "files": {k: len(v) for k, v in tables.items()},
        "cases": len(lock["cases"]),
        "arms": arms,
        "expected": len(lock["cases"]) * len(arms),
        "collected": done,
        "tau": tau,
        "max_blocks": MAX_BLOCKS,
        "max_degree": MAX_DEGREE,
        "max_paths": MAX_PATHS,
        "stages": summarize(tables["stages"], ("arm", "stage")),
        "curves": summarize(tables["curves"], ("arm", "stage", "channel")),
        "motion": summarize(tables["motion"], ("arm", "step", "channel")),
        "contexts": summarize(tables["contexts"], ("id",)),
    }
    summary["filters"] = summarize(tables["filters"], ("arm", "step", "channel"))
    return tables, summary


def save(out, tables, summary, verify):
    from io import StringIO

    if not verify:
        out.mkdir(parents=True, exist_ok=False)

    def write(name, data):
        path = out / name
        if verify:
            check(path.read_bytes() == data.encode(), f"mismatch {path}")
        else:
            path.write_bytes(data.encode())

    for name, rows in tables.items():
        stream = StringIO()
        headers = list(dict.fromkeys(k for row in rows for k in row))
        if not headers and name == "filters":
            headers = [
                "case",
                "arm",
                "id",
                "stage",
                "from_id",
                "step",
                "channel",
                "scope",
                "a",
                "b",
                "early",
                "late",
                "reverse0",
                "reverse1",
                "neighbors",
                "delta_I",
                "W",
                "L2",
                "K",
            ]
        writer = csv.DictWriter(
            stream, fieldnames=headers, delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)
        write(name + ".tsv", stream.getvalue())
    write("summary.json", json.dumps(summary, indent=2, sort_keys=True) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", nargs="?", type=Path)
    parser.add_argument("out", nargs="?", type=Path)
    parser.add_argument(
        "--check", action="store_true", help="compare an earlier extract byte for byte"
    )
    parser.add_argument(
        "--partial",
        action="store_true",
        help="development only, include just replayed cases",
    )
    parser.add_argument("--test", action="store_true")
    parser.add_argument("--no-resolvent", action="store_true")
    args = parser.parse_args()
    if args.test:
        test()
        if not args.study and not args.out:
            return
    if not args.study or not args.out:
        parser.error("specify STUDY OUT")
    tables, summary = collect(
        args.study, None if args.no_resolvent else TAU, args.partial
    )
    save(args.out, tables, summary, args.check)
    print(
        json.dumps(
            {k: summary[k] for k in ["inputs", "files", "expected", "collected", "tau"]}
        )
    )


if __name__ == "__main__":
    main()
