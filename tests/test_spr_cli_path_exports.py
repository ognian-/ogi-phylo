#!/usr/bin/env python3
"""Ordinary CLI path bytes, owned reloads and late publication collisions."""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from generate_workloads import integer, message, nodes, reference_sequence, write_native
from test_sampling_campaign import metrics, parse_native


class SprPathExports(unittest.TestCase):
    def invoke(self, flags, source, okay=True):
        self.children += 1
        command = [str(OPTIONS.ogi), "--format", "native", "--storage", "chain",
                   "--genomes", "shared", "--workers", "1", "--memory-bytes", "268435456",
                   *map(str, flags), str(source)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode == 0, okay, result.stderr)
        if not okay:
            self.assertTrue(result.stderr)
        self.assertEqual(self.source.read_bytes(), self.original)
        return metrics(result.stdout)

    def files(self, prefix):
        return {path.name for path in prefix.parent.iterdir() if path.name.startswith(prefix.name + ".")}

    def leaf_states(self, value):
        leaves = [(value["nodes"][node], value["states"][node])
                  for node, outgoing in value["outgoing"].items() if not outgoing]
        self.assertEqual(len(leaves), 4)
        self.assertEqual(len(dict(leaves)), 4)
        self.assertEqual({name for name, _ in leaves},
                         {f"sample_{i:09d}".encode("ascii") for i in range(4)})
        return dict(leaves)

    def audit(self, path, merged=False):
        value = parse_native(path)
        self.assertEqual(value["reference"], b"ACGT")
        self.assertEqual(self.leaf_states(value), self.expected_leaves)
        if not merged:
            self.assertEqual(value["reference_id"], b"synthetic-reference")
            self.assertEqual(len(value["nodes"]), 8)
            self.assertEqual(len(value["edges"]), 7)
        self.assertEqual(self.invoke(["--validate"], path)["semantic_validation"], "pass")

    def test_two_adapters_and_late_collisions(self):
        self.children = 0
        with tempfile.TemporaryDirectory(prefix="ogi-path % {owned}-") as temporary:
            directory = Path(temporary)
            self.source = directory / "source.pb"
            encoded = BytesIO()
            write_native(encoded, 4, "balanced", reference_sequence(4), 1979)
            # The writer normally leaves unnamed endpoints implicit. Add their
            # valid public node records for the held independent native parser.
            unnamed = [0] + [ordinal + 1 for ordinal, first, end, _, _ in nodes(4, "balanced")
                             if end - first > 1]
            for ordinal in unnamed:
                encoded.write(message(2, integer(1, 1_000_000_007 + ordinal * 104_729)))
            self.original = encoded.getvalue()
            self.source.write_bytes(self.original)
            original = parse_native(self.source)
            self.assertEqual(original["reference"], b"ACGT")
            self.expected_leaves = self.leaf_states(original)

            spr_flags = ["--spr-moves", "1", "--spr-seed", "1979", "--spr-attempts", "1000",
                         "--spr-snapshot-every", "1", "--spr-validate-every", "1", "--spr-merge"]
            spr = directory / "spr prefix % {one}"
            values = self.invoke([*spr_flags, "--spr-save-prefix", spr], self.source)
            self.assertEqual((values["spr_moves_accepted"], values["spr_variants_emitted"],
                              values["merge_graphs_added"], values["exact_snapshot_verification"]),
                             ("1", "1", "2", "pass"))
            self.assertEqual(self.files(spr), {spr.name + ".step-1.pb", spr.name + ".merged.pb"})
            step, merged = Path(str(spr) + ".step-1.pb"), Path(str(spr) + ".merged.pb")
            self.audit(step)
            self.audit(merged, merged=True)

            sampling_flags = ["--sample-trees", "2", "--sample-waves", "1", "--sample-seed", "1979",
                              "--sample-start", "12", "--sample-workers", "1", "--sample-job-bytes", "33554432",
                              "--sample-consume", "--sample-spr", "--sample-spr-moves", "1",
                              "--sample-spr-seed", "2718", "--sample-spr-attempts", "1000"]
            sampled = directory / "sample prefix % {two}"
            values = self.invoke([*sampling_flags, "--sample-spr-save-prefix", sampled], self.source)
            self.assertEqual((values["sampling_spr_succeeded"], values["sampling_spr_failed"]), ("2", "0"))
            self.assertEqual(self.files(sampled), {sampled.name + ".sample-12.spr.pb", sampled.name + ".sample-13.spr.pb"})
            for logical in (12, 13):
                self.assertEqual((values[f"sample_{logical}_spr_status"], values[f"sample_{logical}_spr_completed_moves"]),
                                 ("succeeded", "1"))
                self.audit(Path(str(sampled) + f".sample-{logical}.spr.pb"))

            sentinel = b"previous publication\x00 % {held}\xff"
            blocked = directory / "spr collision % {late}"
            destination = Path(str(blocked) + ".merged.pb")
            destination.write_bytes(sentinel)
            self.invoke([*spr_flags, "--spr-save-prefix", blocked], self.source, okay=False)
            self.assertEqual(destination.read_bytes(), sentinel)
            self.assertEqual(self.files(blocked), {blocked.name + ".step-1.pb", blocked.name + ".merged.pb"})
            self.assertEqual(Path(str(blocked) + ".step-1.pb").read_bytes(), step.read_bytes())

            blocked = directory / "sample collision % {late}"
            destination = Path(str(blocked) + ".sample-13.spr.pb")
            destination.write_bytes(sentinel)
            values = self.invoke([*sampling_flags, "--sample-spr-save-prefix", blocked], self.source, okay=False)
            self.assertEqual((values["sampling_spr_succeeded"], values["sampling_spr_failed"]), ("2", "0"))
            for logical in (12, 13):
                self.assertEqual(values[f"sample_{logical}_spr_status"], "succeeded")
            self.assertEqual(destination.read_bytes(), sentinel)
            self.assertEqual(self.files(blocked), {blocked.name + ".sample-12.spr.pb", blocked.name + ".sample-13.spr.pb"})
            self.assertEqual(Path(str(blocked) + ".sample-12.spr.pb").read_bytes(),
                             Path(str(sampled) + ".sample-12.spr.pb").read_bytes())
            self.assertEqual(self.children, 8)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
