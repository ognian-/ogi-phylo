"""Bounded pure refinements of a checked TREE over its original columns."""

from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from time import monotonic

from . import worker
from .adaptive_pairs import BASES, Limit, Meter, Tree, emit, verify_tree


SUBSETS = tuple(sorted(range(1, 16), key=lambda mask: (mask.bit_count(), mask)))
HITS = {state: sum(1 << mask for mask in SUBSETS if mask & state) for state in SUBSETS}


@lru_cache(maxsize=32768)
def fitting_sets(need):
    """Return the minimum hitting-set size, union, and complete minimizers."""
    width, possible, fitting = 5, 0, []
    for states in SUBSETS:
        if states.bit_count() > width:
            break
        if need & ~HITS[states] == 0:
            width = states.bit_count()
            possible |= states
            fitting.append(states)
    return width, possible, tuple(fitting)


def pure_floor(children, order, profiles, reference, meter):
    # Each child contributes its minimum plus one for a boundary state outside
    # its minimum mask. A pure connector spends one change per extra state in
    # a minimum set meeting all those masks. Different columns may pick
    # different connectors, so the sum is a lower bound for one common TREE.
    root = children[order[0]][0]
    cost = Counter()
    for node in reversed(order[1:]):
        kids = children[node]
        if not kids:
            continue
        counts, groups = Counter(), defaultdict(int)
        for child in kids:
            row = profiles[child]
            meter.add("pure_child_terms", 1 + len(row))
            for site, mask in row.items():
                counts[site] += 1
                groups[site] |= 1 << mask
        meter.add("pure_state_sets", len(groups))
        reply = {}
        for site, required in groups.items():
            ref = reference[site]
            if counts[site] < len(kids):
                required |= 1 << ref
            width, mask, _ = fitting_sets(required)
            if width > 1:
                cost[site] += width - 1
            if mask != ref:
                reply[site] = mask
        profiles[node] = reply
    meter.add("pure_root_terms", len(profiles[root]))
    for site, mask in profiles[root].items():
        if not mask & reference[site]:
            cost[site] += 1
    return cost


def pure_groups(children, profiles, root, site, ref, meter):
    groups = {}
    requests = [(root, ref)]
    while requests:
        node, parent = requests.pop()
        kids = children[node]
        meter.add("pure_traceback", 1 + len(kids))
        if not kids:
            continue
        masks = [profiles[child].get(site, ref) for child in kids]
        if len(kids) <= 2:
            state = max(BASES, key=lambda s: (sum(bool(mask & s) for mask in masks) + (s == parent),
                                               s == parent))
            requests.extend((child, state) for child in kids)
            continue
        _, _, fittings = fitting_sets(sum(1 << mask for mask in set(masks)))
        cover = next((states for states in fittings if states & parent), fittings[0])
        preference = sorted((s for s in BASES if cover & s), key=lambda s: (s != parent, s != ref, s))
        by_state = defaultdict(list)
        for child, mask in zip(kids, masks, strict=True):
            state = next(s for s in preference if s & mask)
            by_state[state].append(child)
            requests.append((child, state))
        parts = {frozenset(row) for row in by_state.values() if 1 < len(row) < len(kids)}
        if parts:
            groups[node] = parts
    return groups


def include(groups, recipe):
    for node, new in recipe.items():
        if any(a & b and not (a <= b or b <= a) for a in new for b in groups.get(node, ())):
            return False
    for node, parts in recipe.items():
        groups.setdefault(node, set()).update(parts)
    return True


def proposals(children, groups):
    for node, sections in sorted(groups.items()):
        ordered = sorted(sections, key=lambda group: (len(group), sorted(group)))
        rows = {group: [] for group in ordered}
        root = []
        for section in ordered:
            containing = next((other for other in ordered if section < other), None)
            (root if containing is None else rows[containing]).append(rows[section])
        for child in children[node]:
            containing = next((section for section in ordered if child in section), None)
            (root if containing is None else rows[containing]).append(child)
        yield {"carrier": node, "released": (), "shape": root}


def produce_pure(binary, witness, directory, *, cpus, seconds, memory_bytes, work_limit,
                 verify_memory_bytes=None):
    """Return an owned checked TREE, a closed pure floor, or a scoped stop."""
    started = monotonic()
    out = Path(directory).resolve()
    out.mkdir(parents=True, exist_ok=True)
    witness = worker.pin(witness) if not isinstance(witness, dict) else witness
    meter = Meter(work_limit, started + seconds, memory_bytes)
    row = {"operator": "pure", "basis": witness, "status": "complete", "stop": None, "offers": []}
    groups = {}
    try:
        tree = Tree(witness, meter)
        check_work = meter.spent
        children, order, reference = tree.children, tree.order, tree.reference
        profiles = {node: row for node, (_, row) in tree.site_profiles.items()}
        old = tree.original_costs
        row.update(incumbent=tree.total, actual_UA=tree.actual_ua,
                   original_columns=len(reference), named_observations=len(tree.originals),
                   polytomies=sum(len(kids) > 2 for kids in children.values()))
        floor = pure_floor(children, order, profiles, reference, meter)
        if any(floor[site] > old[site] for site in floor):
            raise ValueError("pure floor exceeds the checked input assignment")
        open_sites = sorted((site for site in old if floor[site] < old[site]),
                            key=lambda site: (floor[site] - old[site], site))
        row.update(independent_lower=sum(floor.values()), open_originals=len(open_sites))
        chosen = []
        traced = 0
        for site in open_sites:
            # One traceback walks the fixed tree. Once there is a usable
            # proposal, reserve enough work and time to check it first.
            if groups and (meter.work - meter.spent < 2 * len(order) + 2 * check_work or
                           monotonic() - started > seconds * 0.65):
                break
            recipe = pure_groups(children, profiles, tree.root, site, reference[site], meter)
            traced += 1
            if recipe and include(groups, recipe):
                chosen.append(site + 1)
        row.update(traced_originals=traced, chosen_originals=chosen, groups=sum(map(len, groups.values())))
        if groups:
            candidate = out / "pure-candidate.pb"
            emit(tree, proposals(children, groups), candidate)
            left = meter.deadline - monotonic()
            if left <= 0:
                raise Limit("time_cap")
            check_memory = memory_bytes if verify_memory_bytes is None else verify_memory_bytes
            check = verify_tree(binary, candidate, out / "verify", cpus=cpus, seconds=left,
                                memory_bytes=check_memory)
            row["verification"] = check.get("receipt")
            if check.get("status") != "complete":
                row.update(status="incomplete", stop="verification_" + check["status"])
            elif check["score"]["TOTAL"] < row["incumbent"]:
                verified = Tree(check["witness"], meter)
                if not tree.compatible(verified) or (verified.total, verified.actual_ua) != (
                        check["score"]["TOTAL"], check["score"]["actual_UA"]):
                    raise ValueError("verified pure refinement changed its named input or score")
                row["offers"].append({"witness": check["witness"], "score": check["score"], "verified": True,
                                      "verification": check["receipt"], "generator": {"producer": "pure_refinement"}})
                row["stop"] = "verified_strict_refinement"
            else:
                row.update(status="incomplete", stop="candidate_did_not_realize_pure_gain")
        elif open_sites:
            row.update(status="incomplete", stop="open_floor_without_constructed_refinement")
        else:
            row["stop"] = "pure_floor_closed"
    except Limit as error:
        row.update(status="incomplete", stop=str(error))
    except RecursionError:
        row.update(status="incomplete", stop="layout_depth_limit")
    except (KeyError, ValueError, MemoryError) as error:
        row.update(status="refused", stop="input_or_memory", error=str(error))
    row.update(work=meter.spent, operations=dict(meter.operations),
               work_limit=work_limit, elapsed_s=monotonic() - started)
    worker.write(out / "PRODUCER.json", row)
    return row
