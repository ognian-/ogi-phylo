"""Reconcile research counts, physical addresses and the advertised U34 populations."""
from decimal import Decimal
from math import comb
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A33-B33',PUB/'A34-B34'


def programs():
    """Compare counts and allocation fingerprints, including empty families."""
    small = rows(NOW,'s34-fixtures')
    check(len(small)==2137 and len({z['id'] for z in small})==2137,'floor population')
    for z,r in zip(small,rows(PREV,'s33-fixtures'),strict=True):
        check(all(z[k]==r[k] for k in ('id','n','group','at_floor','count','queries','digest')) and
              z['optimum']==r['score'] and z['prior']==r['joins'] and
              int(z['uniform'])+int(z['variable'])==int(z['vertices']),'changed fixture')
    for z,r in zip(rows(NOW,'s34-grids'),rows(PREV,'s33-grids'),strict=True):
        check((z['n'],z['cells'],z['count'],z['terms'],z['positive'])==
              (r['n'],r['pairs'],r['at_floor'],r['terms'],r['cells']),'changed grid')
    large = rows(NOW,'s34-large')
    check(len(large)==48,'large coverage')
    for a,b in zip(large[::2],large[1::2],strict=True):
        check(a['mode']=='marks' and b['mode']=='characters' and
              all(a[k]==b[k] for k in ('panel','n','names','count','peak','joins')) and
              int(a['optimum'])+int(b['increase'])==int(b['optimum']),'incorrect clone-control mass')


def walks():
    truth = {z['region']:z for z in rows(NOW,'u34-verification')}
    check(len(truth)==95 and sum(int(z['closed'])+int(z['recovered']) for z in truth.values())==513,
          'verification population')
    cases = {(z['region'],z['arm']):z for z in rows(NOW,'u34-cases')}
    retry = {(z['region'],z['arm']):z for z in rows(NOW,'u34-retry')}
    check(len(cases)==513 and len(retry)==sum(int(x['recovered']) for x in truth.values()),'arm coverage')
    baseline = {z['region']:z for z in rows(PREV,'u33-cover')}
    for name,z in truth.items():
        fixed = {arm:c for (region,arm),c in cases.items() if region==name}
        check(len(fixed) in (3,7) and int(z['closed'])==sum(int(c['complete']) for c in fixed.values()),
              'wrong completion count')
        for arm,c in fixed.items():
            check(c['optimum']==z['optimum'] and int(c['lower'])<=int(z['optimum'])<=int(c['score'])
                  and int(c['spent'])<=216*int(c['quota']) and
                  ((name,arm) in retry)==(c['complete']=='0'),'invalid outcome')
        selected = fixed['SELECT']
        prefix = 'BOTH' if 2*(int(selected['P'])-int(z['lower']))>int(selected['width']) else 'PR'
        tail = 'plain'
        if len(fixed)==7 and int(selected['width'])>=12:
            tail = {'11':'pairs','12':'cover'}.get(z['n'],'plain')
        check(selected==dict(fixed[prefix+'-'+tail],arm='SELECT'),'changed selector')
        if z['group']=='regression':
            r = baseline[name if name in baseline else name+'-full']
            c = fixed['PR-cover']
            spent = retry[name,'PR-cover']['reopening'] if name.startswith('hold-') and c['complete']=='0' else c['spent']
            check((r['optimum'],r['count'],r['spent'])==(z['optimum'],z['count'],spent)
                  and r['names'] in ('-',z['sha256']),'U33 regression')
    grants = rows(NOW,'u34-conditions')
    prior = {r['source'] for j in (32,33) for r in rows(PUB/f'A{j}-B{j}',f'u{j}-conditions')}
    check(len(grants)==len({r['source'] for r in grants})==12 and
          not {r['source'] for r in grants}&prior,'held-out donors')
    check({r['region'] for r in rows(NOW,'u34-grafts')}==
          {name for name,z in truth.items() if z['group'] in ('real','donor')},'physical replay')
    final = {z['region']:z for z in rows(NOW,'u34-shrink')}
    check(len(final)==8,'shrink population')
    for z in rows(NOW,'u34-survivors'):
        r = final[z['region']]
        check((r['optimum'],r['count'])==(z['optimum'],z['count']) and r['refuses']=='1' and
              int(r['reopened'])>int(r['quota']),'survivor oracle')
    # Distinguish original and reduced cases even when their region names
    # coincide. Every nine-row comparison must use a complete set of masks,
    # including the terminal for the physical exterior.
    needs = {}
    for z in rows(NOW,'u34-diagnostics'):
        r = (final if z['group']=='minimal' else truth)[z['region']]
        check(z['group']==r.get('group','minimal') and
              r['count']==z['count'] and z['optimum']==r['optimum'] and
              int(z['cap'])>=int(r['optimum']),'diagnostic population')
        if z['rows']=='9':
            needs[z['group'],z['region']] = int(r['n'])+1
    masks = {key:set() for key in needs}
    for z in rows(NOW,'u34-nine-floors'):
        key = z['group'],z['region']
        mask = int(z['mask'])
        check(key in needs and 0<mask<1<<needs[key] and mask.bit_count()==9 and
              mask not in masks[key] and int(z['excess'])>=0,'invalid exterior restriction')
        masks[key].add(mask)
    check(len(needs)==23 and all(len(masks[k])==comb(n,9) for k,n in needs.items()),
          'incomplete exterior coverage')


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
    d2 = upper('d2-upper',['box'],'best','A33','best',97)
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

    anchor = int(one(PREV,'b33-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b34-enrich-result',phase='direct',score='629')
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
          before+int(u['additional'])==after==int(u['common_B32'])+int(u['new_since_B32'])
          and int(u['common_B32'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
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

    old = root/'larch3-A33-B33.E0k2xWC6/proof'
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
