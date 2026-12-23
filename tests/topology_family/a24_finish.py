"""Install only the newly priced restrictions. Preserve every untouched predicate."""
from collections import Counter
from pathlib import Path
import sys
from a19_binary import independent
from a19_repack import check, records, table
from a20_allpairs import key
from a23_assemble import PATH, describe
from a23_overlay import FILTER, read_polynomials, restrict
from a23_priority import load, save
from a24_refresh import LIMIT
from a24_search import rank


def run(root):
    base = load(root,'core')
    changes = {key(r):r for r in records(root/'d10-refresh.tsv')}
    check(list(changes)==rank(base)[:LIMIT],'stale restart')
    extra = read_polynomials(root/'refresh-filter.tsv')
    replaced = set()
    final = dict(base)
    for k,r in changes.items():
        v,origin,child,_,before = base[k]
        m = int(r['after'])
        check(before==int(r['before']) and 0<=m<=before,'invalid restart')
        if m<before:
            replaced.add(k)
            if not m:
                del final[k]
            else:
                check(independent(297,*v[:2])==v[2] and m==restrict(v,extra[k]),'wrong restart mass')
                final[k]=v,origin,child,k,m
    check(extra.keys()==replaced&final.keys(),'foreign restriction')
    save(root,16,final)
    def terms():
        for r in records(root/'core-filter.tsv',FILTER.split()):
            if key(r) not in replaced:
                yield tuple(r.values())
        for r in records(root/'refresh-filter.tsv',FILTER.split()):
            yield tuple(r.values())
    table(root/'filters.tsv',FILTER,terms())
    actual = read_polynomials(root/'filters.tsv')
    old = read_polynomials(root/'core-filter.tsv')
    check(actual==({k:v for k,v in old.items() if k not in replaced}|extra),'missing restriction')
    check(load(root,16)==final and actual.keys()=={k for k,v in final.items() if v[-2]},'bad signed output')

    steps = [tuple(r.values()) for r in records(root/'core-frontier.tsv',PATH.split())]
    check(steps[-1]==tuple(map(str,describe('higher',base))),'lost primary scope')
    steps.append(describe('refresh',final))
    table(root/'d10-frontier.tsv',PATH,steps)
    work = [tuple(r.values()) for r in records(root/'core-work.tsv')]
    scores = list(changes.values())
    work.append(('refresh',len(scores),*(sum(int(r[field]) for r in scores)
                                        for field in ('queries','strict','pivots'))))
    table(root/'d10-work.tsv','stage roots trials strict pivots',work)
    grouped, raw, sizes, marked = Counter(), Counter(), Counter(), Counter()
    for (box,_,_),(v,_,_,label,m) in final.items():
        grouped[box] += m
        raw[box] += v[2]
        sizes[box] += 1
        marked[box] += int(label is not None)
    check(sum(grouped.values())==steps[-1][-1],'lost box')
    table(root/'d10-boxes.tsv','box regions signed explicit effective',
          ((b,sizes[b],marked[b],raw[b],m) for b,m in grouped.most_common()))
    summary = [('core' if r['stage']=='A24' else r['stage'],*list(r.values())[1:])
               for r in records(root/'core-concentration.tsv')]
    keys = rank(final)
    for n in (1,16,96,256,512,len(final)):
        labels = [final[k][-2] for k in keys[:n] if final[k][-2]]
        summary.append(('A24',n,len(labels),len(set(labels)),sum(final[k][-1] for k in keys[:n]),steps[-1][-1]))
    table(root/'d10-concentration.tsv','stage count signed predicates effective total',summary)
    print('updated',len(replaced),'addresses, retained', len(final),len(actual),
          sum(map(len,actual.values())),int(steps[0][-1])/steps[-1][-1])


if __name__ == '__main__':
    run(Path(sys.argv[1]))
