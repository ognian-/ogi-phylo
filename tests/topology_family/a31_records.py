"""S31/A31/B31/T31/U31 records on the same aligned named tips, score levels and old populations."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A30-B30',PUB/'A31-B31'


def singletons():
    """Reconcile the direct chart, disjoint construction and insertion index."""
    sweep = rows(NOW,'s31-boundary')
    groups = {(int(r['A'])+1,int(r['C'])):r for r in sweep if
              r['T']=='0' and r['G']=='1' and int(r['A']) and int(r['C'])>=2}
    check(len(sweep)==237 and len(groups)==14, 'missing color multiplicities')
    for method,expected in [('direct',22),('decompose',74)]:
        check(sum(r[method]=='ok' for r in sweep)==expected,'changed one-site capacity')
    def pairs(name):
        return {(int(r['A_with_UA']),int(r['C'])):r for r in rows(NOW,name)}
    insert = pairs('s31-insert')
    grammars = pairs('s31-singleton')
    check(len(grammars)==24 and groups.keys()<=grammars.keys()<=insert.keys(),
          'incomplete insertion panel')
    for (a,c),g in grammars.items():
        i = insert[a,c]
        lower = 2**min(a,c)-2
        check(g['trees']==i['trees'] and g['required_masks']==i['required_masks']==str(lower)
              and lower<=int(g['internal_nodes'])<=4*lower+3, 'wrong singleton certificate')
        if a+c==17:
            check(groups[a,c]['trees']==g['trees'],'one-site count mismatch')
        else:
            check(i['trees']==i['checked'],'unverified small rank')


def walks():
    """Reconcile the census with the native builder and every returned family."""
    guide = rows(NOW,'u31-verification')
    cases = {z['region']:z for z in guide}
    check(len(guide)==len(cases)==52,'changed walk panel')
    for z in rows(NOW,'s31-census-walk'):
        name = z['case']
        local = cases[name]
        native = one(NOW,'s31-repair',case=name,method='decompose')
        check(z['split']==local['panel']==native['panel'] and z['n']==local['n']==native['n'] and
              z['optimum']==local['optimum']==native['score'] and
              z['count']==local['count']==native['trees'] and native['explicit']=='1',
              'changed synthetic family '+name)
    for z in guide:
        if z['panel']=='natural':
            mate = cases[z['region']+'-shuffled']
            check(z['sha256']==mate['sha256'] and z['fresh']==mate['fresh']=='1',
                  'changed physical family')
    results = rows(NOW,'u31-results')
    check(len(results)==len({(r['region'],r['arm'],r['screened'],r['rotate']) for r in results})
          ==16*len(guide),'missing design cell')
    for row in results:
        z = cases[row['region']]
        check(0<int(row['work'])<=216*int(row['quota']) and
              int(row['lower'])<=int(z['optimum'])<=int(row['score']) and
              int(row['upper'])>=int(z['count']),'invalid walk receipt')
        if row['status']=='complete':
            check(row['lower']==z['optimum']==row['score'] and
                  row['known']==z['count']==row['upper'],'invalid walk closure')
    for r in rows(NOW,'u31-regraft'):
        z = cases[r['region']]
        check((r['status']=='refused' and r['sha256']=='-') or
              (r['returned']==z['optimum'] and r['sha256']==z['sha256']),'wrong regraft language')
    payments = one(NOW,'t31-payments',key='grammar')
    check(int(payments['repairs'])==216 and int(payments['choices'])==80,'unmatched grants')


def upper(name,columns,previous,prior,current,n):
    def indexed(src):
        out = {}
        for r in rows(src,name):
            if r['box']=='all':
                continue
            k = tuple(int(r[f]) for f in columns)
            check(k not in out,'repeated counting class')
            out[k] = r
        return out
    old,new = indexed(PREV),indexed(NOW)
    check(old.keys()==new.keys() and len(old)==n,'wrong population')
    for k,r in new.items():
        check(int(old[k][previous])==int(r[prior])>=int(r[current])>=0,'wrong class budget')
    return sum(int(r[prior]) for r in new.values()),sum(int(r[current]) for r in new.values())


def compare():
    old = rows(PREV,'scores')
    check(old==rows(NOW,'scores') and [r['case'] for r in old]==[f'd{i}' for i in range(1,11)],
          'changed score baseline')
    scores = {}
    for r in old:
        lo,hi = int(r['lower']),int(r['tree'])
        check(hi-lo==int(r['gap'])>=0,'wrong score interval')
        scores[r['case']] = lo,hi
    check((scores['d2'],scores['d6'],scores['d10'])==((493,493),(853,853),(628,629)),
          'wrong counting scope')
    d2 = upper('d2-upper',['box'],'best','A30','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','previous','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    start = int(one(PREV,'frontier',case='d10',population='candidate_upper')['current'])
    trace = rows(NOW,'d10-stages')
    baseline = int(trace[0]['target_total'])
    levels = [int(x['effective']) for x in trace]
    check(levels[0]==start and levels==sorted(levels,reverse=True) and levels[-1]>0,
          'changed or nonmonotone global upper')
    check(all(int(x['effective'])-int(x['target_total'])==start-baseline for x in trace),
          'outside parents changed')
    yield 'd10',628,'candidate_upper',start,levels[-1]

    anchor = int(one(PREV,'b30-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b31-enrich-result',phase='direct',score='629')
    check(anchor==int(new['common']) and int(new['lost'])==0 and
          anchor+int(new['new'])==int(new['total']),'named winner overlap')
    yield 'd10',629,'constructed_lower',anchor,int(new['total'])

    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREV,NOW)]
    coverage = one(NOW,'d10-distance-coverage')
    check(two[-1]==anchor and two[0]==int(coverage['previous']) and
          two[0]+int(coverage['additional'])==anchor,'two-NNI anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    check(0<int(u['old_replaced'])<before and
          int(u['final'])-int(u['old_replaced'])==int(u['additional']),'overlapping graft gains')
    check(int(one(PREV,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after==int(u['common_B29'])+int(u['new_since_B29'])
          and int(u['common_B29'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
    yield 'd10',629,'safe_starts_3',before,after


def addresses(root,src):
    """Match every parent and surviving signed term across successive proof and walk ledgers."""
    def indexed(folder):
        panel = rows(folder,'limits')
        out = {(r['rank'],r['box'],r['piece'],r['path']):int(r['effective']) for r in panel}
        check(len(out)==len(panel)==2092,'wrong global denominator')
        return out

    def physical(folder,keep):
        output = [tuple(r[f] for f in ('rank','box','piece','parent','path','arithmetic'))
                  for r in rows(folder,'domains') if r['rank'] in keep]
        check(len(output)==len(set(output)) and {r[0] for r in output}==keep,'lost signed domain')
        return sorted(output)

    old = root/'larch3-A30-B30.H0IyfLus/unified'
    folder,prefix = src,'d10-'
    previous, current = indexed(old), indexed(folder)
    check(previous.keys()==current.keys(),'replaced signed parent')
    for r in rows(folder,'limits'):
        key = tuple(r[k] for k in ('rank','box','piece','path'))
        check(previous[key]==int(r['incoming'])>=current[key]>=0,'invalid incoming limit')
    surviving = {k[0] for k,v in current.items() if v}
    check(physical(old,surviving)==physical(folder,surviving),'changed domain address')
    steps = rows(NOW,prefix+'stages')
    check(steps==rows(folder,prefix+'stages') and sum(previous.values())==int(steps[0]['effective'])
          and sum(current.values())==int(steps[-1]['effective']),'unreconciled parent limits')



def run():
    singletons()
    walks()
    report = ['case\tscore\tpopulation\tprevious\tcurrent\tfactor']
    for case,score,kind,before,after in compare():
        a,b = (before,after) if kind.endswith('_upper') else (after,before)
        check(a>=b>0,'nonpositive count or regression')
        report.append('\t'.join(map(str,(case,score,kind,before,after,format(Decimal(a)/b,'.8f')))))
    data = ('\n'.join(report)+'\n').encode()
    if len(sys.argv)==4 and sys.argv[1]=='--check':
        from pathlib import Path
        addresses(Path(sys.argv[2]),Path(sys.argv[3]))
        check((NOW/'frontier.tsv').read_bytes()==data,'changed population ledger')
    else:
        check(not sys.argv[1:],'expected --check RESULTS_ROOT PROOF or no argument')
        sys.stdout.buffer.write(data)


if __name__=='__main__':
    run()
