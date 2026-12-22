"""Reconcile the records of the two deterministic passes on the signed inputs."""
import argparse
import csv
import hashlib
from collections import Counter
from pathlib import Path


def check(ok, error):
    if not ok:
        raise ValueError(error)


def records(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def one(path):
    row, = records(path)
    return {key: int(value) for key, value in row.items()}


def emit(path, rows):
    with path.open('w') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter='\t', lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def run(archive, directory, panels):
    hashes, summary, paths, pairs, volumes = [], [], [], [], []
    names = ['groups', 'paths', 'envelope', 'paths-summary', 'bounds', 'unresolved']
    for name in panels:
        sub = directory/name
        hashes.extend(sub/(f+'.tsv') for f in names)
        hashes.append(sub/'volume.tsv')
        volume = one(sub/'volume.tsv')
        n = volume['trees']
        check(0 <= volume['branch_vertices'] <= 147*n and
              volume['adjacent'] == 8*(294*n+volume['branch_vertices']) and
              volume['single'] == 590*n and
              2*volume['separated']+volume['adjacent'] == 8*43365*n,
              'wrong physical coverage')
        volumes.append(dict(panel=name, **volume))
        old = one(sub/'envelope.tsv')
        if name == 'M':
            pilot = one(archive/'A19-B19/d10-enrich-distance.tsv')
            for k, v in old.items():
                key = k+'_bound' if k in ('zero', 'negative') else k
                if key in pilot:
                    check(pilot[key] == v, 'A19 envelope changed')
            adjacent = one(archive/'A18-B18/d10-pool-last-adjacent.tsv')
            check(adjacent['negative_bounds'] == 0 and adjacent['orientations'] == 24395207746456,
                  'A18 adjacent check')
        check(old['oriented'] >= old['passed'] == old['negative'] + old['positive'] + old['zero'],
              'loose bound partition')
        groups = records(sub/'groups.tsv')
        check(len(groups) == old['groups'], 'missing receiver')
        choices = Counter()
        site_set, signatures = set(), set()
        for row in groups:
            key = row['state'], row['changed']
            check(key not in signatures and int(row['old']) >= 0 > int(row['loose']), 'receiver')
            signatures.add(key)
            edits = row['changed'].split(',')
            choices[len(edits)] += int(row['count'])
            site_set.update(e.split('=')[0] for e in edits)
        check(sum(choices.values()) == old['negative'] and len(site_set) == old['sites'], 'envelope')
        summary.append(dict(panel=name, **old, states=len(set(row['state'] for row in groups)),
                            single_site=choices[1]))
        lifted = one(sub/'paths-summary.tsv')
        trace = records(sub/'paths.tsv')
        check(lifted['receivers'] == old['negative'] and lifted['groups'] == old['groups'], 'origin')
        check(lifted['pending'] == lifted['lifted'] >= lifted['kept'] >= lifted['merged'] and
              lifted['groups'] + lifted['kept'] - lifted['merged'] == lifted['changes'] == len(trace),
              'transmission totals')
        levels = []
        for i, t in enumerate(trace):
            check(int(t['id']) == i, 'invalid order')
            prior, group, state = (int(t[k]) for k in ('prev', 'group', 'state'))
            if prior == 2**32-1:
                check(i == group and groups[i]['state'] == t['state'], 'invalid initial state')
                levels.append(0)
            else:
                check(0 <= prior < i and trace[prior]['group'] == t['group'] and
                      max(int(trace[prior]['state']), int(t['sibling'])) < state, 'invalid propagation')
                levels.append(levels[prior]+1)
        paths.append(dict(panel=name, **lifted, max_representative_depth=max(levels, default=0)))
        results = records(sub/'bounds.tsv')
        check([r['shape'] for r in results] == ['sibling','chain','fork'], 'missing shape')
        for r in results:
            check(int(r['queries']) >= int(r['tested']) >= int(r['zero']) >= 0, 'bound totals')
            check(int(r['negative']) == 0, 'unresolved lower bound')
            pairs.append(dict(panel=name, **r))
        check(not records(sub/'unresolved.tsv'), 'unresolved pair')
    for key, data in [('envelope', summary), ('paths', paths), ('bounds', pairs),
                      ('volume', volumes), ('literal', records(directory/'literal.tsv'))]:
        target = directory/f'd10-distance-{key}.tsv'
        emit(target, data)
        hashes.append(target)
    for row in records(directory/'literal.tsv'):
        sub = directory/row['case']
        hashes.extend(sub/(f+'.tsv') for f in names)
        hashes.extend((sub/'grammar.tsv', sub/'obs.txt', sub/'volume.tsv'))
    with (directory/'d10-distance-pins.sha256').open('w') as file:
        for path in hashes:
            print(hashlib.sha256(path.read_bytes()).hexdigest(), ' distance/'+str(path.relative_to(directory)), file=file)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('panels', nargs='+')
    options = parser.parse_args()
    run(Path(__file__).resolve().parents[2]/'publication', options.directory, options.panels)
