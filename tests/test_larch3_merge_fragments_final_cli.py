#!/usr/bin/env python3
"""Actual final-context command, separate phase rows and unchanged ordered CLI."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_merge_fragments_cli import four_fixture
from test_sampling_campaign import parse_native


def renamed_fixture(old, new):
    data = four_fixture(3)
    before, after = b"\x12\x01" + old, b"\x12\x01" + new
    if data.count(before) != 1:
        raise ValueError("literal sample-name field is not unique")
    return data.replace(before, after, 1)


def unmatched_fixture():
    # BASE-shaped tree but its old ab clade now carries a,d. Its empty-UA
    # extracted boundary remains explicitly tagged; no final parent has ad.
    data = four_fixture()
    for old, new in ((b"b", b"z"), (b"d", b"b"), (b"z", b"d")):
        before, after = b"\x12\x01" + old, b"\x12\x01" + new
        if data.count(before) != 1:
            raise ValueError("literal unmatched sample-name field is not unique")
        data = data.replace(before, after, 1)
    return data


def projection(path):
    """Secondary role-based wire projection, NOT byte/input-order identity."""
    graph = parse_native(path)
    leaves = {n: {name} if name is not None else set() for n, name in graph["nodes"].items()}
    for _ in graph["nodes"]:
        for edge in graph["edges"]:
            leaves[edge[2]].update(leaves[edge[4]])
    roles = {}
    for n, name in graph["nodes"].items():
        parts = {}
        for e in graph["outgoing"][n]:
            edge = graph["edges"][e]
            parts.setdefault(edge.get(3, 0), set()).update(leaves[edge[4]])
        roles[n] = (0 if n == graph["root"] else 2 if name is not None else 1,
                    name or b"", graph["states"][n], tuple(sorted(leaves[n])),
                    tuple((clade, tuple(sorted(names))) for clade, names in sorted(parts.items())))
    edges = [(roles[e[2]], roles[e[4]], e.get(3, 0), e[6], tuple(e["mutations"])) for e in graph["edges"]]
    return graph["reference"], frozenset(roles.values()), frozenset(edges)


class MergeFragmentsFinalCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    @staticmethod
    def setup(base, first, second):
        return (f'load(base,"{base}"); load(s0,"{first}"); load(s1,"{second}");\n'
                'sample(p0,s0,1979,12); sample(p1,s1,1979,12); extract(f0,p0,2); extract(f1,p1,4);\n')

    def test_final_both_orders_all_arities_phases_owned_outputs_and_old_ordered_schema(self):
        with tempfile.TemporaryDirectory(prefix="ogi-final-context-cli-") as temporary:
            root = Path(temporary)
            base, first, second = (root / name for name in ("base.pb", "first.pb", "second.pb"))
            for path, variant in ((base, 0), (first, 3), (second, 4)):
                path.write_bytes(four_fixture(variant))
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    forward, reverse, triple = (root / f"{name}-{storage}-{workers}.pb" for name in ("forward", "reverse", "triple"))
                    source = (self.setup(base, first, second) +
                              'merge_fragments(old0,base,f0,f1); merge_fragments(old1,base,f1,f0);\n'
                              'drop(old0); drop(old1);\n'
                              'const prior=1; merge_fragments_final(one,base,f0); drop(one);\n'
                              'merge_fragments_final(/* shared whole production */forward,\nbase, f0,\nf1);\n'
                              f'save(forward,"{forward}"); drop(forward);\n'
                              'merge_fragments_final(reverse,base,f1,f0);\n'
                              f'save(reverse,"{reverse}"); drop(reverse);\n'
                              'merge_fragments_final(joined,base,f1,f0,f1);\n'
                              f'save(joined,"{triple}");\n'
                              'drop(base); drop(s0); drop(s1); drop(p0); drop(p1); drop(f0); drop(f1);\n'
                              'objects; validate(joined); sample(child,joined,1979,12); drop(joined);\n'
                              'validate(child); drop(child); objects; quit;\n')
                    flags = ("--storage", storage, "--workers", workers)
                    actual = self.invoke(source, flags)
                    self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                    old = self.rows(actual, "merge_fragments ")
                    self.assertEqual([(len(row), row["output_nodes"], row["output_edges"])
                                      for row in old], [(76, "10", "14"), (76, "10", "13")])
                    summaries = self.rows(actual, "merge_fragments_final ")
                    self.assertEqual(len(summaries), 4)
                    expected = ((1, 9, 10, 5, 4, 1), (2, 10, 14, 8, 6, 3),
                                (2, 10, 14, 8, 6, 3), (3, 10, 14, 11, 8, 5))
                    for row, (count, nodes, edges, local, internal, attachments) in zip(summaries, expected):
                        self.assertEqual(len(row), 77)
                        self.assertNotIn("fragment_calls", row)
                        numbers = {"count": count + 1, "added": count + 1, "published": 1, "workers_requested": int(workers),
                                   "workers_used": 1, "graphs_added": 1, "source_nodes": 8, "source_edges": 7,
                                   "add_calls": 1, "add_successes": 1, "add_failures": 0, "validated": 1, "cancelled": 0,
                                   "merger_current_bytes": 0, "output_nodes": nodes, "output_edges": edges,
                                   "batch_attempted": 1, "batch_complete": 1, "batch_count": count,
                                   "batch_stage_attempted": count, "batch_staged": count,
                                   "batch_attach_attempted": count, "batch_attached": count, "batch_final_prefix_nodes": nodes,
                                   "batch_problem": 0, "batch_problem_offset": 0, "batch_local_nodes": local,
                                   "batch_internal_edges": internal, "batch_context_attachments": attachments,
                                   "batch_context_node_scans": count * (nodes - 1)}
                        for key, value in numbers.items():
                            self.assertEqual(int(row[key]), value, (key, row))
                        phases = ("batch_setup_ns", "batch_validation_ns", "batch_local_ns", "batch_context_ns", "batch_statistics_ns")
                        self.assertLessEqual(sum(int(row[key]) for key in phases), int(row["batch_total_ns"]))
                        self.assertLessEqual(int(row["batch_total_ns"]), int(row["total_ns"]))
                        self.assertGreater(int(row["output_current_bytes"]), 0)
                    inputs = self.rows(actual, "merge_fragments_final_input ")
                    fragments = self.rows(actual, "merge_fragments_final_fragment ")
                    self.assertEqual(len(inputs), 12)
                    self.assertEqual(len(fragments), 8)
                    offset = frag_offset = 0
                    for count, *_ in expected:
                        common_rows = inputs[offset:offset + count + 1]
                        fragment_rows = fragments[frag_offset:frag_offset + count]
                        self.assertEqual([int(row["index"]) for row in common_rows], list(range(count + 1)))
                        self.assertEqual([int(row["index"]) for row in fragment_rows], list(range(count)))
                        for row in common_rows:
                            self.assertEqual(len(row), 7)
                            self.assertEqual((row["attempted"], row["added"], row["problem"]), ("1", "1", "0"))
                        for i, row in enumerate(fragment_rows):
                            self.assertEqual(len(row), 10)
                            self.assertEqual((row["stage_attempted"], row["staged"], row["attach_attempted"], row["attached"], row["problem"]),
                                             ("1", "1", "1", "1", "0"))
                            self.assertEqual(row["source"], common_rows[i + 1]["source"])
                            self.assertEqual(int(common_rows[i + 1]["add_ns"]), int(row["stage_ns"]) + int(row["attach_ns"]))
                        offset += count + 1
                        frag_offset += count
                    self.assertEqual(projection(forward), projection(reverse))
                    self.assertEqual(projection(forward), projection(triple))
                    inventory = self.rows(actual, "objects ")
                    self.assertEqual([row["graphs"] for row in inventory], ["1", "0"])
                    self.assertEqual((inventory[-1]["main_owned_bytes"], inventory[-1]["private_owned_bytes"],
                                      inventory[-1]["private_reserved_bytes"]), ("192", "0", "0"))
                    reload = self.invoke(f'load(copy,"{triple}"); validate(copy); drop(copy); quit;\n', flags)
                    self.assertEqual((reload.returncode, reload.stderr), (0, ""), reload.stderr)

    def test_reversed_prerequisite_success_and_no_partial_response_for_either_failure_phase(self):
        with tempfile.TemporaryDirectory(prefix="ogi-final-context-prefix-") as temporary:
            root = Path(temporary)
            paths = [root / f"input{i}.pb" for i in range(5)]
            for path, variant in zip(paths, (0, 1, 2, 3, 4)):
                path.write_bytes(four_fixture(variant))
            prefix = self.setup(*paths[:3])
            accepted = self.invoke(prefix + 'merge_fragments_final(forward,base,f0,f1); '
                                   'merge_fragments_final(reverse,base,f1,f0); validate(forward,reverse); quit;\n', ("--workers", "4"))
            self.assertEqual((accepted.returncode, accepted.stderr), (0, ""), accepted.stderr)
            self.assertEqual([(row["output_nodes"], row["output_edges"], row["batch_staged"], row["batch_attached"])
                              for row in self.rows(accepted, "merge_fragments_final ")], [("11", "15", "2", "2"), ("11", "15", "2", "2")])
            old = self.invoke(prefix + 'merge_fragments(out,base,f1,f0); quit;\n')
            self.assertEqual(old.returncode, 1)
            self.assertIn("committed_commands=7;", old.stderr)
            prefix = self.setup(paths[0], paths[3], paths[4])
            stage_bad, unmatched, suffix = root / "bad.pb", root / "unmatched.pb", root / "never.pb"
            stage_bad.write_bytes(renamed_fixture(b"a", b"e"))
            unmatched.write_bytes(unmatched_fixture())
            for phase, path, node in (("stage", stage_bad, 2), ("attach", unmatched, 4)):
                setup = prefix + f'load(sb,"{path}"); sample(pb,sb,1979,12); extract(bad,pb,{node});\n'
                for index in range(3):
                    args = ["f0", "f1", "f1"]
                    args[index] = "bad"
                    failed = self.invoke(setup + f'merge_fragments_final(out,base,{",".join(args)}); save(base,"{suffix}");\n')
                    self.assertEqual(failed.returncode, 1, (phase, index, failed.stderr))
                    self.assertIn("committed_commands=10;", failed.stderr)
                    for label in ("merge_fragments_final ", "merge_fragments_final_input ", "merge_fragments_final_fragment "):
                        self.assertEqual(self.rows(failed, label), [])
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", failed.stderr)
            for command, flags in (("merge_fragments_final(out,base,f0,p1,f1);", ()),
                                   ("merge_fragments_final(out,base,f0,f1,missing);", ()),
                                   ("merge_fragments_final(out,base,f0,f1,f1);", ("--merge-bytes", "1"))):
                failed = self.invoke(prefix + f'{command} save(base,"{suffix}");\n', flags)
                self.assertEqual(failed.returncode, 1, failed.stderr)
                self.assertIn("committed_commands=7;", failed.stderr)
                self.assertEqual(self.rows(failed, "merge_fragments_final "), [])
                self.assertFalse(suffix.exists())

    def test_three_described_shapes_check_without_effects_and_reject_bad_shapes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-final-context-check-") as temporary:
            root = Path(temporary)
            script, missing, output = root / "check.l3", root / "missing.pb", root / "never.pb"
            valid = ("merge_fragments_final(out,base,f0);", "merge_fragments_final(out,base,f0,f1);",
                     "const n=1979; merge_fragments_final(out,base,f0,f1,f0); sample(child,out,n+1,12);",
                     f"merge_fragments_final({'x' * 63},base,/*c*/f0,\nf1,f2);")
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("merge_fragments_final();", "merge_fragments_final(out,base);", "merge_fragments_final(out,base,f0,f1,f2,f3);",
                       "merge_fragments_final(out,base,f0,);", "merge_fragments_final(out,base,f0,f1,);",
                       "merge_fragments_final(out,base,f0,,f1);", "merge_fragments_final(out,base,(f0));",
                       'merge_fragments_final(out,base,"f0");', "merge_fragments_final(out,base,1);",
                       "merge_fragments_final(out,base,f0,f1,2+3);", "merge_fragments_final(out,base,f0) extra;",
                       "merge_fragments_final(out,base,f0;", f"merge_fragments_final({'x' * 64},base,f0,f1,f2);")
            for source in invalid:
                script.write_text(f'load(source,"{missing}"); {source} save(source,"{output}");', encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""))
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertFalse(output.exists())
                self.assertNotIn("cannot open", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
