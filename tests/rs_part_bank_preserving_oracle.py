#!/usr/bin/env python3
"""Independent literal preserving-SPR math; run only by the ROOT test owner.

No producer imports, protected-ancestor index, or new API packet is used here.
The expected preserving language is obtained by transforming EVERY old legal
pair and finding exact original leaf-member clades in the emitted whole tree.
The separate all-member-set audit is a theorem check, never the sampler oracle.
"""

import json


MASK64 = (1 << 64) - 1
GOLDEN64 = 0x9E3779B97F4A7C15


def require(value, message):
    if not value:
        raise AssertionError(message)


def leaves(tree):
    if isinstance(tree, str):
        return frozenset((tree,))
    require(isinstance(tree, tuple) and len(tree) == 2, "ordinary binary tree")
    left, right = leaves(tree[0]), leaves(tree[1])
    require(not left & right, "unique named leaves")
    return left | right


def records(tree):
    """Sorted leaf IDs, then ordered postorder interiors, independently built."""
    names = sorted(leaves(tree))
    rows = [[name, None, None, None] for name in names]
    by_name = {name: i for i, name in enumerate(names)}

    def visit(node):
        if isinstance(node, str):
            return by_name[node]
        left, right = visit(node[0]), visit(node[1])
        index = len(rows)
        rows.append([None, left, right, None])
        rows[left][3] = index
        rows[right][3] = index
        return index

    root = visit(tree)
    require(root == len(rows) - 1, "whole root is final source record")
    return rows, root


def below(rows, root):
    result = {root}
    if rows[root][0] is None:
        result |= below(rows, rows[root][1]) | below(rows, rows[root][2])
    return result


def member_rows(rows, root):
    if rows[root][0] is not None:
        return frozenset((rows[root][0],))
    return member_rows(rows, rows[root][1]) | member_rows(rows, rows[root][2])


def find_member(rows, wanted):
    wanted = frozenset(wanted)
    matches = [i for i in range(len(rows)) if member_rows(rows, i) == wanted]
    require(len(matches) == 1, "one source node for an exact member clade")
    return matches[0]


def whole_from_rows(rows, root):
    seen = set()

    def visit(index):
        require(index not in seen, "no emitted cycle or shared child")
        seen.add(index)
        name, left, right, _ = rows[index]
        if name is not None:
            require(left is None and right is None, "ordinary emitted leaf")
            return name
        require(left != right, "two distinct emitted children")
        require(rows[left][3] == index and rows[right][3] == index,
                "emitted parent links")
        return visit(left), visit(right)

    whole = visit(root)
    require(len(seen) == len(rows), "all original records emitted exactly once")
    require(rows[root][3] is None, "whole root has no parent")
    leaves(whole)
    return whole


def all_clades(tree):
    result = set()

    def visit(node):
        members = leaves(node)
        result.add(members)
        if not isinstance(node, str):
            visit(node[0])
            visit(node[1])

    visit(tree)
    return result


def legal_pairs(tree, scope_members):
    """Construct the held residual domain, ordered by original cut/target IDs.

    The cut is a strict descendant of this selected ordered-child scope.  The
    target survives cut removal and parent suppression; the surviving sibling
    itself is the excluded identity bridge.  No protected predicate occurs.
    """
    rows, _ = records(tree)
    scope = find_member(rows, scope_members)
    scoped = below(rows, scope)
    pairs = []
    for cut in sorted(scoped - {scope}):
        parent = rows[cut][3]
        require(parent in scoped, "cut parent remains in scope")
        left, right = rows[parent][1:3]
        sibling = right if left == cut else left
        residual = scoped - below(rows, cut) - {parent, sibling}
        pairs.extend((cut, target) for target in sorted(residual))
    require(len(pairs) == len(set(pairs)), "unique old raw pairs")
    return pairs


def transform(tree, pair):
    """Literal detach, suppress, graft; return the whole AND original-ID rows."""
    rows, root = records(tree)
    cut, target = pair
    require(cut != root and target not in below(rows, cut), "detachable cut")
    parent = rows[cut][3]
    grand = rows[parent][3]
    require(grand is not None, "scoped cut cannot suppress the whole root")
    left, right = rows[parent][1:3]
    sibling = right if left == cut else left
    require(target not in (parent, sibling), "exclude suppression and bridge")
    if rows[grand][1] == parent:
        rows[grand][1] = sibling
    else:
        require(rows[grand][2] == parent, "source grandparent edge")
        rows[grand][2] = sibling
    rows[sibling][3] = grand
    above = rows[target][3]
    require(above is not None, "target below the whole root")
    if rows[above][1] == target:
        rows[above][1] = parent
    else:
        require(rows[above][2] == target, "residual target edge")
        rows[above][2] = parent
    rows[parent] = [None, target, cut, above]
    rows[target][3] = parent
    rows[cut][3] = parent
    whole = whole_from_rows(rows, root)
    require(leaves(whole) == leaves(tree), "complete original observation roster")
    return whole, rows


def exact_domain(tree, scope, protected):
    """Primary authority: ALL raw pairs undergo an ordinary whole transform."""
    protected = frozenset(frozenset(p) for p in protected)
    require(protected <= all_clades(tree), "protected source member clades exist")
    raw = legal_pairs(tree, scope)
    compatible = []
    for raw_ordinal, pair in enumerate(raw):
        whole, _ = transform(tree, pair)
        if protected <= all_clades(whole):
            compatible.append((raw_ordinal, pair))
    return {"raw": raw, "compatible": compatible}


def member_set_audit(tree, pair, protected):
    """Secondary public-lemma audit, using ALL sets, no nearest/Euler index."""
    rows, _ = records(tree)
    cut, target = (member_rows(rows, i) for i in pair)
    for protected_members in protected:
        keep = frozenset(protected_members)
        if cut < keep and not target <= keep:
            return False
        if target < keep and not cut <= keep:
            return False
    return True


def splitmix64(state):
    state = (state + GOLDEN64) & MASK64
    value = state
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & MASK64
    return state, (value ^ (value >> 31)) & MASK64


def bounded(state, bound):
    require(0 < bound <= MASK64, "positive representable compatible count")
    if bound == 1:
        return state, 0, 0
    threshold = ((-bound) & MASK64) % bound
    draws = 0
    while True:
        state, value = splitmix64(state)
        draws += 1
        if value >= threshold:
            return state, value % bound, draws


def select(tree, scopes, protected, preferred, state):
    """Count BOTH domains first; draw only from the selected compatible list."""
    require(preferred in (0, 1) and len(scopes) == 2, "ordered child request")
    domains = [exact_domain(tree, scope, protected) for scope in scopes]
    return select_domains(domains, preferred, state)


def select_domains(domains, preferred, state):
    """Select from already independently completed, ordered raw/filtered lists."""
    require(preferred in (0, 1) and len(domains) == 2, "ordered completed domains")
    selected = preferred
    if not domains[selected]["compatible"]:
        selected = 1 - selected
    counts = [len(d["compatible"]) for d in domains]
    raw_counts = [len(d["raw"]) for d in domains]
    if not domains[selected]["compatible"]:
        return {"raw_counts": raw_counts, "compatible_counts": counts,
                "selected": None, "pair": None, "raw_ordinal": None,
                "compatible_ordinal": None, "next_state": state, "draws": 0}
    next_state, ordinal, draws = bounded(state, counts[selected])
    raw_ordinal, pair = domains[selected]["compatible"][ordinal]
    return {"raw_counts": raw_counts, "compatible_counts": counts,
            "selected": selected, "pair": pair, "raw_ordinal": raw_ordinal,
            "compatible_ordinal": ordinal, "next_state": next_state,
            "draws": draws}


def ordinal_seeds(bound, limit=65536):
    """Finite ROOT-time seed coverage only; never choose using score or gain."""
    found = {}
    for seed in range(limit):
        _, ordinal, _ = bounded(seed, bound)
        found.setdefault(ordinal, seed)
        if len(found) == bound:
            return found
    raise AssertionError("finite literal seed range did not cover compatible ordinals")


def triplet(a, b, c):
    return (a, b), c


def fixture_roster():
    ab, cd = ("a", "b"), ("c", "d")
    balanced4, comb4 = (ab, cd), ((ab, "c"), "d")
    efg = triplet("e", "f", "g")
    abc, de_f = triplet("a", "b", "c"), triplet("d", "e", "f")
    six_a = (triplet("c", "d", "e"), triplet("f", "g", "h"))
    six_b = (triplet("k", "l", "m"), triplet("n", "o", "p"))
    eight = six_a, ("i", "j")
    fourteen = eight, six_b
    return [
        {"name": "balanced8", "whole": ((balanced4, efg), "h"),
         "scopes": [leaves(balanced4), leaves(efg)], "raw_counts": [20, 6],
         "contexts": [("none", []), ("AB", [leaves(ab)]),
                      ("CD", [leaves(cd)]), ("disjoint_AB_CD", [leaves(ab), leaves(cd)]),
                      ("nested_V4_AB", [leaves(balanced4), leaves(ab)]),
                      ("strict_V4", [leaves(balanced4), leaves(ab), leaves(cd)])],
         "strict": [(leaves(balanced4), leaves(ab), leaves(cd))]},
        {"name": "comb8", "whole": ((comb4, efg), "h"),
         "scopes": [leaves(comb4), leaves(efg)], "raw_counts": [18, 6],
         "contexts": [("none", []), ("AB", [leaves(ab)]),
                      ("ABC", [leaves((ab, "c"))]),
                      ("nested", [leaves(comb4), leaves((ab, "c")), leaves(ab)]),
                      ("strict_ABC", [leaves((ab, "c")), leaves(ab), frozenset(("c",))]),
                      ("strict_V4", [leaves(comb4), leaves((ab, "c")), frozenset(("d",))])],
         "strict": [(leaves((ab, "c")), leaves(ab), frozenset(("c",))),
                    (leaves(comb4), leaves((ab, "c")), frozenset(("d",)))]},
        {"name": "triplets8", "whole": ((abc, de_f), ("g", "h")),
         "scopes": [leaves(abc), leaves(de_f)], "raw_counts": [6, 6],
         "contexts": [("none", []), ("AB", [leaves(ab)]),
                      ("AB_DE", [leaves(ab), frozenset(("d", "e"))]),
                      ("partitioned_ABC", [leaves(abc)]),
                      ("strict_ABC", [leaves(abc), leaves(ab), frozenset(("c",))])],
         "strict": [(leaves(abc), leaves(ab), frozenset(("c",)))]},
        {"name": "nested16", "whole": (("a", "b"), fourteen),
         "scopes": [leaves(eight), leaves(six_b)], "raw_counts": [144, 68],
         "contexts": [("none", []), ("six_A", [leaves(six_a)]),
                      ("band6_to14", [leaves(fourteen), leaves(eight), leaves(six_a), leaves(six_b)]),
                      ("band_plus_strict_primary", [leaves(fourteen), leaves(eight), leaves(six_a),
                                                    leaves(six_b), frozenset(("a", "b")),
                                                    frozenset(("a",)), frozenset(("b",))])],
         "strict": [(frozenset(("a", "b")), frozenset(("a",)), frozenset(("b",)))]},
    ]


def ordered_partition_preserved(tree, pair, anchor, left, right):
    whole, _ = transform(tree, pair)
    rows, _ = records(whole)
    at = find_member(rows, anchor)
    return (member_rows(rows, rows[at][1]) == left and
            member_rows(rows, rows[at][2]) == right)


def verify_boundaries(fixture):
    tree, scopes = fixture["whole"], fixture["scopes"]
    rows, root = records(tree)
    v4 = find_member(rows, "abcd")
    ab = find_member(rows, "ab")
    cut_a = find_member(rows, "a")
    cut_c = find_member(rows, "c")
    raw = legal_pairs(tree, scopes[0])
    root_stem, suppressed_parent = (cut_a, v4), (ab, cut_c)
    require(root_stem in raw and suppressed_parent in raw, "literal stem pairs legal")
    for pair in (root_stem, suppressed_parent):
        whole, after = transform(tree, pair)
        require(frozenset("abcd") in all_clades(whole), "V4 exact members survive")
        require(member_rows(after, v4) != frozenset("abcd"),
                "protected member clade may be re-created at another original ID")
    moved, _ = transform(tree, suppressed_parent)
    require(frozenset("ab") in all_clades(moved), "protected cut ROOT can move intact")
    scoped = below(rows, v4)
    require(all(cut != v4 for cut, _ in raw), "scope root never cut")
    for cut, target in raw:
        parent = rows[cut][3]
        sibling = rows[parent][2] if rows[parent][1] == cut else rows[parent][1]
        require(target in scoped and target not in below(rows, cut), "residual scoped target")
        require(target not in (parent, sibling, root), "bridge/parent/outside excluded")


def verify_literals():
    """Executable ROOT-time verification; authors do not execute this function."""
    fixtures = fixture_roster()
    result, seed_cache = [], {}
    transformed = theorem_checks = strict_checks = subsets_checked = 0
    for fixture in fixtures:
        tree, scopes = fixture["whole"], fixture["scopes"]
        rows, root = records(tree)
        raw_lists = [legal_pairs(tree, scope) for scope in scopes]
        require([len(pairs) for pairs in raw_lists] == fixture["raw_counts"],
                fixture["name"] + " complete held raw domain counts")
        # Full whole root, leaf members, and each selected scope root are inert.
        inert = [member_rows(rows, root)] + [frozenset((n,)) for n in sorted(leaves(tree))]
        inert += scopes
        for scope, raw in zip(scopes, raw_lists):
            require(exact_domain(tree, scope, inert)["compatible"] == list(enumerate(raw)),
                    "inert root/leaf/scope protection does not remove legal pairs")
        context_rows = []
        for label, protected in fixture["contexts"]:
            domains = [exact_domain(tree, scope, protected) for scope in scopes]
            counts = [len(d["compatible"]) for d in domains]
            for scope, domain in zip(scopes, domains):
                allowed = {pair for _, pair in domain["compatible"]}
                for pair in domain["raw"]:
                    whole, _ = transform(tree, pair)
                    exact = all(frozenset(p) in all_clades(whole) for p in protected)
                    require(exact == (pair in allowed), "exact ALL-pair compatible membership")
                    require(exact == member_set_audit(tree, pair, protected),
                            "separate member-set theorem agrees with transformed whole")
                    transformed += 1
                    theorem_checks += 1
                # Mathematical duplicate protection sets/order have no effect;
                # this asserts no future native duplicate-input admission policy.
                redundant = list(reversed(protected)) + list(protected)
                require(exact_domain(tree, scope, redundant)["compatible"] == domain["compatible"],
                        "exact-set protection order and multiplicity")
            for preferred in (0, 1):
                selected = preferred if counts[preferred] else 1 - preferred
                count = counts[selected]
                if count and count not in seed_cache:
                    seed_cache[count] = ordinal_seeds(count)
                seeds = seed_cache[count] if count else {0: 17}
                for ordinal, seed in seeds.items():
                    sample = select_domains(domains, preferred, seed)
                    require(sample["raw_counts"] == fixture["raw_counts"] and
                            sample["compatible_counts"] == counts, "both complete domains before draw")
                    if not count:
                        require(sample["pair"] is None and sample["draws"] == 0 and
                                sample["next_state"] == seed, "no pair consumes zero proposal RNG")
                    else:
                        require(sample["selected"] == selected and sample["compatible_ordinal"] == ordinal,
                                "preferred/fallback and unbiased compatible ordinal")
                        require((sample["raw_ordinal"], sample["pair"]) ==
                                domains[selected]["compatible"][ordinal], "original raw ordinal map")
            context_rows.append({"name": label, "compatible_counts": counts})
        for anchor, left, right in fixture["strict"]:
            for scope in scopes:
                for _, pair in exact_domain(tree, scope, (anchor, left, right))["compatible"]:
                    require(ordered_partition_preserved(tree, pair, anchor, left, right),
                            "STRICT original ORDERED primary children survive")
                    strict_checks += 1
        # Exhaust ALL 2^7 internal-protection subsets on BOTH slots of each
        # balanced, comb and two-triplet tiny8 geometry.
        if len(leaves(tree)) == 8:
            internal = [member_rows(rows, i) for i in range(len(rows)) if rows[i][0] is None]
            require(len(internal) == 7, "seven tiny8 internal source member clades")
            for bits in range(1 << len(internal)):
                protected = [members for i, members in enumerate(internal) if bits & (1 << i)]
                for scope in scopes:
                    domain = exact_domain(tree, scope, protected)
                    allowed = {pair for _, pair in domain["compatible"]}
                    for pair in domain["raw"]:
                        require((pair in allowed) == member_set_audit(tree, pair, protected),
                                "all tiny internal protection subsets exact-transform theorem audit")
                        theorem_checks += 1
                        transformed += 1
                subsets_checked += 1
        result.append({"name": fixture["name"], "raw_counts": fixture["raw_counts"],
                       "contexts": context_rows})
    verify_boundaries(fixtures[0])
    triplets = fixtures[2]
    fallback = select(triplets["whole"], triplets["scopes"], [frozenset("ab")], 0, 31)
    require(fallback["raw_counts"] == [6, 6] and fallback["compatible_counts"] == [0, 6]
            and fallback["selected"] == 1, "genuine nonempty-raw preferred protection fallback")
    empty = select(triplets["whole"], triplets["scopes"], [frozenset("ab"), frozenset("de")], 0, 31)
    require(empty["compatible_counts"] == [0, 0] and empty["next_state"] == 31 and
            empty["draws"] == 0, "both nonempty raw domains can be preserving-empty")
    cherries = (("a", "b"), ("c", "d"))
    no_raw = select(cherries, [frozenset("ab"), frozenset("cd")], [], 1, 31)
    require(no_raw["raw_counts"] == [0, 0] and no_raw["draws"] == 0 and
            no_raw["next_state"] == 31, "complete raw-empty cherry domains do not draw")
    require(bounded(123, 1) == (123, 0, 0), "compatible bound1 is a direct no-RNG case")
    # SplitMix is a permutation: input state -G produces first output zero.
    # Bound6 threshold4 must reject it; this tests actual rejection accounting.
    _, ordinal, draws = bounded((-GOLDEN64) & MASK64, 6)
    require(0 <= ordinal < 6 and draws >= 2, "unbiased sampler rejects first zero output")
    return {"status": "PASS_INDEPENDENT_LITERAL_PRESERVING_SPR_MATH",
            "fixtures": result, "all_pair_transforms_checked": transformed,
            "secondary_member_set_theorem_checks": theorem_checks,
            "strict_ordered_partition_checks": strict_checks,
            "tiny_internal_protection_subsets": subsets_checked,
            "ordinal_seed_bounds": sorted(seed_cache), "finite_seed_limit": 65536,
            "source": "ordinary whole transforms; exact original protected leaf-member clades",
            "qualification_scope": "pure HOST math only; no new native/API/CLI or data qualification"}


def held():
    # Root-time ONLY. This is an independently authored predecessor oracle,
    # not a producer implementation; imported lazily so pure math stays inert.
    import rs_part_bank_accumulate_oracle
    return rs_part_bank_accumulate_oracle


def fixture(kind="single"):
    if kind in ("single", "two", "reject"):
        return held().fixture(kind)
    require(kind == "tiny", "named preserving CLI fixture")
    tree = fixture_roster()[2]["whole"]
    masks = {name: (1, 1, 1) for name in leaves(tree)}
    masks["a"], masks["c"] = (2, 2, 1), (2, 2, 1)
    masks["d"], masks["e"] = (1, 1, 2), (1, 1, 2)
    return {"kind": kind, "tree": tree, "masks": masks,
            "primary": frozenset("abc"), "anchor": "a",
            "primary_size": 3, "band": (6, 6)}


def eligible_loci(tree, minimum, maximum):
    rows, root = records(tree)
    result = []
    for cut, row in enumerate(rows):
        if row[0] is not None or cut == root:
            continue
        children = [member_rows(rows, child) for child in row[1:3]]
        sizes = list(map(len, children))
        if minimum <= sum(sizes) <= maximum and min(sizes) >= 3:
            result.append({"cut": cut, "members": children[0] | children[1],
                           "children": children, "sizes": sizes})
    return result


def model(data, seed, loci, draws, mode="partitioned", contributors=None,
          source_cap=64, band=None):
    """Independent logical batch, excluding allocator/work microsteps.

    Every preserving proposal uses literal whole transforms above. Held chart
    LANGUAGE math supplies common membership and primary source-option counts;
    no producer helper, numeric output, score, or protected index is consulted.
    """
    old = held()
    require(0 <= seed <= MASK64 and 0 <= loci <= MASK64 and 1 <= draws <= 64,
            "bounded batch arguments")
    band = data["band"] if band is None else band
    require(0 < band[0] <= band[1], "positive inclusive batch band")
    active = tuple(contributors) if contributors is not None else (data["tree"],)
    current = list(active)
    original = old.fixed.find(data["tree"], data["primary"])
    partition = tuple(map(leaves, original))
    initial_primary = len(old.primary(active, data["primary"]))
    candidates = eligible_loci(data["tree"], *band)
    prepared, common, protected = False, (), ()
    state, raw_draws = seed, 0
    locus_rows, proposals, domains = [], [], []
    staged = changes = completed_proposals = completed_loci = empty_preserving = 0
    stop, failure = "locus_limit", None
    for outer in range(loci):
        initial = state
        if candidates:
            state, ordinal, selection_draws = bounded(state, len(candidates))
            locus = candidates[ordinal]
        else:
            ordinal, selection_draws, locus = MASK64, 0, None
        raw_draws += selection_draws
        row = {"ordinal": outer, "eligible_loci": len(candidates), "selected_ordinal": ordinal,
               "initial_rng_state": initial, "final_rng_state": state, "rng_draws": selection_draws,
               "first_proposal": len(proposals), "proposals_attempted": 0, "proposals_completed": 0,
               "attempted": True, "completed": False, "selected": locus is not None,
               "no_eligible": locus is None, "cancelled": False}
        locus_rows.append(row)
        if locus is None:
            row.update(cut=MASK64, part_leaves=0, child0_leaves=0, child1_leaves=0, completed=True)
            completed_loci += 1
            stop = "no_eligible"
            break
        if not prepared:
            common = tuple(old.whole.selection(data["tree"], active, *band)["parts"])
            protected = common + (data["primary"],) + (partition if mode == "strict" else ())
            prepared = True
        row.update(cut=locus["cut"], part_leaves=len(locus["members"]),
                   child0_leaves=locus["sizes"][0], child1_leaves=locus["sizes"][1])
        for draw in range(draws):
            generated = select(data["tree"], locus["children"], protected, draw % 2, state)
            proposal_index = len(proposals)
            no_pair = generated["pair"] is None
            raw_empty = not any(generated["raw_counts"])
            preserving_empty = no_pair and not raw_empty
            item = {"locus": outer, "draw": draw, "attempted": True, "materialized": False,
                    "inspection_completed": False, "observations_compatible": False,
                    "admissible": False, "rejected": False, "whole_duplicate": False,
                    "staged": False, "primary_changed": False, "no_eligible": raw_empty,
                    "completed": False, "cancelled": False, "common_ports": 0,
                    "preserved_ports": 0, "missing_cut": MASK64,
                    "initial_rng_state": state, "final_rng_state": generated["next_state"],
                    "rng_draws": generated["draws"]}
            domain = {"proposal_index": proposal_index,
                      "raw0": generated["raw_counts"][0], "raw1": generated["raw_counts"][1],
                      "preserving0": generated["compatible_counts"][0],
                      "preserving1": generated["compatible_counts"][1],
                      "raw_ordinal": MASK64 if no_pair else generated["raw_ordinal"],
                      "preserving_ordinal": MASK64 if no_pair else generated["compatible_ordinal"],
                      "attempted": True, "raw_counts_completed": True, "counts_completed": True,
                      "raw_empty": raw_empty, "no_preserving_pair": preserving_empty,
                      "generation_completed": True, "generation_cancelled": False}
            domains.append(domain)
            proposals.append(item)
            row["proposals_attempted"] += 1
            state = generated["next_state"]
            raw_draws += generated["draws"]
            row["rng_draws"] += generated["draws"]
            row["final_rng_state"] = state
            if no_pair:
                item.update(slot=MASK64, ordinal=MASK64, cut=MASK64, target=MASK64, completed=True)
                empty_preserving += int(preserving_empty)
            else:
                whole, _ = transform(data["tree"], generated["pair"])
                require(all(frozenset(p) in all_clades(whole) for p in protected),
                        "full generated whole preserves every protected source clade")
                item.update(slot=generated["selected"], ordinal=generated["raw_ordinal"],
                            cut=generated["pair"][0], target=generated["pair"][1], tree=whole,
                            materialized=True, inspection_completed=True, observations_compatible=True,
                            common_ports=len(common), preserved_ports=len(common), admissible=True)
                require(old.fixed.find(whole, data["primary"]) is not None, "primary anchor survives")
                if mode == "strict":
                    require(tuple(map(leaves, old.fixed.find(whole, data["primary"]))) == partition,
                            "STRICT original ordered primary children survive")
                if whole in current:
                    item.update(whole_duplicate=True, completed=True)
                elif len(current) - 1 >= source_cap:
                    failure, stop = "resource_limit", "resource_limit"
                else:
                    before = len(old.primary(current, data["primary"]))
                    current.append(whole)
                    item.update(staged=True, completed=True,
                                primary_changed=len(old.primary(current, data["primary"])) > before)
                    staged += 1
                    changes += int(item["primary_changed"])
            if not item["completed"]:
                break
            completed_proposals += 1
            row["proposals_completed"] += 1
            if no_pair:
                break  # identical remaining draws at this locus add no information
        if failure is not None:
            break
        row["completed"] = True
        completed_loci += 1
    complete = failure is None
    after = tuple(current) if complete else active
    return {"seed": seed, "max_loci": loci, "draws": draws, "band": band, "mode": mode,
            "before": active, "after": after, "initial_primary": initial_primary,
            "final_primary": len(old.primary(after, data["primary"])), "loci": locus_rows,
            "proposals": proposals, "domains": domains, "loci_completed": completed_loci,
            "proposals_completed": completed_proposals, "materialized": sum(p["materialized"] for p in proposals),
            "admissible": sum(p["admissible"] for p in proposals), "rejected": 0,
            "duplicates": sum(p["whole_duplicate"] for p in proposals), "sources_staged": staged,
            "sources_published": len(after) - len(active), "primary_changes": changes,
            "completed": complete, "stop": stop, "failure": failure,
            "attempted_rng_state": state, "next_rng_state": state if complete else 0,
            "rng_draws": raw_draws, "published": complete and after != active,
            "prepared": prepared, "common": common, "protected": protected,
            "no_preserving_proposals": empty_preserving}


def structural_cases(limit=4096):
    """ROOT-time bounded choices use structure/ordinal/duplication, NO score."""
    single, reject = fixture(), fixture("reject")
    found = {}
    for seed in range(limit):
        if "single" not in found:
            trial = model(single, seed, 2, 1)
            if trial["sources_staged"] == 2:
                found["single"] = seed
        if "nested" not in found:
            old_trial = held().model(reject, seed, 1, 2)
            if (old_trial["loci"][0]["part_leaves"] == 14 and
                    old_trial["rejected"] == 1 and old_trial["sources_staged"] == 1):
                trial = model(reject, seed, 1, 2)
                if trial["sources_staged"] == 2 and trial["rejected"] == 0:
                    found["nested"] = seed
        if len(found) == 2:
            return found
    raise AssertionError("bounded structure-only preserving stream search did not finish")


def verify_full():
    report = verify_literals()
    cases = structural_cases()  # Freeze choices before ANY objective calls.
    data = fixture()
    joint = model(data, cases["single"], 2, 1)
    first = model(data, cases["single"], 1, 1)
    tail = model(data, first["next_rng_state"], 1, 1, contributors=first["after"])
    require(joint["after"] == tail["after"] and joint["next_rng_state"] == tail["next_rng_state"],
            "explicit returned seed + ordered source roster continues the stream")
    duplicate = model(data, cases["single"], 2, 1, contributors=joint["after"], source_cap=2)
    require(duplicate["duplicates"] == 2 and duplicate["sources_staged"] == 0 and
            duplicate["completed"], "whole duplicates at capacity are logical no-ops")
    fatal = model(data, cases["single"], 2, 1, source_cap=1)
    require(not fatal["completed"] and fatal["sources_staged"] == 1 and
            fatal["sources_published"] == 0 and fatal["after"] == fatal["before"] and
            fatal["proposals_completed"] == 1 and fatal["domains"][-1]["generation_completed"],
            "generation complete does not mean admission/batch complete; poststage rollback")
    tiny = fixture("tiny")
    strict = model(tiny, 0, 1, 1, "strict")
    require(strict["domains"][0]["preserving0"] == 0 and
            strict["domains"][0]["preserving1"] == 6 and
            strict["proposals"][0]["slot"] == 1, "STRICT policy genuine fallback")
    empty = model(tiny, 11, 2, 4, band=(2, 6))
    require(empty["completed"] and empty["materialized"] == 0 and
            empty["no_preserving_proposals"] == 2 and len(empty["proposals"]) == 2 and
            empty["rng_draws"] == 0 and empty["next_rng_state"] == 11 and
            empty["stop"] == "locus_limit", "complete preserving-empty per locus is not convergence")
    report.update(structural_seeds=cases, structural_seed_limit=4096,
                  structural_predicate="locus/whole-clade preservation/distinct sources only; no score or gain",
                  prospective_poststage_rollback=True, prospective_explicit_continuation=True,
                  fixture_scope="four exact geometry families plus held singleton/two/reject stream fixtures")
    return report


if __name__ == "__main__":
    print(json.dumps(verify_full(), sort_keys=True))
