"""Join complete covers of cutoff cases without expanding their topologies.

A case names cuts that every topology it covers must display. Its language
here is the set of all binary refinements displaying those cuts. A compatible
union of cases leaves the cutoff open. An empty join excludes the cutoff when
the supplied families cover it.
"""

from dataclasses import dataclass

from forced_block_bounds import ReplayLimit
from split_proof import conflict


@dataclass(frozen=True)
class Case:
    case_id: int
    cuts: tuple[int, ...]


@dataclass(frozen=True)
class Family:
    block_id: int
    cases: tuple[Case, ...]
    complete: bool = True


@dataclass(frozen=True)
class _Row:
    cuts: frozenset[int]
    cases: tuple[tuple[int, int], ...]


class _StateLimit(Exception):
    pass


def _named_cuts(cuts, named, words, work):
    work.take(1 + len(cuts) * words)
    if any(type(cut) is not int or cut <= 0 or cut & ~named or cut == named or
           cut.bit_count() < 2 for cut in cuts):
        raise ValueError('cut is not a proper named clade')
    return frozenset(cuts)


def _crosses(left, right, words, work):
    # Sorting makes the charged short circuit independent of hash iteration.
    work.take(1 + (len(left) * len(left).bit_length() + len(right) * len(right).bit_length()) * words)
    right = sorted(right)
    for a in sorted(left):
        for b in right:
            work.take(words)
            if conflict(a, b):
                return True
    return False


def _retain(rows, candidate, words, work, state_cap):
    """Keep the broader language when one cut requirement is a subset."""
    replaced = []
    for index, row in enumerate(rows):
        work.take(1 + min(len(row.cuts), len(candidate.cuts)) * words)
        if row.cuts <= candidate.cuts:
            return 1
        if candidate.cuts < row.cuts:
            replaced.append(index)
    if len(rows) - len(replaced) == state_cap:
        raise _StateLimit
    if replaced:
        work.take(len(rows))
        replaced = set(replaced)
        rows[:] = [row for index, row in enumerate(rows) if index not in replaced]
    rows.append(candidate)
    return len(replaced)


def join_families(families, required, forbidden, named, work, *, state_cap=10_000, check=None):
    """Return a bounded proof or an open case, with fixed case IDs as provenance.

    ``named`` is the universe without the fixed reference. ``state_cap`` limits
    each of the retained family and joined tables. ``check`` can prove an
    additional exclusion for an entire final cut scope. It receives the sorted
    required and forbidden cuts and the same work meter. Its False result must
    exclude all topologies in that scope satisfying the selected block
    conditions, independently of the retained case IDs. True and None leave
    the scope open. A callback that depends on one network choice would need
    to retain its choice identity in the subsumption relation.
    """
    if type(named) is not int or named <= 0 or type(state_cap) is not int or state_cap < 0:
        raise ValueError('invalid named universe or state cap')
    start = work.left
    words = (named.bit_length() + 63) // 64
    stages = []
    checked = 0

    def report(status, row=None):
        return dict(status=status, complete=status in ('excluded', 'surviving'),
                    excluded=status == 'excluded', work=start - work.left, stages=stages,
                    checked=checked, surviving=None if row is None else
                    dict(cuts=sorted(required | row.cuts), cases=[list(case) for case in sorted(row.cases)]))

    try:
        required = _named_cuts(required, named, words, work)
        forbidden = _named_cuts(forbidden, named, words, work)
        if required & forbidden or _crosses(required, required, words, work):
            return report('excluded')
        work.take(1 + len(families))
        blocks = set()
        for family in families:
            if type(family.block_id) is not int or family.block_id < 0 or family.block_id in blocks:
                raise ValueError('duplicate or invalid block ID')
            blocks.add(family.block_id)
        if any(not family.complete for family in families):
            return report('incomplete_family')
        if state_cap == 0:
            raise _StateLimit

        frontier = [_Row(frozenset(), ())]
        for family in families:
            stage = dict(block=family.block_id, cases=len(family.cases), blocked=0,
                         family_subsumed=0, family_rows=0, attempted=0, crossings=0,
                         join_subsumed=0, joined_rows=0)
            stages.append(stage)
            menu = []
            case_ids = set()
            for case in family.cases:
                work.take()
                if type(case.case_id) is not int or case.case_id < 0 or case.case_id in case_ids:
                    raise ValueError('duplicate or invalid case ID')
                case_ids.add(case.case_id)
                cuts = _named_cuts(case.cuts, named, words, work) - required
                if cuts & forbidden or _crosses(cuts, required, words, work) or _crosses(cuts, cuts, words, work):
                    stage['blocked'] += 1
                    continue
                row = _Row(cuts, ((family.block_id, case.case_id),))
                stage['family_subsumed'] += _retain(menu, row, words, work, state_cap)
                stage['family_rows'] = len(menu)

            joined = []
            for before in frontier:
                for added in menu:
                    work.take(1 + (len(before.cuts) + len(added.cuts)) * words)
                    stage['attempted'] += 1
                    if _crosses(before.cuts, added.cuts, words, work):
                        stage['crossings'] += 1
                        continue
                    work.take(len(before.cases))
                    row = _Row(before.cuts | added.cuts, before.cases + added.cases)
                    stage['join_subsumed'] += _retain(joined, row, words, work, state_cap)
                    stage['joined_rows'] = len(joined)
            if not joined:
                return report('excluded')
            frontier = joined

        if check is None:
            return report('surviving', frontier[0])
        banned = tuple(sorted(forbidden))
        for row in frontier:
            work.take(1 + (len(required) + len(row.cuts)) * words)
            checked += 1
            if check(tuple(sorted(required | row.cuts)), banned, work) is not False:
                return report('surviving', row)
        return report('excluded')
    except ReplayLimit:
        return report('work_cap')
    except _StateLimit:
        return report('state_cap')
