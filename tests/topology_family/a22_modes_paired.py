"""Secondary exact controls on the A22 retention experiment.

Only the original control price receipts and frozen orderings are
prerequisites. All novel LP prices and transferred decisions are verified.
"""
from collections import defaultdict
from fractions import Fraction
from pathlib import Path
import os
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_forecast import atlas, jobs
from a22_forecast_reuse import Library
from a22_modes import NULLS, retain, location
from a22_modes_grade import read_orders, save, validate

SUPPLEMENT = '4cf294aeb6bbfb438d5fc369c3665a73fd353e47eee4ea6a03c76cbfc218250e'
REFRESH = ('paired-direct','paired-modes','paired4','paired7')
DRAWS = tuple('draw'+str(j) for j in range(1,NULLS))
CASES = ('parent box piece path method offered live violations strict reference type paid '
         'right num den discount margin scale solves pivots comparisons new_edges')


def plan(n, matched, after, draws):
    parent = matched[n,'direct']
    current = after[n,'direct']
    choices = {'paired-direct':parent, 'paired-modes':matched[n,'modes'],
               'paired4':retain(parent[:4],current), 'paired7':retain(parent[:7],current)}
    check(retain(draws[n,'draw0'],current)==after[n,'rand4'], 'wrong primary draw')
    for draw in DRAWS:
        choices[draw] = retain(draws[n,draw],current)
    check(tuple(choices)==(*REFRESH,*DRAWS),'unexpected supplementary methods')
    whole = sorted(set().union(*choices.values()))
    return {'paired-union':whole,**choices}


def trial(item):
    n,k,region,control,menus,cached = item
    domain = Domain(atlas(),region)
    domain.pair_rows = decode(control['clauses'])
    gap = domain.gaps(parse_terms(control['witness']))
    live = {q for q in menus['paired-union'] if domain.classify(q)=='shared'}
    # Some inherited rows lose a whole event, or collapse to pair rows.
    # An all-pairs feasible point must satisfy those already.
    check(all(sum(gap[j] for j in q)>=UNIT for q in set(menus['paired-union'])-live),
          'violated unlicensed charge')
    lib = Library(domain,live)
    lib.add('pairs',control)
    output,prices = [],[]
    if cached is not None:
        source = iter(cached)
    for method, seq in menus.items():
        valid = frozenset(q for q in seq if q in live)
        hits = sum(sum(gap[i] for i in q)<UNIT for q in valid)
        result = lib.find(valid)
        work = (0,0,0,0)
        if result is None:
            head = (n,*k,method)
            row = domain.solve(head,valid) if cached is None else next(source)
            domain.verify(head,valid,row)
            prices.append(tuple(row.values()))
            lib.add(method,row)
            work = tuple(int(row[x]) for x in ('rounds','pivots','comparisons','new_edges'))
            result = ('solve',method,'-',Fraction(0))
        strict,paid,discount,value,scale = lib.certify(valid,result)
        kind,left,right,ratio = result
        output.append((n,*k,method,len(seq),len(valid),hits,int(strict),left,kind,encode(sorted(paid)),
                       right,ratio.numerator,ratio.denominator,discount,value,scale,*work))
    if cached is not None:
        check(next(source,None) is None,'unconsumed secondary fit')
    check(output[0][8] == max(r[8] for r in output),'nonmonotone union')
    return prices,output


def acquire(data,run,out):
    pin(Path(__file__).with_name('a22_modes_paired_protocol.txt'),SUPPLEMENT)
    validate(data,run,out)
    wave = ledger(run/'proof',12)
    live = {int(r['parent']):r for r in records(run/'forecast/control-prices.tsv',FIELDS.split())
            if r['strict']=='0'}
    previous = {int(r['parent']):r for r in records(run/'forecast/parent-pairs.tsv') if r['strict']=='0'}
    check(live.keys()<=previous.keys(),'eligible child with already closed parent')
    matched, after, draws = (read_orders(out/p) for p in ('matched-order.tsv','after.tsv','draws.tsv'))
    path = out/'paired-prices.tsv'
    refit = os.environ.get('A22_REFIT')=='1'
    source = defaultdict(list)
    if not refit:
        if not path.exists():
            path = data/'larch3-A22-B22.UlN4aieW/modes/paired-prices.tsv'
        pin(path, '20b034d6cdae2c8ede2b73d417259b33a7fc107ea3600c066c7ff6a473303f9d')
        for r in records(path,FIELDS.split()):
            n = int(r['parent'])
            check(n in live and location(r)==location(live[n]),'wrong pricing address')
            source[n].append(r)
    tasks = [(n,location(r),wave[location(r)],r,plan(n,matched,after,draws),None if refit else source[n])
             for n,r in live.items()]
    bank = Atlas(Bank(data))
    workers = int(os.environ.get('A22_WORKERS','1'))
    receipts, cases = [],[]
    for i,(prices,output) in enumerate(jobs(bank,trial,tasks,workers),1):
        receipts.extend(prices)
        cases.extend(output)
        print('paired',i,'of',len(tasks),'models',len(receipts),flush=True)
    table(out/'paired-prices.tsv',FIELDS,receipts)
    table(out/'paired-cases.tsv',CASES,cases)
    files = ['paired-cases.tsv','paired-prices.tsv','matched.sha256','results.sha256']
    save(out,run,'paired',files,['proof/leaves-12.tsv','forecast/control-prices.tsv','forecast/parent-pairs.tsv'])


if __name__ == '__main__':
    acquire(*map(Path,sys.argv[1:]))
