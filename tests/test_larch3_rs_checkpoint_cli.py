#!/usr/bin/env python3
"""Verified fixed witnesses persist after all producing process owners exit."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import class_fixture, native_tree
from test_larch3_rs_joint_cli import fixture
from test_larch3_rs_context_joint_cli import prefix


def quoted(path):
    return json.dumps(str(path))


def fields(data):
    """Independent protobuf wire reader; no native loader or encoder is used."""
    at = 0

    def integer():
        nonlocal at
        value = 0
        for shift in range(0, 70, 7):
            if at == len(data):
                raise ValueError("unfinished varint")
            byte = data[at]; at += 1
            if shift == 63 and byte > 1:
                raise ValueError("overflowed varint")
            value |= (byte & 127) << shift
            if not byte & 128:
                return value
        raise ValueError("overflowed varint")

    while at < len(data):
        key = integer(); number, kind = key >> 3, key & 7
        assert number
        if kind == 0:
            value = integer()
        elif kind in (2, 5):
            count = integer() if kind == 2 else 4
            if count > len(data) - at:
                raise ValueError("unfinished field")
            value = data[at:at + count]; at += count
        else:
            raise ValueError("unexpected wire kind")
        yield number, kind, value


def wire_checkpoint(path):
    nodes, edges = {}, {}
    reference, identity = None, b""
    for number, kind, value in fields(path.read_bytes()):
        assert kind == 2
        if number == 4:
            assert reference is None
            reference = value
        elif number == 3:
            identity = value
        elif number == 2:
            record = list(fields(value)); ids = [v for f, k, v in record if (f, k) == (1, 0)]
            names = [v for f, k, v in record if (f, k) == (2, 2)]
            assert len(ids) == 1 and ids[0] not in nodes and len(names) <= 1 and len(record) == 1 + len(names)
            nodes[ids[0]] = names
        elif number == 1:
            record = list(fields(value)); scalars = {f: v for f, k, v in record if k == 0}
            assert set(scalars) == {1, 2, 3, 4} and scalars[4] not in edges
            mutations = {}
            for f, k, payload in record:
                if (f, k) != (5, 2):
                    continue
                decoded = list(fields(payload)); position = [v for f, k, v in decoded if (f, k) == (1, 0)]
                parent = [v for f, k, v in decoded if (f, k) == (2, 0)]; alleles = []
                for f, k, v in decoded:
                    if f == 3:
                        alleles.extend(v if k == 2 else [v])
                assert len(position) == len(parent) == 1 and position[0] not in mutations
                assert alleles and alleles == sorted(set(alleles)) and all(0 <= a < 4 for a in alleles)
                mutations[position[0]] = (parent[0], sum(1 << a for a in alleles))
            edges[scalars[4]] = (scalars[1], scalars[2], scalars[3], mutations)
        else:
            raise AssertionError("unexpected checkpoint field")
    assert reference and all(c in b"ACGT" for c in reference)
    assert set(nodes) == set(range(len(nodes))) and nodes[0] == []
    assert set(edges) == set(nodes) - {0} and {e[0] for e in edges.values()} == set(range(len(edges)))
    roots = [child for child, edge in edges.items() if edge[1] == 0]
    assert len(roots) == 1 and edges[roots[0]][2] == 0
    masks = {}
    for child, (_, parent, _, changes) in edges.items():
        assert parent in nodes and parent != child
        if not nodes[child]:
            assert not changes
            continue
        name = nodes[child][0]; assert name not in masks
        row = []
        for site, base in enumerate(reference, 1):
            state = b"ACGT".index(base)
            before, mask = changes.get(site, (state, 1 << state))
            assert before == state and (site not in changes or mask != 1 << state)
            row.append(mask)
        assert all(1 <= site <= len(reference) for site in changes)
        masks[name] = tuple(row)

    def topology(node, ancestors=()):
        assert node not in ancestors
        children = sorted((edge[2], child) for child, edge in edges.items() if edge[1] == node)
        if nodes[node]:
            assert not children
            return nodes[node][0]
        assert len(children) == 2 and [slot for slot, _ in children] == [0, 1]
        return tuple(topology(child, (*ancestors, node)) for _, child in children)

    return reference, identity, masks, topology(roots[0])


class RsCheckpointCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def checkpoint_row(self, actual, total, ua):
        rows = self.rows(actual, "rs_checkpoint "); self.assertEqual(len(rows), 1, actual.stdout)
        row = rows[0]
        expected = {"status": "complete", "scope": "fixed_witness_process_persistent", "format": "native",
                    "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                    "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                    "observations_compatible": "1", "attempted": "1", "completed": "1", "verified": "1", "published": "1",
                    "buffer_bytes": "65536", "writer_peak_bytes": "65552", "writer_scratch_peak_bytes": "65552",
                    "loader_work_metered": "0", "loader_midcall_cancellation": "0"}
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["work"]), sum(int(row[k]) for k in
                         ("plan_work", "write_work", "reload_fold_work", "comparison_work", "topology_work", "verification_work")))
        self.assertEqual(int(row["verification_work"]), int(row["source_score_work"]) + int(row["reload_score_work"]))
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        for budget in ("writer", "reload_graph", "reload_fold", "query"):
            self.assertEqual(row[f"{budget}_current_bytes"], "0")
        self.assertTrue(all(k not in row for k in ("optimal", "global_optimal", "all_optimal", "resumed_grammar")))
        return row

    def test_context_winner_persists_across_processes_and_exact_wire(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoint-process-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            names = [f"{c}-full-original-leaf".encode() for c in "abcdef"]
            expected_masks = {name: tuple(2 if rank in ((0, 1) if site < 2 else (1, 2)) else 1 for site in range(7))
                              for rank, name in enumerate(names)}
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    target = root / f"witness-{storage}-{workers}.pb"
                    source = (prefix(a, b) + 'rs_context_optimize(winner,carrier,7,grammar,0,0);rs_drop(carrier);rs_drop(grammar);'
                              f'const target={quoted(target)};const alias=target;rs_checkpoint(winner,alias);rs_drop(winner);objects;')
                    actual = self.invoke(source, ("--storage", storage, "--workers", workers)); self.success(actual)
                    row = self.checkpoint_row(actual, 9, 0)
                    self.assertEqual(tuple(row[k] for k in ("nodes", "edges", "logical_leaves", "sites", "classes")), ("12", "11", "6", "7", "2"))
                    inventory = self.rows(actual, "objects ")[-1]
                    self.assertEqual((inventory["graphs"], inventory["folds"], inventory["private_owned_bytes"], inventory["private_reserved_bytes"]), ("0", "0", "0", "0"))
                    reference, identity, masks, topology = wire_checkpoint(target)
                    self.assertEqual((reference, identity, masks), (b"AAAAAAA", b"synthetic-rs-stage1", expected_masks))
                    self.assertEqual(topology, ((names[0], (names[1], names[2])), ((names[3], names[4]), names[5])))
                    fresh = self.invoke(f'load(raw,{quoted(target)});rs_fold(restored,raw);drop(raw);rs_score(restored);rs_drop(restored);objects;')
                    self.success(fresh)
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("9", "0")])
                    self.assertEqual(self.rows(fresh, "objects ")[-1]["private_owned_bytes"], "0")
                    self.assertEqual(list(root.glob(target.name + ".tmp.*")), [])

    def test_inherited_condensed_reference_classes_and_root_leaf_escaped_paths(self):
        inherited = native_tree("AAA", (0, 1, 2, 2, 1), {(1, 1): 6, (1, 2): 3, (4, 1): 8, (5, 2): 4},
                                {3: ("same-prefix-full-leaf-one", "same-prefix-full-leaf-two"), 4: ("middle",), 5: ("right",)})
        inherited_masks = {b"same-prefix-full-leaf-one": (6, 3, 1), b"same-prefix-full-leaf-two": (6, 3, 1), b"middle": (8, 3, 1), b"right": (6, 4, 1)}
        classes_masks = {name.encode(): (1, 1, 1, 2, 4, 6) for name in
                         ("same-prefix-full-leaf-one", "same-prefix-full-leaf-two", "same-prefix-full-leaf-three")}
        cases = ((inherited, b"AAA", inherited_masks, 3, 1), (class_fixture(), b"ACAAGA", classes_masks, 3, 3),
                 (native_tree("G", (0,), {(1, 1): 15}, {1: ("root-leaf-full-name",)}), b"G", {b"root-leaf-full-name": (15,)}, 0, 0))
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoint-masks-") as temporary:
            root = Path(temporary); raw = root / "source.pb"
            for index, (data, reference, masks, total, ua) in enumerate(cases):
                raw.write_bytes(data); target = root / f'checkpoint {index} "quoted" \\ name.pb'
                actual = self.invoke(f'load(raw,{quoted(raw)});rs_fold(fold,raw);drop(raw);rs_checkpoint(fold,{quoted(target)});rs_drop(fold);')
                self.success(actual); self.checkpoint_row(actual, total, ua)
                actual_ref, identity, actual_masks, _ = wire_checkpoint(target)
                self.assertEqual((actual_ref, identity, actual_masks), (reference, b"synthetic-rs-stage1", masks))
                fresh = self.invoke(f'load(raw,{quoted(target)});rs_fold(fold,raw);drop(raw);rs_score(fold);rs_drop(fold);')
                self.success(fresh); self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [(str(total), str(ua))])

    def test_check_shapes_paths_and_incomplete_submission_have_no_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoint-shape-") as temporary:
            root = Path(temporary); script, target = root / "query.l3", root / "never.pb"
            script.write_text(f'const path={quoted(target)};const alias=path;rs_checkpoint(absent,alias);', encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", "")); self.assertFalse(target.exists())
            malformed = ('rs_checkpoint();', 'rs_checkpoint(fold);', 'rs_checkpoint(fold,"a",newick);',
                         'rs_checkpoint((fold),1/0);', 'rs_checkpoint(fold,1/0);', 'rs_checkpoint(fold,"");',
                         'rs_checkpoint(fold,"-");', 'const path=1;rs_checkpoint(fold,path);',
                         f'rs_checkpoint({"a" * 64},missing);', 'rs_checkpoint(fold,')
            for source in malformed:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr); self.assertNotIn("division", actual.stderr.lower())
                if "a" * 64 in source:
                    self.assertIn("63 bytes", actual.stderr)
                self.assertFalse(target.exists())

    def test_runtime_failures_and_budgets_preserve_prefix_and_directory(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoint-failure-") as temporary:
            root = Path(temporary); a, b, target, never = (root / n for n in ("a.pb", "b.pb", "target.pb", "never.pb"))
            a.write_bytes(fixture()); b.write_bytes(fixture(True))
            fixed = f'load(raw,{quoted(a)});rs_fold(fold,raw);drop(raw);'
            baseline = self.invoke(fixed + f'rs_checkpoint(fold,{quoted(target)});'); self.success(baseline)
            work = int(self.checkpoint_row(baseline, 12, 0)["work"]); target.unlink()
            suffix = f'load(suffix,{quoted(a)});save(suffix,{quoted(never)});'
            cases = ((fixed, "fold", target, ("--max-node-site-work", str(work - 1)), 3),
                     (fixed, "fold", target, ("--score-bytes", "64"), 3),
                     (fixed, "fold", target, ("--working-bytes", "64"), 3),
                     (fixed, "fold", target, ("--aggregate-bytes", str((120 << 20) + 65552 - 1)), 3),
                     (fixed, "absent", target, (), 3), (f'load(raw,{quoted(a)});', "raw", target, (), 1),
                     (prefix(a, b), "grammar", target, (), 8), (fixed, "fold", root / "missing" / "file.pb", (), 3))
            for setup, name, path, flags, committed in cases:
                before = set(root.iterdir()); actual = self.invoke(setup + f'rs_checkpoint({name},{quoted(path)});' + suffix, flags)
                self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn(f"committed_commands={committed};", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_checkpoint "), []); self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertEqual(set(root.iterdir()), before); self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance", actual.stderr)
            original = b"preexisting destination bytes\x00\xff\n"; target.write_bytes(original); before = set(root.iterdir())
            actual = self.invoke(fixed + f'rs_checkpoint(fold,{quoted(target)});' + suffix)
            self.assertEqual(actual.returncode, 1, actual.stderr); self.assertIn("committed_commands=3;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_checkpoint "), []); self.assertEqual(target.read_bytes(), original)
            self.assertEqual(set(root.iterdir()), before); self.assertFalse(never.exists())

    def test_stream_need_input_once_and_output_failure_retains_committed_file(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoint-stream-") as temporary:
            root = Path(temporary); raw = root / "source.pb"; raw.write_bytes(class_fixture())
            for broken_output in (False, True):
                target, never = root / f"checkpoint-{broken_output}.pb", root / f"never-{broken_output}.pb"
                process = subprocess.Popen([str(OPTIONS.larch3), *LIMITS], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                           stderr=subprocess.PIPE, text=True, restore_signals=False)
                try:
                    process.stdin.write(f'load(raw,{quoted(raw)});rs_fold(fold,raw);drop(raw);\n'); process.stdin.flush()
                    for tag in ("loaded raw ", "rs_fold fold ", "dropped raw "):
                        line = process.stdout.readline()
                        # Existing rs_fold output includes a blank separator.
                        while line and not line.strip():
                            line = process.stdout.readline()
                        self.assertTrue(line.startswith(tag), repr(line))
                    process.stdin.write('rs_checkpoint(fold,\n'); process.stdin.flush(); self.assertFalse(target.exists())
                    if broken_output:
                        process.stdout.close(); process.stdout = None
                    output, error = process.communicate(f'{quoted(target)});' +
                        (f'rs_checkpoint(fold,{quoted(never)});\n' if broken_output else 'rs_drop(fold);objects;quit;\n'), timeout=30)
                    if broken_output:
                        self.assertEqual(process.returncode, 1, error); self.assertIn("committed_commands=4;", error)
                        self.assertIn("command output failed", error); self.assertFalse(never.exists())
                    else:
                        actual = subprocess.CompletedProcess(process.args, process.returncode, output, error)
                        self.success(actual); self.checkpoint_row(actual, 3, 3)
                        self.assertEqual(self.rows(actual, "objects ")[-1]["folds"], "0")
                    self.assertTrue(target.exists()); self.assertEqual(wire_checkpoint(target)[0], b"ACAAGA")
                    self.assertEqual(list(root.glob(target.name + ".tmp.*")), [])
                finally:
                    if process.poll() is None:
                        process.kill(); process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
