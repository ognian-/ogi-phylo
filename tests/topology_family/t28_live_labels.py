"""Measure survival in named intersections and changes in every optional minimal blocker."""
from collections import Counter
from hashlib import sha256
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import read
from b27_block_delta import Stream
from t18_policy import price
from t20_menu import encode
from t28_live_run import ExperimentRun, ACTIONS, REPAIRS, PROPOSALS

LABELS = ('group arm offer stage price count entered persist current_new '
          'blockers added lost new_since_base lost_since_base label')
AUDITS = ('group paths installs physical draws menus inside_joins reverse_joins '
          'projects generated intersection_prices intersection_joins')
HEADERS = {'actions': ACTIONS, 'repairs': REPAIRS, 'labels': LABELS, 'audit': AUDITS}


def measure(run):
    e, g = run.e, run.group
    labels, spells, memo = [], {}, {}
    audit = Counter()
    # Full languages intersect by intersecting the named menus at a shared
    # optimal price. All menus retain the common trigger's complete grammar.
    def overlap(items):
        p = items[0].score
        if any(s.score != p for s in items):
            return 0
        menu = frozenset.intersection(*(run.menu(s) for s in items))
        if menu not in memo:
            q, n, pairs = price(e, menu)
            audit.update(intersection_prices=1, intersection_joins=pairs)
            memo[menu] = q, n
        q, n = memo[menu]
        check(q >= p, 'overlap undercut an optimum')
        return n if q == p else 0

    def blockers(s):
        menu = run.menu(s)
        if menu not in spells:
            # Fresh forward exterior sets and an independent reverse chart.
            stream = Stream(e)
            p, n, factors, names = stream.advance(menu)
            check((p, n) == (s.score, s.count), 'blocker chart drift')
            code = sha256('\n'.join(encode(b) for b in names).encode()).hexdigest()
            spells[menu] = code, frozenset(names)
            audit.update(stream.stats)
        return spells[menu]

    for (arm, offer), path in run.paths.items():
        states = [s for stage, s, k in path]
        _, original = blockers(states[0])
        last = original
        live = 0
        for i, (stage, state, pending) in enumerate(path):
            token, current = blockers(state)
            # Cohort = winners that entered since the immediately preceding
            # stage. Count cohort members that win at EVERY later stage.
            entered = state.count - overlap(states[i-1:i+1]) if i else 0
            persist = overlap(states[i:]) - overlap(states[i-1:]) if i else 0
            check(0 <= persist <= entered, 'incorrect new winner intersection')
            live += persist
            fresh = state.count - overlap([states[0], state])
            labels.append([g, arm, offer, stage, state.score, state.count, entered,
                           persist, fresh, len(current), len(current-last), len(last-current),
                           len(current-original), len(original-current), token])
            last = current
        # The last entrance of a surviving topology is unique, even after a withdrawal.
        check(live + overlap(states) == states[-1].count, 'birth partition mismatch')
    audits = [[g, len(run.paths), len(run.charts), len(run.memo), len(run.proposals), len(spells),
               *(audit[k] for k in ('joins', 'direct_joins', 'projected', 'generated',
                                    'intersection_prices', 'intersection_joins'))]]
    return labels, audits


def group(args):
    root, live, g, audit = args
    run = ExperimentRun(root, live, g, audit)
    run.execute()
    if audit:
        expected = [list(r.values()) for r in read(run.folder / 'draws.tsv')]
        check(expected == [list(map(str, r)) for r in run.proposals], 'sampling replay')
    else:
        table(run.folder / 'draws.tsv', PROPOSALS, run.proposals)
    labels, stats = measure(run)
    return dict(actions=list(run.actions()), repairs=run.repairs, labels=labels, audit=stats)


def collect(pool, root, live, dest, audit):
    jobs = ((root, live, g, audit) for g in range(10))
    groups = list(pool.map(group, jobs))
    for name, header in HEADERS.items():
        combined = [r for result in groups for r in result[name]]
        check(all(len(row) == len(header.split()) for row in combined), 'row length')
        table(dest / f't28-live-{name}.tsv', header, combined)
