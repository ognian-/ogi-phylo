"""Exact bounded contact circuit on a frozen D1 named partition expansion."""

from operator import index
from random import Random
from time import process_time

NODE, VAR, ADD, MUL = range(4)


def coefficient(x, i):
    return index(x.get(i, 0) if isinstance(x, dict) else x[i])


def add(a, b):
    if isinstance(a, tuple):
        return (a[0] + b[0], a[1] + b[1])
    return a + b


def multiply(a, b):
    """Homogeneous dual numbers through degree two.

    Scalars store either a constant or the mixed coefficient. Degree-one
    terms are pairs. Products of total degree above two never reach here.
    """
    if isinstance(a, tuple):
        if isinstance(b, tuple):
            return a[0] * b[1] + a[1] * b[0]
        return a[0] * b, a[1] * b
    if isinstance(b, tuple):
        return a * b[0], a * b[1]
    return a * b


def shape_order(child):
    while isinstance(child, tuple):
        child = child[0]
    return child


def collapse(children):
    # A missing restriction and every degree-one projection are suppressed.
    if not children:
        return None
    if len(children) == 1:
        return children[0]
    return tuple(sorted(children, key=shape_order))


class Circuit:
    """Packed forest with homogeneous gates. A gate has a single marker degree."""

    def __init__(self, degree, max_gates, max_states, max_joins, contacts):
        self.degree = degree
        self.contacts = contacts
        self.max_gates = max_gates
        self.max_states = max_states
        self.max_joins = max_joins
        self.gates = []
        self.variables = {}
        self.count = []
        self.degree_at = []
        self.roots = {}
        self.joins = self.states = self.peak = 0

    def gate(self, op, a, b=-1):
        idx = len(self.gates)
        if idx >= self.max_gates:
            raise RuntimeError("contact circuit gate cap")
        if op == NODE:
            count, d = 1, 0
        elif op == VAR:
            count, d = 1, 1
        elif op == ADD:
            assert self.degree_at[a] == self.degree_at[b]
            count = self.count[a] + self.count[b]
            d = self.degree_at[a]
        else:
            assert op == MUL
            count = self.count[a] * self.count[b]
            d = self.degree_at[a] + self.degree_at[b]
        assert d <= self.degree
        self.gates.append((op, a, b))
        self.count.append(count)
        self.degree_at.append(d)
        return idx

    def put(self, table, key, g):
        if key in table:
            table[key] = self.gate(ADD, table[key], g)
        else:
            if self.states >= self.max_states:
                raise RuntimeError("contact circuit state cap")
            table[key] = g
            self.states += 1
            self.peak = max(self.peak, len(table))

    def mark(self, g, i):
        if i not in self.variables:
            self.variables[i] = self.gate(VAR, i)
        return self.gate(MUL, g, self.variables[i])

    def seal(self, started):
        minima = [None] * (self.degree + 1)
        for d, c, _ in self.roots:
            if minima[d] is None or c < minima[d]:
                minima[d] = c
        self.exact_minima = tuple(minima)
        if minima[0] is None:
            raise ValueError("no unmarked parse")
        for d in range(1, len(minima)):
            if minima[d] is None or minima[d - 1] < minima[d]:
                minima[d] = minima[d - 1]
        self.baseline = minima[0]
        self.minima = tuple(minima)
        self.shapes = tuple(dict.fromkeys(shape for _, _, shape in self.roots))
        self.stats = {
            "gates": len(self.gates),
            "states": self.states,
            "largest_table": self.peak,
            "joins": self.joins,
            "roots": len(self.roots),
            "variables": len(self.variables),
            "max_count_bits": max(self.count).bit_length(),
            "compile_cpu": process_time() - started,
        }
        self.cache = {}

    def weights(self, degree, metric, shape, contrasts):
        if not 0 <= degree <= self.degree:
            raise ValueError("degree outside compiled circuit")
        if metric not in ("weight", "improving", "count", "optimal"):
            raise ValueError("unknown contact statistic")
        for (d, c, s), g in self.roots.items():
            if d != degree or (shape is not None and shape != s):
                continue
            weight = max(0, self.baseline - c)
            if metric == "improving":
                weight = int(weight > 0)
            elif metric == "count":
                weight = 1
            elif metric == "optimal":
                weight = int(c == self.exact_minima[d])
            if contrasts is not None:
                weight *= index(contrasts.get(s, 0))
            if weight:
                yield g, weight

    def live(self, roots):
        """Active cone of a specific weighted output, in topological order."""
        ids = tuple(roots)
        if ids in self.cache:
            return self.cache[ids]
        live = set()
        todo = list(ids)
        while todo:
            g = todo.pop()
            if g in live:
                continue
            live.add(g)
            op, a, b = self.gates[g]
            # A zero-degree subcircuit is its precomputed integer count.
            if self.degree_at[g] and op in (ADD, MUL):
                todo.extend((a, b))
        result = sorted(live)
        if len(self.cache) < 4:
            self.cache[ids] = result
        return result

    def active(self, degree=3, *, metric="weight", shape=None, contrasts=None):
        output = dict(self.weights(degree, metric, shape, contrasts))
        return sorted(
            self.gates[g][1] for g in self.live(output) if self.gates[g][0] == VAR
        )

    def grad(self, u, v, *, metric="weight", shape=None, contrasts=None):
        """Exact mixed coefficient in the gradient. Missing vector keys are zero."""
        seeds = dict(self.weights(3, metric, shape, contrasts))
        if not seeds:
            return {}
        live = self.live(seeds)
        # A homogeneous cubic gate vanishes in the forward pass. Constants
        # already have their exact values from the count circuit.
        vals = [None] * len(self.gates)
        for g in live:
            d = self.degree_at[g]
            if not d:
                vals[g] = self.count[g]
            elif d < 3:
                op, a, b = self.gates[g]
                if op == VAR:
                    vals[g] = coefficient(u, a), coefficient(v, a)
                elif op == ADD:
                    vals[g] = add(vals[a], vals[b])
                else:
                    vals[g] = multiply(vals[a], vals[b])
        adj = [None] * len(self.gates)
        for g, w in seeds.items():
            adj[g] = w
        result = {}
        for g in reversed(live):
            z = adj[g]
            if z is None:
                continue
            op, a, b = self.gates[g]
            if op == VAR:
                if z:
                    result[a] = z
                continue
            for child, other in ((a, b), (b, a)):
                if not self.degree_at[child]:
                    continue
                update = z if op == ADD else multiply(z, vals[other])
                adj[child] = update if adj[child] is None else add(adj[child], update)
        return result

    def gram(self, v, **options):
        """Small-scope exact M-transpose M product via ordered pair slices."""
        result = {}
        for i in self.active(**options):
            vec = self.grad({i: 1}, v, **options)
            for k, value in self.grad({i: 1}, vec, **options).items():
                result[k] = result.get(k, 0) + value
        assert all(z % 2 == 0 for z in result.values())
        return {k: z // 2 for k, z in result.items() if z}

    def signs(self, probes, seed=0, **options):
        """Stream unscaled integral sketches using independent sign vectors."""
        rng = Random(seed)
        variables = sorted(self.variables)
        for _ in range(probes):
            u = {i: rng.choice((-1, 1)) for i in variables}
            v = {i: rng.choice((-1, 1)) for i in variables}
            yield self.grad(u, v, **options)

    def terms(
        self,
        degree=3,
        *,
        metric="weight",
        shape=None,
        contrasts=None,
        max_terms=1_000_000,
    ):
        """Explicit sparse oracle. The total work cap covers intermediate products."""
        seeds = dict(self.weights(degree, metric, shape, contrasts))
        polynomials = {}
        remaining = max_terms
        for g in self.live(seeds):
            op, a, b = self.gates[g]
            if not self.degree_at[g]:
                row = {(): self.count[g]}
                remaining -= 1
            elif op == VAR:
                row = {(a,): 1}
                remaining -= 1
            elif op == ADD:
                remaining -= len(polynomials[a]) + len(polynomials[b])
                if remaining < 0:
                    raise RuntimeError("contact expansion term cap")
                row = polynomials[a].copy()
                for t, n in polynomials[b].items():
                    row[t] = row.get(t, 0) + n
            else:
                remaining -= len(polynomials[a]) * len(polynomials[b])
                if remaining < 0:
                    raise RuntimeError("contact expansion term cap")
                row = {}
                for t, n in polynomials[a].items():
                    for s, m in polynomials[b].items():
                        key = tuple(sorted(t + s))
                        assert len(key) == len(set(key))
                        row[key] = row.get(key, 0) + n * m
            if remaining < 0:
                raise RuntimeError("contact expansion term cap")
            polynomials[g] = row
        result = {}
        for g, w in seeds.items():
            for t, n in polynomials[g].items():
                result[t] = result.get(t, 0) + w * n
        return {t: z for t, z in result.items() if z}

    def inspect(self, contacts, *, shape=None):
        """Exact-use price, multiplicities and one optimal physical preorder."""
        allowed = frozenset(index(i) for i in contacts)
        if any(i < 0 or i >= self.contacts for i in allowed):
            raise ValueError("unknown contact")
        if len(allowed) > self.degree or len(allowed) != len(contacts):
            raise ValueError("expected distinct contacts within degree cap")
        n = len(allowed)
        counts = [0] * len(self.gates)
        for g, (op, a, b) in enumerate(self.gates):
            if self.degree_at[g] > n:
                continue
            if not self.degree_at[g]:
                counts[g] = self.count[g]
            elif op == VAR:
                counts[g] = int(a in allowed)
            elif op == ADD:
                counts[g] = counts[a] + counts[b]
            else:
                counts[g] = counts[a] * counts[b]
        total = improving = weight = 0
        price = best = witness_shape = None
        for (d, c, s), g in self.roots.items():
            if d != n or not counts[g] or (shape is not None and shape != s):
                continue
            total += counts[g]
            if c < self.baseline:
                improving += counts[g]
                weight += (self.baseline - c) * counts[g]
            if price is None or price > c:
                price, best, witness_shape = c, g, s
        nodes = []
        marks = []
        todo = [] if best is None else [best]
        while todo:
            op, a, b = self.gates[todo.pop()]
            if op == NODE:
                nodes.append(a)
            elif op == VAR:
                marks.append(a)
            elif op == ADD:
                todo.append(a if counts[a] else b)
            else:
                todo.extend((b, a))
        if total:
            assert sorted(marks) == sorted(allowed)
            assert len(nodes) == len(set(nodes))
        return {
            "count": total,
            "improving": improving,
            "weight": weight,
            "cost": price,
            "nodes": tuple(nodes),
            "shape": witness_shape,
            "contacts": tuple(sorted(marks)),
        }


def compile_panel(
    menu,
    paid,
    allowed=None,
    *,
    degree=3,
    physical=False,
    anchors=(),
    max_gates=3_000_000,
    max_states=2_000_000,
    max_joins=4_000_000,
):
    """Compile literal physical edges or partition-pooled installed contacts.

    paid is a subset of zero-based originals. anchors are named tip ranks.
    Physical expansion opens every alias pair at each missing named contact.
    """
    started = process_time()
    paid = tuple(paid)
    if len(set(paid)) != len(paid) or any(s < 0 or s >= len(menu.ref) for s in paid):
        raise ValueError("invalid original panel")
    if not 0 <= degree <= 4:
        raise ValueError("degree must be zero through four")
    u = menu.u
    anchors = tuple(anchors)
    if len(set(anchors)) != len(anchors) or not set(anchors) <= set(u.ranks.values()):
        raise ValueError("invalid anchor ranks")
    if allowed is not None:
        allowed = set(allowed)
        if any(m < 0 or m >= len(menu.contact) for m in allowed):
            raise ValueError("unknown contact")
    weights = menu.weights(set(paid))
    sites = tuple(weights)
    mult = tuple(weights.values())
    masks = (1, 2, 4, 8)
    width = len(u.leaves).bit_length()
    field = (1 << width) - 1
    votes = [
        sum(1 << (i * width) for i, b in enumerate(masks) if b & mask)
        for mask in range(16)
    ]
    chart = Circuit(degree, max_gates, max_states, max_joins, len(menu.contact))
    table = {}
    tally = {}

    def winner(code):
        if code not in tally:
            counts = tuple((code >> (i * width)) & field for i in range(4))
            best = max(counts)
            tally[code] = (
                sum(b for b, n in zip(masks, counts, strict=True) if n == best),
                best,
            )
        return tally[code]

    for p in menu.order:
        for v in menu.aliases[p] if physical else (p,):
            node = chart.gate(NODE, v)
            if p not in menu.slots:
                rank = u.ranks[u.leaves[v]]
                leaf = tuple(u.states[v].get(i, menu.ref[i]) for i in sites)
                table[v] = {(0, leaf, 0, rank if rank in anchors else None): node}
                continue
            prefix = {(0, (0,) * len(sites), 0, ()): node}
            for j, slot in enumerate(menu.slots[p]):
                options = {}
                for c, mark in slot:
                    if mark is not None:
                        if allowed is not None and mark not in allowed:
                            continue
                        assert menu.contact[mark] == (p, j, c)
                    for child in menu.aliases[c] if physical else (c,):
                        if physical and mark is None and child not in u.groups[v][j]:
                            continue
                        for (d, m, cost, s), g in table[child].items():
                            if mark is not None:
                                if d == degree:
                                    continue
                                d += 1
                                g = chart.mark(g, mark)
                            chart.put(options, (d, m, cost, s), g)
                choices = [
                    (d, tuple(votes[b] for b in m), cost, sh, g)
                    for (d, m, cost, sh), g in options.items()
                ]
                result = {}
                for (d, counts, cost, shape), g in prefix.items():
                    for extra, signals, q, sh, h in choices:
                        chart.joins += 1
                        if chart.joins > chart.max_joins:
                            raise RuntimeError("contact circuit join cap")
                        if d + extra > degree:
                            continue
                        key = (
                            d + extra,
                            tuple(a + b for a, b in zip(counts, signals, strict=True)),
                            cost + q,
                            shape if sh is None else (*shape, sh),
                        )
                        chart.put(result, key, chart.gate(MUL, g, h))
                prefix = result
            out = {}
            for (d, counts, cost, shape), g in prefix.items():
                replies = tuple(winner(code) for code in counts)
                m = tuple(b for b, _ in replies)
                q = cost + sum(
                    w * (len(menu.slots[p]) - n)
                    for w, (_, n) in zip(mult, replies, strict=True)
                )
                chart.put(out, (d, m, q, collapse(shape)), g)
            table[v] = out
    for v in sorted(u.roots) if physical else menu.tops:
        for (d, m, cost, shape), g in table[v].items():
            total = cost + sum(
                weights[i] for i, b in zip(sites, m, strict=True) if not b & menu.ref[i]
            )
            chart.put(chart.roots, (d, total, shape), g)
    chart.seal(started)
    return chart


def scan(menu):
    """Frozen one-site controls selected by the number of changes on F."""
    from collections import Counter

    from d1_contacts import SOURCES
    from paired_clades import decode

    _, _, _, _, _, _, children, states = decode(SOURCES[0])
    price = Counter()
    for p, slots in children.items():
        for options in slots.values():
            (v,) = options
            above, below = states[p], states[v]
            for i in above.keys() | below.keys():
                if above.get(i) != below.get(i):
                    price[i] += 1
    assert sum(price.values()) == 59416
    sites = sorted(price, key=lambda i: (-price[i], i))[:12]
    rows = []
    for panel in [(s,) for s in sites] + [sites[:n] for n in (2, 4, 8)]:
        row = {"sites": [i + 1 for i in panel], "founder": sum(price[i] for i in panel)}
        start = process_time()
        try:
            model = compile_panel(menu, panel)
            row.update(minima=model.minima, active=len(model.active()), **model.stats)
            del model
        except RuntimeError as err:
            row["unresolved"] = str(err)
        row["cpu"] = process_time() - start
        rows.append(row)
        print(row, flush=True)
    return rows


def verify_trace(menu, row, site, physical):
    """Check all slots and score the chosen literal independently by Sankoff."""
    u = menu.u
    pending = [None]
    children = {}
    marks = []
    for node in row["nodes"]:
        edge = pending.pop()
        if edge is None:
            assert node in (u.roots if physical else menu.tops)
        else:
            p, j = edge
            c = u.cover[node]
            assert u.partitions[p][j] == c
            slot = dict(menu.slots[menu.canon[p]][j])
            mark = slot[menu.canon[node]]
            if mark is not None:
                marks.append(mark)
            elif physical:
                assert node in u.groups[p][j]
            children[p].append(node)
        assert node not in children
        children[node] = []
        pending.extend((node, j) for j in reversed(range(len(u.groups.get(node, ())))))
    assert not pending and set(u.leaves) <= children.keys()
    assert tuple(sorted(marks)) == row["contacts"]
    bases = (1, 2, 4, 8)
    costs = {}
    for v in reversed(children):
        if v in u.leaves:
            obs = u.states[v].get(site, menu.ref[site])
            costs[v] = [int(obs != a) for a in bases]
        else:
            local = [sum(costs[c][i] for c in children[v]) for i in range(4)]
            bound = min(local) + 1
            costs[v] = [min(q, bound) for q in local]
    assert costs[row["nodes"][0]][bases.index(menu.ref[site])] == row["cost"]
    return children


def grade_traces(menu, folder):
    """Rebuild the chosen parses only after both pilot arms have been sealed."""
    import json
    from hashlib import sha256

    from d1_contacts import ARCHIVE, DIGESTS, digest
    from d1_grade import value
    from d1_pivots import read
    from paired_clades import join

    weights = menu.weights(range(len(menu.ref)))
    path = ARCHIVE / "atg-d1.tuyBgAhJ/frontier-3.json"
    scores = read(path, 3)
    receipts = []
    for physical, name in enumerate(("named.json", "physical.json")):
        pilot = folder / name
        data = json.loads(pilot.read_text())
        assert tuple(data["inputs"]) == DIGESTS
        report = data["result"]
        assert physical == report["physical"]
        site = report["site"] - 1
        model = compile_panel(
            menu, [site], physical=bool(physical), anchors=report["anchors"]
        )
        for marks in sorted({tuple(r["marks"]) for r in report["offers"].values()}):
            row = model.inspect(marks)
            assert row["weight"] == next(
                r["weight"] for r in report["checked"] if tuple(r["requested"]) == marks
            )
            tree = verify_trace(menu, row, site, bool(physical))
            states = {}
            for v, children in reversed(tree.items()):
                if children:
                    m, c, *_ = join(
                        [states.pop(k) for k in children], menu.ref, weights
                    )
                    states[v] = (m, c)
                else:
                    m = tuple(
                        sorted(
                            (i, b) for i, b in menu.u.states[v].items() if i in weights
                        )
                    )
                    states[v] = (m, 0)
            (root,) = states.values()
            masks, internal = root
            ua = sum(weights[i] for i, b in masks if not b & menu.ref[i])
            total = internal + ua
            assert total >= value(scores, marks)
            receipts.append(
                {
                    "pilot": digest(pilot),
                    "marks": marks,
                    "physical": bool(physical),
                    "preorder_sha256": sha256(
                        json.dumps(row["nodes"]).encode()
                    ).hexdigest(),
                    "score": total,
                    "ua": ua,
                    "named_enabled_minimum": value(scores, marks),
                }
            )
            print(
                name,
                marks,
                "whole trace",
                total,
                "UA",
                ua,
                "named enabled",
                value(scores, marks),
                flush=True,
            )
        del model
    return {"frontier": digest(path), "traces": receipts}


def spectrum(model, probes):
    """Use one binary scale before converting the integral sketch to floats."""
    import numpy as np

    if probes < 4:
        raise ValueError("use at least four probes")
    samples = list(model.signs(probes, 417))
    ids = sorted(model.variables)
    shift = max(abs(n).bit_length() for row in samples for n in row.values())
    scale = 1 << shift
    matrix = np.asarray([[row.get(i, 0) / scale for row in samples] for i in ids])

    def leader(x):
        eig, vectors = np.linalg.eigh(x.T @ x)
        keep = (eig > 0) & (eig >= eig[-2] - eig[-1] * 1e-10)
        values = ((x @ vectors[:, keep]) ** 2).sum(axis=1)
        return {
            "contact": ids[int(values.argmax())],
            "rank": int(keep.sum()),
            "retained_energy": float(eig[keep].sum() / eig.sum()),
        }

    return {
        "seed": 417,
        "scale_bits": shift,
        "probes": probes,
        "squared_norms": (matrix**2).sum(axis=0).tolist(),
        "full": leader(matrix),
        "even": leader(matrix[:, ::2]),
        "odd": leader(matrix[:, 1::2]),
    }


def probe(menu, site, physical, probes):
    """Decode legal triples on one Startmat pilot. The discovery labels stay sealed."""
    from itertools import combinations
    from resource import RUSAGE_SELF, getrusage

    u = menu.u
    anchors = min(
        c
        for c, ids in u.by_cover.items()
        if len(c) == 3 and len({u.partitions[v] for v in ids}) >= 2
    )
    start = process_time()
    plain = compile_panel(menu, [site], physical=physical)
    ones = dict.fromkeys(plain.variables, 1)
    direct = plain.grad(ones, ones)
    minima = plain.minima
    standard = plain.stats
    del plain
    if not direct:
        return {
            "site": site + 1,
            "physical": physical,
            "unconditional": standard,
            "minima": minima,
            "active": 0,
            "offers": {},
            "probe_cpu": process_time() - start,
            "peak_kib": getrusage(RUSAGE_SELF).ru_maxrss,
        }
    model = compile_panel(menu, [site], physical=physical, anchors=anchors)
    assert model.minima == minima
    print("compiled", model.stats, "minima", minima, "shapes", model.shapes, flush=True)
    total = sum(model.count[g] * w for g, w in model.weights(3, "weight", None, None))
    assert sum(direct.values()) == 6 * total
    slices = {s: model.grad(ones, ones, shape=s) for s in model.shapes}
    for i in model.variables:
        assert direct.get(i, 0) == sum(g.get(i, 0) for g in slices.values())
    contrasts = {s: (-1) ** j for j, s in enumerate(model.shapes)}
    signed = model.grad(ones, ones, contrasts=contrasts)
    for i in model.variables:
        assert signed.get(i, 0) == sum(
            contrasts[s] * g.get(i, 0) for s, g in slices.items()
        )
    print(
        "contractions",
        len(direct),
        "active. Shape slices and contrasts agree",
        flush=True,
    )
    before = process_time()
    sketch = spectrum(model, probes)
    sketch["cpu"] = process_time() - before

    def top(scores):
        return min(scores, key=lambda i: (-scores[i], i))

    leaders = {
        "degree": top(direct),
        "sketch": sketch["full"]["contact"],
        "optimal": top(model.grad(ones, ones, metric="optimal")),
    }
    offers = {}
    checked = {}
    for label, i in leaders.items():
        metric = "optimal" if label == "optimal" else "weight"
        j = top(model.grad({i: 1}, ones, metric=metric))
        third = model.grad({i: 1}, {j: 1}, metric=metric)
        k = top(third)
        marks = tuple(sorted((i, j, k)))
        assert len(set(marks)) == 3
        for d in range(4):
            for s in combinations(marks, d):
                if s not in checked:
                    row = model.inspect(s)
                    if row["count"]:
                        verify_trace(menu, row, site, physical)
                    checked[s] = {k: v for k, v in row.items() if k != "nodes"}
        grade = checked[marks]
        proper = min(
            row["cost"]
            for s, row in checked.items()
            if len(s) < 3 and set(s) <= set(marks) and row["count"]
        )
        if metric == "optimal":
            assert grade["cost"] == model.exact_minima[3]
        else:
            assert third[k] == grade["weight"]
        offers[label] = {
            "leader": i,
            "marks": marks,
            "cost": grade["cost"],
            "best_proper": proper,
        }
        print(label, offers[label], flush=True)
    return {
        "site": site + 1,
        "physical": physical,
        "anchors": anchors,
        "unconditional": standard,
        "conditioned": model.stats,
        "minima": minima,
        "exact_minima": model.exact_minima,
        "shapes": [
            {"shape": s, "weight": sum(g.values()) // 6} for s, g in slices.items()
        ],
        "weight": total,
        "active": len(direct),
        "sketch": sketch,
        "offers": offers,
        "checked": [{"requested": s, **row} for s, row in sorted(checked.items())],
        "probe_cpu": process_time() - start,
        "peak_kib": getrusage(RUSAGE_SELF).ru_maxrss,
    }


if __name__ == "__main__":
    import argparse
    from pathlib import Path

    from d1_contacts import DIGESTS, Menu, dump, load

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--site", type=int, help="one-based original. Omit for the founder-cost scan"
    )
    parser.add_argument("--physical", action="store_true")
    parser.add_argument(
        "--grade", type=Path, help="folder with both sealed site proposals"
    )
    parser.add_argument("--probes", type=int, default=12)
    args = parser.parse_args()
    if args.physical and args.site is None:
        parser.error("physical replay needs --site")
    start = process_time()
    menu = Menu(load())
    setup = process_time() - start
    if args.grade is not None:
        outcome = grade_traces(menu, args.grade)
    elif args.site is None:
        outcome = scan(menu)
    else:
        outcome = probe(menu, args.site - 1, args.physical, args.probes)
    dump(args.out, {"inputs": DIGESTS, "setup_cpu": setup, "result": outcome})
