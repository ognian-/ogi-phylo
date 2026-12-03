"""Check and preserve an optional literal TREE for resumed optimization."""

from math import isfinite
from pathlib import Path
from time import monotonic

from . import worker
from .adaptive_pairs import Limit, Meter, Tree


def _check_time(deadline):
    if monotonic() >= deadline:
        raise Limit("incumbent_time_cap")


def _reference(value, deadline, memory_bytes):
    _check_time(deadline)
    path = Path(value["path"] if isinstance(value, dict) else value).resolve(strict=True)
    if path.stat().st_size > memory_bytes // 8:
        raise Limit("encoded_tree_memory_cap")
    reference = worker.pin(path)
    if isinstance(value, dict) and any(reference[k] != value.get(k) for k in ("bytes", "sha256")):
        raise ValueError(f"artifact changed: {path}")
    return reference


def _snapshot(reference, target, deadline):
    with Path(reference["path"]).open("rb") as source, target.open("xb") as output:
        while chunk := source.read(256 << 10):
            _check_time(deadline)
            output.write(chunk)
            if output.tell() > reference["bytes"]:
                raise ValueError("incumbent grew while copying")
    _check_time(deadline)
    owned = worker.pin(target)
    if any(owned[k] != reference[k] for k in ("bytes", "sha256")):
        raise ValueError("incumbent bytes changed while copying")
    return owned


def verify_incumbent(candidate, observations, directory, *, deadline, memory_bytes):
    """Verify a literal upper bound against a checked original-observation TREE.

    The retained copy has an independently counted literal TOTAL/UA. Source
    inclusion is established separately when the owner admits the TREE.
    """
    if not isfinite(deadline) or type(memory_bytes) is not int or memory_bytes <= 0:
        raise ValueError("incumbent verification requires finite time and a positive memory allowance")
    started = monotonic()
    directory = Path(directory).resolve()
    directory.mkdir(parents=True)
    path = directory / "witness.pb"
    meter = Meter((1 << 63) - 1, deadline, memory_bytes)
    result = {"kind": "verified_incumbent", "status": "refused", "verified": False,
              "input": None, "observations": None, "witness": None, "score": None}
    try:
        given = _reference(candidate, deadline, memory_bytes)
        original = _reference(observations, deadline, memory_bytes)
        result.update(input=given, observations=original)
        owned = _snapshot(given, path, deadline)
        tree, truth = Tree(owned, meter), Tree(original, meter)
        _check_time(deadline)
        if any(len(part.originals) != sum(map(len, part.labels.values())) for part in (tree, truth)):
            raise ValueError("incumbent verification requires unique original names")
        compatible = tree.compatible(truth)
        _check_time(deadline)
        if not compatible:
            result["reason"] = "incumbent differs in reference, original names or original leaf states"
        else:
            result.update(status="checked", verified=True, witness=owned,
                          score={"TOTAL": tree.total, "actual_UA": tree.actual_ua},
                          score_basis="literal_edge_transitions", observations_verified=True,
                          named_observations=len(tree.originals), original_columns=len(tree.reference))
    except Limit as error:
        result.update(status="unresolved", reason=str(error))
    except MemoryError:
        result.update(status="unresolved", reason="incumbent_memory_cap")
    except (OSError, KeyError, TypeError, ValueError) as error:
        result["reason"] = str(error)
    if not result["verified"]:
        path.unlink(missing_ok=True)
    result.update(work=meter.spent, elapsed_s=monotonic() - started)
    receipt = directory / "RESULT.json"
    worker.write(receipt, result)
    return {**result, "receipt": worker.pin(receipt)}
