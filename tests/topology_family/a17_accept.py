"""Research driver for the independent d10 sibling-derivative and evolution audit."""
import csv
from hashlib import sha256
import json
import subprocess
import sys
from pathlib import Path

from a15_founder import Experiment, check


def write(path, fields, rows):
    with path.open("w") as f:
        print(fields.replace(" ", "\t"), file=f)
        for row in rows:
            print(*row, sep="\t", file=f)


def invoke(work, *args):
    print(*args, flush=True)
    return subprocess.check_output([work / "audit", *args], text=True).strip().split("\t")


def sources(root, native, work):
    a16 = root / "larch3-A16-B16.MlbTX4vQ"
    panels = {"D": a16 / "acceptance/donors/pair", "H": a16 / "expansion/run/iterated",
              "F": a16 / "acceptance/fresh-iterated", "P": a16 / "pool/both"}
    for series in ("P", "F", "H"):
        yield series, panels[series], "closure"
    for series, path in panels.items():
        for phase in ("wave-1", "splice", "reprice"):
            yield f"{series}-{phase}", path, phase
    for series, path in (("U", "union"), ("B1", "batch1"), ("B2", "batch2"), ("B3", "batch3")):
        yield series, native / path, "repriced"
    yield "T", native / "target", "closure"
    yield "S", work / "scout-result", "repriced"
    yield "C", native / "combined", "repriced"
    yield "J", work / "joint-result", "repriced"


def build(root, native, work, e):
    obs = work / "obs.txt"
    results, costs = [], []
    for stem, path, phase in sources(root, native, work):
        receipt = json.loads((path / "RESULT.json").read_text())
        check(receipt["mask_order"] == list(e.names) and receipt["complete"] is True and
              receipt["global_coverage"] is False and receipt["score"] == 629, "wrong d10 receipt")
        if phase in ("repriced", "closure"):
            count = receipt["named_count"]
        else:
            with (path / "expansion.tsv").open() as f:
                rows = {r["panel"]: r for r in csv.DictReader(f, delimiter="\t")}
            check(rows[phase]["best"] == "629", "wrong A16 price")
            count = rows[phase]["optimum"]
        fields = invoke(work, "build", obs, path / (phase + ".tsv"), str(count), work / stem, "support")
        print(*fields, flush=True)
        results.append((stem, *fields[:-2]))
        costs.append((stem, *fields[-2:]))
    write(work / "d10-accept.tsv", "panel states rules spans splits named classes products signature_entries comparisons", results)
    write(work / "d10-accept-cost.tsv", "panel peak_KiB elapsed_ms", costs)


def transitions():
    for series in "DHFP":
        yield f"{series}-wave-1", f"{series}-splice"
        yield f"{series}-splice", f"{series}-reprice"
        if series != "D":
            yield f"{series}-reprice", series
    yield "H", "F"
    for prior in ("H", "F"):
        yield prior, "P"
        yield prior, "U"
    yield "U", "P"
    yield "U", "B1"
    yield "B1", "B2"
    yield "B2", "B3"
    yield "B3", "P"
    yield "U", "T"
    yield "P", "T"
    yield "P", "S"
    yield "S", "T"
    yield "P", "C"
    yield "T", "C"
    yield "S", "J"
    yield "C", "J"


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def compare(work):
    counts = {r["panel"]: r["named"] for r in read(work / "d10-accept.tsv")}
    fields = ("before after old_states new_states intersecting_pairs old_gone old_split spans_split max_images "
              "new_unseen new_merged spans_merged max_preimages equal_contexts gained_contexts lost_contexts "
              "crossed_contexts overlap dropped added dropped_local dropped_exterior added_local added_exterior "
              "novel_splits positive_alone best_alone add_zero add_one add_two add_three_plus")
    results, costs = [], []
    for old, new in transitions():
        values = invoke(work, "compare", work / (old + ".q.tsv"), counts[old], work / (new + ".q.tsv"), counts[new])
        row = (old, new, *values[:-2])
        r = dict(zip(fields.split(), row, strict=True))
        print(*row[:17], flush=True)
        if (old, new) not in (("H", "F"), ("P", "T"), ("S", "T")):
            check(int(r["dropped"]) == 0 and int(r["crossed_contexts"]) == 0, "required inclusion")
        if old.endswith("-splice"):
            check(int(r["novel_splits"]) == 0, "repricing changed available split set")
        elif int(r["add_zero"]):
            raise ValueError(f"{old} {new}: lost zero-novel language at fixed price")
        results.append(row)
        costs.append((old, new, *values[-2:]))
    write(work / "d10-accept-transitions.tsv", fields, results)
    write(work / "d10-accept-compare-cost.tsv", "before after peak_KiB elapsed_ms", costs)
    reference = Path(__file__).resolve().parents[2] / "publication/A16-B16"
    rows = read(work / "d10-accept-transitions.tsv")
    for pinned, row in zip(read(reference / "b16-evolution.tsv"), rows[:2], strict=True):
        check(all(value == row[k].removeprefix("D-") for k, value in pinned.items()), "B16 evolution")
    pair = {(r["before"], r["after"]): r for r in rows}
    previous, = read(reference / "d10-pool-overlap.tsv")
    check(previous["old_inter_fresh"] == pair["H", "F"]["overlap"], "historical intersection")
    check(previous["reused_splits"] == counts["U"] and previous["novel_split"] == pair["U", "P"]["added"],
          "historical pooled partition")
    check(counts["P"] == counts["B3"] == pair["B3", "P"]["overlap"], "B3 equality failed")


def observations(root, work):
    e = Experiment(root)
    cols = [col for col in e.columns if len(set(col)) > 1]
    obs = work / "obs.txt"
    with obs.open("w") as f:
        print(e.n, len(cols), file=f)
        for seq in zip(*cols):
            print("".join(format(mask, "x") for mask in seq), file=f)
    return e


def scout(tool, root, work):
    pool = root / "larch3-A16-B16.MlbTX4vQ/pool"
    grammar = pool / "both/closure.tsv"
    expected = json.loads((pool / "both/RESULT.json").read_text())["named_count"]
    args = [work / "scout", work / "obs.txt", grammar, expected, work / "scout", "8192"]
    with (work / "scout.log").open("w") as out:
        subprocess.run(args, check=True, stdout=out)
    source = root / "larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
    reprice(tool, source, work, "scout", grammar, work / "scout.splits.tsv")


def reprice(tool, source, work, stem, *inputs):
    menus = work / (stem + ".list")
    menus.write_text("".join(f"{p}\n" for p in inputs))
    dest = work / (stem + "-result")
    for cmd, flag, action in (("symbolic-topologies", "--out", "produce"), ("verify-symbolic", "--result", "verify")):
        args = [tool, cmd, "--source", source, "--menus", menus, "--memory-mib", "6144", "--seconds", "1200",
                "--work", "80000000000", flag, dest]
        with (work / f"{stem}-{action}.json").open("w") as out:
            subprocess.run(args, check=True, stdout=out)


def validate_scout(e, work):
    fields = (work / "scout.log").read_text().strip().split("\t")
    topology = frozenset(int(m, 16) for m in (work / "scout.clades").read_text().splitlines())
    unseen = fields[7]
    check(int(unseen, 16) in topology and len(topology) == 295, "bad NNI tree")
    with (work / "P.support.tsv").open() as f:
        check(not any(r.startswith(unseen + "\t") for r in f), "inherited clade")
    score = int(fields[6])
    tree = e.read(topology)
    check(e.score(tree) == score, "quartet price")
    e.verify({score: [topology]})
    e.export(tree, work / "scout.pb")
    return fields


def validate_result(work, fields):
    score = int(fields[6])
    rows = read(work / "scout-result/batches.tsv")
    result, = rows
    n, base = int(result["optimum"]), int(read(work / "d10-accept.tsv")[0]["named"])
    check(n > base and int(result["best"]) == score, "scout did not extend family")
    write(work / "d10-accept-scout.tsv",
          "tested neutral improved unseen_ties unseen_spans retained best new_clade peak_KiB elapsed_ms "
          "splits joins named extra", [(*fields, result["splits"], result["joins"], n, n - base)])


def controls(root, work):
    # Three tiny negative tests against an independent, existing A16 grammar.
    original = root / "larch3-A16-B16.MlbTX4vQ/acceptance/donors/pair"
    rows = (original / "wave-1.tsv").read_text().splitlines()
    expected = next(r["optimum"] for r in read(original / "expansion.tsv") if r["panel"] == "wave-1")
    j = next(i for i, line in enumerate(rows[1:], 1) if "/" in line)
    tests = []
    for case, reason in (("repeated", "duplicate production"), ("leaf", "named count mismatch"),
                         ("root", "wrong root count")):
        broken = rows.copy()
        if case == "repeated":
            broken[j] += "," + rows[j].split("\t")[-1].split(",")[0]
        if case == "leaf":
            broken[1] = "0\t1\t2\t-"
        count = "1" if case == "root" else expected
        path = work / "negative.tsv"
        path.write_text("\n".join(broken) + "\n")
        p = subprocess.run([work / "audit", "build", work / "obs.txt", path, count, work / "bad", "none"],
                           capture_output=True, text=True)
        check(p.returncode == 1 and reason in p.stderr, "unexpected negative result")
        tests.append((case, reason))
    path.unlink()
    write(work / "d10-accept-controls.tsv", "case rejected_for", tests)


def summarize(root, native, work):
    counts = {r["panel"]: int(r["named"]) for r in read(work / "d10-accept.tsv")}
    pairs = {(r["before"], r["after"]): r for r in read(work / "d10-accept-transitions.tsv")}
    check(set(pairs) == set(transitions()), "missing temporal edge")
    for (old, new), row in pairs.items():
        overlap, added = int(row["overlap"]), int(row["added"])
        check(overlap + added == counts[new] and overlap + int(row["dropped"]) == counts[old], "union identity")
        check(added == sum(int(row[k]) for k in ("add_zero", "add_one", "add_two", "add_three_plus")),
              "incomplete degree histogram")
        if (old, new) not in (("H", "F"), ("P", "T"), ("S", "T")):
            check(overlap == counts[old], "expected language inclusion")
        if not old.endswith("-splice"):
            check(int(row["add_zero"]) == 0, "new tree with no new split")
    unions = []
    for old in ("P", "S"):
        r = pairs[old, "T"]
        unions.append((old, "T", counts[old], counts["T"], r["overlap"], r["added"], counts[old] + int(r["added"])))
    check(unions[1][-1] >= unions[0][-1], "lost a tree in larger union")
    check(counts["C"] >= unions[0][-1] and counts["J"] >= unions[1][-1], "reprice lost input trees")
    check(int(pairs["P", "S"]["add_one"]) == 0 and int(pairs["P", "S"]["novel_splits"]) == 16384,
          "unexpected singleton NNI gain")
    write(work / "d10-accept-unions.tsv", "old other old_named other_named intersection exclusive_other union", unions)

    def digest(path):
        h = sha256()
        with path.open("rb") as f:
            while chunk := f.read(1024 * 1024):
                h.update(chunk)
        return h.hexdigest()

    rows = []
    for name, folder, phase in sources(root, native, work):
        g = digest(folder / (phase + ".tsv"))
        q = digest(work / (name + ".q.tsv"))
        s = digest(work / (name + ".support.tsv"))
        rows.append((name, g, q, s))
    check(rows[0][1:] == next(r[1:] for r in rows if r[0] == "B3"), "changed pooled grammar")
    write(work / "d10-accept-hashes.tsv", "panel grammar_sha256 quotient_sha256 support_sha256", rows)


def check_offers(work):
    # Every accepted package has a unique newly introduced middle clade.
    # Conditioned on one package, this clade cannot be reached or formed
    # without purchasing both of its productions.
    def support(stem):
        with (work / f"{stem}.support.tsv").open() as f:
            return {int(line.split("\t")[0], 16) for line in f}

    before, after = support("P"), support("S")
    acquired = after - before
    check(before <= after and len(acquired) == 8192, "wrong growth of S")
    old = before | {1 << i for i in range(297)} | {(1 << 297) - 1}
    proposals = read(work / "scout.splits.tsv")
    check(len(proposals) == 2 * len(acquired), "expected two rights per new clade")
    seen = set()
    for lower, upper in zip(proposals[::2], proposals[1::2], strict=True):
        m, x, y = (int(lower[k], 16) for k in ("parent", "left", "right"))
        p, a, b = (int(upper[k], 16) for k in ("parent", "left", "right"))
        check(m in acquired and x in old and y in old and x < y and not x & y and x | y == m, "wrong inner right")
        check(p in old and a < b and m in (a, b) and p ^ m in old and not a & b and a | b == p, "wrong outer right")
        seen.add(m)
    check(seen == acquired, "missing two-split package")


def native_costs(work):
    rows = []
    for stem in ("scout", "joint"):
        candidate, = read(work / f"{stem}-result/batches.tsv")
        for action in ("produce", "verify"):
            receipt = json.loads((work / f"{stem}-{action}.json").read_text())
            check(receipt["complete"] is True, "incomplete native command")
            rows.append((stem, action, candidate["splits"], candidate["joins"], receipt["work"],
                         receipt["peak_bytes"], receipt["elapsed_ns"]))
    write(work / "d10-accept-native.tsv", "panel command splits joins work peak_bytes elapsed_ns", rows)


def rank_pairs(work):
    # Old-clade scores use only P and the known proposal boundaries. A new
    # middle span separates precisely one two-split purchase. Differentiate
    # S independently at zero use of all such middle spans.
    from collections import Counter
    from fractions import Fraction

    offers = read(work / "scout.splits.tsv")
    local, classes = Counter(), Counter()
    with (work / "P.q.tsv").open() as f:
        next(f)
        for line in f:
            _, mask, n, _ = line.split("\t", 3)
            local[mask] += int(n)
            classes[mask] += 1
    with (work / "P.support.tsv").open() as f:
        support = {m: int(n) for m, n in (line.split("\t") for line in f)}
    support[mask] = local[mask]  # terminal row is the full root
    order = {}
    for lower, upper in zip(offers[::2], offers[1::2], strict=True):
        m, x, y = lower["parent"], lower["left"], lower["right"]
        p = upper["parent"]
        z = upper["right"] if upper["left"] == m else upper["left"]
        exact = all(classes[c] == 1 for c in (x, y, z, p))
        interior = local[x] * local[y] * local[z]
        exterior = Fraction(support[p], local[p])
        order[m] = exact, interior, exterior

    with (work / "S.q.tsv").open() as f:
        next(f)
        rows = [line.rstrip("\n").split("\t", 3) for line in f]
    fresh = [row[1] in order for row in rows]
    check(sum(fresh) == len(order), "multiple classes per new span")
    inside = [0] * len(rows)
    outside = [0] * len(rows)
    outside[-1] = 1

    def children(s):
        for pair in s.split(","):
            x, y = pair.split("/")
            yield int(x), int(y)

    for i, (_, _, _, child) in enumerate(rows):
        if child == "-":
            inside[i] = 1
        else:
            inside[i] = sum(inside[x] * inside[y] for x, y in children(child) if not fresh[x] and not fresh[y])
    check(inside[-1] == local[mask], "zero-purchase count")
    for i in reversed(range(len(rows))):
        child = rows[i][3]
        if fresh[i] or child == "-":
            continue
        for x, y in children(child):
            if not fresh[y]:
                outside[x] += outside[i] * inside[y]
            if not fresh[x]:
                outside[y] += outside[i] * inside[x]
    actual = {row[1]: inside[i] * outside[i] for i, row in enumerate(rows) if fresh[i]}
    check(set(actual) == set(order) and min(actual.values()) > 0, "missing individual witness")
    step = next(r for r in read(work / "d10-accept-transitions.tsv") if (r["before"], r["after"]) == ("P", "S"))
    check(sum(actual.values()) == int(step["add_two"]), "wrong total individual yield")
    for m, (exact, inside_count, outside_count) in order.items():
        if exact:
            check(actual[m] == inside_count * outside_count, "wrong old-boundary prediction")

    results = []
    for group in ("single_class", "all"):
        menu = [m for m in order if order[m][0] or group == "all"]
        total = sum(actual[m] for m in menu)
        for method, value in (("order", lambda m: 0), ("inside", lambda m: order[m][1]),
                              ("outside", lambda m: order[m][2]), ("joint", lambda m: order[m][1] * order[m][2]),
                              ("oracle", lambda m: actual[m])):
            ranked = sorted(menu, key=value, reverse=True)
            for k in (1, 16, 128, 512, 1024):
                results.append((group, len(menu), method, k, sum(actual[m] for m in ranked[:k]), total))
    write(work / "d10-accept-ranking.tsv", "panel offers policy k captured standalone_total", results)


def main():
    tool, root, native, work = (Path(s).resolve() for s in sys.argv[1:])
    e = observations(root, work)
    scout(tool, root, work)
    source = root / "larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb"
    reprice(tool, source, work, "joint", work / "scout-result/repriced.tsv", native / "target/closure.tsv")
    build(root, native, work, e)
    validate_result(work, validate_scout(e, work))
    controls(root, work)
    compare(work)
    summarize(root, native, work)
    check_offers(work)
    rank_pairs(work)
    native_costs(work)


if __name__ == "__main__":
    main()
