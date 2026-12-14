"""Audit fractional incidences. Takes previously verified intrinsic block floors and clauses as input."""

import gzip
import json
import math
import runpy
import struct
import sys
from collections import Counter, defaultdict
from fractions import Fraction
from hashlib import sha256
from pathlib import Path

if not __debug__:
    raise RuntimeError("Assertions required")
panel = Path("../ogi-phylo-results/topology-native-port.XbBPZMJT/panel-private-qualified")
fields = runpy.run_path("tests/app368/io_cli_oracle.py")["fields"]


def data(name):
    folder = panel / name
    raw = defaultdict(list)
    with (folder / "certify.stdout").open() as f:
        for line in f:
            tag = line.split(" ", 1)[0].removeprefix("topology_certify").lstrip("_")
            if tag in ("", "choice", "structural_site", "structural_block", "structural_clause"):
                raw[tag].append(
                    {
                        k: int(v) if v.isdigit() else v
                        for k, v in (t.split("=") for t in line.strip().split()[2:])
                    }
                )
    (h,) = raw[""]
    assert (
        h["scope"] == "all_topologies" and h["scoring"] == "unit_free_internal_fixed_reference_ua"
    )
    payload = (folder / "source.pb").read_bytes()
    if payload[:2] == b"\x1f\x8b":
        payload = gzip.decompress(payload)
    edges = []
    names = {}
    refid = b""
    for k, v in fields(payload):
        if k == 1:
            e = {}
            changes = {}
            for t, p in fields(v, edge=True):
                if t == 5:
                    row = dict(fields(p))
                    allele = row[3]
                    if isinstance(allele, bytes):
                        (allele,) = allele
                    changes[row[1] - 1] = allele
                else:
                    e[t] = p
            edges.append((e.get(2, 0), e.get(4, 0), changes))
        if k == 2:
            node = dict(fields(v))
            names[node.get(1, 0)] = node.get(2, b"")
        if k == 3:
            refid = v
        if k == 4:
            ref = v
    (root,) = set(names) - {v for _, v, _ in edges}
    choices = defaultdict(list)
    for row in raw["choice"]:
        u, v, mut = edges[row["edge"]]
        choices[u].append((v, mut))
    founder = bytes(b"ACGT".index(x) for x in ref.upper())
    obs = {}
    stack = [(root, founder)]
    seen = set()
    while stack:
        node, state = stack.pop()
        assert node not in seen
        seen.add(node)
        if choices[node]:
            for v, mut in choices[node]:
                nextstate = bytearray(state)
                for i, a in mut.items():
                    assert 0 <= i < len(ref) and 0 <= a < 4
                    nextstate[i] = a
                stack.append((v, bytes(nextstate)))
        else:
            assert names[node] and names[node] not in obs
            obs[names[node]] = state
    assert len(obs) == h["leaves"]

    def integer(x):
        return struct.pack("<Q", x)

    def prefixed(v):
        return integer(len(v)) + v

    digest = sha256(b"larch3-topology-bound:v1\0" + prefixed(refid) + prefixed(ref))
    assert digest.hexdigest() == h["reference_sha256"]
    digest.update(integer(len(obs)))
    active = set()
    for key in sorted(obs):
        muts = [(s, a) for s, (a, b) in enumerate(zip(obs[key], founder), 1) if a != b]
        digest.update(prefixed(key) + integer(len(muts)))
        for s, a in muts:
            active.add(s)
            digest.update(integer(s) + bytes([a]))
    assert digest.hexdigest() == h["observations_sha256"]
    tips = [obs[n] for n in sorted(obs)] + [founder]
    sites = defaultdict(list)
    for r in raw["structural_site"]:
        sites[r["block"]].append(r["site"])
    assert (
        set().union(*sites.values()) == active
        and sum(map(len, sites.values())) == len(active) == h["active_sites"]
    )
    blocks = raw["structural_block"]
    labels = {}
    points = {}
    assert len(blocks) == h["structural_rows"] == len(sites)
    for i, b in enumerate(blocks):
        assert i == b["ordinal"] and len(sites[i]) == b["width"]
        groups = {}
        points[i] = [
            groups.setdefault(bytes(tip[j - 1] for j in sites[i]), j) for j, tip in enumerate(tips)
        ]
        labels[i] = set(groups.values())
        assert len(labels[i]) == b["distinct"]
    assert sum(b["lower"] for b in blocks) == h["structural_intrinsic"]
    return h, labels, points, raw["structural_clause"]


def rank(tuples):
    rows = defaultdict(set)
    for x, t in enumerate(tuples):
        for b, g in enumerate(t):
            rows[(b, g)].add(x)
    # sparse elimination by symmetric differences
    pivots = {}
    for row in sorted(rows.values(), key=len):
        while row:
            j = min(row)
            if j not in pivots:
                pivots[j] = row
                break
            row = row.symmetric_difference(pivots[j])
    if len(tuples[0]) == 2:
        # graphic cycle control
        pairs = {frozenset(enumerate(t)) for t in tuples}
        graph = defaultdict(set)
        for a, b in pairs:
            graph[a].add(b)
            graph[b].add(a)
        c = 0
        while graph:
            c += 1
            q = [next(iter(graph))]
            while q:
                q.extend(graph.pop(q.pop(), ()))
        assert len(pivots) == len(rows) - c
    return len(pivots)


def verify(name, entry):
    h, labels, points, clauses = data(name)
    price = Fraction(h["structural_intrinsic"])
    load = Counter()
    kind = Counter()
    debit_by = Counter()
    for num, den, debit, e in entry["terms"]:
        assert all(type(v) == int and v > 0 for v in (num, den, debit))
        mass = Fraction(num, den)
        if type(e) == int:
            assert 0 <= e < len(clauses)
            cl = clauses[e]
            assert cl["ordinal"] == e and cl["left"] != cl["right"]
            assert min(cl["left_debit"], cl["right_debit"]) >= debit
            scope = {b: labels[b] for b in (cl["left"], cl["right"])}
            k = "clause"
        else:
            scope = {b: set(reps) for b, reps in e}
            assert len(scope) == len(e) >= 2
            for b, reps in e:
                assert type(b) == int and all(type(g) == int for g in reps)
                assert 0 < len(reps) == len(scope[b]) and scope[b] <= labels[b]
            tuples = sorted(
                {
                    t
                    for t in zip(*(points[b] for b in scope))
                    if all(g in scope[b] for b, g in zip(scope, t))
                }
            )
            assert tuples and len(tuples) - rank(tuples) >= debit, (name, num, den, debit, e)
            k = len(scope)
        for b in scope:
            for g in scope[b]:
                load[b, g] += mass
                assert load[b, g] <= 1
        kind[k] += 1
        debit_by[k] += mass * debit
        price += mass * debit
    assert math.ceil(price) == entry["floor"]
    print(
        name,
        "floor",
        math.ceil(price),
        "exact",
        price,
        "terms",
        dict(kind),
        "load",
        max(load.values()),
        "debits",
        dict(debit_by),
        flush=True,
    )


if __name__ == "__main__":
    if len(sys.argv) > 1:
        for key in sys.argv[1:]:
            h, *_ = data(key)
            print(key, h["structural_intrinsic"], flush=True)
    else:
        terms = json.loads(Path("docs/atg/incidence-cuts.json").read_text())
        for key, entry in terms.items():
            verify(key, entry)
