#!/usr/bin/env python3
"""Budgeted proposal ordering on paid typed attachment observations.

The planner sees recipe geometry, available singleton anchors, site support
and a common scout sample. Joint prices remain with the exact evaluator.
"""

import argparse
from collections import Counter, defaultdict, deque
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
import re
import sys


POLICIES = ("geometry", "margin", "direct", "peer", "spectral", "spectral-delta")
BASIS_FIELDS = ("owner_sha256", "reference_sha256", "observations_sha256")
ROW_FIELDS = frozenset(("id", "cut", "inside", "exterior", "tile", "cost", "geometry_rank",
                        "additive", "support"))


def number(value, name, minimum=0, upper=1 << 63):
    if type(value) is not int or not minimum <= value < upper:
        raise ValueError(f"invalid {name}")
    return value


def identifier(value, name):
    if not isinstance(value, str) or not value:
        raise ValueError(f"missing {name}")
    return value


def basis_record(basis):
    if set(basis) != set(BASIS_FIELDS) or any(
        not isinstance(basis[k], str) or not re.fullmatch(r"[0-9a-f]{64}", basis[k])
        for k in BASIS_FIELDS
    ):
        raise ValueError("need fixed owner, original reference and observation SHA-256 pins")
    return {k: basis[k] for k in BASIS_FIELDS}


def signed_contact(m0, m1, s0, s1, weight=1):
    """Positive weighted mixed term lowers the exact four-arm compound price."""
    masks = (m0, m1, s0, s1)
    if any(type(mask) is not int or not 0 < mask <= 15 for mask in masks):
        raise ValueError("attachment contacts require nonempty four-state masks")
    weight = number(weight, "column weight", 1)
    return weight * (int(not (m1 & s0)) + int(not (m0 & s1)) -
                     int(not (m0 & s0)) - int(not (m1 & s1)))


def aligned_signed_delta(before, after, *, before_basis, after_basis):
    """Compare paid terms on caller-aligned legal four-arm cells.

    Keys are (typed cut, inside recipe, exterior recipe, original column).
    Values are (column weight, weighted signed term). Caller must establish
    that a key denotes the same attachment and legal actions in both owners.
    Unmeasured coordinates and changed weights stay separate.
    """
    left, right = basis_record(before_basis), basis_record(after_basis)
    if any(left[k] != right[k] for k in ("reference_sha256", "observations_sha256")):
        raise ValueError("before and after original observation bases differ")
    for values in (before, after):
        for (cut, inside, exterior, site), (weight, benefit) in values.items():
            identifier(cut, "typed cut")
            identifier(inside, "inside recipe")
            identifier(exterior, "exterior recipe")
            number(site, "original column")
            number(weight, "column weight", 1)
            if type(benefit) is not int or abs(benefit) > 2 * weight:
                raise ValueError("invalid weighted mixed term")
    common, reweighted = [], []
    for coordinate in sorted(before.keys() & after.keys()):
        old_weight, old = before[coordinate]
        new_weight, new = after[coordinate]
        row = {"coordinate": coordinate, "before": old, "after": new}
        if old_weight == new_weight:
            common.append(dict(row, weight=old_weight, delta=new-old))
        else:
            reweighted.append(dict(row, before_weight=old_weight, after_weight=new_weight))
    return {"before_basis": left, "after_basis": right, "matched": common,
            "before_only": sorted(before.keys()-after.keys()),
            "after_only": sorted(after.keys()-before.keys()), "reweighted": reweighted}


@dataclass(frozen=True)
class _Candidate:
    id: str
    cut: str
    inside: str
    exterior: str
    tile: str
    cost: int
    geometry_rank: int
    additive: int | None
    support: dict | None
    support_complete: bool

    def arms(self):
        return (("inside", self.inside), ("exterior", self.exterior))


def _candidate(row, weights):
    keys = set(row)
    if not ROW_FIELDS <= keys or keys - ROW_FIELDS - {"support_complete"}:
        raise ValueError("candidate fields must be the declared pre-quote recipe features")
    ids = [identifier(row[key], key) for key in ("id", "cut", "inside", "exterior", "tile")]
    known = row["support"]
    complete = row.get("support_complete", known is not None)
    if type(complete) is not bool or complete and known is None:
        raise ValueError("invalid support completeness")
    support = {} if known is not None else None
    if known is not None:
        for site, weight in known:
            site = number(site, "original column")
            weight = number(weight, "column weight", 1)
            if site in support or weights.setdefault(site, weight) != weight:
                raise ValueError("duplicated original column or inconsistent column weight")
            support[site] = weight
        support = dict(sorted(support.items()))
    additive = row["additive"]
    if additive is not None:
        # An additive extrapolation from exact singletons can be negative.
        additive = number(additive, "additive price", -(1 << 63))
    return _Candidate(*ids, number(row["cost"], "quote work", 1), number(
        row["geometry_rank"], "geometry rank"), additive, support, complete)


def _observations(scouts, candidates):
    observed = {}
    for identity, values in scouts.items():
        if identity not in candidates:
            raise ValueError("scout names an unknown candidate")
        row = candidates[identity]
        visits = {}
        for site, benefit in values.items():
            if isinstance(site, str):
                if not site.isascii() or not site.isdecimal() or len(site) > 19:
                    raise ValueError("invalid scout column")
                site = int(site)
            site = number(site, "original column")
            if row.support is None or site not in row.support or site in visits:
                raise ValueError("scout column is duplicated or outside declared support")
            if type(benefit) is not int or abs(benefit) > 2 * row.support[site]:
                raise ValueError("scout benefit exceeds the weighted four-arm range")
            visits[site] = benefit
        observed[identity] = dict(sorted(visits.items()))
    return observed


def _spectral_field(visits):
    """One internal normalized hop followed by a typed boundary readout.

    Each face has an inside and an exterior arm. On observed faces B is
    their unsigned incidence and D the two arm degrees. The internal hop
    K = B D^-1 B^T / 2 is symmetric, PSD and row-stochastic. A query hop
    reads only its touched paid arms. Neither step crosses a cut or column.
    """
    totals = defaultdict(float)
    degrees = Counter()
    for arms, value in visits:
        for arm in arms:
            totals[arm] += value
            degrees[arm] += 1
    peer = {arm: value / degrees[arm] for arm, value in totals.items()}
    smoothed = dict.fromkeys(peer, 0.0)
    for arms, _ in visits:
        averaged = sum(peer[arm] for arm in arms) / 2
        for arm in arms:
            smoothed[arm] += averaged
    spectral = {arm: value / degrees[arm] for arm, value in smoothed.items()}
    return peer, spectral, degrees


def _predictions(candidates, observed, *, extrapolate=True):
    channels = defaultdict(list)
    for row in candidates.values():
        for site, value in observed.get(row.id, {}).items():
            channels[row.cut, site].append((row.arms(), value / row.support[site]))
    fields = {key: _spectral_field(visits) for key, visits in channels.items()}
    result = {}
    for row in candidates.values():
        own = observed.get(row.id, {})
        support = row.support or {}
        own_weight = sum(support[site] for site in own)
        measured = sum(own.values())
        fallback = measured / own_weight if extrapolate and own_weight else 0.0
        predicted = {"direct": float(measured), "peer": float(measured), "spectral": float(measured)}
        inferred_sites = 0
        for site, weight in support.items():
            if site in own:
                continue
            predicted["direct"] += weight * fallback
            peer, spectral, degrees = fields.get((row.cut, site), ({}, {}, {}))
            arms = [arm for arm in row.arms() if arm in peer]
            if not arms:
                predicted["peer"] += weight * fallback
                predicted["spectral"] += weight * fallback
                continue
            inferred_sites += 1
            # A concrete action pair occurs once per cut. Distinct missing
            # faces cannot share both arms with an individual paid face.
            count = sum(degrees[arm] for arm in arms)
            predicted["peer"] += weight * sum(peer[arm] * degrees[arm] for arm in arms) / count
            predicted["spectral"] += weight * sum(spectral[arm] for arm in arms) / len(arms)
        result[row.id] = {"mixed_forecasts": predicted, "paid_sites": len(own),
                          "inferred_sites": inferred_sites, "support_sites": len(support) if (
                              row.support is not None) else None,
                          "support_complete": row.support_complete,
                          "unmeasured_sites": len(support)-len(own)-inferred_sites if (
                              row.support is not None) else None,
                          "has_local_evidence": bool(own or inferred_sites)}
    return result, len(fields)


def _digest(seed, purpose, value):
    return sha256(json.dumps([seed, purpose, value], separators=(",", ":")).encode()).digest()


def _priority(row, evidence, target, policy):
    if policy == "geometry":
        return row.geometry_rank, row.cost
    use_delta = policy == "spectral-delta"
    mixed = evidence["mixed_forecasts"].get("spectral" if use_delta else policy, 0.0)
    delta = max(0.0, evidence["delta_forecasts"]["spectral"]) / row.cost if use_delta else 0.0
    if row.additive is None:
        # A positive signed signal can order exploration. Its scale does
        # not stand in for a missing whole-score anchor.
        return 1, -max(0.0, mixed) / row.cost, -delta, row.geometry_rank, row.cost
    margin = target - row.additive + mixed
    if margin > 0:
        return 0, -margin / row.cost, -delta, row.cost, row.geometry_rank
    return 1, -margin, -delta, row.cost, row.geometry_rank


def _tiles(ranked, forecasts, observed, target, policy):
    result = {}
    for row in ranked:
        key = row.cut, row.tile
        if key not in result:
            result[key] = {
                "cut": row.cut, "family": row.tile, "preferred_id": row.id, "preferred_work": row.cost,
                "preferred_priority": _priority(row, forecasts[row.id], target, policy),
                "candidate_count": 0, "scouted_candidates": 0, "evidence_candidates": 0,
            }
        tile = result[key]
        tile["candidate_count"] += 1
        tile["scouted_candidates"] += bool(observed.get(row.id))
        tile["evidence_candidates"] += forecasts[row.id]["has_local_evidence"]
    return list(result.values())


def _reserve_order(candidates, forecasts, observed, seed):
    by_tile = defaultdict(list)
    for row in candidates.values():
        own = observed.get(row.id, {})
        evidence = forecasts[row.id]
        quiet = not evidence["has_local_evidence"] or bool(own and not any(own.values()))
        narrow = row.support is not None and len(row.support) <= 1
        by_tile[row.cut, row.tile].append((not (quiet or narrow), _digest(seed, "reserve row", row.id), row))
    for rows in by_tile.values():
        rows.sort(key=lambda item: item[:2])
    keys = sorted(by_tile, key=lambda tile: (by_tile[tile][0][0], _digest(seed, "reserve tile", tile)))
    # A fresh tile receives a protected slot before a second slot can go
    # to an already opened tile.
    pending = deque(iter(by_tile[tile]) for tile in keys)
    while pending:
        rows = pending.popleft()
        first = next(rows, None)
        if first is not None:
            yield first[2]
            pending.append(rows)


def _transition_fields(transition, basis, candidates, observed, max_cells):
    before = basis_record(transition["before_basis"])
    after = basis_record(transition["after_basis"])
    if after != basis or any(before[k] != basis[k] for k in ("observations_sha256", "reference_sha256")):
        raise ValueError("transition is not on the current original observation basis")
    left, right = {}, {}
    if sum(len(transition[key]) for key in ("matched", "reweighted", "before_only", "after_only")) > max_cells:
        raise ValueError("transition cell cap exhausted")
    for row in transition["matched"]:
        coordinate = tuple(row["coordinate"])
        if coordinate in left or row["delta"] != row["after"] - row["before"]:
            raise ValueError("duplicated or inconsistent matched signed delta")
        left[coordinate] = (row["weight"], row["before"])
        right[coordinate] = (row["weight"], row["after"])
    for row in transition["reweighted"]:
        coordinate = tuple(row["coordinate"])
        if coordinate in left or row["before_weight"] == row["after_weight"]:
            raise ValueError("duplicated or inconsistent reweighted contact")
        left[coordinate] = (row["before_weight"], row["before"])
        right[coordinate] = (row["after_weight"], row["after"])
    for side, key in ((left, "before_only"), (right, "after_only")):
        for raw in transition[key]:
            coordinate = tuple(raw)
            if coordinate in left or coordinate in right:
                raise ValueError("one-sided contact overlaps a matched or another one-sided contact")
            side[coordinate] = (1, 0)  # A placeholder used only to validate identity, never to fit the field.
    aligned = aligned_signed_delta(left, right, before_basis=before, after_basis=after)
    by_pair = {(row.cut, row.inside, row.exterior): row for row in candidates.values()}
    measured = defaultdict(dict)
    ignored = 0
    for cell in aligned["matched"]:
        cut, inside, exterior, site = cell["coordinate"]
        row = by_pair.get((cut, inside, exterior))
        if row is None:
            ignored += 1
            continue
        if (row.support is None or row.support.get(site) != cell["weight"] or
                observed.get(row.id, {}).get(site) != cell["after"]):
            raise ValueError("matched after contact is not in the current paid scout set")
        measured[row.id][site] = cell["delta"]
    details = _predictions(candidates, measured, extrapolate=False)
    return details, dict(aligned, matched_outside_slate=ignored, matched_scout_cells=sum(map(len, measured.values())))


def prioritize(candidates, scouts, *, basis, target, seed, work_cap, max_candidates, policy,
               reserve_fraction=0.25, max_cells=1_000_000, eligible_ids=None, transition=None):
    """Return a frozen queue and cut/family priorities without reading joint labels.

    'additive' is Q10 + Q01 - Q00, or null before singleton acquisition.
    'support' is [(original column, weight), ...], or null when unmeasured.
    'support_complete=False' declares only a fixed bounded scout basis.
    Scouts map candidate IDs to paid original-column signed terms. The caller
    charges scout acquisition separately and exactly prices every selected row.
    In spectral-delta mode current gain stays first. A positive estimate of
    aligned signed change per unit work breaks ties without changing prices.
    """
    basis = basis_record(basis)
    target = number(target, "score target")
    seed = number(seed, "seed", upper=1 << 64)
    available = number(work_cap, "work cap")
    maximum = number(max_candidates, "candidate cap")
    max_cells = number(max_cells, "profile cell cap", 1)
    if policy not in POLICIES:
        raise ValueError("unknown proposal policy")
    if type(reserve_fraction) not in (float, int) or not 0 <= reserve_fraction <= 1:
        raise ValueError("reserve fraction outside [0, 1]")
    by_id, pairs, weights = {}, set(), {}
    support_cells = 0
    for data in candidates:
        known = data.get("support")
        support_cells += len(known) if known is not None else 0
        if support_cells + len(by_id) + 1 > max_cells:
            raise ValueError("profile cell cap exhausted")
        row = _candidate(data, weights)
        pair = row.cut, row.inside, row.exterior
        if row.id in by_id or pair in pairs:
            raise ValueError("duplicated candidate identity or concrete typed pair")
        by_id[row.id] = row
        pairs.add(pair)
    by_id = dict(sorted(by_id.items()))
    eligible = set(by_id) if eligible_ids is None else set(eligible_ids)
    if not eligible <= by_id.keys():
        raise ValueError("quote eligibility names an unknown candidate")
    quotable = {key: row for key, row in by_id.items() if key in eligible}
    observed = _observations(scouts, by_id)
    forecasts, channels = _predictions(by_id, observed)
    transition_summary = None
    if policy == "spectral-delta" and transition is None:
        raise ValueError("spectral-delta requires aligned paid before/after contacts")
    if transition is not None:
        (changes, delta_channels), transition_summary = _transition_fields(
            transition, basis, by_id, observed, max_cells)
        transition_summary["channels"] = delta_channels
        for key, old in changes.items():
            forecasts[key]["delta_forecasts"] = old["mixed_forecasts"]
            forecasts[key]["delta_measured_sites"] = old["paid_sites"]
            forecasts[key]["delta_inferred_sites"] = old["inferred_sites"]
    ranks = sorted(quotable.values(), key=lambda row: (
        _priority(row, forecasts[row.id], target, policy), _digest(seed, "rank tie", row.id)
    ))
    tiles = _tiles(ranks, forecasts, observed, target, policy)
    chosen, selected = set(), []
    used = 0

    def buy(order, allowed, lane, limit):
        nonlocal used
        if allowed == 0 or len(selected) == limit:
            return 0
        lane_spent = 0
        for row in order:
            if len(selected) == limit:
                break
            if row.id in chosen or row.cost > allowed - lane_spent:
                continue
            chosen.add(row.id)
            estimate = forecasts[row.id]
            selected.append({"id": row.id, "cut": row.cut, "family": row.tile, "lane": lane,
                             "cost": row.cost, "additive": row.additive, **estimate})
            lane_spent += row.cost
            used += row.cost
        return lane_spent

    numerator, denominator = reserve_fraction.as_integer_ratio()
    reserved = available * numerator // denominator
    protected_slots = maximum * numerator // denominator
    if reserve_fraction and maximum:
        protected_slots = min(maximum, max(1, protected_slots))
    protected_work = buy(_reserve_order(quotable, forecasts, observed, seed), reserved, "protected", protected_slots)
    buy(ranks, available-used, policy, maximum)
    return {
        "format": "larch3.grammar_spectral_rank.v1", "basis": basis,
        "policy": policy, "target": target, "work_cap": available,
        "quote_work": used, "protected_quote_work": protected_work,
        "protected_work_cap": reserved, "protected_candidate_cap": protected_slots,
        "ordered_ids": [row["id"] for row in selected], "selected": selected, "tiles": tiles,
        "transition": transition_summary,
        "coverage": {
            "candidates": len(by_id), "quotable_candidates": len(quotable), "support_cells": support_cells,
            "scout_cells": sum(map(len, observed.values())), "typed_column_channels": channels,
            "unprofiled_candidates": sum(row.support is None for row in by_id.values()),
            "partially_profiled_candidates": sum(row.support is not None and not row.support_complete
                                                 for row in by_id.values()),
            "without_local_evidence": sum(not x["has_local_evidence"] for x in forecasts.values()),
            "isolated_tiles": sum(not x["evidence_candidates"] for x in tiles),
            "imputed_sites": sum(x["inferred_sites"] for x in forecasts.values()),
        }
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("packet", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        plan = prioritize(**json.loads(args.packet.read_bytes()))
        with args.output.open("x") as out:
            json.dump(plan, out, indent=2, allow_nan=False)
            out.write("\n")
    except (KeyError, OSError, TypeError, ValueError) as failure:
        print(f"grammar_spectral_rank: {failure}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
