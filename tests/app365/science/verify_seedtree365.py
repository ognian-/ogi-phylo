#!/usr/bin/env python3
"""ROOT-run App365 exact-domain plus true four-state Sankoff verification.

Usage: python3 -I -B verify_seedtree365.py INPUT.pb OUTPUT.pb
Source-only narrow adaptation of the CLOSED C314 reviewed verifier. Reuses its
pinned independent parsers/domain checks and the CLOSED four-endpoint score()
function, rather than score_fitch(). No production loader/native score supplies
truth. Root alone executes; its author has not run or imported this file.
"""

import hashlib
import json
from pathlib import Path
import sys


HELPERS = (
    (
        "projection",
        "/home/ogi-agent/github/ogi-phylo-results/campaign303-larch335.pbfhi5_d/science_checkpoint_projection.py",
        3444,
        "a3b3fbef48031534c2d2dc622086f911f8d524032cb7fd8d4e83911d095a5fe1",
    ),
    (
        "pb",
        "/home/ogi-agent/github/ogi-phylo-results/campaign275-larch307.5nhc_7f1/app307_pb_structural.py",
        4296,
        "e363d76177b8dbee6844e9dccf8f8fa4940d54f7f6d82b076f24eaa4cc8c132a",
    ),
    (
        "four_state",
        "/home/ogi-agent/github/ogi-phylo/tests/rs_part_bank_round_oracle.py",
        17665,
        "995b751485a5011d41c4ef7713602894fcf653c50664fc8eb12704a192ef6be3",
    ),
)
HELD_INPUT_BYTES = 279391
HELD_INPUT_SHA256 = "f778843f7ddd628c53b5d6ce8df2bd4bdf151d5d1fec6ddd1bed77de82b8669f"


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True,
                      separators=(",", ":")).encode("utf-8")


def pin(path, payload):
    return dict(path=str(path), bytes=len(payload),
                sha256=hashlib.sha256(payload).hexdigest())


def load_helpers():
    modules, pins = {}, {}
    for role, filename, size, digest in HELPERS:
        path = Path(filename)
        payload = path.read_bytes()
        record = pin(path, payload)
        assert record["bytes"] == size and record["sha256"] == digest, (
            "frozen helper changed", role, record)
        namespace = {"__name__": "seed_session_held_" + role,
                     "__file__": filename}
        # These reviewed modules are inert at top level. Loading their pinned
        # source this way creates no .pyc file in a canonical repository.
        exec(compile(payload, filename, "exec"), namespace)
        modules[role], pins[role] = namespace, record
    return modules, pins


def read_checkpoint(filename):
    path = Path(filename).resolve(strict=True)
    assert path.is_file() and 0 < path.stat().st_size <= 4194304, (
        "checkpoint outside held helper bound", str(path))
    payload = path.read_bytes()
    return path, payload, pin(path, payload)


def measured_tree(tree, domain, scorer, weights):
    total, ua, class_totals, class_ua = scorer(tree, domain)
    assert len(class_totals) == len(class_ua) == len(weights) == 1110
    assert all(isinstance(value, int) and value >= 0 for value in class_totals)
    assert all(value in (0, 1) for value in class_ua)
    assert total == sum(value * weight for value, weight in zip(class_totals, weights))
    assert ua == sum(value * weight for value, weight in zip(class_ua, weights))
    return dict(total=total, ua=ua, class_totals=class_totals,
                class_ua=class_ua, tree=tree,
                tree_sha256=hashlib.sha256(canonical(tree)).hexdigest())


def main(argv):
    if not __debug__:
        raise RuntimeError("assertions must remain enabled")
    assert len(argv) == 3, "usage: verify_seedtree365.py INPUT.pb OUTPUT.pb"
    helpers, helper_pins = load_helpers()
    input_path, input_bytes, input_pin = read_checkpoint(argv[1])
    output_path, output_bytes, output_pin = read_checkpoint(argv[2])
    assert (input_pin["bytes"], input_pin["sha256"]) == (
        HELD_INPUT_BYTES, HELD_INPUT_SHA256), "input is not the frozen C283 owned seedtree"

    project = helpers["projection"]["project_checkpoint"]
    input_projection = project(input_bytes)
    output_projection = project(output_bytes)
    assert input_projection == output_projection, (
        "strict identity/reference/raw names/sparse leaf observations changed")
    identity, reference, sparse_rows = input_projection
    assert len(reference) == 29903 and len(sparse_rows) == 597
    assert sum(len(row) for _, row in sparse_rows) == 20697

    decode = helpers["pb"]["checkpoint"]
    input_tree, input_domain = decode(input_path)
    output_tree, output_domain = decode(output_path)
    assert input_domain == output_domain, "complete expanded leaf/site masks changed"
    assert input_domain[:2] == (reference, identity)
    masks = input_domain[2]
    assert tuple(sorted(name.encode("utf-8") for name in masks)) == tuple(
        name for name, _ in sparse_rows), "expanded/raw-byte names differ"
    assert len(masks) == 597 and all(len(row) == 29903 for row in masks.values())

    columns = helpers["four_state"]["columns"]
    input_columns, output_columns = columns(input_domain), columns(output_domain)
    assert input_columns == output_columns, "complete reference-inclusive patterns/weights changed"
    names, patterns, weights = input_columns
    assert names == sorted(masks) and len(patterns) == len(weights) == 1110
    assert all(isinstance(weight, int) and weight > 0 for weight in weights)
    assert sum(weights) == len(reference) == 29903

    # For every original reference-inclusive class, score() retains all FOUR
    # endpoint costs. Leaves are zero for allowed states and INF otherwise;
    # an internal endpoint adds min_x(child[x] + [x != endpoint]) per child.
    # The unit reference-UA closure is min(endpoint costs) plus its reference
    # membership indicator, then both TOTAL and UA receive original weights.
    # All 1110 independently reconstructed classes cover all 29903 sites.
    scorer = helpers["four_state"]["score"]
    assert scorer.__name__ == "score"
    source = measured_tree(input_tree, input_domain, scorer, weights)
    retained = measured_tree(output_tree, output_domain, scorer, weights)
    assert input_path.read_bytes() == input_bytes, "input changed during verification"
    assert output_path.read_bytes() == output_bytes, "output changed during verification"
    # No score ordering, topology equality, improvement or completion gate is
    # inferred from this checkpoint-only comparison. Root compares the measured
    # result with the actual finish, rs_score and rs_checkpoint rows separately.
    result = dict(
        status="PASS_EXACT_DOMAIN_AND_INDEPENDENT_WHOLE_SCORES",
        helper_pins=helper_pins, input_pin=input_pin, output_pin=output_pin,
        names=597, sites=29903, sparse_observations=20697,
        full_leaf_site_masks_compared=597 * 29903,
        strict_projection_equal=True, expanded_domains_equal=True,
        reference_sha256=hashlib.sha256(reference).hexdigest(),
        identity_hex=identity.hex(), classes=1110, weights_sum=sum(weights),
        pattern_order="FIRST_GENOMIC_OCCURRENCE",
        pattern_digest_encoding="Compact UTF-8 JSON of (reference index, named-mask-column hex), in first-genomic order",
        patterns_sha256=hashlib.sha256(canonical(
            [(ref, column.hex()) for ref, column in patterns])).hexdigest(),
        weights=weights, input=source, output=retained,
        scoring_method="FOUR_STATE_WEIGHTED_SANKOFF",
        score_scope="Independent complete four-endpoint Sankoff over all 1110 original weighted classes/29903 sites, including reference-root UA",
        scorer_function="CLOSED rs_part_bank_round_oracle.py::score",
        fitch_scorer_executed=False,
        tree_digest_encoding="SHA256 of compact UTF-8 JSON actual parsed binary tuple-tree",
        fresh_native_rows_compared=False,
    )
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
