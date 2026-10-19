#!/usr/bin/env python3
"""Actual four-wave bytes, independent local science and source-once merging.

The ordinary controls deliberately reset their merger each invocation. Their
local jobs are equivalent, but merging their final DAGs would count the source
four times and is NOT the session multiplicity oracle.
"""
import argparse
import csv
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from anchor_evidence import prove_bounded_exports, read_jobs
from benchmark_anchor_session import local_signature as evidence_signature
from compare_loaders import compare
from test_anchored_campaign import write_fixture
from test_merge_campaign import dump, tree_count_and_validate

WAVE_FIELDS = ("wave", "generation", "first_job", "job_count", "completed", "committed",
               "merge_graphs_before", "merge_graphs_after", "error_code", "error_offset")


def command(source, prefix=None, *, session=True, storage="chain", genomes="shared", workers=4,
            anchors=(2, 3, 2, 4), start=0, waves=4):
    args = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
            "--workers", "1", "--memory-bytes", str(512 << 20),
            "--anchored-spr-session" if session else "--anchored-spr",
            "--anchor-workers", str(workers), "--anchor-jobs", str(len(anchors)),
            "--anchor-job-start", str(start), "--anchor-job-bytes", str(16 << 20),
            "--anchor-merge-bytes", str(16 << 20), "--anchor-generation", "18",
            "--anchor-seed", "1979", "--anchor-attempts", "64"]
    if session:
        args += ["--anchor-waves", str(waves)]
    for anchor in anchors:
        args += ["--anchor-node", str(anchor)]
    if prefix is not None:
        args += ["--anchor-save-prefix", str(prefix)]
    return [*args, str(source)]


def scalars(text):
    pairs = [line.split("\t") for line in text.splitlines()]
    if any(len(pair) != 2 for pair in pairs) or len(dict(pairs)) != len(pairs):
        raise ValueError("malformed or duplicate session scalar observations")
    return dict(pairs)


def local_signature(values):
    def job_key(key):
        for prefix in ("anchor_job_", "anchor_scored_spr_"):
            if key.startswith(prefix):
                ident, separator, _ = key[len(prefix):].partition("_")
                return bool(separator and ident.isdecimal())
        return False
    return {k: v for k, v in values.items() if job_key(k) and not k.endswith("_seconds")}


def job_artifacts(prefix, ident):
    base = f"{prefix}.job-{ident}"
    return {p.name[len(Path(base).name):]: p.read_bytes()
            for p in Path(prefix).parent.glob(Path(base).name + ".*")}


def read_waves(prefix):
    with Path(f"{prefix}.waves.tsv").open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != WAVE_FIELDS:
            raise ValueError("unknown session wave journal grammar")
        rows = list(reader)
    if any(None in row or any(v is None for v in row.values()) for row in rows):
        raise ValueError("ragged session wave journal")
    return [{k: int(v) for k, v in row.items()} for row in rows]


class AnchoredSessionCampaign(unittest.TestCase):
    def test_signature_global_offsets_exclude_recipe_fields(self):
        for start in (0, 4):
            prefix, candidate = f"anchor_job_{start}_", f"anchor_scored_spr_{start}_"
            values = {"anchor_job_start": str(start), "anchor_job_bytes": "123",
                      prefix + "status": "succeeded", prefix + "selected_score": "7",
                      prefix + "fragment_allocation_count": "9", prefix + "fragment_allocation_delta": "3",
                      prefix + "total_seconds": "0.1", candidate + "initial_state": "1234"}
            expected = {prefix + "status": "succeeded", prefix + "selected_score": "7", candidate + "initial_state": "1234"}
            self.assertEqual(evidence_signature(values), expected)
            self.assertNotIn("anchor_job_start", local_signature(values))
            self.assertNotIn("anchor_job_bytes", local_signature(values))

    def invoke(self, args, success=True):
        result = subprocess.run(args, capture_output=True, text=True, timeout=120)
        if success:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
        return result

    def verify_native(self, source, prefix, row):
        base = f"{prefix}.job-{row['id']}"
        args = [str(OPTIONS.verifier), "--source", str(source), "--anchor", str(row["anchor"]),
                "--fragment", base + ".fragment.pb", "--map", base + ".anchor.map",
                "--normalized", base + ".normalized.pb", "--id", str(row["id"]),
                "--generation", "18", "--memory-bytes", str(256 << 20)]
        if row["candidate_status"] == "scored":
            args += ["--snapshot", base + ".snapshot.pb", "--spr-log", base + ".spr.tsv",
                     "--candidate", base + ".fitch.pb"]
        self.invoke(args)

    def assert_waves(self, prefix, jobs, start=0):
        waves = read_waves(prefix)
        self.assertEqual(len(waves), 4)
        graphs = 1
        for index, wave in enumerate(waves):
            committed = sum(row["committed"] for row in jobs[index * 4:index * 4 + 4])
            expected = dict(wave=index, generation=18, first_job=start + 4 * index, job_count=4,
                            committed=committed, merge_graphs_before=graphs,
                            merge_graphs_after=graphs + committed, error_code=0, error_offset=0)
            self.assertTrue(all(wave[k] == v for k, v in expected.items()), wave)
            self.assertEqual(wave["completed"], 1)
            graphs += committed

    def test_four_winning_waves_equal_independent_full_variants(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-session-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            write_fixture(source)
            original, canonical = source.read_bytes(), None
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 4):
                        name = f"{storage}-{genomes}-{workers}"
                        prefix = directory / name
                        values = scalars(self.invoke(command(source, prefix, storage=storage,
                                                            genomes=genomes, workers=workers)).stdout)
                        self.assertEqual(values["operation"], "anchored_spr_session")
                        jobs = read_jobs(f"{prefix}.jobs.tsv")
                        self.assertEqual([row["id"] for row in jobs], list(range(16)))
                        self.assertEqual([row["anchor"] for row in jobs], [2, 3, 2, 4] * 4)
                        self.assertTrue(all(row["improved"] and row["committed"] for row in jobs))
                        self.assertEqual(int(values["merge_graphs_added"]), 17)
                        self.assertEqual(int(values["snapshot_calls"]), 1)
                        self.assert_waves(prefix, jobs)
                        variants_directory = directory / f"variants-{name}"
                        variants_directory.mkdir()
                        proofs, variants = prove_bounded_exports(source, prefix, generation=18,
                            exhaustive=True, variant_directory=variants_directory)
                        self.assertEqual((len(proofs), len(variants)), (16, 16))
                        # Reusing slots must not change the global stream or any
                        # scientific artifact relative to four fresh controls.
                        for wave in range(4):
                            control = directory / f"control-{name}-{wave}"
                            self.invoke(command(source, control, session=False, storage=storage,
                                                genomes=genomes, workers=workers, start=4 * wave))
                            self.assertEqual(read_jobs(f"{control}.jobs.tsv"), jobs[4 * wave:4 * wave + 4])
                            for row in jobs[4 * wave:4 * wave + 4]:
                                self.assertEqual(job_artifacts(prefix, row["id"]), job_artifacts(control, row["id"]))
                        for row in jobs:
                            self.verify_native(source, prefix, row)
                        actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
                        tree_count_and_validate(actual)
                        ordinary, _ = dump(OPTIONS.ogi, [source, *variants])
                        compare(actual, ordinary)
                        if OPTIONS.larch2:
                            reference, _ = dump(OPTIONS.larch2, [source, *variants])
                            compare(actual, reference)
                        retained = {p.name[len(prefix.name):]: p.read_bytes()
                                    for p in directory.glob(prefix.name + ".*")}
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        if (storage, genomes, workers) == ("chain", "shared", 4):
                            plain = scalars(self.invoke(command(source, storage=storage,
                                                               genomes=genomes, workers=workers)).stdout)
                            self.assertEqual(local_signature(plain), local_signature(values))
                            self.assertEqual(int(plain["merge_graphs_added"]), 17)

    def test_nonzero_global_ids_neutral_waves_and_limits(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-session-neutral-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "proof"
            write_fixture(source, "zero")
            values = scalars(self.invoke(command(source, prefix, anchors=(1, 2, 1, 3), start=53)).stdout)
            jobs = read_jobs(f"{prefix}.jobs.tsv")
            self.assertEqual([row["id"] for row in jobs], list(range(53, 69)))
            proofs, variants = prove_bounded_exports(source, prefix, generation=18, exhaustive=True,
                                                     variant_directory=directory)
            self.assertEqual(variants, [])
            self.assertTrue(all(not row["improved"] and row["selected_score"] == 0 for row in proofs))
            self.assertEqual((int(values["merge_graphs_added"]), int(values["snapshot_calls"])), (1, 1))
            self.assert_waves(prefix, jobs, 53)
            for row in jobs:
                self.verify_native(source, prefix, row)
            # Existing artifacts are exclusive, never silently overwritten.
            before = {p.name: p.read_bytes() for p in directory.glob("proof.*")}
            self.invoke(command(source, prefix, anchors=(1, 2, 1, 3), start=53), False)
            self.assertEqual(before, {p.name: p.read_bytes() for p in directory.glob("proof.*")})
            for anchors in ((0,), (100,)):
                self.invoke(command(source, directory / f"bad-{anchors[0]}", anchors=anchors), False)
            for flag, value in (("--anchor-job-bytes", "1"), ("--anchor-waves", "0"),
                                ("--anchor-job-start", str((1 << 64) - 4))):
                args = command(source, anchors=(1, 2, 1, 3))
                args[args.index(flag) + 1] = value
                self.invoke(args, False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
