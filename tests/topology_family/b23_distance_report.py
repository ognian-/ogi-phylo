"""Reconcile the exact two-move, RF-bounded and physical path studies."""
import hashlib
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def summarize(out, caps):
    pub=Path(__file__).resolve().parents[2]/'publication'
    full=out/'full'
    expanded=one(full/'expanded.tsv')
    n=expanded['trees']
    counts=records(pub/'A22-B22/b22-counts.tsv')
    check([n]==[int(r['count']) for r in counts if r['arm']=='full'] and
          expanded['score']==629 and expanded['states'] >= expanded['compact_states'] >= expanded['spans'] and
          expanded['rules']>=expanded['compact_rules'], 'raw expansion')
    (full/'raw.sha256').write_text(digest(full/'raw.tsv')+'  raw.tsv\n')
    files=[full/'raw.sha256']
    files.extend(full/(k+'.tsv') for k in ('expanded','adjacent','shapes','envelope','groups','paths',
                                            'paths-summary','bounds','unresolved','volume'))
    files.extend(sorted((out/'literal').rglob('*.tsv')))
    files.extend(sorted((out/'literal').rglob('obs.txt')))
    files.extend(out/(k+'.tsv') for k in ('long-walks','long-paths','fast-walks','fast-paths',
                                           'broad-walks','broad-paths','prices','joint-paths','joint','bridge','sankoff'))
    controls=records(out/'sankoff.tsv')
    check(len(controls)==64 and all(t['minimum']==t['observed'] for t in controls),
          'Sankoff controls')
    number=one(full/'volume.tsv')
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
    for cap in caps:
        path=out/f'rf{cap}.tsv'
        files.append(path)
        r=one(path)
        check(r['cap']==cap and 0<r['trees']<=n and r['best']==629 and r['offset']==149 and
              r['last_combinations']>=r['excluded'] and r['nested']>=r['nested_cut'], 'RF result')
        rf.append(r)
    physical=[]
    for name in ('long','fast','broad'):
        rows=records(out/f'{name}-walks.tsv')
        check([v['stage'] for v in rows]==['1','2','3'],'missing physical step')
        for row in rows:
            r={k:int(v) for k,v in row.items()}
            check(r['oriented']==(4096 if name=='long' else 16)*590 ==
                  r['accepted']+r['repaired']+r['geodesic'] and
                  r['geodesic']==r['neutral']+r['paid']+r['higher']>=r['absent_proof'] and
                  r['strict']==r['dead']==0,'wrong path total')
            physical.append(dict(panel=name,**row))
    for fast,broad in zip(physical[3:6],physical[6:]):
        check(all(fast[k]==broad[k] for k in fast if k not in ('panel','search')), 'search discrepancy')
    sample=(out/'fast-paths.tsv').read_bytes()
    check(sample==(out/'broad-paths.tsv').read_bytes() and
          (out/'long-paths.tsv').read_bytes().startswith(sample),'different starts or retained paths')
    bridge=records(out/'bridge.tsv')
    check(len(bridge)==4096,'incomplete bridge test')
    for i,entry in enumerate(bridge):
        r={k:int(v) for k,v in entry.items()}
        check(r['trial']==i and r['adjacent']>=r['ties']==r['accepted']+r['repaired']+r['proper'] and
              r['third']>=r['third_paid']+r['third_tie'] and r['third_strict']==r['strict']==0,
              'invalid bridge counts')
    eligible=sum(int(r['proper'])>0 for r in bridge)
    check(eligible==len(records(out/'joint-paths.tsv')), 'missing bridge path')
    joint=records(out/'joint.tsv')
    check([r['trial'] for r in joint]==[r['trial'] for r in bridge if int(r['proper'])>0] and
          all([int(r[k]) for k in ('distance1','distance2','distance3','neighbors','repairs')]
              ==[1,2,3,590,0] for r in joint), 'independent distance checks')
    totals=dict(starts=len(bridge),eligible=eligible,**{k:sum(int(r[k]) for r in bridge)
                                                   for k in bridge[0] if k!='trial'})
    check(totals['uphill']==int(physical[0]['paid'])+int(physical[0]['higher']), 'different first steps')
    prices=records(out/'prices.tsv')
    check(sum(int(v['paths']) for v in prices)==4096+eligible,'missing path verification')
    outputs=dict(expanded=[expanded],adjacent=[raw],shapes=shapes,separated=[summary],bounds=pair,
                 coverage=[dict(**number,score=629,strict_at_radius_two=0)],rf=rf,walks=physical,
                 bridge=[totals],prices=prices,joint=joint,literal=records(out/'literal/literal.tsv'),sankoff=controls)
    for name,rows in outputs.items():
        path=out/f'd10-distance-{name}.tsv'
        emit(path,rows)
        files.append(path)
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path),' distance/'+str(path.relative_to(out)),file=stream)


if __name__=='__main__':
    summarize(Path(argv[1]).resolve(),list(map(int,argv[2:])))
