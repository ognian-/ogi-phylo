"""Audit all B22 proof receipts and preserve deterministic comparison tables."""
import hashlib
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def summarize(out):
    pub = Path(__file__).resolve().parents[2]/'publication'
    wave = out/'wave'
    expanded = one(wave/'expanded.tsv')
    n = expanded['trees']
    counts = records(pub/'A21-B21/b21-wave-counts.tsv')
    check([n] == [int(r['count']) for r in counts if r['arm'] == 'wave'] and
          expanded['score'] == 629 and expanded['states'] >= expanded['compact_states'] >= expanded['spans'] and
          expanded['rules'] >= expanded['compact_rules'], 'raw expansion')
    (wave/'raw.sha256').write_text(digest(wave/'raw.tsv')+'  raw.tsv\n')
    files = [wave/'raw.sha256', out/'table.tsv', out/'AB/expanded.tsv',
             out/'delta.tsv', out/'receivers.tsv', out/'edits.tsv', out/'novelty.tsv']
    files.extend(wave/(k+'.tsv') for k in ('expanded','adjacent','shapes','envelope','groups','paths',
                                            'paths-summary','bounds','unresolved','volume'))
    files.extend(sorted((out/'literal').rglob('*.tsv')))
    files.extend(sorted((out/'literal').rglob('obs.txt')))
    table = one(out/'table.tsv')
    check(table == dict(tuples=15**5, endpoint_deltas=8*15**5, first_deltas=4*15**5,
                        common=517045, lanes=256), 'missing port tests')
    literal = records(out/'literal/literal.tsv')
    check(len(literal)==9 and [int(r['negative']) for r in literal[:6]]==[1,1,2,2,0,0],
          'missing literal controls')

    number = one(wave/'volume.tsv')
    check(n == number['trees'] and 0 <= number['branch_vertices'] <= 147*n and
          number['adjacent'] == 8*(294*n+number['branch_vertices']) and
          number['single'] == 590*n and
          2*number['separated']+number['adjacent'] == 8*43365*n, 'wrong physical coverage')

    raw = one(wave/'adjacent.tsv')
    check(8*raw['windows'] == raw['orientations'] and
          raw['windows'] >= raw['class_survivors'] >= raw['full_windows'] and
          8*raw['full_windows'] >= raw['zero_bounds'] and raw['negative_bounds'] == 0,
          'unresolved adjacent pair')
    shapes = records(wave/'shapes.tsv')
    check([r['shape'] for r in shapes] == ['balanced','chain'], 'missing adjacent mode')
    for item in shapes:
        row = {k:int(v) for k,v in item.items() if k != 'shape'}
        check(row['windows'] >= row['class_survivors'] >= row['full'] and row['hits'] >= row['full'] and
              row['full'] <= row['active'] <= row['all'] == 312*row['full'] and
              row['negative'] == row['sample_negative'] == 0 and
              row['zero'] >= row['sample_zero'] >= row['stable_zero'] >= 0 and
              row['sample_zero'] >= row['via_630']+row['via_631plus'], 'shape totals')
    for key, name in [('windows','windows'), ('class_survivors','class_survivors'),
                      ('full_windows','full'), ('zero_bounds','zero'), ('negative_bounds','negative')]:
        check(raw[key] == sum(int(r[name]) for r in shapes), 'adjacent total')
    if (wave/'dense.tsv').exists():
        check(raw == one(wave/'dense.tsv'), 'baseline comparison')

    sweep = one(wave/'envelope.tsv')
    paths = one(wave/'paths-summary.tsv')
    groups = records(wave/'groups.tsv')
    trace = records(wave/'paths.tsv')
    check(sweep['oriented'] >= sweep['passed'] ==
          sweep['negative'] + sweep['positive'] + sweep['zero'], 'loose bound partition')
    check(paths['receivers'] == sweep['negative'] == sum(int(v['count']) for v in groups) and
          paths['groups'] == sweep['groups'] == len(groups) and
          len({(v['state'], v['changed']) for v in groups}) == len(groups) and
          all(int(v['old']) >= 0 > int(v['loose']) for v in groups), 'receiver count')
    check(paths['pending'] == paths['lifted'] >= paths['kept'] >= paths['merged'] and
          paths['groups'] + paths['kept'] - paths['merged'] == paths['changes'] == len(trace),
          'transmission totals')
    for i, t in enumerate(trace):
        check(int(t['id']) == i, 'invalid order')
        pred, group, state = (int(t[k]) for k in ('prev', 'group', 'state'))
        if pred == 2**32-1:
            check(i == group and groups[i]['state'] == t['state'], 'invalid initial state')
        else:
            check(0 <= pred < i and trace[pred]['group'] == t['group'] and
                  max(int(trace[pred]['state']), int(t['sibling'])) < state, 'invalid propagation')
    pair = records(wave/'bounds.tsv')
    check([r['shape'] for r in pair] == ['sibling','chain','fork'] and
          all(int(r['queries']) >= int(r['tested']) >= int(r['zero']) >= 0 and
              int(r['negative']) == 0 for r in pair) and not records(wave/'unresolved.tsv'),
          'unresolved separated pair')
    old = records(pub/'A21-B21/d10-distance-separated.tsv')[-1]
    matches = records(out/'receivers.tsv')
    delta = records(out/'delta.tsv')
    check([int(r['group']) for r in matches] == list(range(len(groups))) and
          [int(r['new_available']) for r in matches] == [int(r['count']) for r in groups] and
          len(matches) == sum(int(r['groups']) for r in delta) and
          sweep['negative'] == sum(int(r['oriented_wave']) for r in delta) and
          sorted(int(r['previous_group']) for r in matches if r['reason']=='retained') ==
          list(range(int(old['groups']))) and
          old['panel'] == 'AB' and int(old['possible']) == int(delta[0]['available_AB']),
          'receiver correspondence')
    marginal = dict(panel='wave', singles=sweep['oriented'], possible=sweep['negative'],
                    groups=paths['groups'], lifts=paths['lifted'], messages=paths['changes'],
                    pairs=sum(int(v['queries']) for v in pair),
                    evaluated=sum(int(v['tested']) for v in pair), negative=0)
    edits = records(out/'edits.tsv')
    check([r['panel'] for r in edits] == ['AB','wave'] and
          int(edits[1]['touched']) == sweep['sites'] and
          int(edits[1]['forms']) == len({v['changed'] for v in groups}), 'changed masks')
    novelty = records(out/'novelty.tsv')
    check(sum(int(r['forms']) for r in novelty) == int(edits[1]['forms']) and
          sum(int(r['groups']) for r in novelty) == len(groups) and
          sum(int(r['new_groups']) for r in novelty) == len(groups)-int(old['groups']) and
          sum(int(r['oriented']) for r in novelty) == sweep['negative'], 'novelty partition')
    outputs = dict(table=[table], literal=literal, expanded=[expanded], adjacent=[raw], shapes=shapes,
                   edits=edits, novelty=novelty,
                   delta=delta, separated=[old,marginal], bounds=pair,
                   coverage=[dict(panel='wave', **number, score=629, strict_at_radius_two=0)])
    for name, rows in outputs.items():
        path = out/f'd10-distance-{name}.tsv'
        emit(path, rows)
        files.append(path)
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path), ' distance/'+str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    summarize(Path(argv[1]).resolve())
