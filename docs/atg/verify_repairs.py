"""Rebind two repairs to literal trees and rescore every original including fixed UA.

This script uses the two published tree files, named observations, scope
bindings and proposed shapes. No local mask, offset or held grade is input.
"""

import json
import sys
from collections import Counter
from hashlib import sha256
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from replay import native, parse_tree

if not __debug__:
    raise RuntimeError("Enable assertions")


def checked(path, digest):
    path = Path(path)
    assert sha256(path.read_bytes()).hexdigest() == digest
    return path


def parse(entry):
    graph = native(checked(entry["path"], entry["sha256"]))
    obs, children, ua, total, edge = parse_tree(graph, literal=True)
    return graph, obs, children, ua, total, edge


def verify(dataset, frame, proposal):
    anchor = dataset["anchor"]
    graph, obs, children, ua, stored, _stored_ua = parse(anchor["witness"])
    raw, truth, *_ = parse(anchor["observations"])
    assert (raw.reference, raw.reference_id) == (graph.reference, graph.reference_id)
    assert obs == truth
    ref = [0] + [1 << b"ACGT".index(v) for v in graph.reference.upper()]
    assert stored == anchor.get("encoded_stored_TOTAL", anchor["TOTAL"])
    scope = frame["scope"]
    carrier = scope["old_carrier"]
    assert carrier == proposal["carrier"]
    atoms = [a["old_node_id"] for a in scope["atoms"]]
    parent = {c: v for v, cs in children.items() for c in cs}
    assert len(parent) + 1 == len(children)

    opened = set()

    def matched(v):
        if v in atoms:
            return atoms.index(v)
        opened.add(v)
        return [matched(c) for c in children[v]]

    def key(shape):
        if type(shape) is int:
            return (shape,)
        assert len(shape) >= 2
        return tuple(sorted((key(c) for c in shape), key=repr))

    assert key(matched(carrier)) == key(frame["old"])
    for node, atom in zip(atoms, scope["atoms"], strict=True):
        queue = [node]
        for x in queue:
            queue.extend(children[x])
        tips = [graph.names[x].hex() for x in queue if not children[x]]
        assert sorted(tips) == sorted(atom["covers"])

    # A sparse row defaults to the reference singleton. Charge each
    # column at its actual one-based coordinate, with no compression.
    def join(parts, tally):
        touched = {i for row in parts for i in row}
        result = {}
        for i in touched:
            votes = [
                sum(bool(row.get(i, ref[i]) & a) for row in parts) for a in (1, 2, 4, 8)
            ]
            top = max(votes)
            tally[i] += len(parts) - top
            mask = sum(1 << j for j, c in enumerate(votes) if c == top)
            if mask != ref[i]:
                result[i] = mask
        return result

    # All untouched subtrees have the same topology for every candidate.
    # Reuse their exact replies and recompute the new connector and the
    # complete path from the replaced root to the unary ancestor.
    assert opened == set(scope["old_open"])
    changed = opened.copy()
    node = carrier
    while parent[node] != ua:
        node = parent[node]
        changed.add(node)
    fixed = Counter()
    outside = {}
    for node in reversed(children):
        if node == ua or node in changed:
            continue
        if not children[node]:
            outside[node] = dict(obs[graph.names[node]])
        else:
            outside[node] = join([outside[x] for x in children[node]], fixed)

    def score(shape):
        edits = Counter()
        seen = []

        def rebuild(t):
            if type(t) is int:
                seen.append(t)
                return outside[atoms[t]]
            assert len(t) >= 2
            return join([rebuild(x) for x in t], edits)

        profile = rebuild(shape)
        assert sorted(seen) == list(range(len(atoms)))
        node = carrier
        while parent[node] != ua:
            profile = join(
                [profile if c == node else outside[c] for c in children[parent[node]]],
                edits,
            )
            node = parent[node]
        mismatches = [i for i, m in profile.items() if not (m & ref[i])]
        edits.update(mismatches)
        return fixed.total() + edits.total(), len(mismatches), edits

    old, old_pay, trace = score(frame["old"])
    assert (old, old_pay) == (anchor["TOTAL"], anchor["actual_UA"])
    bank = frame["candidates"]
    shape = proposal["shape"]
    assert key(shape) not in {key(b["shape"]) for b in bank}
    menu = min(score(b["shape"])[0] for b in bank)
    new, new_pay, alt = score(shape)
    alt.subtract(trace)
    delta = {i: v for i, v in sorted(alt.items()) if v}
    assert alt.total() == new - old == proposal["delta"]
    assert menu - old == proposal["menu"] and new < menu
    print(
        proposal["label"],
        carrier,
        len(obs),
        "tips",
        len(ref) - 1,
        "originals",
        len(bank),
        "menu",
        "old",
        old,
        "UA",
        old_pay,
        "best menu",
        menu,
        "repair",
        new,
        "UA",
        new_pay,
        "changes",
        delta,
        flush=True,
    )


def main():
    data = checked(
        ROOT.parent / "ogi-phylo-results/hierarchical-spectral-3h/coherence/DATA.json",
        "72d8909989244b2bfcdc7d93ac08640a9e59a112a481ff5d53ea9d03d47268f3",
    )
    archive = json.loads(data.read_text())["datasets"]
    path = checked(
        HERE / "repair.json",
        "816a94b33ee8e278e75717e204634a1d403b74baea0b17f70f604f8b7756dfb0",
    )
    for sid, proposal in json.loads(path.read_text()).items():
        dataset = archive[proposal["label"]]
        verify(dataset, dataset["frames"][sid], proposal)


if __name__ == "__main__":
    main()
