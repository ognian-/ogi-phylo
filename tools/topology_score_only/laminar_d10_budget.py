"""Derive a tight projected score from the replayed d10 cutoff proof."""


def derive_block_two(groups, ledgers, target, forbidden):
    """Use a checked exact ledger and split exclusions at the same cutoff."""
    if target != 602 or len(groups.basis.blocks) <= 2:
        return None
    block = groups.basis.blocks[2]
    sites = frozenset(block.coordinates)
    if (block.index != 2 or block.lower != 70 or len(sites) != len(block.coordinates)
            or not {563, 575} <= sites or sites & {143, 384}):
        return None
    site_384_split = groups.study.binary.get(384)
    if (site_384_split is None or site_384_split not in forbidden
            or groups.study.floors.get(143) != 1 or groups.study.floors.get(384) != 1):
        return None

    equations = (
        ((sites - {563}) | {384}, 70),
        ((sites - {575}) | {384}, 70),
        (frozenset({143, 563, 575}), 5),
    )
    for ledger in ledgers:
        if ledger.exact != target:
            continue
        terms = {}
        for term in ledger.terms:
            coordinates = frozenset(site for site, _ in term.support)
            if (term.weight > 0 and len(coordinates) == len(term.support)
                    and all(capacity == 1 for _, capacity in term.support)):
                terms[coordinates, term.absolute] = term
        if not all(equation in terms for equation in equations):
            continue

        # A checked ledger of value 602 leaves no slack at this cutoff. The
        # original-coordinate capacities are at most one, so every positive
        # term attains its floor. Writing b for block 2 and v for site 384,
        # the two exchanges give b - x + v = 70, where x is the shared
        # score of sites 563 and 575. The third term gives c143 + 2*x = 5,
        # and c143 >= 1 implies x <= 2. Omitting the split at binary site
        # 384 requires v >= 2. Since b >= 70, x >= v. Thus x = v = 2 and
        # b = 70. All scores include the fixed-reference convention.
        return {
            'proof_kind': 'tight_exchanged_column_terms',
            'target': target,
            'block': block.index,
            'floor': block.lower,
            'maximum': block.lower,
            'coordinates': sorted(sites),
            'ledger': ledger.name,
            'tight_terms': [
                {'name': terms[coordinates, floor].name, 'coordinates': sorted(coordinates),
                 'floor': floor, 'weight': str(terms[coordinates, floor].weight)}
                for coordinates, floor in equations
            ],
            'forbidden_split': {'site': 384, 'mask': hex(site_384_split), 'floor': 2},
            'site_scores': {'143': 1, '384': 2, '563': 2, '575': 2},
        }
    return None
