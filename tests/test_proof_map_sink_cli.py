#!/usr/bin/env python3
"""Actual proof-map CLI codecs, O_EXCL and real partial-file failure."""
import argparse
from pathlib import Path
import resource
import signal
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from anchor_evidence import encode_tree, parse_tree, read_anchor_map, read_jobs

CALLS = 0
NODES = {0: None, 1: None, 2: b"x\x00\xff", 3: b"y"}
EDGES = ((0, 1, 0), (1, 2, 0), (1, 3, 1))
FITCH_MAP = b"OGIFMAP1" + struct.pack("<12Q", 0, 4, 3, 4, 3, 0, 1, 2, 3, 0, 1, 2)
ANCHOR_MAP = b"OGIAMAP1" + struct.pack("<18Q", 0, 17, 4, 3, 1, 0, 0, 1, 4, 4, 3,
                                                   0, 1, 2, 3, 0, 1, 2)


def fixture(path):
    encode_tree({"nodes": NODES, "reference": b"A", "reference_id": b"r\x00",
                 "edges": [{2: parent, 4: child, 3: clade, "mutations": [],
                            "weight": struct.pack("<f", 1.0)} for parent, child, clade in EDGES]}, path)


def scalars(stdout):
    return dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)


def command(source, kind, prefix=None, session=False):
    args = [str(OPTIONS.ogi), "--format", "native", "--workers", "1", "--storage", "chain",
            "--genomes", "shared", "--memory-bytes", str(128 << 20)]
    if kind == "fitch":
        args += ["--fitch", "--fitch-workers", "1", "--fitch-job-bytes", str(8 << 20)]
        if prefix is not None:
            args += ["--fitch-save-prefix", str(prefix)]
    else:
        args += ["--anchored-spr-session" if session else "--anchored-spr", "--anchor-workers", "1",
                 "--anchor-jobs", "1", "--anchor-node", "1", "--anchor-job-bytes", str(8 << 20),
                 "--anchor-merge-bytes", str(8 << 20), "--anchor-generation", "17",
                 "--anchor-seed", "1979", "--anchor-attempts", "8"]
        if session:
            args += ["--anchor-waves", "1"]
        if prefix is not None:
            args += ["--anchor-save-prefix", str(prefix)]
    return [*args, str(source)]


def limit_file_size(limit):
    # Only the exec child changes these process properties; the parent is held.
    def apply():
        _, hard = resource.getrlimit(resource.RLIMIT_FSIZE)
        resource.setrlimit(resource.RLIMIT_FSIZE, (limit, hard))
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
    return apply


class ProofMapSinkCLI(unittest.TestCase):
    def invoke(self, args, success=True, limit=None):
        global CALLS
        CALLS += 1
        child = subprocess.run(args, capture_output=True, text=True, timeout=60,
                               restore_signals=limit is None,
                               preexec_fn=limit_file_size(limit) if limit is not None else None)
        self.assertEqual(child.returncode == 0, success, (args, child.stdout, child.stderr))
        return child

    def exact_tree(self, path, *, reference_id=b"r\x00"):
        tree = parse_tree(path)
        self.assertEqual(tree["nodes"], NODES)
        self.assertEqual([(edge[2], edge[4], edge[3]) for edge in tree["edges"]], list(EDGES))
        self.assertEqual((tree["reference"], tree["reference_id"]), (b"A", reference_id))
        self.assertTrue(all(not genome for genome in tree["genomes"].values()))
        self.assertTrue(all(not edge["mutations"] and edge["weight"] == struct.pack("<f", 1.0)
                            for edge in tree["edges"]))

    def artifact_paths(self, prefix, kind):
        if kind == "fitch":
            return Path(f"{prefix}.fitch-0.map"), [Path(f"{prefix}.fitch-0.pb")]
        return Path(f"{prefix}.job-0.anchor.map"), [Path(f"{prefix}.job-0.fragment.pb"),
                                                  Path(f"{prefix}.job-0.normalized.pb")]

    def success(self, source, prefix, kind, session=False):
        child = self.invoke(command(source, kind, prefix, session))
        values = scalars(child.stdout)
        mapping, preceding = self.artifact_paths(prefix, kind)
        expected = FITCH_MAP if kind == "fitch" else ANCHOR_MAP
        self.assertEqual(mapping.read_bytes(), expected)
        for path in preceding:
            self.exact_tree(path)
        if kind == "fitch":
            expected_values = {"operation": "fitch", "fitch_submitted": "1", "fitch_succeeded": "1",
                               "fitch_failed": "0", "fitch_cancelled": "0", "nodes": "4", "edges": "3",
                               "leaves": "2", "fitch_score": "0", "fitch_source_score": "0", "fitch_ua_score": "0"}
            self.assertEqual({key: values[key] for key in expected_values}, expected_values)
            self.assertGreaterEqual(int(values["fitch_0_scratch_owned_peak_bytes"]), 65552)
        else:
            self.assertEqual(values["operation"], "anchored_spr_session" if session else "anchored_spr")
            parsed = read_anchor_map(mapping)
            self.assertEqual((parsed["node_map"], parsed["edge_map"]), ((0, 1, 2, 3), (0, 1, 2)))
            jobs = read_jobs(f"{prefix}.jobs.tsv")
            self.assertEqual(len(jobs), 1)
            self.assertEqual({key: jobs[0][key] for key in ("id", "anchor", "generation", "original_score",
                                                         "normalized_score", "selected_score", "improved", "committed")},
                             {"id": 0, "anchor": 1, "generation": 17, "original_score": 0,
                              "normalized_score": 0, "selected_score": 0, "improved": 0, "committed": 0})
            self.exact_tree(Path(f"{prefix}.merged.pb"), reference_id=b"")
            budget_prefix = "session_export_" if session else "anchor_export_"
            self.assertEqual(values[budget_prefix + "owned_live_bytes"], "0")
            self.assertGreaterEqual(int(values[budget_prefix + "scratch_owned_peak_bytes"]), 65552)
        return values, mapping, preceding

    def test_two_actual_consumers_and_partial_file_limits(self):
        parent_limits = resource.getrlimit(resource.RLIMIT_FSIZE)
        parent_signal = signal.getsignal(signal.SIGXFSZ)
        with tempfile.TemporaryDirectory(prefix="ogi-proof-map-cli-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            fixture(source)
            self.exact_tree(source)
            original = source.read_bytes()
            for kind in ("fitch", "anchor"):
                with self.subTest(kind=kind):
                    values, mapping, preceding = self.success(source, directory / f"{kind}-good", kind)
                    reference_map = mapping.read_bytes()
                    native_bytes = [path.read_bytes() for path in preceding]
                    # A no-export call must retain the same scientific and work counters.
                    ordinary = scalars(self.invoke(command(source, kind)).stdout)
                    if kind == "fitch":
                        keys = ("nodes", "edges", "leaves", "fitch_score", "fitch_source_score", "fitch_ua_score",
                                "fitch_0_active_sites", "fitch_0_tiles", "fitch_0_dp_passes", "fitch_0_node_site_cells",
                                "fitch_0_edge_site_cells", "fitch_0_leaf_lookups", "fitch_0_payload_copied_bytes",
                                "fitch_0_owned_live_bytes", "fitch_0_tracked_copy_bytes")
                        self.assertEqual(int(values["fitch_0_allocation_count"]) - int(ordinary["fitch_0_allocation_count"]), 3)
                    else:
                        keys = ("anchor_jobs", "anchor_succeeded", "anchor_failed", "anchor_improved", "anchor_committed",
                                "anchor_job_0_original_score", "anchor_job_0_normalized_score", "anchor_job_0_selected_score",
                                "anchor_job_0_extraction_nodes", "anchor_job_0_extraction_edges",
                                "anchor_job_0_extraction_payload_copied_bytes", "merge_graphs_added")
                        self.assertEqual(ordinary["anchor_export_allocation_count"], "0")
                    self.assertEqual({key: values[key] for key in keys}, {key: ordinary[key] for key in keys})
                    # Precreate ONLY the map, so earlier PB/ledger opens can succeed.
                    exclusive_prefix = directory / f"{kind}-exists"
                    exclusive_map, earlier = self.artifact_paths(exclusive_prefix, kind)
                    sentinel = b"held\x00map\xff"
                    exclusive_map.write_bytes(sentinel)
                    failure = self.invoke(command(source, kind, exclusive_prefix), False)
                    message = "cannot exclusively create Fitch provenance map" if kind == "fitch" else "cannot exclusively create anchor map"
                    self.assertIn(message, failure.stderr)
                    self.assertNotIn("operation\t", failure.stdout)
                    self.assertEqual(exclusive_map.read_bytes(), sentinel)
                    self.assertEqual([path.read_bytes() for path in earlier], native_bytes)
                    # The limit applies to each file separately. Prove the previous
                    # native artifacts fit BEFORE invoking the failure child.
                    limit = len(reference_map) - 1
                    self.assertTrue(all(0 < len(data) <= limit for data in native_bytes))
                    limited_prefix = directory / f"{kind}-limited"
                    limited_map, earlier = self.artifact_paths(limited_prefix, kind)
                    failure = self.invoke(command(source, kind, limited_prefix), False, limit)
                    message = "Fitch provenance map write failed" if kind == "fitch" else "anchor map write failed"
                    self.assertIn(message, failure.stderr)
                    self.assertNotIn("operation\t", failure.stdout)
                    self.assertEqual(limited_map.read_bytes(), reference_map[:limit])
                    self.assertEqual([path.read_bytes() for path in earlier], native_bytes)
                    if kind == "anchor":
                        self.assertFalse(Path(f"{limited_prefix}.merged.pb").exists())
                        self.assertFalse(Path(f"{limited_prefix}.job-0.snapshot.pb").exists())
                        # The already-open buffered ledger may itself be partial.
                        self.assertTrue(Path(f"{limited_prefix}.jobs.tsv").exists())
                    self.assertEqual(source.read_bytes(), original)
            self.success(source, directory / "session-good", "anchor", session=True)
            self.assertEqual(source.read_bytes(), original)
        self.assertEqual(resource.getrlimit(resource.RLIMIT_FSIZE), parent_limits)
        self.assertEqual(signal.getsignal(signal.SIGXFSZ), parent_signal)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    try:
        unittest.main(argv=[sys.argv[0], *remaining])
    finally:
        print(f"proof_map_sink_cli_calls\t{CALLS}", file=sys.stderr)
