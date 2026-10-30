"""Exact formerly fenced three-leaf call, checked against literal whole trees."""


def assert_three_leaf_partition_call(test, actual, command, domain, checkpoint,
                                     display, inside, wire_checkpoint, named):
    # These are complete original-scaffold trees, not donor whole trees:
    # only efg changes; balanced abcd and both outside h/i attachments freeze.
    trees = tuple(display(0, right) for right in range(3))
    reference, masks = domain
    values = []
    for tree in trees:
        total = ua = 0
        for site, ref in enumerate(reference):
            row = inside(tree, tuple(leaf[site] for leaf in masks))
            minimum = min(row)
            closure = int(row["ACGT".index(ref)] != minimum)
            total += minimum + closure
            ua += closure
        values.append((total, ua))
    test.assertEqual(values, [(54, 2), (53, 2), (50, 2)])
    selected = min(range(3), key=lambda ordinal: values[ordinal][0])
    test.assertEqual(selected, 2)
    test.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
    row = test.row(actual, command + " winner ")
    wanted = dict(status="complete", scope="frozen_context_root_partition_products",
                  source_count="3", sources_checked="3", pinned_sources="3",
                  part_leaves="3", left_leaves="2", right_leaves="1",
                  left_options="1", right_options="1", partition_count="3",
                  derivations="3", selected_partition="2", selected_derivation="2",
                  selected_partition_derivation="0", left_choice="0", right_choice="0",
                  total=str(values[selected][0]), ua=str(values[selected][1]),
                  verified_total=str(values[selected][0]), verified_ua=str(values[selected][1]),
                  seed_total=str(values[0][0]), seed_ua=str(values[0][1]), seed_verified="1",
                  selected_identity="0", improved="1", classes="26", sites="30", logical_leaves="9",
                  prepared="1", optimal="1", verified="1", materialized="1", completed="1", published="1",
                  identity_verifications="1", incumbents_verified="2", provisional_gains="2",
                  temporary_restorations="2", candidates_scored="3", covered_derivations="0",
                  partition_branches="3", left_branches="2" if "bnb" in command else "3", right_branches="2",
                  family_current_bytes="0", query_current_bytes="0", verification_nodes="17",
                  verification_classes="26", verification_completed="1", materialized_nodes="17")
    bounded = "bnb" in command
    wanted.update(bnb=str(int(bounded)), bounds="2" if bounded else "0",
                  pruned_prefixes="0")
    for partition, sizes in enumerate(((2, 1), (2, 1), (1, 2))):
        wanted.update({f"partition{partition}_left_leaves": str(sizes[0]),
                       f"partition{partition}_right_leaves": str(sizes[1]),
                       f"partition{partition}_left_options": "1", f"partition{partition}_right_options": "1",
                       f"partition{partition}_derivation_offset": str(partition),
                       f"partition{partition}_derivations": "1"})
    test.assertEqual({key: row[key] for key in wanted}, wanted)
    test.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                                          ("selector_work", "family_work", "optimization_work")))
    test.assertLessEqual(int(row["work"]), int(row["max_work"]))
    if "cached" in command:
        cache = dict(cache_requested=1, cache_prepared=1, right_cache_partitions_prepared=2,
                     right_topologies_prepared=2, right_cache_options_completed=2,
                     right_cache_rows=26, right_cache_payload_bytes=32 * 26,
                     right_cache_charge_bytes=16 + 32 * 26, right_cache_tiles=2 * 26,
                     right_cache_node_class_cells=4 * 26, right_cache_response_updates=8 * 26,
                     right_cache_lookups=8 * 26)
        test.assertEqual({key: int(row[key]) for key in cache}, cache)
    # The unchanged trailing command must now execute, and must checkpoint the
    # original carrier, with its exact original observations and topology.
    test.assertTrue(checkpoint.exists())
    saved = test.row(actual, "rs_checkpoint carrier ")
    expected_checkpoint = dict(status="complete", completed="1", verified="1", published="1",
                               total=str(values[0][0]), ua=str(values[0][1]),
                               verified_total=str(values[0][0]), verified_ua=str(values[0][1]),
                               source_score_completed="1", reload_score_completed="1",
                               compatibility_completed="1", observations_compatible="1")
    test.assertEqual({key: saved[key] for key in expected_checkpoint}, expected_checkpoint)
    ref, identity, observed, topology = wire_checkpoint(checkpoint)
    test.assertEqual((ref, identity), (reference.encode(), b"synthetic-rs-stage1"))
    test.assertEqual(observed, {named(chr(97 + leaf)): values for leaf, values in enumerate(masks)})
    test.assertEqual(topology, named(trees[0]))
    test.assertEqual(int(saved["encoded_bytes"]), checkpoint.stat().st_size)
    test.assertEqual(list(checkpoint.parent.glob(checkpoint.name + ".tmp.*")), [])
    # Later still-invalid programs in the same historical loop keep their
    # original suffix-must-not-exist assertion, so retire only this witness.
    checkpoint.unlink()
