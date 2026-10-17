#!/usr/bin/env python3
import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compare_loaders import ComparisonError, Graph, compare


def graph(nodes, edges):
    lines = ["R\t4141"]
    lines += [f"N\t{number}\t{kind}\t{sample}\t" for number, kind, sample in nodes]
    lines += [f"E\t{parent}\t{clade}\t{child}\t00000000\t" for parent, clade, child in edges]
    return Graph("\n".join(lines))


class ExactGraphComparison(unittest.TestCase):
    def test_ids_and_clade_names_do_not_matter(self):
        a = graph([(0, "ua", ""), (1, "leaf", "61"), (2, "leaf", "62")],
                  [(0, 0, 1), (0, 1, 2)])
        b = graph([(20, "leaf", "62"), (90, "ua", ""), (40, "leaf", "61")],
                  [(90, 17, 40), (90, 33, 20)])
        self.assertEqual(compare(a, b)["nodes"], 3)

    def test_clade_grouping_matters(self):
        nodes = [(0, "ua", ""), (1, "leaf", "61"), (2, "leaf", "62")]
        a = graph(nodes, [(0, 0, 1), (0, 1, 2)])
        b = graph(nodes, [(0, 0, 1), (0, 0, 2)])
        with self.assertRaises(ComparisonError):
            compare(a, b)

    def test_regular_graph_sharing_is_exact(self):
        # Both DAGs have identical unfolded subtrees and in/out degrees. One
        # bipartite layer is an 8-cycle; the other is two disjoint 4-cycles.
        nodes = [(0, "ua", "")] + [(i, "inner", "") for i in range(1, 5)]
        nodes += [(i, "leaf", "78") for i in range(5, 9)]
        common = [(0, i, i) for i in range(1, 5)]
        cycle = common + [(i + 1, 0, 5 + i) for i in range(4)]
        cycle += [(i + 1, 1, 5 + (i + 1) % 4) for i in range(4)]
        split = common + [(i + 1, 0, 5 + (i // 2) * 2) for i in range(4)]
        split += [(i + 1, 1, 6 + (i // 2) * 2) for i in range(4)]
        a, b = graph(nodes, cycle), graph(nodes, split)
        with self.assertRaises(ComparisonError):
            compare(a, b)
        self.assertGreater(compare(a, a)["bijection_search_states"], 0)

    def test_search_limit_never_claims_equality(self):
        nodes = [(0, "ua", ""), (1, "leaf", "78"), (2, "leaf", "78")]
        a = graph(nodes, [(0, 0, 1), (0, 1, 2)])
        with self.assertRaisesRegex(ComparisonError, "unproven"):
            compare(a, a, max_states=0)

    def test_bad_endpoint_rejected(self):
        with self.assertRaisesRegex(ComparisonError, "endpoint"):
            graph([(0, "ua", "")], [(0, 0, 1)])


if __name__ == "__main__":
    unittest.main()
