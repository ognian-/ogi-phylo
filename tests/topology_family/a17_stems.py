"""Audit conditional d6 witnesses against A16 and all final suffix permutations.

python3 -B tests/topology_family/a17_stems.py RESULTS_ROOT OUT palette|reroot
python3 -B tests/topology_family/a17_stems.py RESULTS_ROOT OUT summary
"""
import argparse
import csv
import json
from collections import Counter, defaultdict
from functools import cache
from itertools import permutations
from math import factorial
from pathlib import Path
from random import Random

from a16_stems import audited, bits, constraints, digest, hierarchy, inputs, panel, records, select, validate
from campaign import table
from optimal import check

PUB = Path(__file__).resolve().parents[2] / "publication"
MODES = ("palette", "reroot")
ARMS = ("native", "shuffle", "rarity", "carriers", "combined")
CONTROL = "draws legal admissible separating direct tested depth"
HEAD = "box functions gate_pairs mass old_draws old_tested draws bad_prefix legal admissible separating " \
       "direct tested depth moment_work search_work"


def pin(source, mode):
    path = source / "larch3-A16-B16.MlbTX4vQ/replay" / mode
    hashes = {k: v for v, k in (s.split() for s in (PUB / "benchmark-a16-b16.sha256").read_text().splitlines())}
    for name in ("stem-moments.tsv", "stem-probes.tsv", "regions.json"):
        check(digest(path / name) == hashes[f"replay/{mode}/{name}"], "foreign A16 witnesses")
    return path


def representatives(path, n):
    """Read the actual first-rule backpointers of every kept regional root.

    The A16 replay has already validated the complete local grammar.
    The hash guard prevents a substituted derivation or changed premise.
    Keep local clade sets for one chart at a time.
    """
    calls = inputs(path, n)
    wanted = defaultdict(list)
    for r in records(path / "regional.tsv"):
        if r["status"] == "keep":
            wanted[int(r["node"])].append((int(r["entry"]), int(r["cut"], 16)))
    accepted = defaultdict(set)
    chart = None
    for r in records(path / "regional-rules.tsv"):
        if chart != r["chart"]:
            chart = r["chart"]
            trees = {}
        node = int(r["node"])
        selected = ()
        if r["splits"] != "-":
            a, b = map(int, r["splits"].partition(",")[0].split("/"))
            selected = trees[a] + trees[b] + (int(r["mask"], 16),)
        trees[node] = selected
        for entry, cut in wanted.get(node, ()):
            tips = list(bits(cut))
            named = frozenset(sum(t for i, t in enumerate(tips) if m >> i & 1) for m in selected)
            for need, ban in calls[entry]:
                accepted[need, ban, cut].add(named)
    return accepted


def proof(path, keys):
    """Derive the necessary event from single-column price differences.

    The A16 independent full recount is a premise for the exact mass. Each
    retained one-term pair supplies its own signed first-moment check.
    """
    required = defaultdict(list)
    for r in records(path / "stem-moments.tsv"):
        if r["retained"] != "1" or r["varying"] != "1":
            continue
        a, x = keys[int(r["left"])]
        b, y = keys[int(r["right"])]
        positions = [s for s, (u, v) in enumerate(zip(x, y, strict=True), 1) if u != v]
        check(166 in positions and set(positions) <= {166, 636}, "foreign gate")
        # Raw site 636 is G for every retained root in the audited panel.
        delta = [a-b + sum(int(not (m & x[s-1])) - int(not (m & y[s-1]))
                           for s, m in ((166, mask), (636, 4))) for mask in (2, 8, 10)]
        check(delta == [0, 1, 0], "gate no longer forced")
        count = int(r["positive"]) - int(r["negative"])
        check(count == int(r["square"]) > 0, "wrong T-only count")
        required[int(r["box"])].append(count)
    return required


def fold(a, b):
    return tuple((x & y) or (x | y) for x, y in zip(a, b, strict=True))


def enumerate_orders(prefix, state, suffix, ban, prices, classes, successes=None):
    """Enumerate named orders including illegal ones. Score even non-T roots."""
    legal = allowed = wins = 0
    direct = conditioned = 0
    depth = -1
    winner = None
    for rank, rest in enumerate(permutations(suffix), 1):
        m, x = prefix, state[prefix]
        for k in rest:
            m |= k
            if m in ban:
                break
            x = fold(x, state[k])
        else:
            legal += 1
            allowed += x[0] == 8
            observed = {base + sum(not (a & b) for a, b in zip(label, x, strict=True))
                        for base, label in prices}
            if len(observed) == classes:
                check(x[0] == 8, "separator outside forced event")
                wins += 1
                if successes is not None:
                    successes.append(rank)
                if winner is None:
                    winner = rest
                    direct, conditioned = legal, allowed
                    depth = next(k for k in range(len(suffix)+1) if factorial(k) >= rank)
    if winner is None:
        direct, conditioned = legal, allowed
    return (legal, allowed, wins, direct, conditioned, depth), winner


def controls(box, children, state, ban, prices, classes, count):
    """Same bank of exact child subtrees. Draw before seeing any root price.

    Rank by raw differing positions here. Native selection uses grouped
    varying positions and a separate PRNG. These are retrospective controls.
    """
    rarity = Counter()
    for col in range(len(state[children[0]])):
        freq = Counter(state[k][col] for k in children)
        for k in children:
            rarity[k] += 1024 // freq[state[k][col]]
    for arm in ARMS[1:]:
        rng = Random(1700 + box)
        result = (0, 0, 0, 0, 0, -1)
        for draw in range(1, 17):
            sample = sorted(children)
            rng.shuffle(sample)
            tail = []
            for j in range(count):
                def score(k):
                    mask = state[k][0]
                    target = 10 if j == 0 else 8 if j <= 2 else 0
                    a = (mask == target, bool(mask & 8)) if arm in ("combined", "carriers") else ()
                    return a, rarity[k] if arm in ("combined", "rarity") else 0

                best = max(sample, key=score)
                sample.remove(best)
                tail.append(best)
            m = sample[-1]
            x = state[m]
            for k in reversed(sample[:-1]):
                m |= k
                if m in ban:
                    break
                x = fold(x, state[k])
            else:
                result, _ = enumerate_orders(m, {**state, m: x}, list(reversed(tail)), ban, prices, classes)
                break
        yield arm, (draw, *result)


def replay(n, cols, family, cut, keys, probe, row, gate, old, accepted, orders):
    box, classes = int(probe["box"]), int(probe["functions"])
    draws, bad = int(probe["trials"]), int(probe["rejected"])
    past = int(old["trials"])
    check(all(old[field] == probe[field] for field in ("box", "ids", "functions", "minimum",
                                                        "support636", "support166")), "changed A16 menu")
    values = {k: int(v) for k, v in row.items() if k not in ("order", "suffix")}
    check(values["draws"] == draws and values["pairs"] == len(gate) and
          values["charts"] == draws - values["bad_prefix"], "inconsistent chart counts")
    if classes == 1:
        check(not gate and not draws and row["suffix"] == row["order"] == "-" and
              all(v == 0 for k, v in values.items() if k not in ("box", "moment_work")),
              "unexpected singleton chart")
        stats = (0, 0, 0, 0, 0, 0)
        return (box, classes, 0, 0, past, 0, draws, bad, *stats, values["moment_work"], 0), []
    check(int(probe["support166"]) == 1284 and int(probe["support636"]) == 16 and
          values["gate166"] == 256 and gate and set(gate) == {values["mass"]}, "missing T-only proof")
    check(values["charts"] == 1 and values["bad_prefix"] == bad, "unexpected failed tail")
    ids = list(map(int, probe["ids"].split(",")))
    active = [s for s in range(len(cols)) if len({keys[i][1][s] for i in ids}) > 1]
    check(active[0] == 165, "wrong first coordinate")
    prices = [(keys[i][0], tuple(keys[i][1][s] for s in active)) for i in ids]
    need, ban = map(set, constraints(family, n))
    full = (1 << n) - 1
    children = hierarchy(n, sorted(need | {full}))[cut]
    named = {int(m, 16) for m in probe["clades"].split(",")}
    tree = hierarchy(n, sorted(named | {full}))
    check(len(named) == cut.bit_count() - 1 and not named & ban and
          all(x & cut == x for x in named) and {x for x in need if x & cut == x} <= named,
          "illegal named clades")
    for w in select(cut, {x for x in need if x & cut == x}):
        clades = frozenset(x for x in named if x & w == x)
        check(clades in accepted[frozenset(need), frozenset(ban), w], "unretained backpointer")
    used = [s for s in range(len(cols)) if any(keys[i][1][s] for i in ids)]
    basis = [cols[s] for s in used]
    state = {k: tuple(col[k.bit_length()] for col in basis) for k in bits(cut)}
    for m, sub in tree.items():
        if m != full:
            a, b = sub
            state[m] = fold(state[a], state[b])
    observed = [keys[i][0] + sum(bool(keys[i][1][s]) and not (m & keys[i][1][s])
                                  for s, m in zip(used, state[cut], strict=True)) for i in ids]
    check(observed == list(map(int, probe["prices"].split(","))) and len(set(observed)) == classes,
          "wrong full witness prices")
    positions = [used.index(s) for s in active]
    state = {k: tuple(m[i] for i in positions) for k, m in state.items()}
    check(state[cut][0] == 8, "wrong witness mask")
    suffix = tuple(int(k, 16) for k in row["suffix"].split(","))
    order = list(map(int, row["order"]))
    check(len(suffix) == len(set(suffix)) == min(6, len(children) - 1) and set(suffix) <= set(children)
          and sorted(order) == list(range(len(suffix))), "changed suffix choices")
    initial = tuple(suffix[order.index(i)] for i in reversed(range(len(suffix))))
    prefix = cut ^ sum(suffix)
    m = prefix
    for k in suffix:
        check(set(tree[m | k]) == {m, k}, "suffix disagrees with named witness")
        m |= k
    successes = []
    stats, first = enumerate_orders(prefix, state, initial, ban, prices, classes, successes)
    orders.append((box, format(sum(1 << (i-1) for i in successes), "x")))
    legal, admissible, wins, direct, tested, depth = stats
    check(first == suffix and wins and values["direct"] == direct and
          values["final_tested"] == values["tested"] == tested and
          values["final_admissible"] == values["admissible"] == admissible and
          values["final_legal"] == values["legal"] == legal, "wrong conditional search")
    detail = (box, classes, len(gate), gate[0], past, past - int(old["rejected"]), draws, bad,
              *stats, values["moment_work"], values["search_work"])
    arms = [("native", (draws, *stats))]
    arms.extend(controls(box, children, state, ban, prices, classes, len(suffix)))
    return detail, [(box, classes, arm, *values) for arm, values in arms]


def run(source, out, mode, full=False):
    path = out / mode
    baseline = pin(source, mode)
    check(digest(path / "stem-moments.tsv") == digest(baseline / "stem-moments.tsv"), "changed moments")
    csv.field_size_limit(1 << 28)
    audited(path, mode)
    if full:
        validate(source, path, True)
    report = json.loads((path / "regions.json").read_bytes())
    n, cols, boxes, _, cut = panel(source / "larch3-r21.e5SIe8JE", source / "larch3-A13-B13.Qmik1IPg/run/all")
    keys = {int(r["class"]): (int(r["price"]), tuple(int(x, 16) for x in r["joint_masks"]))
            for r in records(path / "pool.tsv") if int(r["class"])}
    required = proof(path, keys)
    accepted = representatives(path, n)
    details, arms, orders = [], [], []
    for probe, row, old in zip(records(path / "stem-probes.tsv"), records(path / "stem-conditions.tsv"),
                               records(baseline / "stem-probes.tsv"), strict=True):
        box = int(probe["box"])
        check(int(row["box"]) == box, "misaddressed chart")
        detail, trials = replay(n, cols, boxes[box], cut, keys, probe, row, required[box], old, accepted, orders)
        details.append(detail)
        arms.extend(trials)
    for field in ("tested", "direct", "admissible", "search_work", "moment_work"):
        counter = "audit_work" if field == "moment_work" else field
        check(report["stem_" + counter] == sum(row[HEAD.split().index(field)] for row in details),
              "wrong cumulative search counters")
    check(report["stem_conditioned"] == len(arms) // len(ARMS) == 154 and
          sum(map(len, required.values())) == 226, "incomplete conditional audit")
    table(out / f"{mode}-stem-boxes.tsv", HEAD, details)
    table(out / f"{mode}-stem-arms.tsv", "box functions arm " + CONTROL, arms)
    table(out / f"{mode}-stem-orders.tsv", "box separating", orders)
    print(mode, "all named suffix orders verified", len(details), "menus", len(arms), "controls")


def order_cover(mode, success, depth):
    """Minimum common suffix templates, conditional on the selected banks.

    The first k! ranks fix the first 6-k attachments and vary the rest.
    A template dominated by another costs the same and covers fewer menus.
    """
    menus = len(success)
    goal = (1 << menus) - 1
    bound = factorial(depth)
    columns = {q: sum(1 << i for i, mask in enumerate(success) if mask >> q & 1)
               for q in range(bound)}
    retained = []
    for q in sorted(columns, key=lambda x: (-columns[x].bit_count(), x)):
        if columns[q] and all(columns[q] & ~columns[r] for r in retained):
            retained.append(q)
    options = {1 << m: [q for q in retained if columns[q] >> m & 1] for m in range(menus)}

    @cache
    def solve(left, budget):
        if not left:
            return ()
        if not budget:
            return None
        pivot = min(bits(left), key=lambda k: len(options[k]))
        for q in options[pivot]:
            more = solve(left & ~columns[q], budget-1)
            if more is not None:
                return (q, *more)
        return None

    for budget in range(1, 5):
        solution = solve(goal, budget)
        if solution is not None:
            break
    check(solution is not None, "four-template empirical upper bound lost")
    score, order = min((sum(next(i for i, q in enumerate(seq, 1) if mask >> q & 1)
                              for mask in success), seq) for seq in permutations(solution))
    solve.cache_clear()
    return (mode, depth, bound, menus, len(retained), len(order),
            ",".join(str(q+1) for q in order), columns[order[0]].bit_count(), score)


def summarize(source, out):
    boxes, arms, totals, covers, joint = [], [], [], [], []
    for mode in MODES:
        baselines = json.loads((pin(source, mode) / "regions.json").read_bytes())
        report = json.loads((out / mode / "regions.json").read_bytes())
        runs = [json.loads((out / f"{mode}-{step}.json").read_bytes()) for step in ("produce", "verify")]
        check(all(r["complete"] for r in runs), "incomplete native run")
        success = [int(r["separating"], 16) for r in records(out / f"{mode}-stem-orders.tsv")]
        check(len(success) == 154, "missing order panel")
        joint.extend(success)
        covers.extend(order_cover(mode, success, d) for d in (4, 6))
        detail = list(records(out / f"{mode}-stem-boxes.tsv"))
        boxes.extend((mode, *(r[k] for k in HEAD.split())) for r in detail)
        rows = list(records(out / f"{mode}-stem-arms.tsv"))
        for arm in ARMS:
            for scope in ("all", "four"):
                selected = [r for r in rows if r["arm"] == arm and
                            (scope == "all" or r["functions"] == "4")]
                check(len(selected) == (154 if scope == "all" else 16), "missing conditional controls")
                hits = [r for r in selected if int(r["separating"])]
                arms.append((mode, arm, scope, len(selected), len(hits),
                             sum(int(r["legal"]) == int(r["admissible"]) > 0 for r in selected),
                             *(sum(int(r[field]) for r in selected) for field in CONTROL.split()[:-1]),
                             max(int(r["depth"]) for r in hits) if hits else "-"))
        old_tested = sum(int(r["old_tested"]) for r in detail)
        check(old_tested == baselines["stem_attempts"] - baselines["stem_illegal"],
              "changed old trial counts")
        totals.append((mode, baselines["stem_attempts"], old_tested, baselines["stem_work"],
                       *(report["stem_" + field] for field in (
                           "attempts", "illegal", "tested", "reused", "audit_work", "search_work", "work")),
                       *(r[k] for r in runs for k in ("work", "peak_bytes")), report["upper"]))
    # Ranks nine and ten have a shared four-join prefix. Check literal
    # coverage separately from the optimum over all 720 permutations.
    check(Counter((mask >> 8) & 3 for mask in joint) == {1: 157, 2: 140, 3: 11},
          "last-two exchange no longer covers the panel")
    covers.extend(order_cover("joint", joint, d) for d in (4, 6))
    table(out / "d6-stem-orders.tsv",
          "mode varied templates menus undominated minimum ranks first_hits template_uses", covers)
    table(out / "d6-stems.tsv",
          "mode old_draws old_tested old_work draws bad_prefix tested reused moment_work search_work "
          "stem_work produce_work produce_peak verify_work verify_peak upper", totals)
    table(out / "d6-stem-boxes.tsv", "mode " + HEAD, boxes)
    table(out / "d6-stem-controls.tsv", "mode arm scope boxes hits forced " + CONTROL.removesuffix("depth") + "max_depth", arms)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("mode", choices=(*MODES, "summary"))
    parser.add_argument("--full", action="store_true", help="repeat the complete A16 audit as well")
    args = parser.parse_args()
    if args.mode == "summary":
        summarize(args.source, args.out)
    else:
        run(args.source, args.out, args.mode, args.full)
