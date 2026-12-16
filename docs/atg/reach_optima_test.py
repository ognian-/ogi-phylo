"""Attainment changes are independent of proof support and must match observations."""

import unittest

from reach_optima import bind


def example(source, upper, choice, count):
    header = (
        "topology_certify S scope=all_topologies scoring=unit incumbent=source "
        "source_pin_available=1 witness_pin_available=0 observations_sha256=obs "
        "reference_sha256=ref lower_bound=7 actual_ua=0 source_actual_ua=0 "
        "source_generation=1 chart_exact=0 chart_work=0 chart_peak_bytes=0 "
        f"status=bounded globally_optimal=0 gap={upper - 7} target={upper - 1} "
        f"source_sha256={source} source_total={upper} upper_bound={upper} choice_rows={count}\n"
    )
    choices = f"topology_certify_choice S edge={choice}\n" * count
    case = f"topology_certify_case S site=5 target={upper - 2} lower=2\n"
    return (
        header + choices + case + f"topology_certify_hybrid S row={source}\n"
    ).encode()


class Binding(unittest.TestCase):
    def setUp(self):
        self.proof = example("first", 10, 4, 2)
        self.tree = example("second", 7, 8, 1)

    def test_choice_and_case(self):
        result = bind(self.proof, self.tree)
        self.assertIn(b"status=optimal globally_optimal=1 gap=0 target=6", result)
        self.assertIn(b"choice_rows=1", result)
        self.assertIn(b"edge=8", result)
        self.assertNotIn(b"edge=4", result)
        self.assertIn(b"site=5 target=5 lower=2", result)
        self.assertTrue(result.endswith(b"row=first\n"))

    def test_foreign_source(self):
        for key in (
            b"observations_sha256",
            b"reference_sha256",
            b"scoring",
            b"upper_bound",
        ):
            with self.subTest(key=key), self.assertRaises(ValueError):
                bind(self.proof, self.tree.replace(key + b"=", key + b"=x"))

    def test_unmatched_arm(self):
        with self.assertRaises(ValueError):
            bind(self.proof, self.tree.replace(b"lower=2", b"lower=3"))
