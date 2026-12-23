"""Aggregate exact second-policy contrasts, keeping the exploratory controls separate."""
from collections import Counter
from pathlib import Path
import sys
from a19_repack import check, records, table
from a20_allpairs import key
from a24_portfolio import ARMS


def summarize(root):
    parents = list(records(root/'d10-by-root.tsv'))
    gates = list(records(root/'d10-gate.tsv'))
    menu = {key(r) for r in parents}
    check([key(r) for r in parents]==[key(r) for r in gates] and len(menu)==len(gates),'gate population')
    arms = [*ARMS,'predicted','oracle','pooled','free','gated','trimmed','retained']
    boxes = sorted({k[0] for k in menu})
    scores = {}
    agreement = {}
    for trial in records(root/'trials-second.tsv'):
        identity = key(trial),trial['absent']
        check(agreement.setdefault(identity,trial['strict'])==trial['strict'],'contradictory duplicate')
    for p,g in zip(parents,gates,strict=True):
        check(p['before']==g['before'],'different incoming mass')
        merged = {**p,**g,'retained':min(int(p['pooled']),int(g['trimmed']))}
        scores[key(p)] = {a:int(merged[a]) for a in ['before',*arms]}
    baseline = sum(r['before'] for r in scores.values())
    stats = []
    for arm in arms:
        totals = Counter()
        for k,r in scores.items():
            totals[k[0]] += r[arm]
        vals = [r[arm]-r['predicted'] for r in scores.values()]
        check(0<=sum(totals.values())<=baseline,'bound mismatch')
        stats.append((arm,len(vals),sum(r['chosen']==arm for r in parents),
                      sum(x>0 for x in vals),sum(x==0 for x in vals),sum(x<0 for x in vals),
                      len(boxes),sum(sum(r[arm]-r['predicted'] for k,r in scores.items() if k[0]!=b)>0
                                     for b in boxes),baseline,sum(totals.values())))
    table(root/'d10-contrasts.tsv','arm roots selected predicted_win tie predicted_loss '
          'boxes predicted_win_omit_one before after',stats)
    print('distinct trials',len(agreement),'of',len(gates)*len(ARMS))


if __name__ == '__main__':
    summarize(Path(sys.argv[1]))
