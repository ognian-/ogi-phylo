#!/usr/bin/env python3
"""Host checks for bounded, score-blind proposal ordering."""

from contextlib import redirect_stderr
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from grammar_spectral_rank import aligned_signed_delta, main, prioritize, signed_contact


BASIS = {"owner_sha256": "0" * 64, "reference_sha256": "1" * 64,
         "observations_sha256": "2" * 64}


def candidate(identity, inside, exterior, *, cut="shared", tile="family", support=None,
              additive=90, cost=1, geometry_rank=0):
    return dict(id=identity, cut=cut, inside=inside, exterior=exterior, tile=tile,
                support=support, additive=additive, cost=cost, geometry_rank=geometry_rank)


def plan(rows, scouts, **fixtures):
    options = dict(basis=BASIS, target=100, seed=2718, policy="spectral", work_cap=60,
                   max_candidates=len(rows), reserve_fraction=0)
    options.update(fixtures)
    return prioritize(rows, scouts, **options)


def choices(result):
    return {row["id"]: row for row in result["selected"]}


class SpectralRanking(unittest.TestCase):
    def test_weighted_mask_sign_is_compound_benefit(self):
        self.assertEqual(signed_contact(1, 2, 1, 2, 7), 14)
        self.assertEqual(signed_contact(1, 2, 2, 1, 7), -14)
        self.assertEqual(signed_contact(3, 2, 1, 2, 7), 7)
        self.assertEqual(signed_contact(3, 2, 3, 3, 7), 0)
        for masks in ((0, 2, 1, 2), (16, 2, 1, 2), (True, 2, 1, 2)):
            with self.subTest(masks=masks), self.assertRaises(ValueError):
                signed_contact(*masks)

    def test_known_incidence_filter_preserves_exact_local_scouts(self):
        site = [[20, 3]]
        rows = [candidate("a", "i0", "o0", support=site),
                candidate("b", "i0", "o1", support=site),
                candidate("c", "i1", "o1", support=site),
                candidate("query", "i1", "o0", support=site)]
        scout = {"a": {20: 6}, "b": {20: 0}, "c": {20: -3}}
        clean = choices(plan(rows, scout))
        # At one original column, the exact observed normalized operator is
        # [[3/4,1/4,0],[1/4,1/2,1/4],[0,1/4,3/4]]. It maps (2,0,-1) to
        # (1.5,.25,-.75). The query uses arms on faces a and c.
        self.assertEqual(clean["query"]["mixed_forecasts"],
                         {"direct": 0.0, "peer": 1.5, "spectral": 1.125})
        self.assertEqual(clean["query"]["inferred_sites"], 1)
        self.assertEqual(clean["query"]["paid_sites"], 0)
        self.assertEqual(clean["b"]["mixed_forecasts"],
                         {"direct": 0.0, "peer": 0.0, "spectral": 0.0})
        self.assertEqual(clean["b"]["paid_sites"], 1)
        self.assertTrue(clean["b"]["has_local_evidence"])

        # The same spelling across cuts or inside/exterior roles does not
        # connect an arm. The same cut at a different column stays separate.
        extras = [candidate("other-cut", "i1", "o0", cut="foreign", support=site),
                  candidate("other-column", "i1", "o2", support=[[21, 3]]),
                  candidate("opposite-roles", "o0", "i1", support=site)]
        with_controls = choices(plan(rows + extras, scout | {"other-cut": {20: -6},
                                                               "other-column": {21: 6}}))
        self.assertEqual(with_controls["query"], clean["query"])
        self.assertFalse(with_controls["opposite-roles"]["has_local_evidence"])

    def test_order_does_not_change_weighted_forecasts_or_schedule(self):
        rows = [candidate("positive", "same", "a", support=[[20, 3], [21, 7]]),
                candidate("fraction", "same", "b", support=[[20, 3], [21, 7]]),
                candidate("negative", "same", "c", support=[[20, 3], [21, 7]]),
                candidate("query", "same", "independent", support=[[20, 3], [21, 7]])]
        scout = {"positive": {20: 6, 21: 14}, "fraction": {20: 1, 21: 2},
                 "negative": {20: -6, 21: -14}}
        reordered = [dict(row, support=list(reversed(row["support"]))) for row in (rows[0], rows[2], rows[1], rows[3])]
        reversed_scouts = {name: dict(reversed(list(sites.items()))) for name, sites in reversed(list(scout.items()))}
        for policy in ("geometry", "margin", "direct", "peer", "spectral"):
            with self.subTest(policy=policy):
                self.assertEqual(plan(rows, scout, policy=policy), plan(reordered, reversed_scouts, policy=policy))

    def test_quote_and_profile_caps_protect_unobserved_space(self):
        sites = [[20, 1], [21, 1]]
        rows = [candidate("known", "i0", "o0", support=sites, cost=2),
                candidate("related", "i0", "o1", support=sites, cost=2),
                candidate("dark", "i1", "o0", cut="dark", additive=None, cost=2),
                candidate("expensive", "i2", "o2", cut="dark", additive=None, cost=9)]
        scouts = {"known": {20: 1, 21: 2}}
        result = plan(rows, scouts, work_cap=8, max_candidates=4, reserve_fraction=0.25)
        picked = choices(result)
        self.assertEqual(result["quote_work"], 6)
        self.assertEqual(result["protected_quote_work"], 2)
        self.assertEqual(result["ordered_ids"][0], "dark")
        self.assertEqual(picked["dark"]["lane"], "protected")
        self.assertIsNone(picked["dark"]["additive"])
        self.assertIsNone(picked["dark"]["support_sites"])
        self.assertIsNone(picked["dark"]["unmeasured_sites"])
        self.assertFalse(picked["dark"]["has_local_evidence"])
        self.assertNotIn("expensive", picked)
        self.assertEqual(result["coverage"]["scout_cells"], 2)
        self.assertEqual(result["coverage"]["unprofiled_candidates"], 2)
        self.assertEqual(plan(rows, scouts, max_candidates=0)["ordered_ids"], [])
        self.assertEqual(plan(rows, scouts, work_cap=0)["quote_work"], 0)
        with self.assertRaisesRegex(ValueError, "profile cell cap"):
            plan(rows, scouts, max_cells=7)

    def test_maximum_work_cap_is_never_rounded_up(self):
        two_quotes = [candidate("a", "same", "a", cost=1 << 62),
                      candidate("b", "same", "b", cost=1 << 62)]
        result = plan(two_quotes, {}, work_cap=(1 << 63) - 1, reserve_fraction=1.0)
        self.assertEqual(result["quote_work"], 1 << 62)
        self.assertEqual(result["protected_quote_work"], 1 << 62)
        self.assertEqual(len(result["ordered_ids"]), 1)

    def test_exact_joint_labels_and_noncanonical_coordinates_do_not_enter_ranking(self):
        row = candidate("one", "i0", "o0", support=[[20, 2]])
        with self.assertRaisesRegex(ValueError, "pre-quote recipe features"):
            plan([dict(row, q11=89)], {})
        with self.assertRaisesRegex(ValueError, "outside declared support"):
            plan([row], {"one": {21: 1}})
        with self.assertRaisesRegex(ValueError, "weighted four-arm range"):
            plan([row], {"one": {20: 5}})
        with self.assertRaisesRegex(ValueError, "concrete typed pair"):
            plan([row, dict(row, id="alias")], {})
        with self.assertRaisesRegex(ValueError, "inconsistent column weight"):
            plan([row, candidate("two", "i1", "o1", support=[[20, 3]])], {})

    def test_cli_freezes_same_schedule_when_separate_labels_change(self):
        rows = [candidate("one", "a", "a", additive=93), candidate("two", "b", "b", additive=95)]
        packet = dict(candidates=rows, scouts={}, basis=BASIS, target=100, seed=2718,
                      work_cap=1, max_candidates=1, policy="spectral", reserve_fraction=0)
        with TemporaryDirectory() as path:
            folder = Path(path)
            visible, hidden = folder / "FEATURES.json", folder / "LABELS.json"
            visible.write_text(json.dumps(packet))
            plans = []
            for name, labels in (("first", {"one": 17, "two": 55}), ("second", {"one": 64, "two": 11})):
                hidden.write_text(json.dumps(labels))
                sealed = folder / f"{name}.json"
                with patch.object(sys, "argv", ["grammar_spectral_rank", str(visible), str(sealed)]):
                    self.assertEqual(main(), 0)
                plans.append(sealed.read_bytes())
            self.assertEqual(*plans)
            self.assertEqual(json.loads(plans[0])["ordered_ids"], ["one"])

            visible.write_text(json.dumps(dict(packet, joint_scores=labels)))
            rejected = folder / "untrusted.json"
            with patch.object(sys, "argv", ["grammar_spectral_rank", str(visible), str(rejected)]), redirect_stderr(StringIO()):
                self.assertEqual(main(), 2)
            self.assertFalse(rejected.exists())

    def test_before_after_only_differences_on_matched_typed_sites(self):
        cell = ("cut", "i0", "o0", 20)
        before_only = ("cut", "i1", "o0", 20)
        after_only = ("new-cut", "i1", "o0", 20)
        changed_weight = ("other", "i1", "o0", 21)
        before = {cell: (3, -2), before_only: (3, 0), changed_weight: (1, 1)}
        after = {cell: (3, 4), after_only: (3, 2), changed_weight: (2, 2)}
        after_basis = dict(BASIS, owner_sha256="3" * 64)
        aligned = aligned_signed_delta(before, after, before_basis=BASIS, after_basis=after_basis)
        self.assertEqual(aligned["matched"], [dict(coordinate=cell, weight=3, before=-2, after=4, delta=6)])
        self.assertEqual(aligned["before_only"], [before_only])
        self.assertEqual(aligned["after_only"], [after_only])
        self.assertEqual(aligned["reweighted"], [dict(coordinate=changed_weight, before=1, after=2,
                                                       before_weight=1, after_weight=2)])
        for attribute in ("reference_sha256", "observations_sha256"):
            with self.subTest(attribute=attribute), self.assertRaisesRegex(ValueError, "observation bases differ"):
                aligned_signed_delta(before, after, before_basis=BASIS,
                                     after_basis=dict(after_basis, **{attribute: "4" * 64}))

    def test_aligned_delta_only_breaks_a_current_tie(self):
        contact = ("shared", "source", "paid", 20)
        reweighted = ("other", "i0", "o0", 21)
        missing = ("other", "i0", "o0", 22)
        before = {contact: (3, -3), reweighted: (1, 1)}
        after = {contact: (3, 0), reweighted: (2, 2), missing: (1, 1)}
        transition = aligned_signed_delta(before, after, before_basis=dict(BASIS, owner_sha256="3" * 64),
                                          after_basis=BASIS)
        current = [candidate("paid", "source", "paid", additive=0, support=[[20, 3]]),
                   candidate("static", "different", "unknown", cost=2),
                   dict(candidate("changing", "source", "other", cost=2, geometry_rank=1, support=[[20, 3]]),
                        support_complete=False),
                   candidate("dark", "i0", "o0", cut="dark", additive=None)]
        scouts = {"paid": {20: 0}}
        limits = dict(work_cap=4, max_candidates=2, reserve_fraction=0.25,
                      eligible_ids=["static", "changing", "dark"])
        static = plan(current, scouts, **limits)
        delta = plan(current, scouts, policy="spectral-delta", transition=transition, **limits)
        self.assertEqual(static["ordered_ids"], ["dark", "static"])
        self.assertEqual(delta["ordered_ids"], ["dark", "changing"])
        self.assertEqual(delta["selected"][0]["lane"], "protected")
        self.assertEqual(delta["quote_work"], static["quote_work"])
        self.assertEqual(delta["coverage"]["quotable_candidates"], 3)
        self.assertEqual(delta["transition"]["matched_scout_cells"], 1)
        self.assertEqual(delta["transition"]["after_only"], [missing])
        self.assertEqual(len(delta["transition"]["reweighted"]), 1)
        changing = choices(delta)["changing"]
        self.assertFalse(changing["support_complete"])
        self.assertEqual(changing["delta_forecasts"], {"direct": 0.0, "peer": 3.0, "spectral": 3.0})
        self.assertEqual(changing["delta_inferred_sites"], 1)
        self.assertEqual(changing["mixed_forecasts"]["spectral"], 0.0)

        worse_current = [dict(row, additive=91) if row["id"] == "changing" else row for row in current]
        refused = plan(worse_current, scouts, policy="spectral-delta", transition=transition, **limits)
        self.assertEqual(refused["ordered_ids"], static["ordered_ids"])
        with self.assertRaisesRegex(ValueError, "not in the current paid scout set"):
            plan(current, {"paid": {20: 1}}, policy="spectral-delta", transition=transition, **limits)
        with self.assertRaisesRegex(ValueError, "not on the current original observation basis"):
            plan(current, scouts, basis=dict(BASIS, owner_sha256="4" * 64),
                 policy="spectral-delta", transition=transition, **limits)


if __name__ == "__main__":
    unittest.main()
