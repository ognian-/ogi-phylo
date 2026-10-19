#!/usr/bin/env python3
"""Actual collection candidates, unchanged optimization and source-once counts."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from anchor_collection_evidence import local_signature, prove_collection_exports, read_publications
from anchor_evidence import read_jobs, reject_pair
from compare_loaders import compare
from scored_spr_evidence import draw, keyed_seed
from test_anchored_campaign import write_fixture
from test_anchored_session_campaign import job_artifacts, scalars
from test_merge_campaign import dump, tree_count_and_validate


def command(source, prefix=None, *, collect=True, storage="chain", genomes="shared",
            workers=4, anchors=(2, 3, 2, 4), waves=4, seed=1979):
    args = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
            "--workers", "1", "--memory-bytes", str(512 << 20),
            "--anchor-collect-scored" if collect else "--anchored-spr-session",
            "--anchor-workers", str(workers), "--anchor-jobs", str(len(anchors)),
            "--anchor-waves", str(waves), "--anchor-job-bytes", str(16 << 20),
            "--anchor-merge-bytes", str(16 << 20), "--anchor-generation", "19",
            "--anchor-seed", str(seed), "--anchor-attempts", "64"]
    for anchor in anchors:
        args += ["--anchor-node", str(anchor)]
    if prefix is not None:
        args += ["--anchor-save-prefix", str(prefix)]
    return [*args, str(source)]


class AnchoredCollectionCampaign(unittest.TestCase):
    def invoke(self, args, success=True):
        result = subprocess.run(args, capture_output=True, text=True, timeout=120)
        self.assertEqual(result.returncode == 0, success, result.stderr)
        return result

    def verify_native(self, source, prefix, row):
        base = f"{prefix}.job-{row['id']}"
        args = [str(OPTIONS.verifier), "--source", str(source), "--anchor", str(row["anchor"]),
                "--fragment", base + ".fragment.pb", "--map", base + ".anchor.map",
                "--normalized", base + ".normalized.pb", "--id", str(row["id"]),
                "--generation", "19", "--memory-bytes", str(256 << 20)]
        if row["candidate_status"] == "scored":
            args += ["--snapshot", base + ".snapshot.pb", "--spr-log", base + ".spr.tsv",
                     "--candidate", base + ".fitch.pb"]
        self.invoke(args)

    def compare_variants(self, source, prefix, variants):
        actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
        tree_count_and_validate(actual)
        ordinary, _ = dump(OPTIONS.ogi, [source, *variants])
        compare(actual, ordinary)
        if OPTIONS.larch2:
            reference, _ = dump(OPTIONS.larch2, [source, *variants])
            compare(actual, reference)

    def test_every_published_candidate_matches_independent_full_variants(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-collection-") as temporary:
            directory, canonical = Path(temporary), None
            source = directory / "source.pb"
            write_fixture(source)
            original = source.read_bytes()
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        values = scalars(self.invoke(command(source, prefix, storage=storage,
                            genomes=genomes, workers=workers)).stdout)
                        self.assertEqual(values["anchor_publication_policy"], "collect_scored_variant")
                        jobs = read_jobs(f"{prefix}.jobs.tsv")
                        variants_dir = directory / f"{prefix.name}-variants"
                        variants_dir.mkdir()
                        proofs, variants = prove_collection_exports(source, prefix, generation=19,
                            exhaustive=True, variant_directory=variants_dir)
                        scored = sum(row["candidate_status"] == "scored" for row in jobs)
                        self.assertTrue(0 < scored < 16)
                        self.assertEqual(len(variants), scored)
                        self.assertEqual(int(values["merge_graphs_added"]), 1 + scored)
                        self.assertTrue(any(row["improved"] and not row["committed"] for row in jobs))
                        self.assertTrue(all(proof["publication"]["kind"] == "scored_candidate"
                            for proof in proofs if proof["publication"]["committed"]))
                        for row in jobs:
                            self.verify_native(source, prefix, row)
                        self.compare_variants(source, prefix, variants)
                        strict = directory / f"{prefix.name}-strict"
                        ordinary_values = scalars(self.invoke(command(source, strict, collect=False,
                            storage=storage, genomes=genomes, workers=workers)).stdout)
                        self.assertNotIn("anchor_publication_policy", ordinary_values)
                        self.assertFalse(Path(f"{strict}.publications.tsv").exists())
                        self.assertEqual(local_signature(values), local_signature(ordinary_values))
                        for row in jobs:
                            self.assertEqual(job_artifacts(prefix, row["id"]), job_artifacts(strict, row["id"]))
                        retained = {p.name[len(prefix.name):]: p.read_bytes()
                            for p in directory.glob(prefix.name + ".*")}
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        if (storage, genomes, workers) == ("chain", "shared", 4):
                            plain = scalars(self.invoke(command(source)).stdout)
                            self.assertEqual(local_signature(plain), local_signature(values))
                            self.assertEqual(plain["anchor_committed"], values["anchor_committed"])

    def test_equal_unselected_candidate_is_the_published_artifact(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-collection-tie-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "tie"
            write_fixture(source, "root-change")
            topology = {"root": 0, "nodes": dict.fromkeys(range(6)),
                "edges": [{2: a, 4: b} for a, b in ((0, 1), (1, 2), (1, 3), (3, 4), (3, 5))],
                "incoming": {0: [], 1: [0], 2: [1], 3: [2], 4: [3], 5: [4]},
                "outgoing": {0: [0], 1: [1, 2], 2: [], 3: [3, 4], 4: [], 5: []}}
            seed = None
            for candidate_seed in range(1, 10000):
                state = keyed_seed(candidate_seed, 0)
                for _ in range(64):
                    state, a = draw(state)
                    state, b = draw(state)
                    pair = a % 6, b % 6
                    if not reject_pair(topology, *pair):
                        if pair == (2, 4):
                            seed = candidate_seed
                        break
                if seed is not None:
                    break
            self.assertIsNotNone(seed)
            self.invoke(command(source, prefix, anchors=(3,), waves=1, workers=1, seed=seed))
            proofs, variants = prove_collection_exports(source, prefix, generation=19, seed=seed,
                exhaustive=True, variant_directory=directory, width=1)
            row = read_jobs(f"{prefix}.jobs.tsv")[0]
            self.assertEqual((row["candidate_score"], row["normalized_score"], row["selected_candidate"]), (2, 2, 0))
            self.assertEqual((row["improved"], row["committed"]), (0, 1))
            self.assertEqual(proofs[0]["publication"]["artifact"], ".fitch.pb")
            self.assertNotEqual(Path(f"{prefix}.job-0.fitch.pb").read_bytes(), Path(f"{prefix}.job-0.normalized.pb").read_bytes())
            self.compare_variants(source, prefix, variants)

    def test_exhaustion_limits_and_exclusive_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-collection-exhausted-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "zero"
            write_fixture(source, "zero")
            values = scalars(self.invoke(command(source, prefix, anchors=(1, 2, 1, 3))).stdout)
            proofs, variants = prove_collection_exports(source, prefix, generation=19, exhaustive=True,
                variant_directory=directory)
            self.assertEqual(variants, [])
            self.assertTrue(all(proof["publication"]["kind"] == "none" for proof in proofs))
            self.assertEqual(int(values["merge_graphs_added"]), 1)
            self.assertEqual(sum(row["committed"] for row in read_publications(prefix)), 0)
            before = {p.name: p.read_bytes() for p in directory.glob("zero.*")}
            self.invoke(command(source, prefix, anchors=(1, 2, 1, 3)), False)
            self.assertEqual(before, {p.name: p.read_bytes() for p in directory.glob("zero.*")})
            args = command(source, anchors=(1, 2, 1, 3))
            args[args.index("--anchor-job-bytes") + 1] = "1"
            self.invoke(args, False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
