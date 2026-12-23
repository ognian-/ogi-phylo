"""Reopen the mandatory-span obstruction with the 34-tip interior free."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit
from b24_distance_shared import cuts


def compare(charts, first, second, cut, witness):
    left, a, _ = charts[first]
    right, b, _ = charts[second]
    check(cut in left & right, 'cut must occur on both sides')
    shared = sorted(a.keys() & b.keys())
    # Relax all equal-span states to one state, and replace the entire
    # disputed interior by a common atom. Any shared exterior survives.
    possible = {u for u in shared if u.bit_count() == 1} | {cut}
    for u in shared:
        if any(v in possible and u ^ v in possible for v in a[u] & b[u]):
            possible.add(u)
    failed = sorted((u for u in (left & right)-possible if u & cut != u),
                    key=lambda u: (u.bit_count(), u))
    root = (1 << 297)-1
    check((root in possible) == (not failed), 'inconsistent collapsed intersection')
    span = failed[0] if failed else 0
    common = sorted(a[span] & b[span]) if span else []
    for v in common:
        check(v not in possible or span ^ v not in possible, 'unexplained conflict')
        witness.append(dict(first=first, second=second, left=f'{v:x}', right=f'{span^v:x}',
                            left_possible=int(v in possible), right_possible=int(span ^ v in possible)))
    return dict(first=first, second=second, cut=f'{cut:x}', relaxed_root=int(root in possible),
                failed_mandatory=len(failed), first_tips=span.bit_count(), first_span=f'{span:x}',
                common_splits=len(common))


def run(out, previous, cut):
    panels = {'A': cuts(previous/'1000-10.tsv'), 'B': cuts(previous/'2000-14.tsv'),
              'anchor': cuts(out/'2000-22.tsv')}
    witness = []
    summary = [compare(panels, first, second, cut, witness)
               for first, second in [('B', 'A'), ('A', 'anchor'), ('B', 'anchor')]]
    emit(out/'cuts.tsv', summary)
    emit(out/'witness.tsv', witness)


if __name__ == '__main__':
    run(Path(argv[1]), Path(argv[2]), int(argv[3], 16))
