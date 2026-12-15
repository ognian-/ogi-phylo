"""Audit directed access sidecars on small, finite named grammars.

    python3 -B docs/atg/directed_oracle.py STUDY --workers 2 --out NEW_DIR
    python3 -B docs/atg/directed_oracle.py RUN

Expand every coherent derivation. Use independent four-state Sankoff prices,
including the reference edge. Compare absolute root and envelope prices,
supports, tie counts, contact histories, transitions and selected repairs.
Check the optional screen on the full menu, including derivations using
more than two missing contacts. The initial discovery controls also test
the protected positive prefix and conditional arrows. No global proof
or forced-contact exclusion follows from these local checks.

Rows count repeated stages and arms. "trees" counts full derivations over
each completed access call, "priced" counts all checked panel pairs in the
envelope and uncensored roots. "missing" counts tracked missing contacts,
"all_marks" counts the full catalog of missing contacts and is the
denominator for "pruned" in a screened arm. "beyond_pair" counts calls for which the
fully open minimum beats the degree-two minimum. "tied" counts degrees
with several minimizing roots. "fallback" counts protected quotes and
"protected_win" includes ties kept by the protected quote. Replay checks
bind supplied receipts to results, without re-executing the proof engine.
"""

import argparse
import contextlib
import csv
import io
import json
import os
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from math import prod
from pathlib import Path

os.environ["OPENBLAS_NUM_THREADS"] = "1"
import numpy as np
from expand_generated import digest, native, parse_tree, require
from rank_oracle import fields, read
from retention_frozen import MASK, menu_for, mix
from wait_oracle import panel_price, panels, select_hub
from wait_watch import catalog, reachable, relaxed


def rule_key(parts):
    """Fingerprint a tuple of slots labelled by their sorted terminal ranks."""

    def word(seed):
        tags = sum(
            mix((sum(mix(i ^ seed) for i in slot) & MASK) ^ (0x534C4F54 << 32))
            for slot in parts
        )
        return mix((tags & MASK) ^ len(parts) ^ (0x52554C45 << 32))

    return word(0x243F6A8885A308D3), word(0xA4093822299F31D0)


def optional(prices, marks):
    """Opening a permission does not require using it."""
    if len(marks) <= 2:
        return min(
            prices.get(tuple(sorted(marks)), prices[()]),
            prices[()],
            *(prices.get((m,), prices[()]) for m in marks),
        )
    return min(
        prices.get(s, prices[()])
        for n in range(len(marks) + 1)
        for s in combinations(sorted(marks), n)
    )


class Exact:
    """One row per derivation, with a vector of prices for each parent base."""

    def __init__(self, paths):
        with contextlib.redirect_stdout(io.StringIO()):
            m = self.menu = menu_for(paths)
        self.edges, self.tokens = catalog(m)
        self.marks = range(len(m.contact))
        self.top = {m.rank[p]: p for p in sorted(m.tops, key=m.rank.get)}
        self.names = {r: rule_key(m.u.partitions[p]) for r, p in self.top.items()}
        require(
            len(set(self.names.values())) == len(self.top), "ambiguous root identity"
        )
        self.roots = {}
        self.exact = {}
        self.ua = defaultdict(set)
        self.reach = {}
        self.trees = 0
        sites = [g[0] for g in m.patterns]
        weights = np.array([len(g) for g in m.patterns], dtype=np.int64)
        dna = np.array([1, 2, 4, 8])[:, None]
        ref = np.array([m.ref[i] for i in sites])
        stem = (dna != ref).astype(np.int32)
        data = {}
        for p in m.order:
            if p not in m.slots:
                seq = [m.u.states[p].get(i, m.ref[i]) for i in sites]
                data[p] = [()], (dna != seq).astype(np.int32)[None, :, :]
                continue
            n = prod(sum(len(data[c][0]) for c, _ in group) for group in m.slots[p])
            require(n * len(sites) <= 8_000_000, "menu too large for exhaustive oracle")
            supports = [()]
            costs = np.zeros((1, 4, len(sites)), dtype=np.int32)
            for group in m.slots[p]:
                rights = [
                    s if k is None else (*s, k) for c, k in group for s in data[c][0]
                ]
                vectors = np.concatenate([data[c][1] for c, _ in group])
                supports = [a + b for a in supports for b in rights]
                costs = (costs[:, None] + vectors[None, :]).reshape(-1, 4, len(sites))
            low = costs.min(axis=1)
            if p not in m.tops:
                data[p] = supports, np.minimum(costs, low[:, None, :] + 1)
                continue
            r = m.rank[p]
            scores = self.roots[r] = {}
            self.trees += len(supports)
            # Charge the UA edge after selecting one coherent derivation.
            total = (costs + stem).min(axis=1)
            for support, cost, ua in zip(
                supports, total @ weights, (total - low) @ weights, strict=True
            ):
                s = tuple(sorted(support))
                v = int(cost)
                require(len(set(s)) == len(s), "repeated contact")
                scores[s] = min(scores.get(s, v), v)
                self.exact[s] = min(self.exact.get(s, v), v)
                self.ua[r, s, v].add(int(ua))
            nodes = {p}
            for parent in reversed(m.order):
                if parent in nodes:
                    nodes.update(
                        c for group in m.slots.get(parent, ()) for c, _ in group
                    )
            self.reach[r] = {m.u.partitions[v] for v in nodes}
        self.base = self.exact[()]
        self.curve = {r: self.prices(r) for r in self.roots}
        self.envelope = [min(vals) for vals in zip(*self.curve.values(), strict=True)]
        self.open = min(self.exact.values())

    def cost(self, *marks):
        return optional(self.exact, marks)

    def prices(self, r):
        return [
            min((v, len(s), s, r) for s, v in self.roots[r].items() if len(s) <= k)
            for k in range(3)
        ]

    def selected(self, mode, new, incumbent):
        if mode == "observe":
            return None
        if mode == "new":
            best = min(
                (
                    (v, 1, s, r)
                    for r, rows in self.roots.items()
                    for s, v in rows.items()
                    if len(s) == 1 and s[0] in new
                ),
                default=None,
            )
        else:
            best = self.envelope[{"single": 1, "pair": 2}[mode]]
        if best and best[0] < min(self.base, incumbent):
            return best
        return None

    def screen(self, trace, threshold):
        """Check the relaxation on each root and the removed marks on every tree."""
        m = self.menu
        bounds, keep, visits = relaxed(m, threshold)
        live = [r for r in m.tops if bounds[r] < threshold]
        dead = set(self.marks) - keep
        require(self.base <= threshold, "screen threshold below unmarked optimum")
        patterns = len(m.patterns)
        inside = len(self.edges) * patterns
        require(trace["inside"] in (inside, inside * (1 + len(live))), "inside visits")
        fields(
            trace,
            {
                "patterns": patterns,
                "outside": visits * patterns if self.marks else 0,
                "threshold": threshold,
                "roots": len(self.roots),
                "live_roots": len(live),
                "marks": len(self.marks),
                "reachable": len(reachable(m, live)),
                "survivors": len(keep),
            },
            "screen",
        )
        for r, rows in self.roots.items():
            require(
                bounds[self.top[r]] <= min(rows.values()), "invalid relaxed root bound"
            )
            for s, v in rows.items():
                require(
                    v >= threshold or dead.isdisjoint(s),
                    "screen removed a possible strict improvement",
                )
        require(
            min(v for s, v in self.exact.items() if dead.isdisjoint(s)) == self.open,
            "screen changed the all-open optimum",
        )
        return bounds, dead

    def emit_prices(self, trace, panel, root=None, censored=False):
        scores = self.exact if root is None else self.roots[root]
        choices = self.envelope if root is None else self.curve[root]
        curve = [v for v, *_ in choices]
        supports = [list(s) for _, _, s, _ in choices]
        single = [None] * len(panel)
        pairs = []
        if censored:
            curve[1:] = supports[1:] = [None, None]
        else:
            for i, rights in enumerate(panel):
                if rights is not None:
                    single[i] = optional(scores, rights)
            for i, j in combinations(
                [i for i, v in enumerate(single) if v is not None], 2
            ):
                cab = optional(scores, panel[i] | panel[j])
                pairs.append(
                    [
                        i,
                        j,
                        cab,
                        str(single[i] + single[j] - cab - scores[()]),
                        single[i] - cab,
                        single[j] - cab,
                    ]
                )
        fields(
            trace,
            {
                "curve": curve,
                "supports": supports,
                "single": single,
                "priced": len(pairs),
            },
            ("prices", root),
        )
        require(trace["pairs"] == pairs, ("conditional pairs", root))
        return len(pairs)


def conditional(o, h, kept, local):
    """Check all ordinary and conditional corners, including colliding slots."""
    ids = o.menu.contact
    voters = [i for i in kept if ids[i][0] == ids[h][0]]
    zeros = local[:24]
    heads = defaultdict(int)
    arrows = []
    distinct = checks = 0
    for i in voters + zeros:
        for j in zeros:
            if i in zeros and i >= j:
                continue
            checks += 1
            v, raw, cost = o.cost(h, i), o.cost(i, j), o.cost(h, i, j)
            if len({ids[x][:2] for x in (h, i, j)}) == 3:
                distinct += 1
            else:
                require(cost == min(v, raw), "collision reduced an optional price")
            if cost < v:
                for a, b in [(i, j), (j, i)] if i in zeros else [(i, j)]:
                    arrows.append([a, b, v, raw, cost])
                    heads[b] = max(heads[b], v - cost)
    targets = sorted(heads, key=lambda x: (-heads[x], x))
    return {
        "local": len(local),
        "checks": checks,
        "distinct": distinct,
        "arrow_count": len(arrows),
        "arrows": arrows[:32],
        "targets": targets,
    }


def neutral(o, e, settings):
    """Check full-menu prices of each completed action, even after a later cap."""
    q = e["neutral"]
    mode, cap, ids = settings["neutral_mode"], settings["neutral_panel"], o.menu.contact
    fields(
        q,
        {
            "mode": mode,
            "work": sum(q[k] for k in ("panel_work", "selection_work", "triple_work")),
        },
        "neutral charge",
    )
    require(
        q["work"] == e["discovery_work"]
        and q.get("fallback_work", 0) <= q["panel_work"]
        and q.get("context_work", 0) <= q["selection_work"],
        "neutral work split",
    )
    protected = mode in ("parent", "context")
    best = o.envelope[2][0]
    h = select_hub(o)
    if q["base_total"] is None:
        require(not e["complete"] and not q["complete"], "missing base price")
        return {"fallback": None, "checks": 0, "arrows": 0}
    fields(e, {"marks": len(o.marks), "baseline": o.base}, "neutral basis")
    require(q["base_total"] == best, "incorrect degree-two winner")
    seed = settings["seed"]
    pos, _, zero = panels(o, ids, h, cap, "positive", seed)
    hit = q["complete"] or q["panel_total"] is not None
    if hit or q.get("fallback_total") is not None:
        fields(
            q,
            {
                "hub": h,
                "hub_cost": None if h is None else o.cost(h),
                "votes": len(o.marks) - len(zero) - 1 if h is not None else 0,
                "lift": sum(
                    max(0, o.cost(h) + o.cost(i) - o.cost(h, i) - o.base)
                    for i in o.marks
                    if i != h
                )
                if h is not None
                else 0,
            },
            "hub",
        )
    if protected and (hit or q["fallback_total"] is not None):
        fields(
            q, {"fallback": pos, "fallback_total": panel_price(o, h, pos)}, "fallback"
        )
    if hit:
        kept, reserved, _ = panels(
            o, ids, h, cap, mode if not protected else "slots", seed
        )
        local = [i for i in zero if ids[i][0] == ids[h][0]]
        if mode == "parent":
            kept = pos
            occupied = {ids[i][:2] for i in kept}
            reps = []
            for i in sorted(local, key=lambda i: (ids[i][:2] in occupied, i)):
                if ids[i][:2] != ids[h][:2] and all(
                    ids[j][:2] != ids[i][:2] for j in reps
                ):
                    reps.append(i)
            reserved = list(dict.fromkeys(reps[:2] + local))[: cap - len(kept)]
        elif mode == "context":
            corners = conditional(o, h, kept, local)
            fields(q, corners, "conditional arrows")
            reserved = list(dict.fromkeys(corners["targets"] + reserved))[
                : len(reserved)
            ]
        fields(
            q,
            {
                "positive": len(kept),
                "zero": len(reserved),
                "panel": kept + reserved,
                "panel_total": panel_price(o, h, kept + reserved),
            },
            "discovery panel",
        )
    winner, index = "base", None
    for option in ("fallback", "panel"):
        v = q.get(option + "_total")
        if v is not None and v < best:
            winner, best = option, v
    for i, (a, b, c, v) in enumerate(q["trials"]):
        require(v == o.cost(a, b, c), "flat triple price")
        if v < best:
            winner, index, best = "triple", i, v
    fields(
        q, {"total": best, "winner": winner, "triple": index}, "discovery tie or winner"
    )
    marks = tuple(q["marks"])
    require(o.exact[marks] == best, "winning support")
    if winner in ("fallback", "panel"):
        require(
            set(marks) <= {h, *q[winner]} and len(set(marks) - {h}) <= 3,
            "panel support",
        )
    elif winner == "triple":
        require(marks == tuple(q["trials"][index][:3]), "triple support")
    else:
        require(len(marks) <= 2, "base support")
    if e["complete"]:
        fields(
            e,
            {
                "verified": best < e["incumbent"],
                "total": best if best < e["incumbent"] else None,
            },
            "discovery publication",
        )
    return {
        "fallback": q.get("fallback_total"),
        "checks": q.get("checks", 0),
        "arrows": q.get("arrow_count", 0),
    }


def winner_tree(o, path, trace):
    """Check the selected root, marks, observations and literal with the UA edge."""
    tree = native(path)
    leaves, children, ua, total, edge = parse_tree(tree, literal=True)
    m = o.menu
    require(
        tree.reference == m.u.identity[1]
        and leaves
        == {
            name: tuple((i + 1, b) for i, b in sorted(m.u.states[p].items()))
            for p, name in m.u.leaves.items()
        },
        "changed witness observations",
    )
    rules = {m.u.partitions[v]: v for v in m.slots}
    installed = {
        (p, m.u.cover[c], c): k
        for p, slots in m.slots.items()
        for slot in slots
        for c, k in slot
    }
    terminal = {name: v for v, name in m.u.leaves.items()}
    marks = []

    def visit(v):
        if not children[v]:
            return terminal[tree.names[v]]
        kids = list(map(visit, children[v]))
        parent = rules[tuple(sorted(m.u.cover[c] for c in kids))]
        for c in kids:
            mark = installed[parent, m.u.cover[c], c]
            if mark is not None:
                marks.append(mark)
        return parent

    root = m.rank[visit(children[ua][0])]
    require(
        edge in o.ua[root, tuple(sorted(marks)), total], "wrong witness UA or support"
    )
    fields(
        trace,
        {"total": total, "ua": edge, "root": root, "marks": sorted(marks)},
        "published tree",
    )


def access(dest, e, s, o, prior, stats):
    """Match optional prices and carry identities forward across local renumbering."""
    fields(
        e,
        {
            "trace": f"access-{e['id']:06d}.json",
            "roots": len(o.roots),
            "marks": len(o.marks),
            "curve": [v[0] for v in o.envelope],
        },
        "event",
    )
    t = read(dest / e["trace"])
    old, previous = prior if prior else (None, [])
    if old:
        for token in o.edges.keys() & old.edges.keys():
            require(o.edges[token][1] == old.edges[token][1], "edge identity collision")
        for r, v in o.names.items():
            for j, w in old.names.items():
                if v == w:
                    require(
                        o.menu.u.partitions[o.top[r]]
                        == old.menu.u.partitions[old.top[j]],
                        "root collision",
                    )
    new = {k for k in o.marks if old and o.tokens[k] not in old.edges}
    expected = [[m, *token] for token, (m, _) in o.edges.items()]
    require(t["catalog"] == expected, "edge catalog")
    fields(e, {"newly": len(new)}, "all new marks")
    fields(
        t,
        {
            "version": 1,
            "scope": "advisory",
            "mode": "new_single" if e["mode"] == "new" else e["mode"],
            "marks": len(o.marks),
            "newly": len(new),
            "prior": bool(old),
            "panel": s["access_panel"],
            "screened": s["access_screen"],
        },
        "sidecar",
    )
    bounds, dead = {}, set()
    if s["access_screen"]:
        bounds, dead = o.screen(t["screen"], e["incumbent"])
        require(t["screen"]["work"] == e["screen_work"], "screen charge")
        stats.update(screened=1, pruned=len(dead))
    else:
        require("screen" not in t and e["screen_work"] == 0, "unexpected screen")
    panel = list(dict.fromkeys([*previous, *(o.tokens[k] for k in o.marks)]))[
        : s["access_panel"]
    ]
    rights = []
    for token, row in zip(panel, t["contacts"], strict=True):
        m, desc = o.edges.get(token, (None, None))
        status = "absent" if desc is None else "present" if m is None else "missing"
        fields(
            row,
            {
                "hi": token[0],
                "lo": token[1],
                "status": status,
                "mark": m,
                "screened": m in dead,
                "new": (token not in old.edges) if old and desc else None,
            },
            "panel",
        )
        rights.append(None if desc is None else set() if m is None else {m})
        stats[status] += 1
    count = o.emit_prices(t["envelope"], rights)
    censored = 0
    for r, row in zip(o.top, t["roots"], strict=True):
        reach = o.reach[r]
        active = [o.edges[v][1][0] in reach if v in o.edges else None for v in panel]
        mask = any(o.edges[o.tokens[m]][1][0] in reach for m in dead)
        censored += mask
        hi, lo = o.names[r]
        margin = [
            None if mask and k else x[0] - o.envelope[k][0]
            for k, x in enumerate(o.curve[r])
        ]
        fields(
            row,
            {
                "root": r,
                "hi": hi,
                "lo": lo,
                "new": (hi, lo) not in old.names.values() if old else None,
                "ambiguous": False,
                "censored": mask,
                "bound": bounds.get(o.top[r]),
                "reachable": active,
                "margin": margin,
            },
            "root",
        )
        count += o.emit_prices(
            row,
            [v if flag else None for v, flag in zip(rights, active, strict=True)],
            r,
            mask,
        )
    ties = [
        sum(o.curve[r][k][0] == x[0] for r in o.top) for k, x in enumerate(o.envelope)
    ]
    stats.update(
        priced=count,
        censored=censored,
        tied=sum(v > 1 for v in ties),
        new=len(new),
        roots=len(o.top),
        transitions=int(bool(prior)),
        access=1,
        trees=o.trees,
        all_marks=len(o.marks),
        beyond_pair=int(o.open < o.envelope[2][0]),
    )
    fields(
        t["envelope"],
        {
            "winners": [x[-1] for x in o.envelope],
            "ties": ties if not censored else [ties[0], None, None],
        },
        "envelope",
    )
    selected = o.selected(e["mode"], new, e["incumbent"])
    a = t["selected"]
    if selected:
        v, _, marks, root = selected
        stats["outside_panel"] += int(any(o.tokens[m] not in panel for m in marks))
        fields(a, {"total": v, "marks": list(marks), "root": root}, "selected")
        winner_tree(o, dest / f"access-{e['id']:06d}.pb", a)
        stats["offers"] += 1
    else:
        require(a is None, "spurious offer")
    fields(
        e,
        {
            "selected": a["marks"] if a else [],
            "verified": bool(a),
            "eligible": bool(a),
            "total": a and a["total"],
            "actual_ua": a and a["ua"],
        },
        "checked access",
    )
    return o, panel


def audit(dest, cache, pins=None):
    """Rebuild from the committed snapshot at the exact position in the ledger."""
    result = read(dest / "RESULT.json")
    s = result["settings"]
    ledger = [
        json.loads(line) for line in (dest / "LEDGER.jsonl").read_text().splitlines()
    ]
    stats = Counter(runs=1)
    if pins is not None or (dest / "replay.json").exists():
        proof = read(dest / "replay.json")
        fields(
            proof,
            {
                k: result[k]
                for k in (
                    "lower_bound",
                    "upper_bound",
                    "gap",
                    "reference_sha256",
                    "observations_sha256",
                    "globally_optimal",
                )
            },
            "replay",
        )
        fields(
            dict(result["best_checked"], file_sha256=digest(dest / "witness.pb")),
            proof["best_checked"],
            "replay witness",
        )
        stats["replays"] += 1
    profiles = {}
    paths = {}
    remaining = s["route_work"]
    prior = commit = None
    offers = {}
    index = charge = post = 0
    last = -1
    for e in ledger:
        kind = e["event"]
        if kind == "profile":
            i = e["index"]
            profiles[i] = e
            rel = Path(e["file"]).relative_to(Path(profiles[0]["file"]).parent)
            require(".." not in rel.parts, "profile path")
            paths[i] = dest / rel
            if pins is not None and e["kind"] in ("founder", "donor"):
                require(
                    digest(paths[i]) == pins[f"inputs/{dest.parent.name}/{i}.pb"],
                    "founder pin",
                )
            if e["kind"] == "post_request":
                offer = offers[index - 1]
                require(
                    rel == Path(offer["trace"]).with_suffix(".pb"), "post-request file"
                )
                fields(
                    e,
                    {"total": offer["total"], "actual_ua": offer["actual_ua"]},
                    "post-request profile",
                )
                post += 1
        if kind == "commit":
            commit = e
            if e["reason"] == "post_request":
                offer = offers[e["access"]]
                fields(
                    e,
                    {"request": offer["request"], "offered_total": offer["total"]},
                    "post-request commit",
                )
                if e["accepted"]:
                    require(e["total"] <= e["offered_total"], "post-request chart")
                stats["admitted"] += int(e["accepted"])
        if kind in (
            "access",
            "route",
            "condition",
            "request",
            "root_repair",
            "exchange",
            "uphill",
            "retention",
        ):
            before = remaining
            remaining -= e["work"]
            require(remaining >= 0, "route overdraw")
        if kind != "access" and not (
            kind == "root_repair" and e["producer"] == "discover" and e["id"] == 0
        ):
            continue
        owner = e["candidate"]
        donors = [
            i
            for i, p in profiles.items()
            if p["kind"] == "donor" and i != owner and "duplicate" not in p
        ]
        source = dest / commit["snapshot"] / "source.pb"
        fields(e, {k: commit[k] for k in ("snapshot", "epoch", "generation")}, "commit")
        fields(
            e,
            {"incumbent": profiles[owner]["total"], "inputs": 2 + len(donors)},
            "basis",
        )
        require(digest(source) == commit["source_sha256"], "snapshot pin")
        if kind == "access":
            step = 4 * e["round"] + ("before", "repair", "request", "search").index(
                e["stage"]
            )
            require(
                last < step < 4 * s["access_rounds"]
                and (step == 0 or e["stage"] != "before"),
                "stage order",
            )
            last = step
            mode = (
                s.get("post_request", "observe")
                if e["stage"] == "request" and not commit["exhausted"]
                else "observe"
            )
            fields(
                e,
                {
                    "id": index,
                    "scope": "advisory",
                    "mode": mode,
                    "prior": bool(prior),
                    "screened": s["access_screen"],
                    "allowance": min(s["access_work"], before),
                    "remaining": remaining,
                },
                "access ledger",
            )
            require(
                sum(v for k, v in e.items() if k.endswith("_work"))
                <= e["work"]
                <= e["allowance"],
                "access charge",
            )
            index += 1
            charge += e["work"]
            if not e["complete"]:
                require(
                    e["stop"]
                    in (
                        "resource_limit",
                        "unsupported",
                        "work_cap",
                        "time_cap",
                        "memory_cap",
                    ),
                    "unexpected access failure",
                )
                fields(
                    e,
                    {
                        "eligible": False,
                        "verified": False,
                        "total": None,
                        "actual_ua": None,
                    },
                    "incomplete access",
                )
                require(
                    not {"trace", "newly", "selected", "curve"} & e.keys(),
                    "published capped access",
                )
                prior = None
                stats["caps"] += 1
                continue
        inputs = [paths[owner], source, *(paths[i] for i in donors)]
        token = tuple(map(digest, inputs))
        if token not in cache:
            cache[token] = Exact(inputs)
        o = cache[token]
        if kind == "access":
            prior = access(dest, e, s, o, prior, stats)
            if e["eligible"]:
                offers[e["id"]] = e
        else:
            q = neutral(o, e, s)
            stats.update(
                discover=1,
                fallback=int(q["fallback"] is not None),
                protected_win=int(e["neutral"]["winner"] == "fallback"),
                incomplete=int(not e["neutral"]["complete"]),
                checks=q["checks"],
                arrows=q["arrows"],
            )
    fields(
        result,
        {"route_remaining": remaining, "route_work": s["route_work"] - remaining},
        "route accounting",
    )
    if "access_work" in s:
        fields(
            result,
            {
                "access_calls": index,
                "access_work": charge,
                "post_repairs": stats["offers"],
            },
            "access accounting",
        )
        require(post == stats["offers"], "post-request publication")
    return stats


def cohort(args):
    folder, arms, pins = args
    cache = {}
    rows = []
    for arm in arms:
        try:
            stats = audit(folder / arm, cache, pins)
        except Exception as exc:
            raise RuntimeError(f"{folder.name}/{arm}: {exc}") from exc
        rows.append(dict(case=folder.name, arm=arm, **stats))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "source", type=Path, help="study containing run.json, or one joint run"
    )
    parser.add_argument("--out", type=Path, help="new audit output directory")
    parser.add_argument("--workers", type=int, default=1)
    parser.add_argument(
        "--available", action="store_true", help="skip runs without replay receipts"
    )
    args = parser.parse_args()
    base = args.source
    report = {}
    if (base / "run.json").exists():
        plan = read(base / "run.json")
        require(plan["plan"] == digest(base / "PLAN.json"), "study pin")
        pins = read(base / "PLAN.json")["pins"]
        cases = []
        for case in plan["cases"]:
            folder = base / "runs" / case
            arms = [
                a
                for a in plan["arms"]
                if not args.available or (folder / a / "replay.json").exists()
            ]
            if arms:
                cases.append((folder, arms, pins))
        report.update(
            planned=len(plan["cases"]) * len(plan["arms"]),
            study=digest(base / "run.json"),
        )
    else:
        cases = [(base.parent, [base.name], None)]
    require(cases, "no complete cases")
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        rows = [r for group in pool.map(cohort, cases) for r in group]
    cols = sorted(set().union(*(r.keys() for r in rows)) - {"case", "arm"})
    report.update(cases=len(cases), **{k: sum(r.get(k, 0) for r in rows) for k in cols})
    if args.out:
        args.out.mkdir(exist_ok=False)
        with (args.out / "checks.tsv").open("w") as f:
            writer = csv.DictWriter(
                f,
                ["case", "arm", *cols],
                delimiter="\t",
                restval=0,
                lineterminator="\n",
            )
            writer.writeheader()
            writer.writerows(rows)
        report.update(
            oracle=digest(Path(__file__)), checks_sha256=digest(args.out / "checks.tsv")
        )
        (args.out / "SUMMARY.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, sort_keys=True))


if __name__ == "__main__":
    main()
