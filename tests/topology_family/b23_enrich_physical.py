"""Check every selected origin and exclusion. Reconstruct example trees."""
from collections import Counter, defaultdict
import csv
from pathlib import Path
import sys
from a15_founder import Experiment, nodes, parse
from b18_rectangles import table


def read_origins(x, grammar, examples):
    labels = []
    with grammar.open("rb") as stream:
        next(stream)
        for line in stream:
            state, mask, _ = line.split(b"\t", 2)
            assert int(state) == len(labels)
            labels.append(int(mask, 16))
    selected = {}
    sources = {}
    novel = set()
    eligible = set()
    rescue = set()
    cross = Counter()
    seen = Counter()
    with (x / "selected.tsv").open() as stream:
        for r in csv.DictReader(stream, delimiter="\t"):
            arm = r["arm"]
            i = int(r["i"])
            assert i == seen[arm]
            seen[arm] += 1
            if (arm, i) in examples:
                selected[arm, i] = r
            middle = int(r["middle"], 16)
            origins = []
            for side in ("lo_", "hi_"):
                probe = int(r[side+"probe"])
                ids = tuple(int(r[side+key]) for key in "pcxyz")
                value = (*ids, int(r[side+"cost"]))
                assert sources.setdefault(probe, value) == value
                p, c, a, y, z = (labels[k] for k in ids)
                assert a | z == middle and a | y == c and c | z == p
                assert not (a & y or c & z)
                origins.append((min(a,z), max(a,z), y))
            l, u = origins
            if l != u:
                assert arm in "CFADXI" and l[0] != u[0] and l[2] != u[2]
                novel.add((l[0], l[1], u[2]))
                cross[arm] += 1
            else:
                assert arm in "WAH" and r["lo_probe"] == r["hi_probe"]
            if arm == "D":
                rescue.add((middle, u[2]))
            if arm == "X":
                eligible.add(middle)
    possible_whole = set()
    with (x / "missing.tsv").open("rb") as stream:
        next(stream)
        for row in stream:
            probe, p, c, a, y, z, cost = map(int, row.split(b"\t", 7)[:7])
            if probe in sources:
                assert sources.pop(probe) == (p, c, a, y, z, cost)
            a, z, y = labels[a], labels[z], labels[y]
            assert (min(a,z), max(a,z), y) not in novel
            if cost == 629:
                assert (a | z, y) not in rescue
                if a | z in eligible:
                    possible_whole.add(a | z)
    assert not sources and len(possible_whole) == seen["C"] and len(eligible) == seen["X"]
    with (x / "origins.tsv").open("w") as stream:
        print("arm", "selected", "undrawn", "intact", sep="\t", file=stream)
        for k in seen:
            print(k, seen[k], cross[k], seen[k]-cross[k], sep="\t", file=stream)
    return selected


def run(x, root):
    grammar = root / "larch3-A22-B22.UlN4aieW/enrichment/full/restricted.tsv"
    rows = table(x / "physical.tsv")
    wanted = {(r["arm"], int(r["i"])) for r in rows}
    selected = read_origins(x, grammar, wanted)
    assert wanted == selected.keys()
    e = Experiment(root)
    folder = x / "literal"
    folder.mkdir(exist_ok=True)
    records = []
    samples = defaultdict(set)
    menus = {}
    for arm in sorted({k for k, _ in wanted}):
        with (x / (arm + ".tsv")).open() as stream:
            next(stream)
            for i, line in enumerate(stream):
                if (arm, i//2) in wanted:
                    menus[arm, i//2, i%2] = tuple(int(x,16) for x in line.split())
    for r in rows:
        arm, i = r["arm"], int(r["i"])
        q = selected[arm, i]
        m = int(q["middle"],16)
        l = menus[arm, i, 0]
        u = menus[arm, i, 1]
        assert l[0] == m and m in u[1:]
        costs = [629, int(q["lo_cost"]), 629, int(q["hi_cost"]), int(q["cost"])]
        sets = {}
        for tag, price in zip(("l_old","l_offer","h_old","h_offer","bought"), costs, strict=True):
            topology = parse(r[tag])
            t = e.read(topology)
            assert e.score(t) == price
            samples[price].add(topology)
            sets[tag] = {node.rule for node in nodes(t) if node.left}
            if i == 0:
                e.export(t,folder / f"{arm}-{tag}.pb")
        l_orig, l_alt, h_orig, h_alt, bought = sets.values()
        assert len(l_alt-l_orig) == len(h_alt-h_orig) == 2
        assert l in l_alt-l_orig and u in h_alt-h_orig
        assert u not in l_alt and l not in h_alt
        assert bought == ({edge for edge in l_alt if edge[0]&m == edge[0]} |
                          {edge for edge in h_alt if edge[0]&m != edge[0]})
        assert bought - (l_orig|h_orig) == {l, u}
        records.append([arm, i, q["lo_probe"], q["hi_probe"], len(l_orig-h_orig), *costs])
    e.verify(samples)
    with (x / "literal.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow("arm i lower_probe upper_probe changed_splits old_lower whole_lower old_upper whole_upper crossed".split())
        writer.writerows(records)
    print("B23 literals", len(records), "Sankoff", e.work["verified"])


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    run(*map(Path,sys.argv[1:]))
