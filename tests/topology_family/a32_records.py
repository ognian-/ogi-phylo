"""Cross-check U32 panels and S32 families against earlier ledgers at fixed prices."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A31-B31',PUB/'A32-B32'


def programs():
    """Reconcile both insertion indices, the multiplicity DP and the old chart."""
    core = [z for z in rows(NOW,'s32-cores') if z['n']=='17']
    single = rows(NOW,'s32-insert-boundary')
    previous = rows(PREV,'s31-boundary')
    check(len(previous)==237,'one-site boundary changed')
    for s,c,p in zip(single,core,previous,strict=True):
        check(all(p[k]==c[k] for k in ('A','C','G','T','score','trees')) and
              all(p[k]==s[k] for k in ('score','trees','direct','decompose')) and
              s['tips']==''.join(x*int(p[x]) for x in 'ACGT') and c['previous']==p['decompose']
              and 1<=int(c['programs'])<=31, 'inconsistent shape')
    check(sum(s['leaf']!='-' for s in single)==36,'insertion scope')
    for a,b in zip(rows(NOW,'s32-insert-scale'),rows(PREV,'s31-insert'),strict=True):
        check((a['a'],a['c'])==(b['A_with_UA'],b['C']) and
              all(a[k]==b[k] for k in ('n','trees','required_masks')) and
              int(a['edges'])==2*int(a['n'])-3,'inconsistent insertion index')
    charts = rows(NOW,'s32-separator-compile')
    check(len(charts)==len({z['case'] for z in charts})==40,'separator panel')
    for z in charts:
        v = one(NOW,'s32-separator-verify',case=z['case'])
        s = one(NOW,'s32-separator-scores',case=z['case'])
        check(all(s[k]==z[k]==v[k] for k in ('tips','score','trees','case')) and
              int(s['score'])*int(s['trees'])==int(s['score_sum']),'separator score certificate')
    residual = rows(NOW,'s32-products')
    check(len(residual)==len({r['id'] for r in residual})==
          sum(int(r['outside']) for r in rows(NOW,'s32-sections')),'changed residual panel')
    for r in residual:
        check(int(r['floor'])<=int(r['optimum']) and int(r['at_floor'])==
              (int(r['trees']) if r['floor']==r['optimum'] else 0),'invalid signed intersection')
    boundary = rows(NOW,'s32-triples')
    check(len(boundary)==200 and all(r['tips']=='4' and min(int(r[k]) for k in ('xy','xz','yz'))>0
          and int(r['floor'])+1==int(r['optimum']) for r in boundary),'triple obstruction changed')
    bridge = rows(NOW,'u32-bridge')
    check(len(bridge)==166,'incomplete support bridge')
    for z,b in zip(bridge[::2],bridge[1::2],strict=True):
        check(z['chart']=='Center' and b['chart']=='Screened' and all(z[k]==b[k] for k in
              ('id','index','columns','n','optimum','count','clades','rules','signature')),
              'wrong physical marginals')


def walks():
    guide = rows(NOW,'u32-verification')
    cases = {(z['group'],z['region']):z for z in guide}
    check(len(guide)==len(cases)==133,'walk panel')
    for z in rows(PREV,'u31-verification'):
        old = cases['regression',z['region']]
        check(all(old[f]==z[f] for f in ('n','score','optimum','count','sha256')),'changed regression')
    for (group,name),z in cases.items():
        if z['panel'] in ('real','donor'):
            mate = cases[group,name+'-shuffled']
            check(z['sha256']==mate['sha256'],'changed physical family')
    results = rows(NOW,'u32-results')
    check(len(results)==len({(r['group'],r['region'],r['arm']) for r in results})
          ==6*len(cases)+48,'missing arm')
    controls = {r['region']:r for r in rows(NOW,'u32-challenge')}
    check(len(controls)==24,'missing holdout')
    for z in rows(NOW,'u32-blocks'):
        c = controls[z['region']]
        check((c['optimum'],c['count'],c['sha256'])==(z['score'],z['count'],z['sha256']) and
              int(z['fits'])==(int(z['total'])<=int(z['cap'])),'changed exploratory result')
    for r in results:
        z = controls[r['region']] if r['group']=='challenge' else cases[r['group'],r['region']]
        n = int(z['n'])
        check(r['count']==z['count'] and r['optimum']==z['optimum'] and
              0<int(r['work'])<=216*n*2**(n-1) and int(r['lower'])<=int(z['optimum'])<=int(r['score'])
              and int(r['upper'])>=int(z['count']),'invalid walk receipt')
        if r['status']=='complete':
            check(r['lower']==z['optimum']==r['score'] and
                  r['known']==z['count']==r['upper'],'invalid walk closure')
    for label in ('all','challenge'):
        for arm in (('PR','CENTER') if label=='challenge' else ('P','PR','PBGP','PBGPR','BOTH','CENTER')):
            lines = [r for r in results if r['arm']==arm and
                      (r['group']=='challenge' if label=='challenge' else r['group'] in ('real','donor','random'))]
            item = one(NOW,'u32-limits',panel=label,arm=arm,cap='216')
            check(len(lines)==int(item['cases']) and sum(int(r['work']) for r in lines)==int(item['full_work']) and
                  sum(r['status']=='complete' for r in lines)==int(item['grammar']),'panel totals')
    check(len({z['region'] for z in rows(NOW,'u32-conditions')})==10,'missing payment stratum')
    check(sum(int(z['grants']) for z in rows(NOW,'t32-checks'))==796,'changed T32 grant population')
    named = rows(NOW,'u32-support')
    check(len(named)==181,'incomplete physical support audit')
    for z in named:
        truth = controls[z['region']] if z['group'].startswith('challenge') else cases[z['group'],z['region']]
        check(z['trees']==truth['count'],'wrong support denominator')
    for z in rows(NOW,'u32-cross'):
        truth = controls[z['region']] if z['group']=='challenge' else cases[z['group'],z['region']]
        if z['status']=='complete':
            check(z['name_digest']==truth['sha256'],'crossover returned different names')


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
    d2 = upper('d2-upper',['box'],'best','A31','best',97)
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

    anchor = int(one(PREV,'b31-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b32-enrich-result',phase='direct',score='629')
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
          before+int(u['additional'])==after==int(u['common_B30'])+int(u['new_since_B30'])
          and int(u['common_B30'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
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

    old = root/'larch3-A31-B31.hrSfmI5A/proof'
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
    programs()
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
