"""Audit an address-only forecast of natural two-ended TBR moves."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, nodes, parse, proper, table
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t17_founder_transfer import actions, FILES, PROTOCOL


def addresses(t):
    split, sibling = {}, {}
    for c in nodes(t):
        if c.left:
            split[c.mask] = (c.left.mask, c.right.mask)
            sibling[c.left.mask] = c.right.mask
            sibling[c.right.mask] = c.left.mask
    return split, sibling


def identify(e, left, right):
    """Describe the moved span from a changed sister and changed root split."""
    before, old = addresses(left)
    after, new = addresses(right)
    span, = [c for c in old.keys() & new.keys() if c in before and
             before[c] != after[c] and old[c] != new[c]]

    def single(pair):
        return ",".join(e.names[m.bit_length() - 1] for m in pair if m.bit_count() == 1) or "-"

    return [span.bit_count(), old[span].bit_count(), new[span].bit_count(),
            single(before[span]), single(after[span])]


def validate(source, parent, out, publish):
    check(digest(out / "transfer.txt") == PROTOCOL and
          (out / "sealed.sha256").read_text() == assignments(out, FILES), "forecast changed")
    predictions = read(out / "predictions.tsv")
    e = Experiment(source)
    x, y = actions(e)
    verify = defaultdict(set)
    ledger = []
    lines = defaultdict(list)
    for r in read(parent / "parent-history.tsv"):
        if r["phase"] in ("direct", "tbr"):
            lines[r["lineage"]].append(r)

    def test(before):
        root = e.read(parse(before["clades"]))
        check(root.key.hex() == before["key"] and e.score(root) == int(before["score"]), "invalid source")
        first, second = e.move(root, x), e.move(root, y)
        both = e.move(first, y) if first else None
        reverse = e.move(second, x) if second else None
        values = []
        for t in (root, first, second, both, reverse):
            if t:
                val = e.score(t)
                values.append(val)
                verify[val].add(proper(t))
            else:
                values.append(None)
        return values, both, reverse

    details = []
    for p in predictions:
        name = p["lineage"]
        origin, *path = lines[name]
        check(origin["phase"] == "direct" and origin["key"] == p["direct_key"], "changed direct input")
        local, fwd, rev = test(origin)
        base = local[0]
        positive = int(p["predict"])
        check([int(v is not None) for v in local[1:3]] == [int(p["legal_x"]), int(p["legal_y"])],
              "illegal named transfer")
        local_match = int(fwd is not None and rev is not None and fwd.key == rev.key and
                          local == [base, base, base - 1, base - 2, base - 2])
        previous = origin
        events, nominal = [], []
        for i, current in enumerate(path):
            witness = parent / current["path"]
            data = dict(arg.split("=") for arg in witness.with_suffix(".txt").read_text().split()[1:])
            check(int(current["step"]) == i and digest(witness) == current["sha256"]
                  and data["status"] == "complete" and data["skipped"] == "0"
                  and data["start"] == previous["score"] and data["best"] == current["score"]
                  and (int(current["score"]) < int(previous["score"])) == (i + 1 < len(path)),
                  "TBR ledger or endpoint")
            if int(data["both"]):
                events.append(i)
                scores, a, b = test(previous)
                same = int(a is not None and b is not None and a.key == b.key and a.key.hex() == current["key"])
                if same:
                    nominal.append(i)
                observed = e.read(parse(current["clades"]))
                check(observed.key.hex() == current["key"] and e.score(observed) == int(current["score"]),
                      "two-ended witness mismatch")
                verify[int(current["score"])].add(proper(observed))
                description = identify(e, e.read(parse(previous["clades"])), observed)
                details.append([name, i, *scores, current["score"], same, current["key"], *description])
            previous = current
        strict = (not events if not positive else len(events) == 1 and events == nominal and events[0] < 5)
        ledger.append([name, positive, *local, local_match, len(path), len(events), len(nominal),
                       ",".join(map(str, nominal)) or "-", int(strict)])
    e.verify(verify)
    table(out / "audit-work.tsv", "metric count", sorted(e.work.items()))
    table(publish / "t17-founders-transfer.tsv",
          "lineage predict price X Y XY YX local_match scans two_ended bundle steps exact_event", ledger)
    table(publish / "t17-founders-transfer-events.tsv", "lineage step price X Y XY YX native bundle key "
          "span sister_before sister_after singleton_before singleton_after", details)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("parent", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    validate(a.source, a.parent, a.out, a.publish)
