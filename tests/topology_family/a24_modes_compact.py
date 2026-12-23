"""A24 differential proof. Can either nonclique debit suffice on its own?"""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a21_forecast_oracle import Domain, decode, encode
from a21_modes import digest
from a22_modes import location
from a24_modes_inputs import A23
from a24_modes_prices import BASE, HEADER, Offered, audit, fit, residual


def compact(data,root,generate):
    witness=next(r for r in records(root/'inputs.tsv') if r['case']=='40')
    addr=[witness[k] for k in BASE.split()]
    wave=ledger(data/A23/'proof',14)
    model=Domain(Atlas(Bank(data)),wave[location(witness)])
    original=parse_terms(witness['witness'])
    before=model.gaps(original)
    clique=next(r for r in records(root/'prices.tsv') if r['case']=='40' and r['stage']=='clique')
    after=model.gaps(parse_terms(clique['witness']))
    old=[(1,*q) for q in decode(witness['clauses'])]
    full={tuple(map(int,line.split())) for line in (root/'charges/40.tsv').read_text().splitlines()}
    shared={q for q in full if len(q)==q[0]+2}
    check(len(shared)==129,'changed clique menu')
    paid=decode(next(r for r in records(root/'d10-modes-closures.tsv')
                     if r['case']=='40' and r['stage']=='all')['paid'])
    check(len(paid)==2,'unexpected support')
    if not generate:
        source=records(data/'larch3-A24-B24.zSsgzIxi/modes/compact-prices.tsv',HEADER.split())
    fits,output=[],[]
    for i,q in enumerate(paid,1):
        conflicts=[t for t in combinations(q[1:],2) if model.disjoint(*t)]
        for base,bank in (('alone',set()),('clique',shared)):
            menu=bank|{q}
            header=(*addr,base+str(i))
            offered=Offered(menu,model.space)
            proposal=fit(model,header,offered,old,original) if generate else next(source)
            strict,used,_,_=audit(model,header,menu,old,offered,proposal)
            check(not strict or q in used,'debit not needed')
            fits.append(tuple(proposal.values()))
            output.append((base,*q,encode(conflicts),residual(before,q),residual(after,q),int(strict),
                           encode(sorted(used)),proposal['numerator'],proposal['denominator']))
    check(generate or next(source,None) is None,'unconsumed fits')
    table(root/'compact-prices.tsv',HEADER,fits)
    table(root/'d10-modes-compact.tsv','base debit i j k l conflicts before after strict paid numerator denominator',output)
    with (root/'compact.sha256').open('w') as stream:
        for path in ('compact-prices.tsv','d10-modes-compact.tsv','d10-modes-kinds.tsv','report.sha256'):
            print(digest(root/path),' '+path,file=stream)


if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('data',type=Path)
    p.add_argument('root',type=Path)
    p.add_argument('--generate',action='store_true')
    compact(**vars(p.parse_args()))
