"""Checked conditional projected floors from complete connector catalogs."""

from dataclasses import dataclass
from hashlib import sha256
import json

from forced_block_bounds import ReplayLimit
from connector_signatures import floor_networks
from laminar_span_trees import _validate_cuts, spanning_tree_cuts
from split_proof import conflict


KIND = 'laminar_split_obligation_v1'
SPANNING = 'required_and_positive_forbidden'


@dataclass(frozen=True)
class CheckedSplitObligation:
    sites: tuple[int, ...]
    floor: int
    required: tuple[int, ...]
    forbidden: tuple[int, ...]
    universe: int
    projection_sha256: str

    @property
    def minimum(self):
        return self.floor + 1

    def literals(self):
        return tuple((mask, True) for mask in self.required) + tuple((mask, False) for mask in self.forbidden)


def _digest(data):
    return sha256(json.dumps(data, separators=(',', ':')).encode()).hexdigest()


def _prepare(projected, sites, universe, floor, required, forbidden, work, catalog_limits):
    if not 1 <= len(sites) <= 32 or any(type(site) is not int or site < 1 for site in sites):
        raise ValueError('invalid original-coordinate projection')
    if sites != tuple(sorted(set(sites))) or type(floor) is not int or floor < 0:
        raise ValueError('invalid ordered projection or checked floor')
    _validate_cuts(universe, required, forbidden)
    names = 0
    words = (universe.bit_length() + 63) // 64
    for genome, mask in projected.items():
        work.take(1 + words)
        if type(genome) is not int or type(mask) is not int or mask <= 0 or names & mask:
            raise ValueError('duplicate or invalid named attachment')
        names |= mask
    if names != universe:
        raise ValueError('projection does not cover the named universe')
    projection_sha256 = _digest([sites, universe, sorted(projected.items())])
    catalogue = floor_networks(projected, len(sites), floor, work, **(catalog_limits or {}))
    identity = _digest(catalogue.configurations) if catalogue.complete else None
    return projection_sha256, catalogue, identity


def _checker(checker):
    if checker is None:
        return SPANNING, spanning_tree_cuts
    method, evaluate = checker
    if not isinstance(method, str) or not method or method == SPANNING or not callable(evaluate):
        raise ValueError('invalid alternate split checker')
    return method, evaluate


def _check_catalogue(projected, width, universe, floor, catalogue, required, forbidden, work, evaluate,
                     trial_limit, vertex_limit):
    cases = trees = trials = 0
    for connectors in catalogue.configurations:
        case = evaluate(projected, connectors, width, universe, required, forbidden, work,
                        trial_limit=trial_limit - trials, vertex_limit=vertex_limit, checked_floor=floor)
        cases += 1
        trials += case.edge_subsets
        trees += case.spanning_trees
        if not case.complete or not case.excluded:
            return dict(status=case.status, complete=case.complete, excluded=False, cases=cases,
                        edge_subsets=trials, spanning_trees=trees)
    return dict(status='excluded', complete=True, excluded=True, cases=cases,
                edge_subsets=trials, spanning_trees=trees)


def _premises(literals):
    return (tuple(mask for mask, present in literals if present),
            tuple(mask for mask, present in literals if not present))


def _split_state(required, forbidden, work):
    fixed = set(required)
    banned = set(forbidden)
    ordered = sorted(fixed)
    for index, mask in enumerate(ordered):
        work.take(1 + index)
        if mask in banned or any(conflict(mask, ordered[other]) for other in range(index)):
            return fixed, banned, False
    return fixed, banned, True


def mine_split_obligation(projected, sites, universe, floor, required, forbidden, work, *, trial_limit=25_000,
                          vertex_limit=192, check_limit=128, catalog_limits=None, checker=None):
    """Prove and shrink a sufficient split core from an independently checked floor.

    The seed scope proposes literals only. The output implication applies in
    every topology displaying its required cuts and omitting its forbidden
    cuts, independent of the TOTAL cutoff that suggested those literals.
    """
    if min(trial_limit, check_limit) < 0 or vertex_limit < 1:
        raise ValueError('invalid split proof allowance')
    method, evaluate = _checker(checker)
    sites, required, forbidden = tuple(sites), tuple(sorted(set(required))), tuple(sorted(set(forbidden)))
    start = work.left
    count = 0
    observations = []

    def result(status, obligation=None, minimized=False):
        return dict(status=status, obligation=obligation, minimized=minimized, checks=count,
                    work=start - work.left, observations=observations)

    try:
        projection, catalogue, catalogue_sha = _prepare(projected, sites, universe, floor, required, forbidden,
                                                        work, catalog_limits)
        if not catalogue.complete:
            return result(catalogue.reason)
        if not _split_state(required, forbidden, work)[2]:
            return result('inconsistent_seed')

        def verify(literals):
            nonlocal count
            if count == check_limit or not work.left:
                return None
            count += 1
            must, ban = _premises(literals)
            try:
                row = _check_catalogue(projected, len(sites), universe, floor, catalogue, must, ban,
                                       work, evaluate, trial_limit, vertex_limit)
            except ReplayLimit:
                row = dict(status='work_cap', complete=False, excluded=False)
            observations.append(dict(literals=len(literals), **row))
            return row

        core = tuple((mask, True) for mask in required) + tuple((mask, False) for mask in forbidden)
        witnessed = verify(core)
        if witnessed is None:
            return result('check_cap' if count == check_limit else 'work_cap')
        if not witnessed['excluded']:
            return result(witnessed['status'])

        # Delete chunks first. Single omissions finish an inclusion-minimal
        # pass. If a probe is capped, retain the last fully checked core.
        size = max(1, (len(core) + 1) // 2)
        minimized = True
        while core:
            removed = False
            for index in range(0, len(core), size):
                trial = core[:index] + core[index + size:]
                probe = verify(trial)
                if probe is None or not probe['complete']:
                    minimized = False
                    break
                if probe['excluded']:
                    core = trial
                    witnessed = probe
                    removed = True
                    break
            if not minimized or (not removed and size == 1):
                break
            if not removed:
                size = max(1, size // 2)

        must, ban = _premises(core)
        obligation = dict(kind=KIND, method=method, sites=list(sites), floor=floor, minimum=floor + 1,
                          required=list(map(hex, must)), forbidden=list(map(hex, ban)), universe=hex(universe),
                          projection_sha256=projection, catalogue_sha256=catalogue_sha,
                          catalogue_cases=len(catalogue.configurations), original_literals=len(required) + len(forbidden),
                          evidence=witnessed)
        return result('proved', obligation, minimized)
    except ReplayLimit:
        return result('work_cap')


def replay_split_obligation(projected, sites, universe, checked_floor, obligation, work, *, trial_limit=25_000,
                            vertex_limit=192, catalog_limits=None, checker=None):
    """Independently regenerate the full catalog and verify the submitted implication."""
    start = work.left
    method, evaluate = _checker(checker)
    sites = tuple(sites)
    if trial_limit < 0 or vertex_limit < 1 or obligation['kind'] != KIND or obligation['method'] != method:
        raise ValueError('invalid split proof kind or replay allowance')
    if (sites != tuple(obligation['sites']) or checked_floor != obligation['floor']
            or checked_floor + 1 != obligation['minimum'] or int(obligation['universe'], 16) != universe):
        raise ValueError('split proof belongs to another checked projection, floor or named universe')
    required = tuple(int(mask, 16) for mask in obligation['required'])
    forbidden = tuple(int(mask, 16) for mask in obligation['forbidden'])
    if required != tuple(sorted(set(required))) or forbidden != tuple(sorted(set(forbidden))):
        raise ValueError('split proof premises are not in canonical order')

    def result(status, checked=None, evidence=None):
        return dict(status=status, checked=checked, evidence=evidence, work=start - work.left)

    try:
        projection, catalogue, catalogue_sha = _prepare(projected, sites, universe, checked_floor, required, forbidden,
                                                        work, catalog_limits)
        if projection != obligation['projection_sha256']:
            raise ValueError('split proof observation pin changed')
        if not catalogue.complete:
            return result(catalogue.reason)
        if catalogue_sha != obligation['catalogue_sha256'] or len(catalogue.configurations) != obligation['catalogue_cases']:
            raise ValueError('split proof connector catalog pin changed')
        if not _split_state(required, forbidden, work)[2]:
            raise ValueError('split proof core has inconsistent premises')
        evidence = _check_catalogue(projected, len(sites), universe, checked_floor, catalogue, required, forbidden,
                                    work, evaluate, trial_limit, vertex_limit)
        if not evidence['excluded']:
            return result('falsified' if evidence['complete'] else evidence['status'], evidence=evidence)
        checked = CheckedSplitObligation(sites, checked_floor, required, forbidden, universe, projection)
        return result('verified', checked, evidence)
    except ReplayLimit:
        return result('work_cap')


def _literal(mask, present, fixed, banned, work):
    work.take()
    if mask in fixed:
        return present
    if mask in banned:
        return not present
    for other in sorted(fixed):
        work.take()
        if conflict(mask, other):
            return not present
    return None


def _add(mask, present, fixed, banned):
    (fixed if present else banned).add(mask)


def propagate_split_obligations(obligations, required, forbidden, ceilings, work):
    """Use received conditional floors under independently checked score maxima.

    `ceilings` maps tuples of original coordinates to a maximum for the
    parent case. A projection capped at its old floor cannot satisfy every
    premise of its implication. This gives unit propagation over named
    splits. Fully active implications can also strengthen a price ledger.
    """
    rows = tuple(obligations)
    if any(not isinstance(row, CheckedSplitObligation) for row in rows):
        raise ValueError('split obligations require completed replay')
    if rows and any(row.universe != rows[0].universe for row in rows):
        raise ValueError('split obligations have different named universes')
    required, forbidden = tuple(required), tuple(forbidden)
    if rows:
        _validate_cuts(rows[0].universe, required, forbidden)
    start = work.left
    fixed, banned = set(required), set(forbidden)
    debits = {}
    forced = []

    def result(status, decisive=None):
        return dict(status=status, excluded=status == 'excluded', required=tuple(sorted(fixed)),
                    forbidden=tuple(sorted(banned)), debits=debits, forced=forced, decisive=decisive,
                    work=start - work.left)

    try:
        if not _split_state(fixed, banned, work)[2]:
            return result('excluded', 'inconsistent_scope')
        while True:
            added = False
            for index, row in enumerate(rows):
                work.take()
                pending = []
                for mask, present in row.literals():
                    truth = _literal(mask, present, fixed, banned, work)
                    if truth is False:
                        break
                    if truth is None:
                        pending.append((mask, present))
                else:
                    ceiling = ceilings.get(row.sites)
                    pinned = ceiling is not None and ceiling < row.minimum
                    if not pending:
                        debits[row.sites] = max(row.minimum, debits.get(row.sites, 0))
                        if pinned:
                            return result('excluded', index)
                    elif len(pending) == 1 and pinned:
                        mask, present = pending[0]
                        _add(mask, not present, fixed, banned)
                        forced.append(dict(obligation=index, mask=hex(mask), present=not present, maximum=ceiling))
                        added = True
            if not added:
                return result('open')
    except ReplayLimit:
        return result('work_cap')


def split_obligation_cases(checked, required, forbidden, work, *, case_limit=32, truth_table=False):
    """Cover a parent scope by first falsifiers or total literal assignments."""
    if (not isinstance(checked, CheckedSplitObligation) or type(case_limit) is not int or case_limit < 0
            or type(truth_table) is not bool):
        raise ValueError('invalid checked split obligation or case allowance')
    required, forbidden = tuple(required), tuple(forbidden)
    _validate_cuts(checked.universe, required, forbidden)
    start = work.left
    cases = []

    def finish(status):
        return dict(status=status, complete=status == 'complete', cases=cases, work=start - work.left)

    def save(fixed, banned, literal, active):
        if len(cases) == case_limit:
            return False
        work.take(1 + len(fixed) + len(banned))
        cases.append(dict(required=tuple(sorted(fixed)), forbidden=tuple(sorted(banned)),
                          falsifier=literal, active=active))
        return True

    def assignments(fixed, banned):
        literals = checked.literals()
        pending = [(0, fixed, banned, None)]
        while pending:
            at, fixed, banned, falsifier = pending.pop()
            while at < len(literals):
                mask, present = literals[at]
                at += 1
                truth = _literal(mask, present, fixed, banned, work)
                if truth is True:
                    continue
                rejected = falsifier or (hex(mask), present)
                if truth is False:
                    falsifier = rejected
                    continue
                work.take(1 + len(fixed) + len(banned))
                matching, matching_bans = fixed.copy(), banned.copy()
                _add(mask, present, matching, matching_bans)
                pending.append((at, matching, matching_bans, falsifier))
                _add(mask, not present, fixed, banned)
                falsifier = rejected
            if not save(fixed, banned, falsifier, falsifier is None):
                return finish('case_cap')
        return finish('complete')

    try:
        fixed, banned, consistent = _split_state(required, forbidden, work)
        if not consistent:
            return finish('complete')
        if truth_table:
            return assignments(fixed, banned)
        for mask, present in checked.literals():
            truth = _literal(mask, present, fixed, banned, work)
            if truth is True:
                continue
            alternative, other_bans = fixed.copy(), banned.copy()
            if truth is None:
                _add(mask, not present, alternative, other_bans)
            if not save(alternative, other_bans, (hex(mask), present), False):
                return finish('case_cap')
            if truth is False:
                return finish('complete')
            _add(mask, present, fixed, banned)
        return finish('complete' if save(fixed, banned, None, True) else 'case_cap')
    except ReplayLimit:
        return finish('work_cap')
