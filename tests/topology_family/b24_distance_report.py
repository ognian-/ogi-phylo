"""Reconcile B23 full two-move ledgers with the selected RF sublanguages."""
import hashlib
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def summarize(out, panels):
    pub=Path(__file__).resolve().parents[2]/'publication'
    full=out/'full'
    expanded=one(full/'expanded.tsv')
    n=expanded['trees']
    counts=records(pub/'A23-B23/b23-wave-counts.tsv')
    check([n]==[int(r['count']) for r in counts if r['arm']=='wave'] and
          expanded['score']==629 and expanded['states'] >= expanded['compact_states'] >= expanded['spans'] and
          expanded['rules']>=expanded['compact_rules'], 'raw expansion')
    if (full/'raw.tsv').exists():
        (full/'raw.sha256').write_text(digest(full/'raw.tsv')+'  raw.tsv\n')
    files=[full/'raw.sha256',out/'baseline.tsv.marked']
    files.extend(full/(k+'.tsv') for k in ('expanded','adjacent','shapes','envelope','groups','paths',
                                            'paths-summary','bounds','unresolved','volume'))
    files.extend(out/(k+'.tsv') for k in ('sankoff','ports','overlap','baseline'))
    files.extend(out/(k+'.tsv') for k in ('union','mandatory','witness'))
    ports=one(out/'ports.tsv')
    check(ports['tuples']==15**5 and ports['endpoint_deltas']==8*15**5 and
          ports['first_deltas']==4*15**5,'missing adjacent controls')
    check(digest(out/'sankoff.tsv')==digest(pub/'A23-B23/d10-distance-sankoff.tsv'),
          'Sankoff controls')
    number=one(full/'volume.tsv')
    marks=records(out/'baseline.tsv.marked')
    check([v['panel'] for v in marks]==['B22','B23'],'compact marked panels')
    previous=one(pub/'A23-B23/d10-distance-coverage.tsv')
    for row,target in zip(marks,(previous,number)):
        check(all(int(row[key])==target[key] for key in number),'compact marked count')
    check(n==number['trees'] and 0<=number['branch_vertices']<=147*n and
          number['adjacent']==8*(294*n+number['branch_vertices']) and
          number['single']==590*n and
          2*number['separated']+number['adjacent']==8*43365*n, 'wrong physical coverage')
    raw=one(full/'adjacent.tsv')
    shapes=records(full/'shapes.tsv')
    check(8*raw['windows']==raw['orientations'] and
          raw['windows']>=raw['class_survivors']>=raw['full_windows'] and
          8*raw['full_windows']>=raw['zero_bounds'] and raw['negative_bounds']==0,
          'unresolved adjacent pair')
    check([r['shape'] for r in shapes]==['balanced','chain'], 'missing adjacent mode')
    for key,name in [('windows','windows'), ('class_survivors','class_survivors'),
                     ('full_windows','full'), ('zero_bounds','zero'), ('negative_bounds','negative')]:
        check(raw[key]==sum(int(r[name]) for r in shapes), 'adjacent total')
    sweep=one(full/'envelope.tsv')
    paths=one(full/'paths-summary.tsv')
    groups=records(full/'groups.tsv')
    trace=records(full/'paths.tsv')
    check(sweep['oriented']>=sweep['passed']==sweep['negative']+sweep['positive']+sweep['zero'],
          'loose bound partition')
    check(paths['receivers']==sweep['negative']==sum(int(v['count']) for v in groups) and
          paths['groups']==sweep['groups']==len(groups) and
          len({(v['state'], v['changed']) for v in groups})==len(groups) and
          all(int(v['old'])>=0>int(v['loose']) for v in groups), 'receiver count')
    check(paths['pending']==paths['lifted']>=paths['kept']>=paths['merged'] and
          paths['groups']+paths['kept']-paths['merged']==paths['changes']==len(trace),
          'transmission totals')
    pair=records(full/'bounds.tsv')
    check([r['shape'] for r in pair]==['sibling','chain','fork'] and
          all(int(r['queries'])>=int(r['tested'])>=int(r['zero'])>=0 and int(r['negative'])==0 for r in pair)
          and not records(full/'unresolved.tsv'), 'unresolved separated pair')
    summary=dict(singles=sweep['oriented'],possible=sweep['negative'],groups=paths['groups'],
                 lifts=paths['lifted'],messages=paths['changes'],
                 pairs=sum(int(v['queries']) for v in pair),
                 evaluated=sum(int(v['tested']) for v in pair),negative=0)
    rf=[]
    overlap=records(out/'overlap.tsv')
    check(panels and [row['panel'] for row in overlap]==panels,'missing panel')
    for panel,join in zip(panels,overlap):
        den,cap=map(int,panel.split('-'))
        selection=one(out/f'{panel}-selection.tsv')
        row=one(out/f'{panel}-rf.tsv')
        files.extend(out/f'{panel}{suffix}.tsv' for suffix in ('','-selection','-rf'))
        check((den,cap)==(selection['denominator'],selection['capacity']) and
              selection['trees']==row['trees']==int(join['trees'])==int(join['common_B23']) and
              selection['states']==row['live'] and selection['rules']==row['rules'] and
              0<=selection['common']<=selection['states'] and
              0<=selection['fallback']<=selection['states']-297 and
              row['rules']<=cap*(row['live']-297) and row['cap']==0,'selector')
        check(0<=int(join['common_largest'])<=row['trees']<=n and
              0<=int(join['common_B22'])==row['trees']-int(join['new_since_B22'])<=row['trees'],
              'invalid intersection')
        check(row['best']==629 and row['offset']==149 and row['last_combinations']>=row['excluded']
              and row['nested']>=row['nested_cut'],'RF result')
        row.pop('cap')
        rf.append(dict(panel=panel,**(selection|row)))
    check(int(overlap[-1]['common_largest'])==rf[-1]['trees'],'self intersection')
    baseline=records(out/'baseline.tsv')
    check([v['capacity'] for v in baseline]==['3','4','5'] and
          all(0<int(v['trees'])<=n for v in baseline),'baseline counts')
    union=one(out/'union.tsv')
    mandatory=records(out/'mandatory.tsv')
    witness=records(out/'witness.tsv')
    check(len(overlap)==2 and int(overlap[0]['common_largest'])==0 and
          union['trees']==sum(r['trees'] for r in rf)<=n and
          union['trees']==union['common_B22']+union['new_since_B22'] and
          union['failed_mandatory']==len(mandatory) and
          int(mandatory[0]['shared'])==len(witness),'incomplete union')
    outputs=dict(expanded=[expanded],adjacent=[raw],shapes=shapes,separated=[summary],bounds=pair,
                 coverage=[dict(**number,score=629,strict_at_radius_two=0)],rf=rf,overlap=overlap,
                 baseline=baseline,union=[union],mandatory=mandatory,witness=witness)
    for name,rows in outputs.items():
        path=out/f'd10-distance-{name}.tsv'
        emit(path,rows)
        files.append(path)
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path),' distance/'+str(path.relative_to(out)),file=stream)


if __name__=='__main__':
    summarize(Path(argv[1]).resolve(),argv[2:])
