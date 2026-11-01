"""Independent finite whole-tree bounds; tests alone execute this literal oracle."""
import rs_part_bank_triple_oracle as literal


def prediction(declared, observations):
    exhaustive = literal.prediction(declared, observations)
    reference, masks = observations
    per_site = tuple(tuple(literal.pair.score(tree, reference[site:site + 1],
                                            tuple(row[site:site + 1] for row in masks))[0]
                           for site in range(len(reference)))
                     for tree in declared['trees'])
    dc = declared['axes'][2]['derivations']
    prefixes = declared['axes'][0]['derivations'] * declared['axes'][1]['derivations']
    best, ua = exhaustive['values'][0]
    selected = 0
    scored, covered = {0}, set()
    rows = []
    gains = []
    contextual = []
    for prefix in range(prefixes):
        for part, geometry in enumerate(declared['axes'][2]['rows']):
            for left in range(geometry['left_options']):
                local = tuple(geometry['derivation_offset'] + left * geometry['right_options'] + right
                              for right in range(geometry['right_options']))
                whole = tuple(prefix * dc + c for c in local)
                pending = tuple(index for index in whole if index != 0)
                # One RIGHT topology must be coherent within each class;
                # different classes may choose different RIGHTs for a bound.
                lower = sum(min(per_site[index][site] for index in whole)
                            for site in range(len(reference)))
                entry = dict(prefix=prefix, partition=part, left=left, choices=whole,
                             pending=pending, lower=lower, upper_before=best, pruned=lower >= best)
                rows.append(entry)
                if lower >= best:
                    assert not scored.intersection(pending) and not covered.intersection(pending)
                    covered.update(pending)
                    continue
                for index in pending:
                    assert index not in scored and index not in covered
                    scored.add(index)
                    contextual.append(index)
                    total, current_ua = exhaustive['values'][index]
                    if total < best:
                        best, ua, selected = total, current_ua, index
                        gains.append(index)
    assert scored.isdisjoint(covered) and scored | covered == set(range(declared['derivations']))
    assert (best, ua, selected) == (*exhaustive['value'], exhaustive['selected'])
    return dict(exhaustive, scored=frozenset(scored), covered=frozenset(covered),
                bounds=tuple(rows), strict_gains=tuple(gains), contextual=tuple(contextual))


def nodes(tree):
    return 1 if isinstance(tree, str) else 1 + sum(nodes(child) for child in tree)


def clade_members(tree):
    return len(literal.pair.members(tree)) + (0 if isinstance(tree, str) else sum(clade_members(child) for child in tree))


def fields(test, row, declared, observations, mode, tile=4):
    expected = prediction(declared, observations)
    classes = len(set(zip(observations[0], *observations[1])))
    whole = 119 * classes
    S = declared['axes'][0]['derivations'] * declared['axes'][1]['derivations']
    dc = declared['axes'][2]['derivations']
    # Owning only: B0/A0 boundaries plus nonzero-A profile replay across nonzero B.
    auxiliary = sum(axis['derivations'] - 1 for axis in declared['axes'][:2]) + (declared['axes'][0]['derivations'] - 1) * (declared['axes'][1]['derivations'] - 1)
    tiles = (classes + tile - 1) // tile
    gains = len(expected['strict_gains'])
    emissions = tuple(declared['trees'][prefix * dc] for prefix in range(1, S))
    emissions += tuple(declared['trees'][at] for at in expected['strict_gains']) + (expected['tree'],)
    C = declared['axes'][2]['displays']
    bound_cells = 0
    for rectangle in expected['bounds']:
        local = tuple(index % dc for index in rectangle['choices'])
        bound_cells += nodes(C[local[0]][0]) + sum(nodes(C[at][1]) for at in local)
    candidate_cells = sum(nodes(C[index % dc][0]) + nodes(C[index % dc][1])
                          for index in expected['contextual'])
    wanted = dict(status='complete', scope='disjoint_three_anchor_product',
        domain='retained_contributor_cartesian_product', search='global_incumbent_bnb', topology_mode=mode,
        total=str(expected['value'][0]), ua=str(expected['value'][1]),
        verified_total=str(expected['value'][0]), verified_ua=str(expected['value'][1]),
        identity_total=str(expected['values'][0][0]), identity_ua=str(expected['values'][0][1]),
        baseline_total=str(expected['values'][0][0]), derivations=str(declared['derivations']),
        selected_derivation=str(expected['selected']), candidates_scored=str(len(expected['scored'])),
        identity_verifications='1', incumbents_verified=str(gains), temporary_restorations=str(gains),
        materialized_nodes=str(sum(nodes(tree) for tree in emissions)),
        materialized_clade_members=str(sum(clade_members(tree) for tree in emissions)),
        classes=str(classes), sites=str(len(observations[0])), logical_leaves='14',
        identity_nodes='27', identity_classes=str(classes), verification_nodes='27', verification_classes=str(classes),
        identity_work=str(whole), verification_work=str(whole), selected_identity=str(int(expected['selected'] == 0)),
        improved=str(int(expected['value'][0] < expected['values'][0][0])),
        prepared='1', completed='1', optimal='1', verified='1', published='1', verification_completed='1',
        query_current_bytes='0', working_current_bytes='0', b_preparation_seed_verified='0', c_preparation_seed_verified='0',
        b_preparation_seed_work='0', c_preparation_seed_work='0')
    for label, family, at in zip('abc', declared['axes'], expected['choices']):
        part, left, right = family['coordinates'][at]
        geometry = family['rows'][part]
        wanted.update({f'{label}_derivations': str(family['derivations']),
                       f'{label}_partition_count': str(len(family['rows'])),
                       f'{label}_selected_derivation': str(at), f'{label}_selected_partition': str(part),
                       f'{label}_left_choice': str(left), f'{label}_right_choice': str(right)})
        wanted.update({f'{label}_selected_{key}': str(geometry[key])
                       for key in ('left_leaves', 'right_leaves', 'left_options', 'right_options')})
    g = dict(prefixes_started=S, prefixes_completed=S, ab_materializations=S - 1, original_ab_reuses=1,
             working_restorations=S - 1, ab_verification_work=0, c_rebuilds=S - 1,
             c_preparation_seed_verifications=0, c_context_inside_reuses=S - 1,
             c_context_reused_forms=7 * (S - 1 + auxiliary), c_context_evaluated_forms=21 * (S - 1) - 6 * auxiliary,
             c_context_reused_classes=classes * (S - 1 + auxiliary), bounds=len(expected['bounds']),
             bound_tiles=len(expected['bounds']) * tiles, bound_node_class_cells=bound_cells * classes,
             left_branches=len(expected['bounds']), right_branches=len(expected['contextual']),
             pruned_prefixes=sum(entry['pruned'] for entry in expected['bounds']),
             covered_derivations=len(expected['covered']), candidate_tiles=len(expected['contextual']) * tiles,
             candidate_node_class_cells=candidate_cells * classes, provisional_gains=gains,
             incumbent_score_work=gains * whole, incumbent_node_class_cells=gains * 27 * classes)
    wanted.update({'global_' + key: str(value) for key, value in g.items()})
    test.assertEqual({key: row[key] for key in wanted}, wanted)
    test.assertEqual(int(row['candidates_scored']) + int(row['global_covered_derivations']), declared['derivations'])
    test.assertEqual(int(row['work']), sum(int(row[key]) for key in ('selector_work', 'preparation_work', 'optimization_work')))
    phases = ('identity_work', 'global_control_work', 'global_ab_work', 'global_c_selector_work',
              'global_c_preparation_work', 'global_c_correspondence_work', 'global_bound_work',
              'global_candidate_score_work', 'global_incumbent_work', 'final_work')
    test.assertEqual(int(row['optimization_work']), sum(int(row[key]) for key in phases))
    test.assertEqual(row['candidate_work'], row['global_candidate_score_work'])
    test.assertLessEqual(int(row['work']), int(row['max_work']))
    for subset, total in (('c_context_binding_work', 'c_context_work'), ('c_context_work', 'c_preparation_work'),
                          ('incumbent_score_work', 'incumbent_work')):
        test.assertLessEqual(int(row['global_' + subset]), int(row['global_' + total]))
    test.assertEqual(row['working_peak_bytes'] == '0', S == 1)
    test.assertGreaterEqual(int(row['final_work']), whole)
    return expected
