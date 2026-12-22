"""Cross-check the radius-two panels and pin the deterministic proof receipts."""
import hashlib
import re
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def summarize(out, prior):
    pub = Path(__file__).resolve().parents[2]/'publication'
    previous, = records(pub/'A20-B20/b20-attribution.tsv')
    counts = dict(third=int(previous['old']), AB=int(previous['total']))
    check(counts['AB'] == sum(int(previous[t]) for t in ('old', 'A_only', 'B_only', 'both')),
          'old tree decomposition')
    ab = out/'AB'
    expanded = one(ab/'expanded.tsv')
    check(expanded['trees'] == counts['AB'] and expanded['score'] == 629 and
          expanded['states'] >= expanded['compact_states'] >= expanded['spans'] and
          expanded['rules'] >= expanded['compact_rules'], 'raw expansion')
    (ab/'raw.sha256').write_text(digest(ab/'raw.tsv')+'  raw.tsv\n')
    files = [ab/'raw.sha256', ab/'expanded.tsv', out/'table.tsv']
    check(one(out/'table.tsv') == {'tuples': 15**5, 'orientations': 8*15**5}, 'missing five-port tests')
    lit = out/'literal'
    files.extend(sorted(lit.rglob('*.tsv')))
    files.extend(sorted(lit.rglob('obs.txt')))
    controls = records(lit/'literal.tsv')
    check(len(controls) == 6 and
          [int(row['strict']) for row in controls] == [1, 1, 2, 2, 0, 0] and
          [int(row['via_631']) for row in controls] == [0, 0, 1, 1, 0, 0], 'literal controls')
    raw, closure, marginal = [], [], []
    for panel in ('third', 'AB'):
        root = out if panel == 'third' else ab
        paired = prior/'distance/third' if panel == 'third' else ab
        sweep = one(paired/'envelope.tsv')
        stats = one(paired/'paths-summary.tsv')
        volume = one(paired/'volume.tsv')
        n = volume['trees']
        check(n == counts[panel] and 0 <= volume['branch_vertices'] <= 147*n and
              volume['adjacent'] == 8*(294*n+volume['branch_vertices']) and
              volume['single'] == 590*n and
              2*volume['separated']+volume['adjacent'] == 8*43365*n,
              'wrong physical coverage')
        if panel == 'AB':
            files.extend(ab/(k+'.tsv') for k in ('envelope', 'groups', 'paths', 'paths-summary',
                                                  'bounds', 'unresolved', 'volume'))
        triples = records(paired/'groups.tsv')
        traces = records(paired/'paths.tsv')
        check(sweep['oriented'] >= sweep['passed'] ==
              sweep['negative'] + sweep['positive'] + sweep['zero'], 'loose bound partition')
        check(len({(v['state'], v['changed']) for v in triples}) == len(triples) and
              len({e.partition('=')[0] for v in triples for e in v['changed'].split(',')})
              == sweep['sites'], 'receiver profiles')
        check(stats['receivers'] == sweep['negative'] == sum(int(v['count']) for v in triples) and
              stats['groups'] == sweep['groups'] == len(triples) and
              all(int(v['old']) >= 0 > int(v['loose']) for v in triples), 'receiver count')
        check(stats['pending'] == stats['lifted'] >= stats['kept'] >= stats['merged'] and
              stats['groups'] + stats['kept'] - stats['merged'] == stats['changes'] == len(traces),
              'transmission totals')
        for i, t in enumerate(traces):
            check(int(t['id']) == i, 'invalid order')
            pred, group, state = (int(t[k]) for k in ('prev', 'group', 'state'))
            if pred == 2**32-1:
                check(i == group and triples[i]['state'] == t['state'], 'invalid initial state')
            else:
                check(0 <= pred < i and traces[pred]['group'] == t['group'] and
                      max(int(traces[pred]['state']), int(t['sibling'])) < state, 'invalid propagation')
        pair = records(paired/'bounds.tsv')
        check([r['shape'] for r in pair] == ['sibling','chain','fork'] and
              all(int(r['queries']) >= int(r['tested']) >= int(r['zero']) >= 0 and
                  int(r['negative']) == 0 for r in pair) and not records(paired/'unresolved.tsv'),
              'unresolved separated pair')
        marginal.append(dict(panel=panel, singles=sweep['oriented'], possible=sweep['negative'],
                             groups=stats['groups'], lifts=stats['lifted'], messages=stats['changes'],
                             pairs=sum(int(v['queries']) for v in pair),
                             evaluated=sum(int(v['tested']) for v in pair), negative=0))
        audit = one(root/'reference.tsv')
        files.append(root/'reference.tsv')
        check(8*audit['windows'] == audit['orientations'] and
              audit['windows'] >= audit['class_survivors'] >= audit['full_windows'] and
              8*audit['full_windows'] >= audit['zero_bounds'] and
              audit['negative_bounds'] == 0, 'unresolved physical window')
        raw.append(dict(panel=panel, **audit))
        closure.append(dict(panel=panel, **volume, score=629, strict_at_radius_two=0))
    # This pilot is deliberately partial. Both full raw sweeps above are mandatory.
    files.append(ab/'classes.log')
    match = re.fullmatch(r'profiles (\d+) unordered rules (\d+)\n'
                         r'rules (\d+) windows (\d+) full (\d+) negative (\d+)\n',
                         (ab/'classes.log').read_text())
    check(match, 'incomplete class projection pilot')
    profiles, rules, prefix, windows, full, negative = map(int, match.groups())
    check(prefix == 10000 < rules and windows >= full > 0 and 0 < negative <= 8*full and
          profiles == raw[-1]['profile_vectors'] and
          rules <= raw[-1]['ordered_pairs'] <= 2*rules, 'class pilot counts')
    grouping = [dict(panel='AB', profiles=profiles, rules=rules, prefix=prefix,
                     windows=windows, orientations=8*windows, full=full, negative=negative)]
    outputs = dict(table=records(out/'table.tsv'), literal=controls,
                   expanded=records(ab/'expanded.tsv'), adjacent=raw, classes=grouping,
                   separated=marginal, coverage=closure)
    for name, rows in outputs.items():
        path = out/f'd10-distance-{name}.tsv'
        emit(path, rows)
        files.append(path)
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path), ' distance/'+str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    summarize(*(Path(s).resolve() for s in argv[1:]))
