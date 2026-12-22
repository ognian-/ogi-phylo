"""Small exact explanations for the differential residual wins.

Verify row necessity in the full offer menu and separately within a
sparse inclusion-minimal certificate. All LP and transfer checks are
local to a single signed domain.
"""
from argparse import ArgumentParser
from collections import defaultdict
from fractions import Fraction

from pathlib import Path
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank
from a20_crossprice import Atlas
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_forecast_reuse import Library, margin
from a22_modes import location
from a22_modes_grade import save
from a23_modes_checks import validate
from a23_modes_grade import panels


def datasets(run,out,sibling):
    prefix = 'siblings-' if sibling else ''
    aux = 'aux-siblings' if sibling else 'aux'
    values,prices = defaultdict(dict),defaultdict(dict)
    for path in (run/'forecast'/(prefix+'cases.tsv'),out/(aux+'-cases.tsv')):
        for r in records(path):
            values[location(r)][r['method']] = int(r['strict'])
    for tag,path in (('menu',run/'forecast'/(prefix+'menu-prices.tsv')),('aux',out/(aux+'-prices.tsv'))):
        for r in records(path,FIELDS.split()):
            prices[location(r)][tag+'/'+r['stage']] = r
    return values,prices


def smallest(lib,active):
    options = []
    for name,(result,charges) in lib.duals.items():
        loss = sum(v for q,v in charges.items() if q not in active)
        if loss<margin(result):
            count = len(set(charges)&active)
            options.append((count,loss,name))
    _,loss,name = min(options)
    plan = ('floors' if loss else 'support',name,'-',Fraction(0))
    return plan, lib.certify(active,plan)


def acquire(data,run,out,fit):
    old,_,banks,menus = validate(data,run,out)
    wave = ledger(run/'proof',14)
    problem = Atlas(Bank(data))
    catalogs = {key:datasets(run,out,key=='siblings') for key in ('main','siblings')}
    if not fit:
        source = records(run/'modes/need-prices.tsv',FIELDS.split())
    tested,compact,priced = [],[],[]
    for label,n,k,control,first in panels(run,out,old,banks,menus):
        cases,prices = catalogs[label]
        status = cases[k]
        if status['direct'] or status['matched'] or not status['bank']:
            continue
        arm = 'residual-modes' if status['residual-modes'] else 'bank'
        domain = Domain(problem,wave[k])
        domain.pair_rows = decode(control['clauses'])
        seq = menus[n,'residual-modes'] if arm=='residual-modes' else sorted(banks[n])
        active = frozenset(q for q in seq if domain.classify(q)=='shared')
        lib = Library(domain,active)
        for tag,r in dict(pairs=control,first=first,**prices[k]).items():
            lib.add(tag,r)

        def drop(scope,ordered,q):
            offered = ordered-{q}
            choice = lib.find(offered)
            if choice is None:
                tag = 'drop'+str(len(priced)+1)
                head = (n,*k,tag)
                r = domain.solve(head,offered) if fit else next(source)
                domain.verify(head,offered,r)
                lib.add(tag,r)
                priced.append(tuple(r.values()))
                choice = ('solve',tag,'-',Fraction(0))
            strict,paid,discount,value,scale = lib.certify(offered,choice)
            kind,l,r,ratio = choice
            u,v = ratio.numerator,ratio.denominator
            if strict:
                excess = '-'
            else:
                x = lib.points[l][q]
                y = x if r=='-' else lib.points[r][q]
                excess = (v-u)*x+u*y
                check(excess>0,'nonessential charge')
            def rank(m):
                menu = menus[n,m]
                return menu.index(q)+1 if q in menu else '-'
            tested.append((label,n,*k,arm,scope,len(ordered),*q,rank('direct'),rank('matched'),
                rank('residual-direct'),rank('residual-modes'),rank('residual-shuffle'),
                lib.points['pairs'][q],lib.points.get('first',{}).get(q,'-'),int(not strict),
                kind,l,r,u,v,excess,encode(sorted(paid))))
            return strict,paid

        plan,(strict,initial,*_) = smallest(lib,active)
        check(strict and initial,'no sparse receipt')
        required = {q for q in sorted(initial) if not drop('full',active,q)[0]}
        # A row outside the original strict support cannot be necessary.
        # Minimize that support itself. Earlier failed deletions remain
        # impossible when more rows are removed by monotonicity.
        reduced = initial
        for q in sorted(initial):
            if q in reduced:
                strict,paid = drop('support',reduced,q)
                if strict:
                    reduced = paid
        choice,(strict,proof,loss,value,scale) = smallest(lib,reduced)
        check(strict and proof==reduced and required<=reduced,'inconsistent minimality')
        compact.append((label,n,*k,arm,len(active),encode(sorted(required)),encode(sorted(initial)),
                        encode(sorted(reduced)),choice[1],loss,value,scale))
        print(label,n,arm,'inclusion-minimal',sorted(reduced),'required',sorted(required),flush=True)
    check(fit or next(source,None) is None,'unconsumed necessity fits')
    table(out/'need-prices.tsv',FIELDS,priced)
    table(out/'d10-modes-necessity.tsv','cohort parent box piece path method scope shared i j k direct matched '
          'residual_direct residual_modes residual_shuffle pre post necessary type left right numerator denominator '
          'excess paid',tested)
    table(out/'d10-modes-sparse.tsv','cohort parent box piece path method shared necessary initial minimal '
          'reference discount margin scale',compact)
    save(out,run,'necessity',['aux.sha256','aux-siblings.sha256','need-prices.tsv',
         'd10-modes-necessity.tsv','d10-modes-sparse.tsv'],
         ['forecast/'+p+t+'.tsv' for p in ('','siblings-') for t in ('cases','menu-prices')])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('data','run','out'):
        p.add_argument(name,type=Path)
    p.add_argument('--fit',action='store_true')
    acquire(**vars(p.parse_args()))
