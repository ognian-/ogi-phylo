"""A30/B30/T30/U30 records on the same aligned named tips, score levels and old populations."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A29-B29',PUB/'A30-B30'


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
    d2 = upper('d2-upper',['box'],'best','A29','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','previous','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    start = int(one(PREV,'frontier',case='d10',population='candidate_upper')['current'])
    for name in ('d10-', 'u30-'):
        trace = rows(NOW,name+'stages')
        initial = start if name=='d10-' else middle
        baseline = int(trace[0]['target_total'])
        levels = [int(x['effective']) for x in trace]
        check(levels[0]==initial and levels==sorted(levels,reverse=True) and levels[-1]>0,
              'changed or nonmonotone global upper')
        check(all(int(x['effective'])-int(x['target_total'])==initial-baseline for x in trace),
              'outside parents changed')
        if name=='d10-':
            middle = levels[-1]
    yield 'd10',628,'candidate_upper',start,levels[-1]

    anchor = int(one(PREV,'b29-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b30-enrich-result',phase='direct',score='629')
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
          before+int(u['additional'])==after==int(u['common_B28'])+int(u['new_since_B28'])
          and int(u['common_B28'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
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

    old = root/'larch3-A29-B29.mhdFDpuN/proof/extension'
    for folder,prefix in ((src,'d10-'),(src.parent/'unified','u30-')):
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
        old = folder


def run():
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
