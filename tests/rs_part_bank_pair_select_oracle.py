"""Independent full-pattern expectations for cached numeric B selections.

No author executes this oracle. ROOT tests use held literal full-tree Fitch
and bounds; native response metrics never determine the scientific winner.
"""
import rs_part_bank_pair_bnb_oracle as oracle

def cache_prediction(declared, observations, expected, width=4):
    """Count complete local extractions; space is a sequential MAX, traffic SUM."""
    classes = len(set(zip(observations[0], *observations[1])))
    searched = [row for p, row in enumerate(declared["b"]["rows"])
                if p or row["left_options"] != 1 or row["right_options"] != 1]
    da = declared["a"]["derivations"]
    options = sum(row["right_options"] for row in searched)
    nodes = sum((2 * row["right_leaves"] - 1) * row["right_options"] for row in searched)
    return dict(right_cache_rows=classes if searched else 0,
                right_cache_payload_bytes=32 * classes if searched else 0,
                right_cache_tiles=da * options * ((classes + width - 1) // width),
                right_cache_node_class_cells=da * nodes * classes,
                right_topologies_prepared=da * options, right_cache_options_completed=da * options,
                right_cache_response_updates=da * options * classes * 4,
                right_cache_lookups=expected["counts"]["bounds"] * classes * 4,
                right_cache_partitions_prepared=da * len(searched),
                right_cache_solvers_prepared=da if searched else 0)


def scientific(self, row, declared, observations, mode):
    expected = oracle.prediction(declared, observations)
    da, db = declared["a"]["derivations"], declared["b"]["derivations"]
    a, b = expected["selected_a"], expected["selected_b"]
    ap, al, ar = declared["a"]["coordinates"][a]
    bp, bl, br = declared["b"]["coordinates"][b]
    classes = len(set(zip(observations[0], *observations[1])))
    counts = expected["counts"]
    wanted = dict(status="complete", scope="disjoint_two_anchor_product",
                  domain="retained_contributor_cartesian_product", search="conditioned_bnb_cached", topology_mode=mode,
                  total=str(expected["value"][0]), ua=str(expected["value"][1]),
                  verified_total=str(expected["value"][0]), verified_ua=str(expected["value"][1]),
                  identity_total=str(expected["values"][0][0]), identity_ua=str(expected["values"][0][1]),
                  baseline_total=str(expected["values"][0][0]),
                  a_derivations=str(da), b_derivations=str(db), derivations=str(da * db),
                  a_partition_count=str(len(declared["a"]["rows"])), b_partition_count=str(len(declared["b"]["rows"])),
                  selected_derivation=str(expected["selected"]), a_selected_derivation=str(a), b_selected_derivation=str(b),
                  a_selected_partition=str(ap), b_selected_partition=str(bp),
                  a_left_choice=str(al), a_right_choice=str(ar), b_left_choice=str(bl), b_right_choice=str(br),
                  candidates_scored=str(counts["scored"]), identity_verifications="1",
                  incumbents_verified=str(expected["global_gains"]), temporary_restorations=str(counts["gains"]),
                  materialized_nodes=str(19 * (da + counts["gains"])),
                  materialized_clade_members=str(48 * (da + counts["gains"])),
                  classes=str(classes), sites=str(len(observations[0])), logical_leaves="10",
                  verification_nodes="19", verification_classes=str(classes), identity_nodes="19", identity_classes=str(classes),
                  seed_verified="1", verification_completed="1", prepared="1", completed="1", optimal="1", verified="1", published="1",
                  selected_identity=str(int(expected["selected"] == 0)),
                  improved=str(int(expected["value"][0] < expected["values"][0][0])),
                  conditioned_prefixes_started=str(da), conditioned_prefixes_completed=str(da),
                  conditioned_a_materializations=str(da - 1), conditioned_b_rebuilds=str(da - 1),
                  conditioned_working_restorations=str(da - 1),
                  conditioned_b_preparation_seed_verifications="0",
                  conditioned_b_search_identity_verifications=str(da), conditioned_b_final_verifications="0",
                  conditioned_b_selections_completed=str(da), conditioned_b_selections_verified=str(da),
                  conditioned_b_incumbents_verified=str(counts["gains"]),
                  conditioned_bounds=str(counts["bounds"]), conditioned_pruned_prefixes=str(counts["pruned"]),
                  conditioned_covered_derivations=str(counts["covered"]),
                  conditioned_left_branches=str(counts["left"]), conditioned_right_branches=str(counts["right"]),
                  query_current_bytes="0", working_current_bytes="0")
    for prefix, part in (("a_selected_", declared["a"]["rows"][ap]),
                         ("b_selected_", declared["b"]["rows"][bp]), ("b_", declared["b"]["rows"][0])):
        wanted.update({prefix + k: str(part[k]) for k in ("left_leaves", "right_leaves", "left_options", "right_options")})
    for p, part in enumerate(declared["a"]["rows"]):
        wanted.update({f"partition{p}_{k}": str(v) for k, v in part.items()})
    self.assertEqual({k: row[k] for k in wanted}, wanted)
    self.assertEqual(int(row["candidates_scored"]) + int(row["conditioned_covered_derivations"]), da * db)
    self.assertEqual(int(row["work"]), sum(int(row[k]) for k in ("selector_work", "preparation_work", "optimization_work")))
    if da == 1:
        self.assertEqual(row["working_peak_bytes"], "0")
    else:
        self.assertGreater(int(row["working_peak_bytes"]), 0)
    self.assertLessEqual(int(row["working_peak_bytes"]), int(row["working_limit_bytes"]))
    self.assertGreater(int(row["conditioned_b_selector_work"]), 0)
    self.assertGreater(int(row["conditioned_correspondence_work"]), 0)
    for key in ("conditioned_b_preparation_work",):
        if da == 1:
            self.assertEqual(row[key], "0")
        else:
            self.assertGreater(int(row[key]), 0)
    self.assertEqual(row["conditioned_b_preparation_seed_work"], "0")
    self.assertGreater(int(row["conditioned_b_search_identity_work"]), 0)
    self.assertEqual(1 + int(row["conditioned_a_materializations"]), da)
    self.assertGreater(int(row["conditioned_a_verification_work"]), 0)
    self.assertLessEqual(int(row["conditioned_a_verification_work"]), int(row["conditioned_a_work"]))
    self.assertLessEqual(int(row["work"]), int(row["max_work"]))
    return row, expected


def cached_fields(self, row, declared, observations, mode, charge_probe=None):
    row, expected = scientific(self, row, declared, observations, mode)
    prediction = cache_prediction(declared, observations, expected)
    self.assertEqual({"conditioned_" + key: row["conditioned_" + key] for key in prediction},
                     {"conditioned_" + key: str(value) for key, value in prediction.items()})
    payload = prediction["right_cache_payload_bytes"]
    if payload:
        self.assertGreater(int(row["conditioned_right_cache_charge_bytes"]), payload)
        self.assertGreater(int(row["conditioned_right_cache_work"]), 0)
        self.assertLessEqual(int(row["conditioned_right_cache_work"]), int(row["conditioned_b_search_work"]))
        if charge_probe is not None:
            self.assertEqual(row["conditioned_right_cache_charge_bytes"], charge_probe["right_cache_charge_bytes"])
    else:
        self.assertEqual((row["conditioned_right_cache_charge_bytes"], row["conditioned_right_cache_work"]), ("0", "0"))
    return row, expected
