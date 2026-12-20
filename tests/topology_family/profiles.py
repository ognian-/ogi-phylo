#!/usr/bin/env python3
"""Verify A6 profile classes, binary partitions and restricted charts.

python3 -B tests/topology_family/profiles.py R21_ARCHIVE A5_RUN A6_RUN [--case d7]
[--d5-multiset PLAN_D5]

The A5 proof files pinned in publication/benchmark-a5-b5.sha256 are
premises. Reconstruct the binary constraints and profiles from the literal
observations. For d7 and d8 also solve on named subsets and compare every
optimal topology with the earlier binary DAG and the current grammar.
Use pairs.py separately to verify rejection proofs. This script checks
the residual partition using the binary answers in those receipts.
"""

import argparse
import csv
from collections import Counter, defaultdict
from functools import cache, reduce
from hashlib import sha256
from itertools import combinations, product
from math import comb, prod
from operator import or_
from pathlib import Path
from tempfile import TemporaryDirectory

from direct import forced
from grammar import PUBLICATION, pinned
from independent import dataset, hierarchy, sankoff, solve
from joint import allowed, read, resolutions
from optimal import check
from pairs import paired


CASES = ("d2", "d5", "d6", "d7", "d8", "d10")
FIELDS = ("region mask arity local_sites variable_units bans types largest cells "
          "residual free groups").split()
LEAF_FIELDS = ("leaf required forbidden mass arity types max_cells active constant "
               "score trees cells profiles joins pruned").split()
DNA = (1, 2, 4, 8)


def compare(actual, expected, label):
    for k, v in expected.items():
        check(type(actual.get(k)) is type(v) and actual[k] == v,
              f"{label} {k} got {actual.get(k)!r}, expected {v!r}")


def project(parts, forbidden):
    """Express a ban in immediate child coordinates, or prove it impossible."""
    check(forbidden.isdisjoint(parts), "forbidden compulsory clade")
    result = {m: set() for m in parts}
    for b in forbidden:
        owner = min(m for m in parts if m & b == b)
        bits = [i for i, t in enumerate(parts[owner]) if t & b == t]
        if sum(parts[owner][i] for i in bits) == b:
            check(2 <= len(bits) < len(parts[owner]), "invalid projected ban")
            result[owner].add(sum(1 << i for i in bits))
        else:
            check(any(x & b not in (0, x, b) for x in parts), "missing compatible ban")
    return result


def premises(archive, prior, current, tag):
    panel = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / tag / "solution/witness.pb"
    pins = {}
    for line in (PUBLICATION / "benchmark-a5-b5.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        data = (prior / name).read_bytes()
        check(sha256(data).hexdigest() == pins[f"{prior.name}/{name}"], f"foreign A5 {name}")
        check(data == (current / name).read_bytes(), f"changed A5 {name}")
    report = read(prior / "RESULT.json")
    check(sha256(witness.read_bytes()).hexdigest() == report["source_sha256"], "foreign witness")
    names, columns, masks, _, _ = dataset(witness, prior)
    before = hierarchy(len(names), masks)
    total = prod(resolutions(len(children)) for children in before.values())
    check(str(total) == report["remaining_refinements"], "wrong prior refinement count")

    with (prior / "joint.tsv").open() as stream:
        probes = csv.DictReader(stream, delimiter="\t")
        # A failed positive branch forces the binary character to be perfect.
        decisions = {int(r["site"]): r["record"] == "positive" for r in probes
                     if r["record"] != "summary" and r["rejected"] == "1" and r["states"] == "2"}
    required, forbidden = set(), set()
    rows = []
    for site, need in sorted(decisions.items()):
        col = columns[site - 1]
        m = sum(1 << j for j, b in enumerate(col[1:]) if b != col[0])
        check(len(set(col)) == 2 and 1 < m.bit_count() < len(names), "nonbinary decision")
        (required if need else forbidden).add(m)
        rows.append(f"{'required' if need else 'forbidden'}\t{site}\t{m:x}\n")
    check("".join(rows).encode() == (prior / "binary.tsv").read_bytes(), "changed commitments")
    parts = hierarchy(len(names), sorted(set(masks) | required))
    # Numeric order gives a postorder. The file names units by least tip rank.
    parts = {m: sorted(parts[m], key=lambda x: x & -x) for m in sorted(parts)}
    return report, columns, parts, forbidden


@cache
def cheapest(child_sets):
    """Return the size and union of minimum palettes meeting every child."""
    for size in range(1, 5):
        hits = [p for p in range(1, 16) if p.bit_count() == size and all(p & x for x in child_sets)]
        if hits:
            return size, reduce(or_, hits)
    raise AssertionError("no palette covers children")


def responses(col, parts):
    """Bound each possible incoming cost on an arbitrary binary refinement.

    Keep full four-entry cost vectors for unresolved Sankoff. For the other
    bound, connect a set meeting all child minima, paying one fewer change
    than the size of that set. An exterior state outside all minimizing
    palettes needs one additional change.
    """
    carriers = {b: sum(1 << i for i, x in enumerate(col[1:]) if x == b) for b in set(col)}
    lower = {1 << i: (0, b) for i, b in enumerate(col[1:])}
    star = {1 << i: tuple(int(s != b) for s in DNA) for i, b in enumerate(col[1:])}
    variable = set()
    for m, children in parts.items():
        size, states = cheapest(frozenset(lower[c][1] for c in children))
        cost = sum(lower[c][0] for c in children) + size - 1
        lower[m] = cost, states
        sums = list(map(sum, zip(*(star[c] for c in children))))
        star[m] = tuple(min(v, min(sums) + 1) for v in sums)
        for b, value in zip(DNA, star[m]):
            if b == col[0] or carriers.get(b, 0) & ~m:
                floor = cost + (not (states & b))
                check(floor <= value, "invalid relaxed score")
                if floor < value:
                    variable.add(m)
    return lower, variable


def classify(parts, columns):
    local = Counter()
    variable = defaultdict(set)
    signatures = defaultdict(list)
    active = []
    constant = informative = 0
    full = max(parts)
    # Repeated columns affect site counts, but repeating a coordinate in
    # every unit signature cannot alter the equivalence classes.
    for col, copies in Counter(map(bytes, columns)).items():
        counts = Counter(col)
        if sum(v > 1 for v in counts.values()) <= 1:
            constant += copies * (len(counts) - 1)
            continue
        informative += copies
        lower, varying = responses(col, parts)
        if full not in varying:
            cost, states = lower[full]
            constant += copies * (cost + (not (states & col[0])))
            continue
        active.extend([col] * copies)
        for m in varying:
            if len(parts[m]) > 2:
                local[m] += copies
                for c in parts[m]:
                    signatures[c].append(lower[c][1])
                    if c in varying:
                        variable[m].add(c)
    return active, informative, constant, local, variable, signatures


def labels(keys):
    ids = {}
    return tuple(ids.setdefault(key, len(ids)) for key in keys)


@cache
def grouped_count(groups, bans):
    """Count named trees by all ordered splits, dividing by two at each root."""
    sizes = tuple(Counter(groups).values())
    blocked = set()
    for b in bans:
        counts = Counter(k for i, k in enumerate(groups) if b >> i & 1)
        digits = tuple(counts[i] for i in range(len(sizes)))
        check(all(k in (0, n) for k, n in zip(digits, sizes)), "ban cuts an equivalence class")
        blocked.add(digits)
    # Use a second counting method where the split volume is modest.
    if prod((n + 2) * (n + 1) // 2 for n in sizes) > 200000:
        return None

    @cache
    def count(part):
        if part in blocked:
            return 0
        if sum(part) == 1:
            return 1
        total = 0
        for a in product(*(range(k + 1) for k in part)):
            if not any(a) or a == part:
                continue
            b = tuple(n - k for n, k in zip(part, a))
            ways = prod(comb(n, k) for n, k in zip(part, a))
            total += ways * count(a) * count(b)
        check(total % 2 == 0, "odd number of oriented splits")
        return total // 2

    return count(sizes)


def rows(parts, projected, local, variable, signatures):
    for region, (m, children) in enumerate(parts.items()):
        bans = projected[m]
        groups = labels((c if c in variable[m] else tuple(signatures[c]),
                         tuple(bool(b >> i & 1) for b in sorted(bans)))
                        for i, c in enumerate(children))
        sizes = Counter(groups)
        residual = allowed(len(children), bans)
        check(grouped_count(groups, frozenset(bans)) in (None, residual), "different grouped count")
        yield dict(region=region, mask=f"{m:x}", arity=len(children), local_sites=local[m],
                   variable_units=len(variable[m]), bans=len(bans), types=len(sizes),
                   largest=max(sizes.values()), cells=prod(k + 1 for k in sizes.values()),
                   residual=residual, free=int(not local[m] and not bans),
                   groups=",".join(map(str, groups)))


def named_chart(parts, excluded, active, constant, upper):
    """Count on named subsets, recording the distinct multiset work separately.

    Every named split has multiplicity one. No group factors or binomial
    coefficients enter the score or count. The distinct cell and split
    signatures predict native storage and join counts.
    """
    full = max(parts)
    n = full.bit_count()
    check(max(map(len, parts.values())) <= 8, "oversized named chart")
    if not active and not any(excluded.values()):
        total = prod(resolutions(len(children)) for children in parts.values())
        return dict(score=constant, trees=str(total), constant=constant, active=0, max_types=0,
                    max_cells=0, cells=0, profiles=0, joins=0, pruned=0)
    # Use one byte per active character, with four low bits for the DNA
    # state set. The high bit of 0x80 minus that byte detects an empty set.
    unit = int.from_bytes(b"\x01" * len(active), "little")
    high = unit << 7
    reference, *tips = [int.from_bytes(bytes(c[i] for c in active), "little") for i in range(n + 1)]

    def empty(x):
        return (high - x) & high

    def exterior(branches):
        # Each remaining subtree is allowed its own cheapest score and,
        # independently, any attachment state from any surviving solution.
        cost = sum(x for x, _ in branches)
        sets = 0
        for site in range(len(active)):
            children = frozenset((s >> (site * 8)) & 15 for _, s in branches)
            size, states = cheapest(children)
            sets |= states << (site * 8)
            cost += size - 1
        return cost, sets

    inside = {1 << i: (0, tip) for i, tip in enumerate(tips)}
    outside = {full: (0, reference)}
    for m, children in parts.items():
        inside[m] = exterior([inside[c] for c in children])
    for m, children in reversed(parts.items()):
        for c in children:
            if c in parts:
                outside[c] = exterior([outside[m], *(inside[x] for x in children if x != c)])

    roots = {1 << i: {tip: (0, 1)} for i, tip in enumerate(tips)}
    peak_types = peak_cells = cells = joins = profiles = pruned = 0
    for m, children in parts.items():
        bans = excluded[m]
        pruned += len(bans)
        groups = labels((next(iter(roots[c])) if len(roots[c]) == 1 else ("variable", c),
                         tuple(bool(b >> i & 1) for b in sorted(bans)))
                        for i, c in enumerate(children))
        summaries = {c: (min(roots[c].values())[0], reduce(or_, roots[c])) for c in children}
        # Retirement is valid when every exterior observation and every
        # remaining unit can only provide the reference state.
        difference = reduce(or_, (v ^ reference for j, v in enumerate(tips) if not (m >> j & 1)), 0)
        end = (1 << len(children)) - 1
        table = {}
        boxes, splits = {}, set()

        def signature(subset):
            return tuple(sorted(g for i, g in enumerate(groups) if subset >> i & 1))

        for t in range(1, end + 1):
            box = signature(t)
            if t.bit_count() == 1:
                table[t] = roots[children[t.bit_length() - 1]]
            else:
                table[t] = {}
            rows_here = table[t]
            if not rows_here and t not in bans:
                unplaced = [summaries[c] for i, c in enumerate(children) if not (t >> i & 1)]
                floor, possible = exterior([outside[m], *unplaced])
                reserve = upper - constant - floor
                retire = empty(reduce(or_, (v ^ reference for _, v in unplaced), difference))
                erase = (retire >> 7) * 15
                # Choose a named pivot from the first type present. Track
                # distinct left type counts independently of named choices.
                pivot = next(1 << i for i, g in enumerate(groups) if g == box[0] and t >> i & 1)
                rest = t ^ pivot
                b = rest if reserve >= 0 else 0
                while b:
                    left, right = table[t ^ b], table[b]
                    key = box, signature(b)
                    if key not in splits:
                        joins += len(left) * len(right)
                        splits.add(key)
                    for (x, (u, a_count)), (y, (v, b_count)) in product(left.items(), right.items()):
                        missing = empty(x & y)
                        z = (x & y) | ((x | y) & ((missing >> 7) * 15))
                        cost = u + v + missing.bit_count() + (retire & empty(z & reference)).bit_count()
                        z = (z & ~erase) | (reference & erase)
                        if cost + empty(z & possible).bit_count() > reserve:
                            continue
                        best, ways = rows_here.get(z, (upper + 1, 0))
                        if cost <= best:
                            rows_here[z] = cost, a_count * b_count + (ways if cost == best else 0)
                    b = (b - 1) & rest

            check(boxes.setdefault(box, set(rows_here)) == rows_here.keys(),
                  "named subsets disagree within a multiset")
        roots[m] = table[end]
        peak_types = max(peak_types, len(set(groups)))
        peak_cells = max(peak_cells, len(boxes))
        cells += len(boxes)
        profiles += sum(map(len, boxes.values()))
        if not roots[m]:
            break
    if full in roots and roots[full]:
        check(roots[full].keys() == {reference}, "unresolved reference")
        score, trees = roots[full][reference]
        score += constant
    else:
        score, trees = None, 0
    return dict(score=score, trees=str(trees), constant=constant, active=len(active),
                max_types=peak_types, max_cells=peak_cells, cells=cells, profiles=profiles,
                joins=joins, pruned=pruned)


def exchanges(family, parts, expected):
    """Generator transpositions suffice to test permutations within each class."""
    generators = changed = 0
    for children, row in zip(parts.values(), expected, strict=True):
        if len(children) < 3 or row["types"] == len(children):
            continue
        first = {}
        for b, group in zip(children, row["groups"].split(","), strict=True):
            a = first.setdefault(group, b)
            if a == b:
                continue
            generators += 1
            # Move entire units, preserving their internal named trees.
            # Only strict ancestors containing one unit but not both move.
            union = a | b
            # A tree is fixed exactly when these two units are siblings.
            moved = family.total - family.count((union,))
            changed += moved
            if family.groups is not None:
                # On d5 it suffices to permute the two complete classes,
                # since this exchange commutes with binary refinement.
                for group in family.groups:
                    image = {x ^ union if x not in (a, b) and x & union in (a, b) else x
                             for x in group}
                    check(image in family.groups, "d5 exchange changed the covering hierarchies")
                continue
            observed = 0
            for tree in family.keys:
                other = tuple(sorted(x ^ union if x not in (a, b) and x & union in (a, b) else x
                                     for x in tree))
                check(other in family.keys, "profile exchange lost a winner")
                observed += other != tree
            check(observed == moved, "wrong number of exchange fixed points")
    return generators, changed


def controls(root, tag, plan, columns, parts, forbidden, projected, active, informative, constant,
             frontier, family):
    stats = named_chart(parts, projected, active, constant, plan["upper"])
    compare(frontier["multiset"], stats, "multiset")
    check(frontier["multiset"]["work"] > 0, "missing chart work")

    # A separate, uncompressed solver keeps all informative coordinates
    # and ignores bans entirely. No optimal tree may have been lost to a
    # ban or to retirement, response grouping or score pruning.
    masks = list(parts)
    best, winners, _, _ = solve(family.n, columns, masks, plan["upper"])
    check(family.score == best == stats["score"] and str(len(winners)) == stats["trees"],
          "wrong optimum or number of minimizers")
    check({key[:-1] for key in winners} == family.keys, "different named winners from binary DAG")
    check(all(forbidden.isdisjoint(key) for key in winners), "ban discards an optimum")
    sankoff(family.n, columns, masks, winners, best)

    run = root / tag
    result = read(run / "RESULT.json")
    for path in ("plan.json", "binary.tsv", "joint.tsv", "hierarchy.tsv"):
        source = "RESULT.json" if path == "plan.json" else path
        check((run / path).read_bytes() == (root / ("plan-" + tag) / source).read_bytes(),
              f"different direct premises {path}")
    compare(result, dict(complete=True, global_coverage=True, source_sha256=plan["source_sha256"],
                         reference_sha256=family.pins[0], observations_sha256=family.pins[1],
                         minimum_changes=best, represented_trees=str(family.total),
                         forced_clades=len(parts) - 1, joint_clades=len(parts) - 1 - plan["forced_clades"],
                         active_sites=len(active), retired_informative_sites=informative - len(active),
                         max_arity=max(map(len, parts.values())), forbidden_clades=len(forbidden),
                         skipped_subsets=stats["pruned"], bypassed_free=0), "direct")
    check(set(forced(result)) == set(masks[:-1]), "changed direct hierarchy")
    family.verify_grammar(run)
    for artifact in ("grammar.tsv", "grammar.json"):
        earlier = PUBLICATION / "A5-B5" / f"{tag}-{artifact}"
        check((run / artifact).read_bytes() == earlier.read_bytes(), f"different A5 {artifact}")
    print(f"{tag} score={best} winners={family.total} skipped={stats['pruned']} "
          f"multiset cells={stats['cells']} profiles={stats['profiles']} joins={stats['joins']}", flush=True)


def prior_family(tag, plan):
    if tag not in ("d5", "d7", "d8"):
        return None
    family = pinned(tag)
    check(family.names == plan["mask_order"] and family.pins ==
          (plan["reference_sha256"], plan["observations_sha256"]), "foreign pinned family")
    if tag == "d5":
        # The A4 grammar is a disjoint union of two refinement classes.
        # Check its language against the A3 tight-cover hierarchies.
        with TemporaryDirectory() as tmp:
            for file in ("grammar.tsv", "grammar.json"):
                (Path(tmp) / file).symlink_to(PUBLICATION / "A4-B4" / ("d5-" + file))
            family.verify_grammar(Path(tmp))
    return family


def d5_multiset(folder, original, family, active, constant):
    for path in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv", "profiles.tsv"):
        check((folder / path).read_bytes() == (original / path).read_bytes(), "foreign d5 multiset premises")
    report = read(folder / "frontier.json")
    compare(report, dict(source_sha256=read(original / "RESULT.json")["source_sha256"],
                         ceiling=family.score, conditional=False), "d5 multiset source")
    stats = report["multiset"]
    compare(stats, dict(score=family.score, trees=str(family.total), constant=constant,
                        active=len(active), pruned=0), "d5 multiset")
    check(stats["work"] > 0, "missing d5 chart work")
    print(f"d5 score={stats['score']} winners={stats['trees']} original multiset", flush=True)


def winner_count(family, need, ban):
    """Count prior global optima in one leaf, including all negative tests."""
    if family.keys is not None:
        return sum(need.issubset(k) and ban.isdisjoint(k) for k in family.keys)
    # Intersect the new leaf with each disjoint d5 class. Any crossed
    # requirement or forbidden mandatory mask makes this intersection empty.
    total = 0
    for group in family.groups:
        masks = need | group | {(1 << family.n) - 1}
        if masks & ban or any(a & b not in (0, a, b) for a, b in combinations(masks, 2)):
            continue
        parts = hierarchy(family.n, sorted(masks))
        projected = project(parts, ban)
        total += prod(allowed(len(ch), projected[m]) for m, ch in parts.items())
    return total


def restrictions(folder, columns):
    """Reconstruct the Boolean conditions from the separately checked probes."""
    candidates, clauses = {}, set()

    def site(token):
        s = int(token)
        if s not in candidates:
            check(1 <= s <= len(columns) and len(set(columns[s - 1])) == 2, "foreign partition site")
            col = columns[s - 1]
            candidates[s] = sum(1 << i for i, b in enumerate(col[1:]) if b != col[0])
        return s

    with (folder / "masses.tsv").open() as stream:
        for record in csv.DictReader(stream, delimiter="\t"):
            a, b = site(record["first"]), site(record["second"])
            for i, field in enumerate(("pp", "px", "xp", "xx")):
                if int(record["rejected"]) >> i & 1 and int(record[field]):
                    clauses.add(frozenset((a if i & 2 else -a, b if i & 1 else -b)))
    with (folder / "closure.tsv").open() as stream:
        for record in csv.DictReader(stream, delimiter="\t"):
            s = site(record["site"])
            if int(record["rejected"]):
                clauses.add(frozenset((-s if record["record"] == "perfect" else s,)))
    return candidates, clauses


def masks(text, n):
    if text == "-":
        return set()
    tokens = text.split(",")
    values = [int(x, 16) for x in tokens]
    check(len(set(values)) == len(values) and
          all(1 < m.bit_count() < n and m < (1 << n) and f"{m:x}" == x
              for m, x in zip(values, tokens)), "invalid partition masks")
    return set(values)


def partitions(folder, tag, columns, parts, forbidden, family, frontier):
    full = max(parts)
    n = full.bit_count()
    candidates, clauses = restrictions(folder, columns)
    # Count the full surviving language independently of the reported leaf
    # order. Every leaf must satisfy the conditions. Disjointness and equal
    # total mass then exclude all omissions, including unscored branches.
    expected = paired(n, set(parts), forbidden, candidates, clauses)
    check(str(expected) == frontier["closed_residual"], "wrong closed count")
    evaluated = "partitioned" in frontier
    check(evaluated == (family is not None), "unexpected partition scoring mode")
    boxes = []
    total = winners = arity = types = cells = 0
    counters = Counter()
    with (folder / "partitions.tsv").open() as stream:
        table = csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(table.fieldnames == LEAF_FIELDS, "wrong partition header")
        for idx, record in enumerate(table, 1):
            check(record["leaf"] == str(idx) and record.keys() == set(LEAF_FIELDS), "wrong partition index")
            need, ban = masks(record["required"], n), masks(record["forbidden"], n)
            check(parts.keys() <= need | {full} and forbidden <= ban, "missing initial conditions")
            check((need | ban) - parts.keys() - forbidden <= set(candidates.values()), "unknown leaf condition")
            facts = {s for s, m in candidates.items() if m in need}
            facts.update(-s for s, m in candidates.items() if m in ban)
            check(all(clause & facts for clause in clauses), "leaf admits a rejected assignment")
            check(all(need & b or ban & a for a, b in boxes), "overlapping leaves")
            boxes.append((need, ban))

            regions = hierarchy(n, sorted(need | {full}))
            regions = {m: sorted(regions[m], key=lambda x: x & -x) for m in sorted(regions)}
            local = project(regions, ban)
            active, _, constant, sites, variable, signatures = classify(regions, columns)
            profile = list(rows(regions, local, sites, variable, signatures))
            mass = prod(r["residual"] for r in profile)
            data = dict(mass=mass, arity=max(r["arity"] for r in profile),
                        types=max(r["types"] for r in profile), max_cells=max(r["cells"] for r in profile),
                        active=len(active), constant=constant)
            check(mass > 0, "report contains empty partition")
            compare(record, {k: str(v) for k, v in data.items()}, f"{tag} partition {idx}")
            total += mass
            arity = max(arity, data["arity"])
            types = max(types, data["types"])
            cells = max(cells, data["max_cells"])
            if not evaluated:
                check(all(record[k] == "-" for k in LEAF_FIELDS[-6:]), "unexpected scored leaf")
                continue

            count = winner_count(family, need, ban)
            winners += count
            check(count <= mass, "more winners than refinements")
            compare(record, dict(score=str(family.score) if count else "-", trees=str(count)),
                    f"{tag} partition {idx}")
            # The d5 junctions can have over sixty children. Their exact
            # score and count come from A4. On d7 and d8 we can also
            # predict the precise submultiset and join counters.
            if family.keys is not None:
                saved = named_chart(regions, local, active, constant, family.score)
                check(saved["score"] == (family.score if count else None) and
                      saved["trees"] == str(count), "named chart disagrees with prior winners")
                compare(record, {k: str(saved[k]) for k in LEAF_FIELDS[-4:]}, "leaf DP")
            for key in LEAF_FIELDS[-4:]:
                value = int(record[key])
                check(value >= 0 and str(value) == record[key], "invalid leaf counter")
                counters[key] += value
    check(total == expected, "partition does not cover the residual")
    compare(frontier, dict(partition_count=len(boxes), partition_max_arity=arity,
                           partition_max_types=types, partition_max_cells=str(cells)), "partition")
    if evaluated:
        check(winners == family.total, "partition lost global winners")
        compare(frontier["partitioned"], dict(score=family.score, trees=str(winners), **counters),
                "partition sum")
    print(f"{tag} partitions={len(boxes)} max_cells={cells} "
          f"scored_trees={winners if evaluated else '-'}", flush=True)


def audit(archive, prior, root, tag, extra):
    name = "target-d10" if tag == "d10" else "plan-" + tag
    folder = root / name
    plan, columns, parts, forbidden = premises(archive, prior / name, folder, tag)
    projected = project(parts, forbidden)
    active, informative, constant, local, variable, signatures = classify(parts, columns)
    expected = list(rows(parts, projected, local, variable, signatures))
    with (folder / "profiles.tsv").open() as stream:
        table = csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(table.fieldnames == FIELDS, "different profile fields")
        for actual, record in zip(table, expected, strict=True):
            check(actual == {k: str(v) for k, v in record.items()},
                  f"{tag} profile mismatch at region {record['region']}")
    residual = prod(r["residual"] for r in expected)
    check(0 < residual and str(residual) == plan["residual_refinements"], "wrong residual product")

    def peak(field):
        return max(row[field] for row in expected)

    frontier = read(folder / "frontier.json")
    compare(frontier, dict(schema="larch3.frontier.v1", source_sha256=plan["source_sha256"],
                           ceiling=plan.get("conditional_upper", plan["upper"]), conditional=tag == "d10",
                           required_clades=len(parts) - 1, forbidden_clades=len(forbidden),
                           active_sites=len(active), invariant_sites=len(columns) - len(active),
                           constant=constant, free_regions=sum(r["free"] for r in expected),
                           max_arity=peak("arity"), max_types=peak("types"), max_group=peak("largest"),
                           max_local=peak("local_sites"), max_bans=peak("bans"), max_cells=str(peak("cells")),
                           total_cells=str(sum(r["cells"] for r in expected))), "frontier")
    check(frontier["profile_work"] > 0, "unmetered profile")
    print(f"{tag} regions={len(parts)} active={len(active)} free={frontier['free_regions']} "
          f"bans={sum(map(len, projected.values()))}/{len(forbidden)} "
          f"max_types={peak('types')} residual_digits={len(str(residual))}", flush=True)
    family = prior_family(tag, plan)
    if family:
        check(parts.keys() - {max(parts)} <= family.common, "required clade absent from an optimum")
        generators, changed = exchanges(family, parts, expected)
        print(f"{tag} generators={generators} changed_trees_summed={changed}", flush=True)
    if tag == "d5":
        if "multiset" in frontier:
            d5_multiset(folder, folder, family, active, constant)
        if extra:
            d5_multiset(extra, folder, family, active, constant)
    if "pair_budget" in frontier:
        partitions(folder, tag, columns, parts, forbidden, family, frontier)
    if tag in ("d7", "d8"):
        controls(root, tag, plan, columns, parts, forbidden, projected,
                 active, informative, constant, frontier, family)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--d5-multiset", type=Path)
    args = parser.parse_args()
    check(__debug__, "run without -O to enable grammar assertions")
    for case in ([args.case] if args.case else CASES):
        audit(args.archive, args.prior, args.current, case, args.d5_multiset)


if __name__ == "__main__":
    main()
