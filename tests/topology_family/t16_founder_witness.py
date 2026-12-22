"""Audit missing d10 topology witnesses, then splice their exact responses.

This post-forecast acquisition experiment never changes a choice or label.
The archive contains one best witness per first action. No claim is made
that it contains all trees tied for that action.
"""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

from a15_founder import Experiment, check, named, nodes, parse, proper, table, tags
from a15_founder_expand import State, extract, write_check
from a15_founder_native import digest, read
from t16_founder_fit import TRAIN
from t16_founder_predict import check_lock

PUB = Path(__file__).resolve().parents[2] / "publication"


def stage(root, label, parent):
    rel = "expanded/" + label + ".tsv"
    pins = {x.split()[1]: x.split()[0] for x in
            (PUB / "A15-B15/d10-founder.sha256").read_text().splitlines()}
    check(digest(root / rel) == pins[rel], "untrusted A15 grammar")
    masks, splits = [], set()
    rows = read(root / rel)
    for i, row in enumerate(rows):
        check(i == int(row["state"]), "unindexed grammar")
        m = int(row["mask"], 16)
        masks.append(m)
        if m == parent:
            for pair in row["children"].split(","):
                a, b = map(int, pair.split("/"))
                check(0 <= a < i and 0 <= b < i and (masks[a] | masks[b]) == m, "bad contact")
                splits.add(min(masks[a], masks[b]))
    return rows, splits


def main(source, out, publish):
    check_lock(out)
    e = Experiment(source)
    prior = source / TRAIN
    parent, = {int(r["left"], 16) | int(r["right"], 16)
               for r in read(PUB / "A15-B15/temporal-rights.tsv") if r["bit"] == "2"}
    repertoire = {}
    for label in ("all-starts-NNI", "wave-1", "splice"):
        ledger, repertoire[label] = stage(prior, label, parent)
    index, live = {}, []
    old_pairs, old_splits = {}, set()

    def join(a, b):
        p, d = e.fitch.join(a.profile, b.profile)
        e.work["loaded_rules"] += 1
        return p, a.cost + b.cost + d

    for r in ledger:
        mask = int(r["mask"], 16)
        if r["children"] == "-":
            state = State(mask, e.tips[mask].profile, 0, 1)
        else:
            edges = []
            for code in r["children"].split(","):
                a, b = map(int, code.split("/"))
                x, y = live[a], live[b]
                check(0 < x.mask < y.mask and x.mask | y.mask == mask and not x.mask & y.mask,
                      "invalid production")
                edges.append((x, y))
                old_splits.add((x.mask, y.mask))
            state = State(mask, *join(*edges[0]), 0, edges)
            state.count = sum(x.count * y.count for x, y in edges)
            for x, y in edges:
                check((x, y) not in old_pairs and join(x, y) == (state.profile, state.cost),
                      "ambiguous or incorrect state")
                old_pairs[x, y] = state
        key = mask, state.profile, state.cost
        check(key not in index and state.count == int(r["named_count"]), "input response or count")
        index[key] = state
        live.append(state)
    roots = [r for r in live if r.mask == e.full]
    before = sum(r.count for r in roots)
    check(str(before) == read(PUB / "A15-B15/d10-founder-splice.tsv")[0]["after"], "input count")
    pool = {r: set(r.splits) for r in live}
    n_original = len(live)
    representations = []
    witnesses = defaultdict(set)
    sources = defaultdict(set)
    for phase, file, field in (("parent", "parent-history", "score"), ("start", "starts", "score"),
                               ("first", "tied", "best")):
        for record in read(out / (file + ".tsv")):
            if record[field] == "629":
                key = parse(record["clades"])
                sources[key].add(phase)
                if phase == "start" and record["radius"] == "anchor":
                    sources[key].add("anchor")
    status = Counter()
    seen_rights = set()
    for clades, kinds in sources.items():
        t = e.read(clades)
        check(e.score(t) == 629, "foreign topology score")
        witnesses[629].add(clades)
        p = named(t, parent)
        slot = p.left.mask if p else None
        if "anchor" in kinds:
            check(slot is not None, "anchor lost contact")
            seen_rights.add(slot)
        missing = 0

        def intern(node):
            nonlocal missing
            key = node.mask, node.profile, node.cost
            if not node.left:
                return index[key], True
            left, a = intern(node.left)
            right, b = intern(node.right)
            if (left.mask, right.mask) not in old_splits:
                missing += 1
            r = index.get(key)
            if r is None:
                r = State(*key, 0)
                index[key] = r
                pool[r] = set()
            pool[r].add((left, right))
            return r, a and b and old_pairs.get((left, right)) is r

        row, accepted = intern(t)
        if row not in roots:
            roots.append(row)
        status["in_grammar" if accepted else "missing_split" if missing else "incoherent"] += 1
        representations.append([t.key.hex(), ",".join(sorted(kinds)), int(accepted), missing,
                                f"{slot:x}" if slot else "-", *(int(slot in s) for s in repertoire.values())])

    def key(r):
        return r.mask, r.profile, r.cost

    examples = {}
    for state in sorted(index.values(), key=key):
        if not pool[state]:
            examples[state] = 0, ()
            continue
        state.splits = sorted(pool[state], key=lambda edge: (key(edge[0]), key(edge[1])))
        state.count = sum(a.count * b.count for a, b in state.splits)
        examples[state] = max((examples[a][0] + examples[b][0] + int((a, b) not in old_pairs),
                               examples[a][1] + examples[b][1] + (state.mask,)) for a, b in state.splits)
    after = sum(r.count for r in roots)
    check(after >= before + len(sources) - status["in_grammar"], "lost prior or acquired trees")
    current, ids = extract(roots)
    check(len(current) == len(index), "dead additions")
    write_check(e, out, "donor-splice", current, ids, 629, after)
    novel, topology = max(examples[r] for r in roots)
    witnesses[629].add(frozenset(topology[:-1]))
    e.verify(witnesses)
    table(out / "donor-example.tsv", "score novel clades", [[629, novel, tags(topology[:-1])]])
    table(out / "donor-audit.tsv", "key sources accepted missing contact nni wave splice", representations)
    table(out / "donor-cost.tsv", "metric count", sorted(e.work.items()))
    table(publish / "t16-founders-coverage.tsv", "control contacts fresh shared",
          ([n, len(s), len(seen_rights), len(s & seen_rights)] for n, s in repertoire.items()))
    table(publish / "t16-founders-splice.tsv",
          "sources accepted missing_split incoherent prior_states prior_rules states rules before after novel",
          [[len(sources), status["in_grammar"], status["missing_split"], status["incoherent"],
            n_original, len(old_pairs), len(current), sum(len(x.splits) for x in current), before, after, novel]])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    main(a.source, a.out, a.publish)
