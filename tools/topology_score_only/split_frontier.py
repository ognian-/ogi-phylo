"""Propagate proven split implications within one inclusive cutoff."""

from copy import deepcopy
from hashlib import sha256
import json

from split_proof import conflict


def mask_list(masks):
    return [hex(mask) for mask in sorted(masks)]


def scope(fixed, absent):
    return dict(required=mask_list(fixed), forbidden=mask_list(absent))


def branch_checks(evaluate, fixed, absent, candidates, limit):
    """Price both exhaustive branches against the same parent assumptions."""
    rows = []
    for split in candidates:
        if split in fixed or split in absent:
            continue
        if len(rows) == limit:
            break
        present = evaluate(fixed | {split}, absent)
        omitted = evaluate(fixed, absent | {split})
        rows.append(dict(split=hex(split), present=present, omitted=omitted))
    return rows


def propagate(evaluate, target, required, forbidden, candidates, *, rounds, checks):
    """Retain every implication supported by an evaluated branch at this target.

    `lower` applies to the starting scope. `conditional_lower` can be larger
    because the added implications apply only through the specified cutoff.
    """
    if type(target) is not int or target < 0 or min(rounds, checks) < 0:
        raise ValueError('invalid target or split check allowance')
    candidates = tuple(dict.fromkeys(candidates))
    fixed, absent = frozenset(required), frozenset(forbidden)
    initial = scope(fixed, absent)
    history = []
    work = 0
    lower = 0
    status = 'round_cap'
    for _ in range(rounds + 1):
        parent_floor = evaluate(fixed, absent)
        lower = max(lower, parent_floor)
        if lower > target:
            status = 'target_excluded'
            break
        if work == checks:
            status = 'check_cap'
            break
        if len(history) == rounds:
            break
        prices = branch_checks(evaluate, fixed, absent, candidates, checks - work)
        work += len(prices)
        required_here = frozenset(int(row['split'], 16) for row in prices if row['omitted'] > target)
        forbidden_here = frozenset(int(row['split'], 16) for row in prices if row['present'] > target)
        history.append(dict(parent=scope(fixed, absent), floor=parent_floor, branches=prices,
                            admitted=scope(required_here, forbidden_here)))
        lower = max([lower, *(min(row['present'], row['omitted']) for row in prices)])
        fixed |= required_here
        absent |= forbidden_here
        ordered = tuple(sorted(fixed))
        if fixed & absent or any(conflict(split, sibling)
                                 for i, split in enumerate(ordered) for sibling in ordered[:i]):
            lower = max(lower, target + 1)
        if lower > target:
            status = 'target_excluded'
            break
        if not required_here and not forbidden_here:
            status = 'stable' if work < checks else 'check_cap'
            break
    return dict(target=target, initial=initial, final=scope(fixed, absent), rounds=history,
                checks=work, lower=min(lower, target + 1), conditional_lower=lower,
                excludes_target=lower > target, status=status)


def basis_pin(basis):
    blocks = [(block.index, block.coordinates, block.lower, sorted(block.bridges)) for block in basis.blocks]
    partition = sha256(json.dumps(blocks, separators=(',', ':')).encode('ascii')).hexdigest()
    return dict(inputs=deepcopy(basis.pins), observations_sha256=basis.observations_sha256,
                reference_sha256=basis.reference_sha256, partition_sha256=partition, upper=basis.upper)


def record(basis, evaluate, target, required, forbidden, candidates, *, rounds, checks):
    candidates = tuple(candidates)
    return dict(format=1, basis=basis_pin(basis), candidates=[hex(mask) for mask in candidates],
                limits=dict(rounds=rounds, checks=checks),
                result=propagate(evaluate, target, required, forbidden, candidates, rounds=rounds, checks=checks))


def replay(basis, evaluate, target, required, forbidden, receipt):
    """Replay with independently verified starting assumptions and original inputs."""
    if receipt['format'] != 1 or receipt['basis'] != basis_pin(basis):
        raise ValueError('split frontier uses another proof basis')
    expected = receipt['result']
    if expected['target'] != target or expected['initial'] != scope(required, forbidden):
        raise ValueError('split frontier uses another target or initial scope')
    candidates = tuple(int(mask, 16) for mask in receipt['candidates'])
    actual = propagate(evaluate, target, required, forbidden, candidates, **receipt['limits'])
    if actual != expected:
        raise ValueError('recomputed split frontier differs from the saved proof')
    return actual
