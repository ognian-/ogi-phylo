#!/usr/bin/env python3
"""Wave-major source bindings, actual candidate variants and legacy compatibility."""
import argparse
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from anchor_collection_evidence import local_signature, prove_collection_exports
from anchor_evidence import read_anchor_map, read_jobs
from anchor_schedule_evidence import check_frozen_map, signed_id, structural_inventory
import test_anchored_collection_campaign as collection
from test_anchored_campaign import write_fixture
from test_anchored_session_campaign import job_artifacts, read_waves, scalars

SCHEDULE = (2, 3, 2, 4, 4, 2, 3, 2, 3, 4, 2, 4, 2, 2, 4, 3)


def command(source, prefix=None, *, roots=SCHEDULE, scheduled=True, **options):
    args = collection.command(source, prefix, **options)
    if not scheduled:
        return args
    result, index = [], 0
    while index < len(args):
        if args[index] == "--anchor-node":
            index += 2
        else:
            result.append(args[index])
            index += 1
    return [*result[:-1], *(item for node in roots for item in ("--anchor-schedule-node", str(node))), result[-1]]


class AnchoredScheduleCampaign(unittest.TestCase):
    invoke = collection.AnchoredCollectionCampaign.invoke
    verify_native = collection.AnchoredCollectionCampaign.verify_native
    compare_variants = collection.AnchoredCollectionCampaign.compare_variants

    def test_signed_runtime_ids_and_structural_inventory(self):
        self.assertEqual((signed_id(0), signed_id((1 << 64) - 1), signed_id(1 << 63)), (0, -1, -(1 << 63)))
        with tempfile.TemporaryDirectory(prefix="ogi-schedule-topology-") as temporary:
            source = Path(temporary) / "source.pb"
            write_fixture(source)
            inventory = structural_inventory(source)
            self.assertEqual([inventory[k] for k in ("nodes", "edges", "leaves")], [10, 9, 5])
            rows = {row["anchor"]: row for row in inventory["metadata"]}
            self.assertEqual((rows[2]["subtree_nodes"], rows[2]["leaves"]), (7, 4))

    def test_actual_scheduled_candidates_equal_independent_full_variants(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-schedule-") as temporary:
            directory, canonical = Path(temporary), None
            source = directory / "source.pb"
            write_fixture(source)
            original = source.read_bytes()
            inventory = {row["anchor"]: row for row in structural_inventory(source)["metadata"]}
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        values = scalars(self.invoke(command(source, prefix, storage=storage,
                            genomes=genomes, workers=workers)).stdout)
                        self.assertEqual(values["anchor_root_mode"], "wave_major_schedule")
                        self.assertEqual(int(values["anchor_schedule_entries"]), 16)
                        jobs = read_jobs(f"{prefix}.jobs.tsv")
                        self.assertEqual([row["id"] for row in jobs], list(range(16)))
                        self.assertEqual([row["anchor"] for row in jobs], list(SCHEDULE))
                        variants_directory = directory / f"variants-{prefix.name}"
                        variants_directory.mkdir()
                        proofs, variants = prove_collection_exports(source, prefix, generation=19,
                            exhaustive=True, variant_directory=variants_directory)
                        self.assertEqual(len(proofs), 16)
                        self.assertEqual(len(variants), sum(row["committed"] for row in jobs))
                        self.assertEqual(int(values["merge_graphs_added"]), 1 + len(variants))
                        for row in jobs:
                            mapping = read_anchor_map(f"{prefix}.job-{row['id']}.anchor.map")
                            check_frozen_map(inventory[row["anchor"]], mapping, int(values[f"anchor_job_{row['id']}_extraction_leaves"]))
                            self.verify_native(source, prefix, row)
                        for wave, journal in enumerate(read_waves(prefix)):
                            self.assertEqual((journal["wave"], journal["first_job"], journal["job_count"], journal["completed"]),
                                             (wave, 4 * wave, 4, 1))
                        self.compare_variants(source, prefix, variants)
                        strict = directory / f"strict-{prefix.name}"
                        control = scalars(self.invoke(command(source, strict, collect=False,
                            storage=storage, genomes=genomes, workers=workers)).stdout)
                        self.assertEqual(local_signature(values), local_signature(control))
                        for row in jobs:
                            self.assertEqual(job_artifacts(prefix, row["id"]), job_artifacts(strict, row["id"]))
                        actual = {path.name[len(prefix.name):]: path.read_bytes() for path in directory.glob(prefix.name + ".*")}
                        if canonical is None:
                            canonical = actual
                        self.assertEqual(actual, canonical)
                        self.assertEqual(source.read_bytes(), original)

    def test_explicit_repetition_matches_legacy_and_rejects_bad_schedules(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-schedule-legacy-") as temporary:
            directory = Path(temporary)
            source, fixed, explicit = directory / "source.pb", directory / "fixed", directory / "explicit"
            write_fixture(source)
            for collect in (False, True):
                left, right = Path(f"{fixed}-{collect}"), Path(f"{explicit}-{collect}")
                default = scalars(self.invoke(command(source, left, scheduled=False, collect=collect)).stdout)
                scheduled = scalars(self.invoke(command(source, right, roots=(2, 3, 2, 4) * 4, collect=collect)).stdout)
                self.assertNotIn("anchor_root_mode", default)
                self.assertEqual(local_signature(default), local_signature(scheduled))
                self.assertEqual(read_jobs(f"{left}.jobs.tsv"), read_jobs(f"{right}.jobs.tsv"))
                self.assertEqual(read_waves(left), read_waves(right))
                self.assertEqual(Path(f"{left}.merged.pb").read_bytes(), Path(f"{right}.merged.pb").read_bytes())
                for ident in range(16):
                    self.assertEqual(job_artifacts(left, ident), job_artifacts(right, ident))
            for roots in (SCHEDULE[:-1], (*SCHEDULE, 2), (*SCHEDULE[:-1], 0), (*SCHEDULE[:-1], 999)):
                rejected = directory / f"rejected-{len(list(directory.glob('rejected-*')))}"
                self.invoke(command(source, rejected, roots=roots), False)
                self.assertFalse(list(directory.glob(rejected.name + ".*")))
            mixed = command(source)
            mixed[-1:-1] = ["--anchor-node", "2"]
            self.invoke(mixed, False)
            retained = {path.name: path.read_bytes() for path in directory.glob(explicit.name + "-True.*")}
            self.invoke(command(source, Path(f"{explicit}-True"), roots=(2, 3, 2, 4) * 4), False)
            self.assertEqual(retained, {path.name: path.read_bytes() for path in directory.glob(explicit.name + "-True.*")})


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    collection.OPTIONS = OPTIONS
    unittest.main(argv=[sys.argv[0], *remaining])
