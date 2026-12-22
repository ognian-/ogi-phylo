"""Retrospective fixed-capacity direct retention using already verified prices.

This is conditional on the upstream integer price and support replays.
A subset match certifies a sufficient set. Absence of a match is unknown.
"""
from collections import defaultdict
import csv
from hashlib import sha256
from pathlib import Path
import sys


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def write(path, fields, data):
    with path.open('w') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow(fields.split())
        writer.writerows(data)


def decode(s):
    if s == '-':
        raise ValueError('missing paid support')
    return frozenset(tuple(map(int,x.split(','))) for x in s.split(';'))


def main(run,out):
    base = run/'forecast'
    source = defaultdict(set)
    menus = defaultdict(list)
    for layer,name in (('parent','lock'),('child','after')):
        for r in rows(out/f'{name}.tsv'):
            if r['rank'] == '0':
                continue
            p = int(r['parent'])
            order = menus[p,layer,r['method']]
            if len(order)+1 != int(r['rank']):
                raise ValueError('out of order')
            order.append(tuple(int(r[f'event{i}']) for i in (1,2,3)))
    for r in rows(base/'paid.tsv'):
        prices = decode(r['support'])
        if len(prices)!=int(r['size']):
            raise ValueError('paid count')
        source[int(r['parent'])].add(prices)
    examples = []
    for r in rows(base/'after-grade.tsv'):
        if r['strict'] != '1':
            continue
        p = int(r['parent'])
        prices = decode(r['paid'])
        source[p].add(prices)
        if r['prior'] == '0':
            for triple in sorted(prices):
                def locate(layer, method):
                    order = menus[p,layer,method]
                    return order.index(triple)+1 if triple in order else '-'
                examples.append([p, *triple, locate('parent','direct'), locate('parent','modes'),
                                 locate('child','direct'), locate('child','modes')])
    controls = {int(r['parent']) for r in rows(base/'control.tsv') if r['strict']=='0'}
    if not set(source)<=controls:
        raise ValueError('off-panel certificate')
    scores, all_witnesses = [], []
    for k in range(33):
        seats, covered, witnesses = 0,[],[]
        for p in sorted(controls):
            mix = set(menus[p,'parent','direct'][:k])
            for ids in menus[p,'child','direct']:
                if len(mix)>=32:
                    break
                mix.add(ids)
            seats += len(mix)
            if p not in source:
                continue
            options = [sorted(proof) for proof in source[p] if proof<=mix]
            if options:
                best = min(options, key=lambda x:(len(x),x))
                covered.append(p)
                witnesses.append([k,p,len(best),';'.join(','.join(map(str,x)) for x in best)])
        missed = sorted(set(source)-set(covered))
        scores.append((k,len(controls),seats,len(covered),','.join(map(str,missed)) or '-'))
        all_witnesses.extend(witnesses)
    write(out/'mixed-paid.tsv','retain parent paid support',all_witnesses)
    write(out/'d10-modes-mix.tsv','retain eligible seats sufficient no_match_among_known',scores)
    write(out/'d10-modes-extra.tsv','parent i j k direct_parent mode_parent direct_child mode_child',examples)
    with (out/'reserve.sha256').open('w') as stream:
        for folder,names in ((base,('paid.tsv','after-grade.tsv','control.tsv')),
                             (out, ('reserve.tsv','paid.tsv','mixed-paid.tsv','lock.tsv','after.tsv',
                                  'd10-modes-mix.tsv','d10-modes-extra.tsv','d10-modes-reserve.tsv',
                                  'd10-modes-reserve-work.tsv','d10-modes-paid.tsv'))):
            for name in names:
                path = folder/name
                print(sha256(path.read_bytes()).hexdigest(),' '+('forecast' if folder==base else 'modes')+'/'+name,
                      file=stream)


if __name__ == '__main__':
    main(*map(Path,sys.argv[1:]))
