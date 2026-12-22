"""Reissue A17's 24 repairs, then refresh replaced addresses against the new cover."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_temporal import rows
from a17_conditioned import levels, samples
from a17_preserve import repair
from a17_transfer import baseline

A17 = "larch3-A17-B17.qrfvZtIE"
A16 = "larch3-A16-B16.MlbTX4vQ"
PUB = Path(__file__).resolve().parents[2] / "publication"


def digest(path):
    with path.open("rb") as stream:
        return sha256(stream.read()).hexdigest()


def address(row):
    return int(row["box"]), int(row["piece"])


def restrictions(row):
    return parse(row["required"]), parse(row["forbidden"])


def cover(root):
    path = root / A17 / "transfer/survivors.tsv"
    check(digest(path) == "b3b67ff98f6a71a1a4a5a14998d50d986a37aef6778b904de0bc11746225c2e8",
          "changed A17 cover")
    return {address(r): restrictions(r) for r in rows(path)}


def prepare(root, out):
    out.mkdir(exist_ok=True, parents=True)
    old = root / A17
    pins = {k: v for v, k in (s.split() for s in (PUB / "benchmark-a17-b17.sha256").read_text().splitlines())}
    for path in ("protected/retained-trees.tsv", "protected/retained.tsv", "conditioned/queue.tsv",
                 "conditioned/witnesses.tsv"):
        check(digest(old / path) == pins[path], "changed A17 source " + path)
    for folder, pin in [(A16, "9e7054309da4ae67d5cb886315d1aaf7c338ca5dd3967b33986d980141861266"),
                        (A17, "cbd1106d64cb07df56c803a11dd7d310fd181425956700be38cfbeab55789d56")]:
        check(digest(root / folder / "founder/parent-history.tsv") == pin, "changed donors")
    e = Experiment(root)
    donors = list(samples(e, root / A16 / "founder", old / "founder"))
    check(len(donors) == 34, "donor pool")
    original, updated = baseline(root), cover(root)
    mass = {address(r): int(r["mass"]) for r in rows(old / "transfer/survivors.tsv")}
    anchors = defaultdict(list)
    for r in rows(old / "conditioned/witnesses.tsv"):
        anchors[address(r)].append(e.read(parse(r["clades"])))
    starts = {address(r): int(r["start"]) for r in rows(old / "protected/retained.tsv") if r["step"] == "0"}
    shortlist = [address(r) for r in rows(old / "conditioned/queue.tsv") if int(r["closest"])]
    check(set(shortlist) == starts.keys() and len(shortlist) == 24, "wrong historical agenda")
    # Keep every selected A16 piece to compare against A17 at fixed inputs.
    # Issue a separate closest descendant on each replaced piece.
    agenda = [("original", key, key, restrictions(original[key])) for key in shortlist]
    for key in shortlist:
        req, ban = restrictions(original[key])
        if key in updated:
            check((req, ban) == updated[key], "unexpected continuation identity")
            continue
        choices = [k for k, (a, b) in updated.items() if k[0] == key[0] and req <= a and ban <= b]
        if choices:
            def distance(k):
                a, b = updated[k]
                return min(len(a - dict(t).keys()) + len(b & dict(t).keys()) for t in donors), -mass[k], k
            child = min(choices, key=distance)
            agenda.append(("refresh", key, child, updated[child]))
    selected = {k for _, _, k, _ in agenda}
    for box in (196, 32, 72, 61):
        key = min((k for k in updated if k[0] == box and k not in selected), key=lambda k: (-mass[k], k))
        agenda.append(("mass", key, key, updated[key]))
    cases, trees = [], []
    for case, (scope, parent, key, (req, ban)) in enumerate(agenda):
        groups = levels(e, req)
        def distance(tree):
            rights = dict(tree).keys()
            return len(req - rights) + len(ban & rights)
        pool = []
        for donor in sorted(donors, key=distance)[:6]:
            t = repair(e, donor, groups, req, ban)
            if t:
                pool.append(t)
        if scope == "original":
            pool.extend(anchors[key])
        if not pool:
            check(scope != "original", "lost A17 starting cell")
            print("no repaired donor", scope, key, flush=True)
            continue
        tree = min(pool, key=e.score)
        start = e.score(tree)
        if scope == "original":
            check(start == starts[key], "changed starting score")
        check(all(req <= proper(t) and not proper(t) & ban for t in pool), "invalid repair")
        # A17 used the six repaired trees and the best beam witness if it won.
        if scope == "original" and anchors[key]:
            pool = pool[:-len(anchors[key])]
        pool = list({t.key: t for t in [tree, *pool]}.values())
        cases.append((case, scope, *parent, *key, int(key in updated), start, len(pool), tags(req), tags(ban)))
        trees.extend((case, i, e.score(t), t.key.hex(), tags(proper(t))) for i, t in enumerate(pool))
        print(case, scope, key, start, len(pool), flush=True)
    table(out/"cases.tsv", "case scope old_box old_piece box piece active start founders required forbidden", cases)
    table(out/"seeds.tsv", "case owner score key clades", trees)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    prepare(args.source, args.out)
