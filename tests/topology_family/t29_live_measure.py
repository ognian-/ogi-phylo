"""Independent observation of released payments, genuinely new rules and T29 winner changes."""
from a15_founder import check, table
from t18_policy import price
from t28_live_labels import measure, HEADERS
from t28_live_open import Surface
from t29_live_run import Run
from t29_live_open import save, GROUPS

RAW = ['t29-live-' + stem + '.tsv' for stem in (*HEADERS, 'effects', 'grants')]


def grants(run):
    for (arm, offer), path in run.paths.items():
        prev = None
        for stage, state, pending in path:
            if stage.startswith('grant'):
                source, p, j, donor, q = state.details
                gained = run.menu(state) - run.menu(prev)
                released = prev.held & ~state.held
                check(state.fresh == len(gained) and state.released >= released.bit_count(),
                      'new grammar or paid occupancy mismatch')
                yield dict(group=run.group, arm=arm, offer=offer, stage=stage, source=source,
                           donor=donor, unchanged=int(source == donor), fresh=len(gained),
                           freed=released.bit_count(), inherited=state.released-released.bit_count(),
                           held=state.held.bit_count(), released_mask=format(released, 'x'),
                           price=state.score, count=state.count)
            prev = state


def effects(run):
    """Hold the installed grammar fixed except for the literal fresh grant.
    Mark the already installed early rights as compulsory. Additional bank
    budget is varied independently of which productions the donor introduced.
    """
    for row in run.offers:
        name = row['name']
        path = run.paths['refill', name]
        states = {stage: state for stage, state, _ in path}
        x, y = states['install'], states['grant1']
        actual, final = states['repair'], states['grant2']
        k = (x.held & ~y.held).bit_count()
        predicted = int(row['released'])
        room = 5-x.held.bit_count()
        old, fresh = run.menu(x), run.menu(y)
        check(old <= fresh and len(fresh-old) == y.fresh, 'bad grant decomposition')
        state = dict(group=run.group, name=name, matched=row['matched'], direct=row['direct'],
                     pair=row['pair'], unchanged=int(y.details[0] == y.details[3]),
                     fresh=y.fresh, freed=k, inherited=y.released-k,
                     predicted_freed=predicted, predicted_price=row['price'],
                     predicted_count=row['count'])
        bills = 0
        for menu, arms in [(old, ('neither', 'release')), (fresh, ('addition', 'both'))]:
            s = Surface(run.e, menu, run.bank, run.flags, 5)
            if menu == old:
                v = s.value(s.fix(cap=room+predicted))
                check(v == (int(row['price']), int(row['count'])), 'forecast replay')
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
            check(k == predicted and y.fresh == 0, 'unchanged donor changed grammar')
        state.update(final_price=final.score, final_count=final.count, audit_units=bills)
        yield state


def collect(root, live, dest, audit=False):
    results = {k: [] for k in HEADERS}
    components, offers = [], []
    for g in range(GROUPS):
        run = Run(root, live, g, audit)
        run.execute()
        labels, stats = measure(run)
        results['actions'].extend(run.actions())
        results['labels'].extend(labels)
        results['repairs'].extend(run.repairs)
        results['audit'].extend(stats)
        components.extend(grants(run))
        offers.extend(effects(run))
    for k, body in results.items():
        check(all(len(x) == len(HEADERS[k].split()) for x in body), 'unexpected field count')
        table(dest / f't29-live-{k}.tsv', HEADERS[k], body)
    save(dest / 't29-live-grants.tsv', components)
    save(dest / 't29-live-effects.tsv', offers)
