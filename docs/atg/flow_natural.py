"""Prefix-only temporal features for named-partition pair responses.

Extract and pin historical snapshots with prepare; then run grade to forecast
against later prices. No native controller or newly generated cohort is used.
"""

import argparse
import hashlib
import json
from collections import Counter
from itertools import combinations
from pathlib import Path
from time import process_time

from d1_contacts import ARCHIVE, digest
from d2_frozen import local
from qualify_joint import table
from retention_frozen import menu_for, price, sources

SERIES = ARCHIVE / "atg-survive.CYM2Q0qV/natural/runs/series"
CASES = [f"d{i}" for i in range(1, 11)]


def dump(path, obj):
    with path.open("x") as f:
        json.dump(obj, f, separators=(",", ":"), sort_keys=True)
        f.write("\n")


class Names:
    """One exact ordered dictionary per sequence, append only."""

    def __init__(self):
        self.known = {}
        self.identity = None

    def snapshot(self, paths, name):
        m = menu_for(paths)
        u = m.u
        if self.identity is None:
            self.identity = u.identity
        assert self.identity == u.identity
        parts = {
            p: self.known.setdefault(u.partitions[p], len(self.known)) for p in m.rank
        }
        edges = [(parts[p], j, parts[c]) for p, j, c in m.contact]
        known = {
            (parts[p], j, parts[c])
            for p, slots in m.slots.items()
            for j, slot in enumerate(slots)
            for c, k in slot
            if k is None and c in parts
        }
        assert len(edges) == len(set(edges)) and not set(edges) & known
        roots, stats = local(m, range(len(m.ref)), 2)
        data = {}
        for p, index in roots:
            base = index[()][0]
            strict = [
                [s, v]
                for s, (v, _) in sorted(index.items())
                if not s
                or v
                < min(
                    [base] + [index[a,][0] for a in s if (a,) in index and len(s) == 2]
                )
            ]
            data[parts[p]] = {"rank": m.rank[p], "prices": strict}
        assert len(roots) == len(data)
        return {
            "name": name,
            "inputs": {str(p.relative_to(ARCHIVE)): digest(p) for p in paths},
            "roots": data,
            "edges": edges,
            "installed": sorted(known),
            "stats": stats,
        }


def histories(case):
    run = SERIES / case / "repeat/run"
    events = [
        json.loads(line) for line in (run / "LEDGER.jsonl").read_text().splitlines()
    ]
    steps = [e for e in events if e["event"] == "search"]
    assert len(steps) == 16
    prev = (-1, -1)
    for i, e in enumerate(steps):
        assert e["dir"] == f"search-{i:06}" and e["exact"]
        folder = run / e["dir"]
        lines = (folder / "COMMIT.txt").read_bytes().splitlines(keepends=True)
        assert (
            len(lines) == 5
            and hashlib.sha256(b"".join(lines[:4])).hexdigest()
            == lines[-1].decode().strip()
        )
        head, *vals = lines[0].decode().split()
        epoch, generation, total, ua, nodes, edges = map(int, vals)
        assert head == "LARCH3-G1" and (epoch, generation) >= prev
        prev = epoch, generation
        assert [epoch, generation, total, ua] == [
            e[k] for k in ["epoch", "generation", "total", "actual_ua"]
        ]
        for j, name in enumerate(["source.pb", "witness.pb", "trace.jsonl"], 1):
            assert digest(folder / name) == lines[j].decode().strip()
        yield (
            folder / "source.pb",
            {
                "epoch": epoch,
                "generation": generation,
                "total": total,
                "ua": ua,
                "nodes": nodes,
                "edges_native": edges,
                "commit": lines[-1].decode().strip(),
            },
        )


def prepare(out):
    start = process_time()
    out.mkdir(exist_ok=True, parents=True)
    names = Names()
    f, h, b = sources("FHB")
    for name, paths in [("H", [h]), ("FH", [f, h]), ("HB", [h, b]), ("FHB", [f, h, b])]:
        snap = names.snapshot(paths, name)
        dump(out / (name + ".json"), snap)
        print(
            "done",
            name,
            len(snap["edges"]),
            len(snap["roots"]),
            process_time() - start,
            flush=True,
        )
    for case in CASES:
        names = Names()
        snaps = []
        for i, (path, pins) in enumerate(histories(case)):
            snap = names.snapshot([path], f"{case}-{i:02}")
            snaps.append({**snap, **pins})
        dump(out / (case + ".json"), snaps)
        print(
            "done",
            case,
            len(snaps),
            max(len(s["edges"]) for s in snaps),
            max(len(s["roots"]) for s in snaps),
            process_time() - start,
            flush=True,
        )


def extra(out):
    """Continue the Startmat prefixes with the two older checked cross witnesses."""
    names = Names()
    x, y, f, h, b = sources("cross")
    for tag, paths in [("H", [h]), ("FH", [f, h]), ("HB", [h, b]), ("FHB", [f, h, b])]:
        m = menu_for(paths)
        if names.identity is None:
            names.identity = m.u.identity
        assert names.identity == m.u.identity
        parts = {
            p: names.known.setdefault(m.u.partitions[p], len(names.known))
            for p in m.rank
        }
        old = json.loads((out / (tag + ".json")).read_text())
        assert old["edges"] == [[parts[p], j, parts[c]] for p, j, c in m.contact]
        assert {k: v["rank"] for k, v in old["roots"].items()} == {
            str(parts[p]): m.rank[p] for p in m.tops
        }
    for tag, paths in [("FHBX", [f, h, b, x]), ("FHBXY", [f, h, b, x, y])]:
        snap = names.snapshot(paths, tag)
        dump(out / (tag + ".json"), snap)
        print("done", tag, len(snap["edges"]), len(snap["roots"]), flush=True)


def ids(x):
    return ",".join(map(str, sorted(x)))


class Frame:
    def __init__(self, x):
        self.name = x["name"]
        self.edges = list(map(tuple, x["edges"]))
        self.keys = {a: i for i, a in enumerate(self.edges)}
        self.installed = set(map(tuple, x["installed"]))
        assert not self.installed & self.keys.keys()
        self.rows = {
            int(k): {tuple(s): v for s, v in r["prices"]} for k, r in x["roots"].items()
        }
        self.b = {k: r[()] for k, r in self.rows.items()}
        self.base = min(self.b.values())
        self.owners = {k for k, v in self.b.items() if v == self.base}
        self.singles = {s[0] for r in self.rows.values() for s in r if len(s) == 1}
        self.strict = {s for r in self.rows.values() for s in r if len(s) == 2}
        self.degree = Counter(i for t in self.strict for i in t)
        self.g1 = {
            i: self.base - min(r.get((i,), r[()]) for r in self.rows.values())
            for i in self.singles
        }

    def match(self, other, t):
        out = [self.keys.get(other.edges[i]) for i in t]
        return tuple(out) if None not in out else None

    def inactive(self, other, t):
        unknown = [other.edges[i] for i in t if other.edges[i] not in self.keys]
        if not unknown:
            return "available"
        return "installed" if all(e in self.installed for e in unknown) else "absent"

    def response(self, t):
        # Keep the direction attached to the ordered IDs of the requesting frame.
        values = {}
        delta = {}
        masks = {}
        winners = {}
        for i, j in combinations(t, 2):
            pair = tuple(sorted((i, j)))
            v = {}
            q = {}
            for k, r in self.rows.items():
                a, b = r.get((i,), r[()]), r.get((j,), r[()])
                cost = min(a, b, r.get(pair, r[()]))
                v[k] = cost
                q[k] = a - cost, b - cost
                assert (min(q[k]) > 0) == (pair in r)
            values[i, j] = v
            delta[i, j] = q
            masks[i, j] = {k for k, ab in q.items() if min(ab) > 0}
            best = min(v.values())
            winners[i, j] = {k for k, c in v.items() if c == best}
        return Responses(self, t, values, delta, masks, winners)


class Responses:
    def __init__(self, source, t, values, delta, masks, winners):
        self.roots = set(source.rows)
        self.winners = list(winners.values())
        self.m = set.intersection(*masks.values())
        self.slack = {
            r: max(v[r] - min(v.values()) for v in values.values()) for r in self.roots
        }
        self.delta = {
            r: tuple(d for g in delta.values() for d in g[r]) for r in self.roots
        }
        self.direct = {
            "votes": len(self.m),
            "levels": len({source.b[r] for r in self.m}),
            "slack": -sum(self.slack[r] for r in self.m),
            "root_cost": -sum(source.b[r] - source.base for r in self.m),
            "volume": sum(sum(v) for v in self.delta.values()),
            "reserved": sum(self.slack[r] == 0 for r in self.m),
            "nearest": -min((self.slack[r] for r in self.m), default=10**9),
            "directed": sum(u > 0 for vec in self.delta.values() for u in vec),
            "joint": sum(min(vec) for vec in self.delta.values()),
            "sum_gains": sum(source.g1.get(i, 0) for i in t),
            "pair_sum": sum(source.base - min(v.values()) for v in values.values()),
            "local": max(
                sum(source.b[r] - v[r] for v in values.values())
                - (len(t) - 1) * (source.b[r] - source.base)
                for r in self.roots
            ),
            "broad_margin": sum(self.slack[r] <= 1 for r in self.m),
        }


def motion(before, now):
    common = now.roots & before.roots
    assert common
    a, b = before.m & common, now.m & common
    moved = sum(before.winners[i] != now.winners[i] for i in range(len(now.winners)))
    persistent = a & b
    return {
        "prior": len(a),
        "prior_gain": before.direct["pair_sum"],
        "prior_nearest": before.direct["nearest"],
        "prior_slack": before.direct["slack"],
        "prior_directed": before.direct["directed"],
        "prior_root": before.direct["root_cost"],
        "slack_drop": now.direct["slack"] - before.direct["slack"],
        "retained": len(persistent),
        "born": len(b - a),
        "lost": len(a - b),
        "turnover": len(a ^ b),
        "net": len(b) - len(a),
        "new_roots": len(now.m - common),
        "owner_change": moved,
        "switches": sum(
            not (u & v) for u, v in zip(before.winners, now.winners, strict=True)
        ),
        "drift": sum(
            max(0, b - a)
            for r in common
            for a, b in zip(before.delta[r], now.delta[r], strict=True)
        ),
        "retreat": sum(
            max(0, a - b)
            for r in common
            for a, b in zip(before.delta[r], now.delta[r], strict=True)
        ),
        "closer": sum(before.slack[r] - now.slack[r] for r in persistent),
        "static": -len(a ^ b),
        "prior_mask": ids(a),
        "comparable_mask": ids(common),
        "born_mask": ids(b - a),
        "lost_mask": ids(a - b),
    }


def signature(frames, cur, t):
    """Price-only equivalence retains one endpoint orientation through time."""

    def vector(pair):
        result = []
        for f in frames:
            a, b = f.match(cur, pair)
            for k, r in sorted(f.rows.items()):
                result.append(
                    (k, r[()], price(r, [a]), price(r, [b]), price(r, [a, b]))
                )
        return tuple(result)

    return min(vector(t), vector(t[::-1]))


def forecast(prev, cur, t):
    v = cur.response(t)
    old = prev.match(cur, t)
    degree = sum(cur.degree[i] for i in t)
    if old is not None:
        feature = motion(prev.response(old), v)
    else:
        feature = {k: None for k in motion(v, v)}
    return dict(
        before=prev.name,
        source=cur.name,
        marks=ids(t),
        history=prev.inactive(cur, t),
        old=ids(old) if old else None,
        current_mask=ids(v.m),
        price_owners="|".join(map(ids, v.winners)),
        repeated=int(len(v.m) >= 2),
        degree=degree,
        sparse=-degree,
        degree_drift=degree - sum(prev.degree[i] for i in old) if old else None,
        **v.direct,
        **feature,
    )


def roster(cur, mode):
    if mode == "flat":
        options = sorted(i for i in cur.singles if cur.g1[i] == 0)
        for t in combinations(options, 2):
            if min(price(r, t) for r in cur.rows.values()) == cur.base:
                yield t
    elif mode == "direct":
        yield from combinations(sorted(i for i in cur.singles if cur.g1[i] > 0), 3)
    else:
        assert mode == "live"
        yield from sorted(cur.strict)


def forecast_job(prev, cur, mode):
    return [(t, forecast(prev, cur, t)) for t in roster(cur, mode)]


def score_job(job, cur, nxt, mode, hidden):
    new = set(nxt.keys) - set(cur.keys)
    for t, row in job:
        dest = nxt.match(cur, t)
        row.update(
            target=nxt.name,
            mode=mode,
            target_status=nxt.inactive(cur, t),
            next_marks=ids(dest) if dest else None,
            next_mask=None,
            changed=None,
            new_votes=None,
            expired=None,
            extensions=None,
        )
        if dest is None:
            continue
        after = nxt.response(dest)
        change = motion(cur.response(t), after)
        row.update(
            next_mask=ids(after.m),
            changed=int(change["turnover"] > 0),
            new_votes=change["born"],
            expired=change["lost"],
        )
        if mode == "live":
            row["extensions"] = row["changed"]
        elif mode == "direct":
            row["extensions"] = int(tuple(sorted(dest)) in hidden)
        else:
            row["extensions"] = sum(
                set(dest) < set(s) and any(nxt.edges[i] in new for i in s)
                for s in hidden
            )
    return [r for t, r in job]


def summarize(prev, nxt):
    live = prev.strict
    common = set(prev.keys) & set(nxt.keys)
    old_support = {tuple(sorted(prev.edges[i] for i in t)) for t in live}
    new_support = {tuple(sorted(nxt.edges[i] for i in t)) for t in nxt.strict}
    union = [pair for pair in old_support | new_support if set(pair) <= common]
    motion_rows = []
    for pair in union:
        a = prev.response(tuple(prev.keys[i] for i in pair))
        b = nxt.response(tuple(nxt.keys[i] for i in pair))
        motion_rows.append(motion(a, b))
    return {
        "source": prev.name,
        "target": nxt.name,
        "base": prev.base,
        "next_base": nxt.base,
        "roots": len(prev.rows),
        "root_ids": ids(prev.rows),
        "owners": ids(prev.owners),
        "next_owners": ids(nxt.owners),
        "owner_switch": int(not (prev.owners & nxt.owners)),
        "common_roots": len(prev.rows.keys() & nxt.rows.keys()),
        "added_roots": len(nxt.rows.keys() - prev.rows.keys()),
        "lost_roots": len(prev.rows.keys() - nxt.rows.keys()),
        "marks": len(prev.keys),
        "transportable": len(common),
        "installed": len(prev.keys.keys() & nxt.installed),
        "renumbered": sum(prev.keys[i] != nxt.keys[i] for i in common),
        "novel": len(nxt.keys) - len(common),
        "active": len(live),
        "next_active": len(nxt.strict),
        "both": len(old_support & new_support),
        "union_comparable": len(union),
        "changed": sum(r["turnover"] > 0 for r in motion_rows),
        "constant_count_switch": sum(
            r["turnover"] > 0 and not r["net"] for r in motion_rows
        ),
        "born": sum(r["born"] for r in motion_rows),
        "lost": sum(r["lost"] for r in motion_rows),
        "inserted": sum(r["new_roots"] for r in motion_rows),
    }


def ranks(rows):
    from geo_natural import expected

    primary = [
        "",
        "votes",
        "levels",
        "broad_margin",
        "reserved",
        "nearest",
        "directed",
        "joint",
        "sum_gains",
        "pair_sum",
        "local",
        "repeated",
        "degree",
        "sparse",
        "repeated sparse",
        "repeated degree",
        "votes sparse",
        "votes degree",
        "slack",
        "root_cost",
        "volume",
        "votes slack",
        "votes root_cost",
        "votes volume",
        "votes nearest",
        "votes local",
        "votes directed",
        "votes levels",
    ]
    temporal = [
        "prior_gain",
        "prior_nearest",
        "prior_slack",
        "prior_root",
        "prior_directed",
        "slack_drop",
        "degree_drift",
        "prior",
        "retained",
        "born",
        "lost",
        "turnover",
        "static",
        "new_roots",
        "owner_change",
        "switches",
        "drift",
        "retreat",
        "closer",
        "net",
    ]
    temporal += ["votes " + k for k in temporal] + [
        "switches sparse",
        "switches degree",
        "votes prior born",
        "votes local turnover",
    ]
    for scope in ["available", "linked", "unlinked"]:
        subset = [
            r
            for r in rows
            if r["extensions"] is not None
            and (
                scope == "available"
                or (scope == "linked") == (r["history"] == "available")
            )
        ]
        if not subset:
            continue
        for rule in primary + (temporal if scope == "linked" else []):
            yield dict(scope=scope, **expected(subset, rule.split()))


def test():
    # Keep both direction and root ownership under independent local ID changes.
    def toy(tag, pair):
        targets = [[1, 0, 2], [3, 1, 4]]
        if tag == "b":
            targets.reverse()
        return Frame(
            {
                "name": tag,
                "edges": targets,
                "installed": [],
                "roots": {
                    str(k): {
                        "prices": [[[], 11], [[0 if tag == "a" else 1], 10]]
                        + ([[[0, 1], 9]] if k in pair else [])
                    }
                    for k in [12, 13]
                },
            }
        )

    a, b = toy("a", {12}), toy("b", {13})
    t = b.match(a, (0, 1))
    assert t == (1, 0)
    x, y = a.response((0, 1)), b.response(t)
    assert x.delta[12] == y.delta[13] == (1, 2)
    d = motion(x, y)
    assert d["switches"] == 1 and d["net"] == 0 and d["turnover"] == 2


def reference():
    from retention_frozen import history

    frontier = history()[0]
    target = frontier["FHB"][0]
    hidden = {
        t
        for t, c in target.items()
        if len(t) == 3
        and c < target[()]
        and all(price(target, p) == target[()] for p in combinations(t, 2))
    }
    assert len(hidden) == 68
    return frontier, hidden


def graded(out, report, extended=True):
    from itertools import pairwise

    report.mkdir(exist_ok=True, parents=True)
    records = []
    transitions = []
    rankings = []
    groups = []
    collision = []
    snapshot = []
    for case in CASES:
        raw = json.loads((out / (case + ".json")).read_text())
        frames = list(map(Frame, raw))
        assert len(frames) == 16
        for x, (path, pins), f in zip(raw, histories(case), frames, strict=True):
            assert f.base == pins["total"]
            assert all(x[k] == v for k, v in pins.items())
            assert x["inputs"] == {str(path.relative_to(ARCHIVE)): digest(path)}
            snapshot.append(
                {
                    "case": case,
                    "name": f.name,
                    "commit": x["commit"],
                    "generation": x["generation"],
                    "roots": len(f.rows),
                    "owners": ids(f.owners),
                    "singletons": len(f.singles),
                    "pairs": len(f.strict),
                    "score": f.base,
                    "marks": len(f.keys),
                }
            )
        transitions.extend(summarize(a, b) for a, b in pairwise(frames))
    sequence = ["H", "FH", "HB", "FHB"] + (["FHBX", "FHBXY"] if extended else [])
    graphs = {}
    jobs = []
    # Only the previous two snapshots are passed to each predictor.
    for tag in sequence:
        raw = json.loads((out / (tag + ".json")).read_text())
        assert all(digest(ARCHIVE / key) == v for key, v in raw["inputs"].items())
        x = graphs[tag] = Frame(raw)
        snapshot.append(
            {
                "case": "Startmat",
                "name": tag,
                "commit": None,
                "generation": None,
                "roots": len(x.rows),
                "owners": ids(x.owners),
                "singletons": len(x.singles),
                "pairs": len(x.strict),
                "score": x.base,
                "marks": len(x.keys),
            }
        )
        if tag in ["FH", "HB"]:
            transitions.append(summarize(graphs["H"], x))
            for mode in ["live", "flat" if tag == "FH" else "direct"]:
                jobs.append(("H", tag, "FHB", mode, forecast_job(graphs["H"], x, mode)))
        elif tag == "FHB":
            for old in ["FH", "HB"]:
                transitions.append(summarize(graphs[old], x))
                if extended:
                    jobs.append(
                        (old, tag, "FHBX", "live", forecast_job(graphs[old], x, "live"))
                    )
        elif tag in ["FHBX", "FHBXY"]:
            prev = graphs[tag[:-1]]
            transitions.append(summarize(prev, x))
            if tag == "FHBX":
                jobs.append(
                    ("FHB", tag, "FHBXY", "live", forecast_job(prev, x, "live"))
                )
    dump(
        report / "features.json",
        [
            {"before": a, "current": b, "mode": mode, "rows": [r for t, r in job]}
            for a, b, c, mode, job in jobs
        ],
    )
    frontier, hidden = reference()
    for tag in ["FH", "FHB"]:
        x = graphs[tag]
        truth = frontier[tag][0]
        for s in (
            x.strict | {(i,) for i in x.singles} | {s for s in truth if len(s) <= 2}
        ):
            assert min(price(row, s) for row in x.rows.values()) == price(truth, s)
    for a, b, c, mode, job in jobs:
        rows = score_job(job, graphs[b], graphs[c], mode, hidden)
        label = f"{a}-{b}-{c}-{mode}"
        records.extend(rows)
        linked = [
            r
            for r in rows
            if r["history"] == "available" and r["extensions"] is not None
        ]
        if mode != "direct":
            classes = [{} for _ in range(4)]
            for r in linked:
                t = tuple(map(int, r["marks"].split(",")))
                one = signature([graphs[b]], graphs[b], t)
                full = signature([graphs[a], graphs[b]], graphs[b], t)
                keys = [one, full, (full, r["degree"]), (one, r["degree"])]
                c = [
                    maps.setdefault(key, len(maps))
                    for maps, key in zip(classes, keys, strict=True)
                ]
                if mode == "flat":
                    assert r["switches"] == r["repeated"]
                collision.append(
                    {
                        "job": label,
                        "static_context": c[3],
                        "closer": r["closer"],
                        "turnover": r["turnover"],
                        "marks": r["marks"],
                        "current": c[0],
                        "history": c[1],
                        "context": c[2],
                        "degree": r["degree"],
                        "switches": r["switches"],
                        "extensions": r["extensions"],
                    }
                )
        groups.append(
            {
                "job": label,
                "requested": len(rows),
                "available": sum(r["extensions"] is not None for r in rows),
                "positives": sum(bool(r["extensions"]) for r in rows),
                "linked": len(linked),
                "linked_positive": sum(bool(r["extensions"]) for r in linked),
                "history_moves": sum(bool(r["turnover"]) for r in linked),
                "history_switches": sum(bool(r["switches"]) for r in linked),
                "next_moves": sum(bool(r["changed"]) for r in linked),
            }
        )
        rankings.extend(dict(job=label, **r) for r in ranks(rows))
    table(report / "classes.tsv", collision)
    table(report / "diagnostic.tsv", list(diagnostics(collision)))
    table(report / "snapshots.tsv", snapshot)
    table(report / "transitions.tsv", transitions)
    table(report / "groups.tsv", groups)
    table(report / "predictions.tsv", records)
    table(report / "ranks.tsv", rankings)


def diagnostics(collision):
    from fractions import Fraction

    from geo_natural import expected

    for job in sorted({r["job"] for r in collision}):
        rows = [r for r in collision if r["job"] == job]
        for field in ["current", "history", "static_context", "context"]:
            counts = Counter(r[field] for r in rows)
            wins = Counter(r[field] for r in rows if r["extensions"])
            pairs = [
                (p, n)
                for p in rows
                if p["extensions"]
                for n in rows
                if not n["extensions"] and p[field] == n[field]
            ]

            def conditional(key, pairs=pairs):
                return (
                    sum((p[key] > n[key]) + 0.5 * (p[key] == n[key]) for p, n in pairs)
                    / len(pairs)
                    if pairs
                    else None
                )

            rates = [
                {
                    "rate": Fraction(wins[r[field]], counts[r[field]]),
                    "extensions": r["extensions"],
                }
                for r in rows
            ]
            yield {
                "job": job,
                "field": field,
                "classes": len(counts),
                "mixed": sum(0 < wins[c] < n for c, n in counts.items()),
                "tied_contrasts": len(pairs),
                "oracle_auc": expected(rates, ["rate"])["auc"],
                "within_closer": conditional("closer"),
                "within_turnover": conditional("turnover"),
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=["prepare", "extra", "grade", "test"])
    parser.add_argument("out", type=Path, nargs="?")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if args.stage == "test":
        return test()
    if args.out is None:
        parser.error("output directory needed")
    if args.stage == "grade":
        return graded(args.out, args.report or args.out)
    if args.stage == "extra":
        return extra(args.out)
    prepare(args.out)


if __name__ == "__main__":
    main()
