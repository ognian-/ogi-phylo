"""Reconcile research counts, physical addresses and the advertised U33 populations."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A32-B32',PUB/'A33-B33'


def programs():
    """Compare common-family counts and recover the exact failure allocations."""
    old = {z['index']:z for z in rows(PREV,'s32-triples')}
    current = rows(NOW,'s33-triples')
    check(len(current)==len(old)==200 and set(old)=={z['id'] for z in current},'obstruction population')
    for z in current:
        r = old[z['id']]
        check(all(r[k]==z[k] for k in ('x','y','z','floor')) and z['count']==r['trees']
              and int(z['score'])==int(r['optimum'])==int(r['floor'])+1 and
              sum(int(z[k]) for k in ('miss_x','miss_y','miss_z'))==int(r['trees'])
              and (z['miss_x'],z['miss_y'],z['miss_z'])==(r['yz'],r['xz'],r['xy']),'triple allocation')
    small = rows(NOW,'s33-fixtures')
    check(len(small)==2137 and len({z['id'] for z in small})==2137,'floor population')
    lookup = {z['id']:z for z in small}
    for r in rows(PREV,'s32-products'):
        z = lookup[r['id']]
        check(z['floor']==r['floor'] and z['at_floor']==r['at_floor'] and z['score']==r['optimum']
              and z['count']==r['trees'] and z['terms']==r['terms'],'changed residual family')
    for r,z in zip(rows(PREV,'s32-grids'),rows(NOW,'s33-grids'),strict=True):
        check((r['tips'],r['cells'])==(z['n'],z['pairs']) and all(r[k]==z[k] for k in
              ('id','floor','at_floor','terms')),'changed grid')


def walks():
    truth = {z['region']:z for z in rows(NOW,'u33-verification')}
    check(len(truth)==86 and sum(int(z['closed'])==0 for z in truth.values())==
          sum(int(z['recovered']) for z in truth.values()),'verification population')
    cases = {(z['region'],z['arm']):z for z in rows(NOW,'u33-cases')}
    check(len(cases)==5*len(truth),'arm coverage')
    baseline = {z['region']:z for z in rows(PREV,'u32-blocks')}
    for name,z in truth.items():
        fixed = [cases[name,arm] for arm in ('DIRECT','CENTER','BLOCKS','BOTH')]
        check(int(z['closed'])==sum(int(c['complete']) for c in fixed),'wrong completion count')
        for c in fixed:
            check(c['optimum']==z['optimum'] and int(c['lower'])<=int(z['optimum'])<=int(c['score'])
                  and int(c['spent'])<=216*int(c['quota']),'invalid outcome')
        selected = cases[name,'SELECT']
        expected = 'DIRECT' if 2*(int(fixed[0]['prefix'])-int(z['lower']))<=int(fixed[0]['width']) else 'BLOCKS'
        check(selected==dict(cases[name,expected],arm='SELECT'),'selector')
        if z['group']=='regression':
            r = baseline[name]
            check((r['score'],r['count'],r['sha256'])==(z['optimum'],z['count'],z['sha256'])
                  and fixed[2]['complete']=='0','U32 refusal')
    grants = rows(NOW,'u33-conditions')
    check(len(grants)==len({r['source'] for r in grants})==12 and
          not {r['source'] for r in grants}&{r['source'] for r in rows(PREV,'u32-conditions')},
          'held-out donor identity')
    check({r['region'] for r in rows(NOW,'u33-grafts')}==
          {name for name,z in truth.items() if z['group'] in ('real','donor')},'physical replay')
    verified = {k:v['sha256'] for k,v in truth.items()}
    for z in rows(NOW,'u33-packing'):
        base = z['region'].rsplit('-',1)[0]
        chain = [v for v in rows(NOW,'u33-shrink') if v['region']==base]
        r = chain[0 if z['region'].endswith('-full') else -1]
        if z['region'].endswith('-full'):
            check(verified[base]==z['names'],'regression recovery drift')
        check(z['count']==r['count'] and z['optimum']==r['optimum'] and z['cap']==r['price']
              and verified.setdefault(z['region'],z['names'])==z['names'],'shrink alignment')
    for key in ('cover','return'):
        panel = rows(NOW,'u33-'+key)
        expected = {name for name,r in truth.items() if r['group']=='random'
                    and (key=='cover' or r['closed']=='0')}
        check({r['region'] for r in panel if r['group']=='random'}==expected and
              len(panel)==len(expected)+4,'retrospective panel')
        for z in panel:
            done = z['names']!='-'
            check((not done or verified[z['region']]==z['names']) and
                  int(z['fits'])==int(done and int(z['spent'])<=int(z['ceiling'])),'cover result')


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
    d2 = upper('d2-upper',['box'],'best','A32','best',97)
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

    anchor = int(one(PREV,'b32-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b33-enrich-result',phase='direct',score='629')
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
          before+int(u['additional'])==after==int(u['common_B31'])+int(u['new_since_B31'])
          and int(u['common_B31'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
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

    old = root/'larch3-A32-B32.KvjqtxmH/proof'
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
