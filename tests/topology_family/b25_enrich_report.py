"""Reconcile B25 acquisition, paired contacts and restricted counts."""
from collections import Counter
import csv
from io import StringIO
from itertools import groupby
import json
from pathlib import Path
import sys

from b17_rectangles import digest
from b18_rectangles import table
from independent import replay
from signals import measurements


def tsv(x, name, fields, rows, check):
    output = StringIO()
    writer = csv.writer(output, delimiter="\t", lineterminator="\n")
    writer.writerow(fields.split())
    writer.writerows(rows)
    data = output.getvalue().encode()
    if check:
        assert data == (x / name).read_bytes(), name
    else:
        (x / name).write_bytes(data)


def numbers(row, *skip):
    return {k: int(v) for k, v in row.items() if k not in skip}


def source(root, result):
    tree = root / "larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
    assert digest(tree) == result["source_sha256"]
    g = replay.native(tree)
    obs, _, _, score, _ = replay.parse_tree(g, literal=True)
    key = replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id)
    assert key == (result["reference_sha256"], result["observations_sha256"])
    assert score == 629 and len(obs) == 297 and len(g.reference) == 667
    ranks = {name: i for i, name in enumerate(sorted(obs))}
    assert [name.decode() for name in ranks] == result["mask_order"]
    columns = [bytearray([1 << b"ACGT".index(c)]) * 298 for c in g.reference.upper()]
    for leaf, values in obs.items():
        for site, mask in values:
            columns[site - 1][ranks[leaf] + 1] = mask
    return ranks, key, columns


def fixed_clades(x, root, original, check):
    data = (root / "larch3-A19-B19.eMcgLgLA/enrichment/obs.txt").read_text().split()
    n, width = map(int, data[:2])
    columns = [(j, c) for j, c in enumerate(original, 1) if len(set(c)) > 1]
    assert len(columns) == width == 312 and n == 297
    for k, (_, col) in enumerate(columns):
        assert bytes(int(row[k], 16) for row in data[2:]) == col
    assert (columns[26][0], columns[134][0]) == (57, 372)
    named = {}
    for k in (26, 134):
        for r in table(x / f"exceptions-{k}.tsv"):
            key = k, r["middle"]
            assert key not in named and int(r["active_column"]) == k
            assert int(r["complete_unseen_rectangle"]) == 1
            a, b, c, d = (int(r[f]) for f in ("x0", "x1", "y0", "y1"))
            delta = int(not a & c) + int(not b & d) - int(not a & d) - int(not b & c)
            assert delta == int(r["delta"]) != 0
            named[key] = delta
    totals = {}
    seen = set()
    actual = {}
    for r in table(x / "physical.tsv"):
        k, m, mode = int(r["active_column"]), r["middle"], r["mode"]
        assert (k, m, mode) not in seen and (k, m) in named
        seen.add((k, m, mode))
        p = [int(r["P" + suffix]) for suffix in ("00", "01", "10", "11")]
        delta = p[0] + p[3] - p[1] - p[2]
        assert int(r["Dtotal"]) == delta and not int(r["extra_sites"])
        assert min(p) >= 629 and int(r["D26"]) + int(r["D134"]) == delta
        if mode == "realized":
            assert int(r[f"D{k}"]) == named[k, m]
            actual[k, m] = p
        for model, correction in (("anchors", 0), ("site57", int(r["D26"])),
                                  ("both", int(r["D26"]) + int(r["D134"]))):
            c = totals.setdefault((k, mode, model), Counter())
            c["rectangles"] += 1
            for i, truth in enumerate(p):
                # Rotate which entry is held out. The other three are known.
                estimate = p[i ^ 1] + p[i ^ 2] - p[i ^ 3] + (1 if i in (0, 3) else -1) * correction
                c["entries"] += 1
                c["winners"] += truth == 629
                c["error"] += truth != estimate
                c["false_neutral"] += estimate == 629 and truth > 629
                c["missed_neutral"] += estimate != 629 and truth == 629
                if model == "both":
                    assert truth == estimate
    assert seen == {(k, m, mode) for k, m in named for mode in ("realized", "literal")}
    found = set()
    for r in table(x / "physical-trees.tsv"):
        key = int(r["active_column"]), r["middle"]
        cell = 2 * int(r["i"]) + int(r["j"])
        assert (key, cell) not in found and actual[key][cell] == int(r["price"])
        found.add((key, cell))
        leaves = set()
        stack = 0
        for t in r["postfix"].split():
            if t == "-":
                assert stack >= 2
                stack -= 1
            else:
                leaves.add(int(t))
                stack += 1
        assert stack == 1 and leaves == set(range(298))
    assert len(found) == 4 * len(named)
    fields = "rectangles entries winners error false_neutral missed_neutral"
    rows = [[columns[k][0], mode, model, *(c[f] for f in fields.split())]
            for (k, mode, model), c in sorted(totals.items())]
    tsv(x, "corrections.tsv", "source_site mode model " + fields, rows, check)


def acquisition(x, batch, old):
    inv = numbers(table(x / "inventory.tsv")[0])
    assert inv["accepted"] + inv["dormant"] == inv["paid"] == old["splits"]
    scope = numbers(table(x / "scope.tsv")[0])
    assert (scope["states"], scope["products"], scope["count"]) == (
        batch["live_states"], batch["live_rules"], batch["optimum"])
    workspace = [numbers(t) for t in table(x / "workspace.tsv")]
    assert [r["source"] for r in workspace] == [0, 1, 2]
    targets = 0
    for r in workspace:
        price = "stale-prices.tsv" if not r["source"] else "fresh-prices.tsv"
        rows = [numbers(t) for t in table(x / price) if int(t["biased"]) == (r["source"] == 2)]
        assert sum(t["draws"] for t in rows) == 6000000
        assert min(t["price"] for t in rows) == 629
        singles = sum(t["draws"] for t in rows if t["price"] == 629 and t["fresh"] in (1, 2))
        pairs = sum(t["draws"] for t in rows if t["price"] == 629 and t["fresh"] == 3)
        assert (singles, pairs) == (r["singles"], r["pairs"])
        targets += r["new_rights"]
        assert targets == r["cumulative"]
    assert sum(r["singles"] + r["pairs"] for r in workspace) == scope["packets"]
    assert scope["rights"] == targets == batch["splits"] - inv["paid"]
    manifest = table(x / "full/menu-inputs.tsv")
    assert [int(r["added"]) for r in manifest] == [inv["accepted"], inv["dormant"], targets]
    for r in manifest[1:]:
        assert int(r["links"]) == int(r["added"])
    return scope


def licensing(x, old, scope, check):
    counts = {r["arm"]: numbers(r, "arm") for r in table(x / "counts.tsv")}
    expected = {"prefix", "singles", "stale", "fresh", "tempered", "expanded"}
    expected.update(a + "-" + b for a in ("proxy", "old", "plain", "live") for b in ("pool", "alt"))
    openings = {f"open-{a}-{s}" for a in ("proxy", "exact") for s in range(3)}
    expected.update(openings)
    labels = ["matched-" + c for c in ("intact", "plain", "live", "bonus")]
    assert set(counts) == expected.union(labels)
    for r in table(x / "prices.tsv"):
        p = numbers(r, "basis")
        assert p["lower_gain"] + p["upper_gain"] + p["interaction"] == p["combined"]
        assert p["pairs"] >= p["positive_interaction"] >= p["no_single_gain"]
        if r["basis"] == "old":
            assert p["pairs"] + p["singles"] == scope["packets"]
    for arm, r in counts.items():
        assert min(r.values()) >= 0
        ref = old if arm == "prefix" or arm in openings else counts["singles" if arm in labels else "prefix"]["count"]
        assert ref == r["base"]
        assert scope["count"] >= r["count"] == ref + r["gain"]
        assert r["gain"] == r["individual"] + r["within_pair"] + r["across_packets"]
        if arm in expected:
            assert r["stale"] + r["fresh"] + r["tempered"] == r["singles"] + r["pairs"]
            if arm in openings:
                assert (r["slots"], r["singles"], r["pairs"]) == (200000, 150000, 25000)
                assert r[("stale", "fresh", "tempered")[int(arm[-1])]] == 175000
            elif arm == "prefix":
                assert (r["slots"], r["singles"], r["pairs"]) == (400000, 300000, 50000)
            else:
                pairs = 0 if arm == "singles" else 25000
                assert (r["slots"], r["singles"], r["pairs"]) == (550000 + 2 * pairs, 150000, pairs)
            if arm.endswith("-alt") or arm == "prefix":
                assert r["stale"] == r["fresh"] and not r["tempered"]
    # Audit disjoint charging in the physical ledgers independently of the DP.
    charged = bytearray(scope["rights"] + 1)
    groups = set()
    singles = bytearray(len(charged))
    orders = {}
    with (x / "buys.tsv").open("rb") as stream:
        next(stream)
        for key, rows in groupby(stream, lambda row: row.split(b"\t", 1)[0].decode()):
            assert key not in groups
            groups.add(key)
            flags = bytearray(len(charged)) if key in openings else (
                charged if key == "prefix" else charged.copy())
            sources = [0, 0, 0]
            tail = set()
            for row in rows:
                _, source, probe, lo, up = row.split()
                source, probe, lo, up = map(int, (source, probe, lo, up))
                assert (probe >= 6000000) == (source == 2)
                sources[source] += 1
                for right in (lo, up):
                    if right:
                        assert not flags[right]
                        flags[right] = 1
                        tail.add(right)
                if key == "live-pool" and not (lo and up):
                    singles[lo or up] = 1
                if key == "singles":
                    assert singles[lo or up]
            r = counts[key]
            assert sources == [r["stale"], r["fresh"], r["tempered"]]
            assert sum(flags) == r["slots"]
            if key not in ("prefix", "singles"):
                assert len(tail) == 200000
                orders[key] = tail
    assert groups == expected
    assert sum(singles) == 150000
    contrasts = [(s + "-alt", s + "-pool") for s in ("proxy", "old", "plain", "live")]
    contrasts += [(s, "live-pool") for s in ("proxy-pool", "old-pool", "plain-pool", "stale", "fresh")]
    contrasts += [("live-pool", "expanded")]
    contrasts += [(f"open-{k}-1", f"open-{k}-2") for k in ("proxy", "exact")]
    delta = []
    for left, right in contrasts:
        shared = len(orders[left] & orders[right])
        delta.append([left, right, shared, 200000 - shared,
                      *(counts[right][k] - counts[left][k]
                        for k in ("individual", "within_pair", "across_packets", "gain"))])
    tsv(x, "switches.tsv", "left right common_rights replaced_rights individual within_pair across_packets gain",
        delta, check)
    base = bytearray(a | b for a, b in zip(charged, singles))
    used = {k: base.copy() for k in labels}
    costs = {k: [0, 0] for k in labels}
    seen = set()
    changed = 0
    with (x / "contacts.tsv").open() as stream:
        for middle, rows in groupby(csv.DictReader(stream, delimiter="\t"), key=lambda r: r["middle"]):
            assert middle not in seen
            seen.add(middle)
            rows = list(rows)
            assert [r["arm"] for r in rows] == labels
            pairs = []
            for r in rows:
                arm = r["arm"]
                pair = int(r["lower"]), int(r["upper"])
                pairs.append(pair)
                for right in pair:
                    assert right and not used[arm][right]
                    used[arm][right] = 1
                costs[arm][0] += int(r["individual"])
                costs[arm][1] += int(r["interaction"])
            assert pairs[0] not in pairs[1:]
            changed += pairs[1] != pairs[2]
    summary = numbers(table(x / "bundles.tsv")[0])
    assert changed == summary["partner_changed"]
    assert 0 < len(seen) == summary["selected_middles"] <= 25000
    for k in labels:
        r = counts[k]
        assert r["pairs"] == len(seen) and r["slots"] == sum(used[k]) == 550000 + 2 * len(seen)
        assert costs[k] == [r["individual"], r["within_pair"]]


def run(x, root, check):
    old = numbers(table(root / "larch3-A24-B24.zSsgzIxi/enrichment/full/batches.tsv")[0])
    batch = numbers(table(x / "full/batches.tsv")[0])
    result = json.loads((x / "full/RESULT.json").read_bytes())
    ranks, key, columns = source(root, result)
    fixed_clades(x, root, columns, check)
    assert result["complete"] and not result["global_coverage"]
    assert result["score"] == batch["best"] == old["best"] == 629
    assert int(result["named_count"]) == batch["optimum"] > old["optimum"]
    sample = x / "full/restricted.pb"
    assert digest(sample) == result["witness_sha256"]
    assert measurements(sample, ranks, key, columns)[0] == 629
    p = list(map(int, (x / "product.tsv").read_text().split()))
    assert p[15:18] == [old["optimum"], 0, batch["optimum"] - old["optimum"]]
    scope = acquisition(x, batch, old)
    licensing(x, old["optimum"], scope, check)
    meters = []
    for op, name in (("produce", "symbolic-topologies"), ("verify", "verify-symbolic")):
        m = json.loads((x / f"full.{op}.json").read_bytes())
        assert m["complete"] and m["operation"] == name
        meters.append([op, m["work"], m["peak_bytes"], m["elapsed_ns"]])
    tsv(x, "meters.tsv", "op work bytes elapsed_ns", meters, check)
    tsv(x, "result.tsv", "price old common lost new total paid joins native_work replay_work",
        [[629, old["optimum"], *p[15:18], batch["optimum"], batch["splits"], batch["joins"],
          meters[0][1], meters[1][1]]], check)
    files = [f.name for f in x.glob("*.tsv") if f.name not in ("meters.tsv", "pins.tsv")]
    files += ["protocol.txt", "lock.sha256", "holdout.sha256", "full/batches.tsv", "full/menu-inputs.tsv",
              "full/RESULT.json", "full/restricted.tsv", "full/restricted.pb"]
    hashes = {name: digest(x / name) for name in sorted(files)}
    for r, name in zip(table(x / "full/menu-inputs.tsv")[1:], ("dormant.tsv", "claims.tsv")):
        assert hashes[name] == r["sha256"]
    for manifest in ("lock.sha256", "holdout.sha256"):
        for row in (x / manifest).read_text().splitlines():
            expected, name = row.split()
            assert hashes[name] == expected, name
    tsv(x, "pins.tsv", "file sha256", hashes.items(), check)
    print("B25", batch["optimum"], batch["optimum"] / old["optimum"])


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
