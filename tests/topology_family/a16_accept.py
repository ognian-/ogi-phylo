"""Directed loss over nested common cuts, using the A15 founders and fixtures.

python3 -B tests/topology_family/a16_accept.py LARCH3 RESULTS_ROOT NEW_WORK_DIR
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
import json
from pathlib import Path

from a14_exchange import records, run
from a15_exchange import audit
from a15_founder import check, table
from a15_founder_native import digest
from a16_accept_grammar import A15, NESTED
from optimal import DNA, clades
from refinements import Panel
from strassen_windows import paths


def classify(out):
    stats = Counter()
    cells = defaultdict(dict)
    for r in records(out / "swaps.tsv"):
        m, x, c = int(r["clade"], 16), int(r["inside"]), int(r["context"])
        cells[m][x, c] = int(r["state"]), int(r["excess"]), int(r["outside_count"])
    entries = records(out / "directed.tsv")
    pairs = {(int(r["clade"], 16), int(r["x"]), int(r["y"])): r for r in entries}
    check(len(pairs) == len(entries), "duplicate directed row")
    failed = set()
    for m, rows in cells.items():
        ids = sorted({x for x, _ in rows})
        cols = sorted({c for _, c in rows})
        if len(ids) == 1:
            continue
        failed.add(m)
        for x, y in combinations(ids, 2):
            r = pairs.pop((m, x, y))
            a, b = rows[x, 0][0], rows[y, 0][0]
            check(int(r["state_x"]) == a and int(r["state_y"]) == b, "unknown states")
            actual = Counter()
            witness = {}
            for c in cols:
                u, p, w = rows[x, c]
                v, q, z = rows[y, c]
                check(a == u and b == v and w == z > 0, "inconsistent addresses")
                if p != q:
                    witness.setdefault("witness_price", c)
                if p == q == 0:
                    actual["shared"] += w
                elif not p:
                    witness.setdefault("witness_xy", c)
                    actual["x_only"] += w
                    actual["loss_xy"] += w * q
                elif not q:
                    witness.setdefault("witness_yx", c)
                    actual["y_only"] += w
                    actual["loss_yx"] += w * p
                actual["squared_gap"] += w * (p - q)**2
            for field in ("shared", "x_only", "y_only", "loss_xy", "loss_yx", "squared_gap"):
                check(int(r[field]) == actual[field], "wrong directed weight")
            for field in ("witness_price", "witness_xy", "witness_yx"):
                check(r[field] == str(witness.get(field, "-")), "invalid first separation")
            cuts = int(actual["x_only"] > 0) + int(actual["y_only"] > 0)
            check((cuts == 0) == (a == b), "directed equivalence failed")
            stats[("equal_acceptance", "strict_inclusion", "incomparable")[cuts]] += 1
            stats["equal_live_prices"] += not actual["squared_gap"]
            stats["directed_pairs"] += 1
    check(not pairs, "extra directed pairs")
    report = json.loads((out / "RESULT.json").read_bytes())
    for name in ("equal_acceptance", "strict_inclusion", "incomparable", "directed_pairs", "equal_live_prices"):
        check(stats[name] == report[name], "wrong directed totals")
    return failed, stats


def regression(binary, work):
    # This seven-tip analogue of the 32104/32106 failure has a common
    # boundary below an optional ancestor absent in every winner.
    rows = ["CA", "AA", "AA", "CC", "CA", "AC", "CA"]
    panel = Panel("AA", rows[:6])
    panel.names = [f"tip_{i:02d}" for i in range(len(rows))]
    panel.rows = rows
    shapes = [((((((0, 1), 2), 5), 6), 4), 3),
              ((((((0, 2), 1), 6), 3), 4), 5),
              ((((0, 1), 2), (3, (4, 6))), 5),
              (((((0, 1), 2), 6), (4, 5)), 3),
              ((((0, (1, 2)), 4), 6), (3, 5))]
    files = []
    for i, t in enumerate(shapes):
        source = work / f"dead-{i}.pb"
        source.write_bytes(panel.witness(tree=t, stem=False)[0])
        files.append(source)
    original, out = work / "dead-full", work / "dead-compact"
    run(binary, files, original, locality=False)
    for verify in (False, True):
        run(binary, files, out, locality=False, verify=verify, extra=["--compact", "--directed"])
    columns = [bytes(1 << DNA.index(x) for x in col) for col in zip(panel.ref, *rows, strict=True)]
    members = [frozenset(clades(t)[1][:-1]) for t in shapes]
    audit(out, original, members, len(rows), columns)
    check(7 in classify(out)[0], "expected a coupled three-tip boundary")


def main(binary, source, work):
    work.mkdir()
    regression(binary, work)
    tests = source / A15 / "exchange"
    flags = ["--compact", "--directed"]
    tiny = Counter()
    for j in range(60):
        name = f"case-{j}"
        inputs = sorted(tests.glob(name + "-*.pb"))
        out = work / name
        run(binary, inputs, out, extra=flags)
        run(binary, inputs, out, verify=True, extra=flags)
        for file in ("swaps", "states", "rules", "witnesses"):
            check((out / f"{file}.tsv").read_bytes() == (tests / f"compact-{j}/{file}.tsv").read_bytes(),
                  "A15 literal input control changed")
        _, stats = classify(out)
        tiny.update(stats)
    print("60 controls", dict(tiny))
    folder = source / "atg-horizons.MyeWrJQf"
    ledger = folder / "signal/anchors.json"
    check(digest(ledger) == "3b5403f8d5cdf3deb5952cd2f3f8f7cfae2c9ad31653a46e8cdade953749662e", "founders")
    founders = [folder / r["witness"] for r in json.loads(ledger.read_bytes()) if r["score"] == 629]
    _, members, columns, n = paths(source)
    out = work / "nested"
    costs = []
    for verify in (False, True):
        info = run(binary, founders, out, locality=False, extra=flags, verify=verify)
        costs.append([info["operation"], info["work"], info["peak_bytes"], info["elapsed_ns"]])
    report, _, _ = audit(out, tests / "grammar-full", members, n, columns)
    failed, stats = classify(out)
    check(failed == NESTED and stats["directed_pairs"] == 13 and report["score"] == 629, "nested cuts")
    print("d10", dict(stats))
    table(work / "cost.tsv", "operation work peak_bytes elapsed_ns", costs)
    reverse = work / "reverse"
    run(binary, founders[::-1], reverse, locality=False, extra=flags)
    for path in out.glob("*.tsv"):
        check(path.read_bytes() == (reverse / path.name).read_bytes(), "founder order changed result")
    path = out / "directed.tsv"
    data = path.read_bytes()
    path.write_bytes(data.replace(b"\t0\t", b"\t1\t", 1))
    check(path.read_bytes() != data, "mutation did nothing")
    run(binary, founders, out, locality=False, extra=flags, verify=True, status=2)
    path.write_bytes(data)
    run(binary, founders, out, locality=False, extra=flags, verify=True)
    for extra, code in ((["--directed"], 2), (flags + ["--directed"], 2),
                        (flags + ["--work", str(costs[0][1] - 1)], 3), (flags + ["--max-limbs", "1"], 3)):
        run(binary, founders, work / "limited", locality=False, extra=extra, status=code)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for key in ("binary", "source", "work"):
        p.add_argument(key, type=Path)
    args = p.parse_args()
    main(args.binary, args.source, args.work)
