#!/usr/bin/env python3
"""Independent publication policy layered on the mature anchored science oracle.

Optimizer selection is checked unchanged. Collection publication is checked
separately and every published full variant uses the actual candidate bytes.
Whole-source Python reconstruction remains explicitly bounded.
"""
import csv
from pathlib import Path

from anchor_evidence import (exact_extraction, full_variant, parse_tree, read_anchor_map,
                             read_jobs, replay_snapshot, sankoff, verify_job)
from benchmark_anchor_session import local_signature as session_local_signature

PUBLICATION_FIELDS = ("id", "wave", "policy", "kind", "score", "committed", "artifact")
COLLECTION = "collect_scored_variant"


def local_signature(values):
    """Local science independent of publication and cumulative slot budgets."""
    return {k: v for k, v in session_local_signature(values).items()
            if not k.endswith(("_committed", "_publication_kind", "_publication_score"))}


def read_publications(prefix):
    with Path(f"{prefix}.publications.tsv").open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != PUBLICATION_FIELDS:
            raise ValueError("unknown collection publication ledger grammar")
        rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError("ragged collection publication ledger")
    result = [{k: int(v) if k in ("id", "wave", "score", "committed") else v
               for k, v in row.items()} for row in rows]
    ids = [row["id"] for row in result]
    if ids != sorted(set(ids)):
        raise ValueError("publication IDs are not unique and ordered")
    return result


def publication_for(row, width=4, start=0):
    scored = row["candidate_status"] == "scored"
    return {"id": row["id"], "wave": (row["id"] - start) // width,
            "policy": COLLECTION, "kind": "scored_candidate" if scored else "none",
            "score": row["candidate_score"] if scored else 0,
            "committed": int(scored), "artifact": ".fitch.pb" if scored else "none"}


def prove_collection_exports(source_path, prefix, seed=1979, max_attempts=64,
                             generation=1, exhaustive=False, variant_directory=None,
                             width=4, start=0):
    source = parse_tree(source_path)
    jobs, publications = read_jobs(f"{prefix}.jobs.tsv"), read_publications(prefix)
    if len(jobs) != len(publications):
        raise ValueError("publication/job ledger dimensions differ")
    proofs, variants = [], []
    for row, publication in zip(jobs, publications):
        if publication != publication_for(row, width, start) or row["committed"] != publication["committed"]:
            raise ValueError("actual candidate publication differs from explicit collection policy")
        cp = f"{prefix}.job-{row['id']}"
        mapping = read_anchor_map(cp + ".anchor.map")
        if (mapping["id"], mapping["generation"], mapping["anchor"]) != (row["id"], generation, row["anchor"]) or row["generation"] != generation:
            raise ValueError("collection job/anchor provenance differs")
        parent = source["runtime_nodes"][mapping["parent"]]
        boundary = source["genomes"][parent]
        fragment = parse_tree(cp + ".fragment.pb", boundary)
        exact_extraction(source, fragment, mapping)
        normalized = parse_tree(cp + ".normalized.pb", boundary)
        normal = sankoff(fragment, normalized, exhaustive)
        candidate, candidate_proof = None, None
        if row["candidate_status"] == "scored":
            snapshot = parse_tree(cp + ".snapshot.pb", boundary)
            replay_snapshot(normalized, snapshot, cp + ".spr.tsv")
            candidate = parse_tree(cp + ".fitch.pb", boundary)
            candidate_proof = sankoff(snapshot, candidate, exhaustive)
        elif any(Path(cp + suffix).exists() for suffix in (".snapshot.pb", ".spr.tsv", ".fitch.pb")):
            raise ValueError("exhausted collection job exported a candidate")
        # The mature verifier checks strict optimizer semantics. Actual
        # publication is deliberately independent and was checked above.
        verify_job({**row, "committed": row["improved"]}, fragment, normalized,
                   candidate, seed, max_attempts)
        if publication["committed"] and variant_directory is not None:
            path = Path(variant_directory) / f"variant-{row['id']}.pb"
            full_variant(source, row["anchor"], candidate, path)
            variants.append(path)
        proofs.append({"id": row["id"], "anchor": row["anchor"], "normalization": normal,
            "candidate": candidate_proof, "selected_score": row["selected_score"],
            "selected_candidate": row["selected_candidate"], "improved": row["improved"],
            "publication": publication})
    return proofs, variants
