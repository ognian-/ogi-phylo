"""Replay A14 regional split grammars, root profiles and strict rival tests.

python3 -B tests/topology_family/a14_regions.py R21_ARCHIVE A13_PLAN OUTPUT_DIR --case d2|d5|d6|d7|d8 [--reroot] [--events]

The original verified A13 plan supplies the observations and box partition.
Use alongside the panel-specific audit of exterior counts and composition.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import lru_cache, reduce
from itertools import groupby
from math import prod
from operator import or_
from pathlib import Path

from a13_response_junction import Fitch
from boxes import constraints
from independent import dataset, hierarchy
from joint import read
from optimal import check
from pair_residual import count
from pairs import crosses
from projections import records
from resumed import terminals
from strassen_d2 import classes, dominates, exterior
from strassen_regions_check import SITES, bits, contracted, event_counts, select


def local_masks(values, cut, tips):
    return {sum(1 << i for i, t in enumerate(tips) if x & t) for x in values if x & cut == x}


def active(cut, cols):
    tips = list(bits(cut))
    return [col for col in cols if len({col[t.bit_length()] for t in tips}) > 1]


def grammar(group, start, cut, cols, need, ban):
    """Check every rule, including raw classes with no possible winning exterior.

    A topology determines a unique child split and Fitch vector. Distinct states
    for identical (mask, cost, vector), and repeated ordered or swapped child
    pairs, would break the one-parse count. Checking clade compatibility at
    every internal node forces each required mask in any binary refinement.
    An independent inclusion-exclusion count checks completeness.
    """
    tips = list(bits(cut))
    full = (1 << len(tips)) - 1
    required = local_masks(need, cut, tips)
    forbidden = local_masks(ban, cut, tips)
    total = count(len(tips), required, forbidden)
    f = Fitch(cols) if cols else None
    nodes, roots, seen = {}, {}, set()

    @lru_cache(maxsize=16384)
    def join(x, y):
        return f.join(x, y) if f else (0, 0)

    @lru_cache(maxsize=None)
    def legal(mask):
        return (0 < mask <= full and mask not in forbidden and
                all(not crosses(mask, x) for x in required))

    links = 0
    for j, r in enumerate(group, start):
        mask = int(r["mask"], 16)
        check(int(r["node"]) == j and legal(mask), "foreign node address or forbidden clade")
        expected_score = int(r["score"])
        value, ways = None, 0
        if r["splits"] == "-":
            check(mask.bit_count() == 1 and not expected_score, "invalid leaf profile")
            value = f.leaves[tips[mask.bit_length() - 1]] if f else 0
            ways = 1
        else:
            distinct = set()
            for pair in r["splits"].split(","):
                x, y = map(int, pair.split("/"))
                check(x in nodes and y in nodes, "missing or forward child")
                distinct.add((min(x, y), max(x, y)))
                a, u, p, left = nodes[x]
                b, v, q, right = nodes[y]
                check(not a & b and a | b == mask, "wrong named split")
                m, cost = join(u, v)
                check(cost + p + q == expected_score, "wrong joint score")
                if value is None:
                    value = m
                check(value == m, "mixing distinct root profiles")
                ways += left * right
            check(len(distinct) == r["splits"].count(",") + 1, "duplicate production")
            links += len(distinct)
        key = mask, value, expected_score
        check(key not in seen and ways == int(r["trees"]), "duplicate state or missing tied tree")
        seen.add(key)
        nodes[j] = *key, ways
        if mask == full:
            masks = tuple((value >> (4 * s)) & 15 for s in reversed(range(len(cols))))
            roots[j] = (expected_score, masks), ways
    check(sum(v for _, v in roots.values()) == total > 0, "incomplete named root family")
    return roots, len(nodes), links


def profile_cost(rows, domains, mode, original):
    """Check the minimum strict advantage against the actual row in the proof."""
    by_key = {key: i for i, (key, _, _) in rows.items()}
    if mode == "parent":
        winners = classes(by_key, domains)[-1]
    result = {}
    for i, (key, _, status) in rows.items():
        state, rival, gap = status
        if mode == "match":
            check(key in original and status == original[key], "changed common-rival decision")
        elif state == "strict":
            check(rival in rows, "rival outside same region")
            cost, masks = key
            d, q = rows[rival][0]
            advantage = sum(max(int(not z & b) - int(not z & a) for z in col)
                            for a, b, col in zip(masks, q, domains, strict=True))
            check(cost - d - advantage == gap > 0, "invalid exclusion or lost equality")
        else:
            check(not gap and not rival and (state == "keep" or (mode == "parent" and state == "covered")),
                  "missing rival")
        if mode == "parent":
            check((state == "keep") == (key in winners), "joint parent test differs")
        result[key] = status
    if mode in ("hierarchy", "palette"):
        # Strict dominance is transitive. Any remaining dominated row
        # would have a retained rival at the end of a strictly improving chain.
        live = [k for k, status in result.items() if status[0] == "keep"]
        check(live and not any(dominates(x, y, domains) for x in live for y in live),
              "undischarged strict reduction")
    return result


def expected_requests(n, case, plan, out, reroot):
    """Match the multiset of cache requests against the verified box panel."""
    full = (1 << n) - 1
    families = {i: tuple(map(frozenset, constraints(r, n))) for i, r in terminals(plan).items()}
    want = Counter()
    if case != "d6":
        common = frozenset.intersection(*(a for a, _ in families.values()))
        parts = hierarchy(n, sorted(common | {full}))
        cuts = [k for k in parts[full] if 4 <= k.bit_count() <= 16 and
                all(len(v) <= 10 for m, v in parts.items() if k & m == m)]
        for k in cuts:
            want[common, frozenset(), k, "hierarchy"] += 1
            for need, ban in families.values():
                want[need, ban, k, "match"] += 1
        if not (out / "blocks.json").exists():  # amended sweep only consumes the filters
            return want
        for r in records(out / "block-responses.tsv"):
            a, b = families[int(r["box"])]
            mode = "palette" if r["scope"] == "observed" else r["scope"]
            want[a, b, int(r["cut"], 16), mode] += 1
        menu = {f"{r['site']}/{r['states']}": int(r["mask"], 16) for r in records(plan / "common.tsv")}
        for r in records(out / "block-counterexamples.tsv"):
            a, b = families[int(r["box"])]
            omitted = menu[f"{r['site']}/{r['states']}"]
            for k in cuts:
                want[a, b | {omitted}, k, "match"] += 1
        if (out / "block-closure.tsv").exists():
            extra = {int(r["mask"], 16) for r in records(out / "block-required.tsv")}
            for r in records(out / "block-closure.tsv"):
                if int(r["mass"]):
                    a, b = families[int(r["box"])]
                    new = {menu[tag] for tag in r["added"].split(",") if tag != "-"}
                    for k in cuts:
                        want[a | extra | new, b, k, "match"] += 1
    else:
        for r in records(plan / "optimal.tsv"):
            a, b = families[int(r["box"])]
            cut = int(r["cut"], 16)
            for k in select(cut, {x for x in a if x & cut == x}):
                want[a, b, k, "hierarchy" if reroot else "palette"] += 1
    return want


def inputs(path, n):
    def parse(text):
        values = [int(x, 16) for x in text.split(",")] if text != "-" else []
        check(len(set(values)) == len(values), "duplicate input mask")
        return frozenset(values) - {(1 << n) - 1}

    calls = defaultdict(list)
    premises = {}
    for i, r in enumerate(records(path / "regional-inputs.tsv"), 1):
        call, entry, premise = (int(r[k]) for k in ("call", "entry", "premise"))
        check(i == call and 0 < premise <= call and entry > 0, "wrong call index")
        if call == premise:
            premises[call] = parse(r["required"]), parse(r["banned"])
        else:
            check(r["required"] == r["banned"] == "-" and premise in premises, "wrong reuse")
        calls[entry].append(premises[premise])
    return calls


def check_factors(plan, out, columns, entries, rows, reroot, events):
    """Rebuild the multiplicities, optionally lifting the raw roots through the exterior."""
    roots = terminals(plan)
    n = len(columns[0]) - 1
    details = records(out / "regions.tsv")
    counts = records(out / "events.tsv")
    for opt, item, event in zip(records(plan / "optimal.tsv"), details, counts, strict=True):
        box, cut = int(opt["box"]), int(opt["cut"], 16)
        check(opt["box"] == item["box"] == event["box"], "shifted regional box")
        a, b = map(frozenset, constraints(roots[box], n))
        need, ban = (frozenset(x for x in group if x & cut == x) for group in (a, b))
        regions = select(cut, need)
        marginals, before, after = {}, [], []
        for w in regions:
            i = entries[a, b, w, "hierarchy" if reroot else "palette"]
            total, retained, marginals[w] = rows[i]
            before.append(total)
            after.append(retained)
        skeletons = contracted(cut, need, ban, regions)
        mass, kept = skeletons * prod(before), skeletons * prod(after)
        check(list(map(int, item["trees"].split(","))) == before and
              list(map(int, item["kept"].split(","))) == after and
              [int(x, 16) for x in item["regions"].split(",")] == regions and
              item["cut_trees"] == opt["cut_trees"] == str(mass) and item["cut_kept"] == str(kept),
              "inconsistent contraction")
        if events:
            four = event["735"] != "-"
            check(four or box not in (4, 7), "missing four-event placement proof")
            expected = event_counts(columns, cut, need, ban, marginals, prod(after), kept, four)
            if box not in (4, 7):
                expected[-1] = "-"
            check(list(event.values())[1:] == expected, f"wrong root event at box {box}")


def verify(archive, plan, out, case, reroot=False, events=False):
    witness = archive / "candidate/panels/validation/cold" / case / "solution/witness.pb"
    names, columns, *_ = dataset(witness, plan)
    n = len(names)
    check(dataset(witness, out)[:2] == (names, columns), "changed observations, ranks or reference")
    full = (1 << n) - 1
    calls = inputs(out, n)
    expected = expected_requests(n, case, plan, out, reroot)

    @lru_cache(maxsize=None)
    def varied(cut):
        return active(cut, columns)

    @lru_cache(maxsize=None)
    def parts(need):
        return hierarchy(n, sorted(need | {full}))

    @lru_cache(maxsize=None)
    def palette(cut):
        outside = [i for i in range(n + 1) if not i or not cut & (1 << (i - 1))]
        return tuple(tuple(bits(reduce(or_, (col[i] for i in outside)))) for col in varied(cut))

    @lru_cache(maxsize=None)
    def hierarchy_domains(cut, need):
        return tuple(exterior(cut, parts(need), col) for col in varied(cut))

    data = records(out / "regional.tsv")
    rules = groupby(records(out / "regional-rules.tsv"), key=lambda r: int(r["chart"]))
    roots, local, classifications, contexts = {}, {}, {}, {}
    entries, weights = {}, {}
    decisions = Counter()
    nodes = splits = seen = requests = 0
    for ordinal, (entry, group) in enumerate(groupby(data, key=lambda r: int(r["entry"])), 1):
        check(entry == ordinal and entry in calls, "unreferenced regional chart")
        lines = list(group)
        parts_key, = {(int(r["cut"], 16), int(r["chart"]), r["mode"], int(r["common"])) for r in lines}
        cut, chart, mode, common = parts_key
        check(mode in ("hierarchy", "palette", "parent", "match"), "unknown classification")
        tips = list(bits(cut))
        check(2 <= len(tips) <= 16, "oversize cut")
        for need, ban in calls.pop(entry):
            check(cut in need, "unrequired clade")
            expected[need, ban, cut, mode] -= 1
            entries[need, ban, cut, mode] = entry
            requests += 1
            shape = cut, local_masks(need, cut, tips), local_masks(ban, cut, tips)
            check(local.setdefault(chart, shape) == shape, "stale chart used with changed constraints")
            if mode == "parent":
                domains = ((1, 2, 4, 8),) * len(varied(cut))
            elif mode == "palette":
                domains = palette(cut)
            else:
                domains = hierarchy_domains(cut, need)
            check(contexts.setdefault(entry, (cut, domains)) == (cut, domains), "stale exterior domain")
        if chart not in roots:
            chart_id, ruleset = next(rules)
            check(chart_id == chart == len(roots) + 1, "wrong local chart ID")
            roots[chart], states, links = grammar(ruleset, nodes + 1, cut, varied(cut), need, ban)
            nodes += states
            splits += links
        if mode == "match":
            check(0 < common < entry and contexts[common][0] == cut and classifications[common][0] == "hierarchy",
                  "missing compatible common proof")
            check(all(set(x) <= set(y) for x, y in zip(domains, contexts[common][1], strict=True)),
                  "box outside common domains")
        else:
            check(not common, "unexpected filter")
        checked = {}
        for (index, (key, ways)), r in zip(roots[chart].items(), lines, strict=True):
            i = int(r["row"])
            cost, observed = int(r["score"]), int(r["trees"])
            check(i == seen + 1 and int(r["node"]) == index and (cost, observed) == (key[0], ways),
                  "wrong root address, score or tie count")
            checked[i] = key, ways, (r["status"], int(r["rival"]), int(r["gap"]))
            decisions[r["status"]] += 1
            seen += 1
        original = classifications[common][1] if common else None
        classifications[entry] = mode, profile_cost(checked, domains, mode, original)
        if case == "d6":
            live = [(key, ways) for key, ways, status in checked.values() if status[0] == "keep"]
            hist = {}
            for site in SITES:
                col = columns[site - 1]
                k = varied(cut).index(col) if col in varied(cut) else None
                hist[site] = Counter()
                for (_, vector), ways in live:
                    mask = vector[k] if k is not None else col[tips[0].bit_length()]
                    hist[site][mask] += ways
            weights[entry] = sum(v[1] for v in checked.values()), sum(v[1] for v in live), hist
    check(not calls and not any(expected.values()), "unexpected or omitted regional request")
    check(next(rules, None) is None, "trailing rule set")
    if case == "d6":
        report = read(out / "regions.json")
        check(report["reroot"] == reroot and report["regions"] == requests and
              report["charts"] == len(roots) and report["domain_views"] == len(contexts),
              "wrong regional report")
        check_factors(plan, out, columns, entries, weights, reroot, events)
    print(case, requests, "requests,", len(roots), "charts,", nodes, "states,", splits, "binary splits,",
          dict(decisions))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("plan", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--case", required=True, choices=["d2", "d5", "d6", "d7", "d8"])
    parser.add_argument("--reroot", action="store_true", help="d6 hierarchy ablation")
    parser.add_argument("--events", action="store_true", help="also replay d6 weighted root events")
    args = parser.parse_args()
    csv.field_size_limit(32 << 20)
    verify(args.archive, args.plan, args.out, args.case, args.reroot, args.events)
