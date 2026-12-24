"""Observe T31 payment changes, literal grant contents and winner survival."""
from a15_founder import check, table
from t30_live_measure import effects
from t28_live_labels import HEADERS, measure
from t29_live_measure import grants
from t31_forecast import LANES, REPLICATES
from t31_live_open import GROUPS, save
from t31_live_run import Run

RAW = ['t31-live-' + stem + '.tsv' for stem in (*HEADERS, 'effects', 'grants')]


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
        table(dest / f't31-live-{k}.tsv', fields, body)
    save(dest / 't31-live-grants.tsv', components)
    save(dest / 't31-live-effects.tsv', offers)
