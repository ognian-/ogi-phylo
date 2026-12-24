"""Observe T30 payment changes, literal grant contents and winner survival."""
from a15_founder import check, table
from t18_policy import price
from t28_live_labels import HEADERS, measure
from t28_live_open import Surface
from t29_live_measure import grants
from t30_forecast import LANES, REPLICATES
from t30_live_open import GROUPS, save
from t30_live_run import Run

RAW = ['t30-live-' + stem + '.tsv' for stem in (*HEADERS, 'effects', 'grants')]


def effects(run):
    """Profile occupancy separately from the grant's new grammar."""
    for row in run.offers:
        if int(row['replicate']) != run.rep:
            continue
        name = row['name']
        path = run.paths['refill', name]
        states = {stage: state for stage, state, _ in path}
        x, y = states['install'], states['grant1']
        actual, final = states['repair'], states['grant2']
        k = (x.held & ~y.held).bit_count()
        room = 5-x.held.bit_count()
        old, fresh = run.menu(x), run.menu(y)
        check(old <= fresh and len(fresh-old) == y.fresh, 'bad grant decomposition')
        state = dict(group=run.group, lane=run.lane, replicate=run.rep, name=name,
                     selected=row['selected'], unchanged=int(y.details[0] == y.details[3]),
                     fresh=y.fresh, freed=k, inherited=y.released-k,
                     predicted=row['released'], predicted_mask=row['used'],
                     actual_mask=format(x.held & ~y.held, 'x'))
        bills = 0
        for menu, arms in [(old, ('neither', 'release')), (fresh, ('addition', 'both'))]:
            s = Surface(run.e, menu, run.bank, run.flags, 5)
            for label, budget in zip(arms, (room, room+k), strict=True):
                z = s.fix(cap=budget)
                answer = s.value(z)
                check(answer == price(run.e, menu | s.decode(z))[:2], 'component witness')
                state[label+'_price'], state[label+'_count'] = answer
                if label == 'both':
                    check(answer == (actual.score, actual.count) and z == actual.bought,
                          'independent refill check')
            bills += s.tariff()
        if state['unchanged']:
            check(state['actual_mask'] == row['used'] and y.fresh == 0, 'unchanged donor drift')
        state.update(final_price=final.score, final_count=final.count, audit_units=bills)
        yield state


def collect(root, live, dest, audit=False):
    results = {k: [] for k in HEADERS}
    components, offers = [], []
    for g in range(GROUPS):
        for lane in range(LANES):
            run = Run(root, live, g, lane, audit)
            for rep in range(REPLICATES):
                counts = len(run.charts), len(run.memo), len(run.proposals)
                run.execute(rep)
                labels, stats = measure(run)
                # The lane memo survives the replicate boundary. Count each
                # physical job only once here and charge each use in actions.
                for i, count in enumerate(counts, 2):
                    stats[0][i] -= count
                for k, body in [('actions', run.actions()), ('labels', labels),
                                ('repairs', run.repairs), ('audit', stats)]:
                    results[k].extend([r[0], lane, rep, *r[1:]] for r in body)
                components.extend(dict(lane=lane, replicate=rep, **row) for row in grants(run))
                offers.extend(effects(run))
            run.finish()
    for k, body in results.items():
        fields = HEADERS[k].replace('group ', 'group lane replicate ')
        check(all(len(x) == len(fields.split()) for x in body), 'unexpected field count')
        table(dest / f't30-live-{k}.tsv', fields, body)
    save(dest / 't30-live-grants.tsv', components)
    save(dest / 't30-live-effects.tsv', offers)
