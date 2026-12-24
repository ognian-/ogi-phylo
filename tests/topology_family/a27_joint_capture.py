"""Recover the actual retained terminal menus during the independent A15 audit."""
import json
from pathlib import Path
import sys

import a15_d2 as audit
from a23_joint_mixed import check


def capture(data,out):
    saved = audit.verify_prices
    old = data/'larch3-A19-B19.eMcgLgLA/d2'
    names = json.loads((old/'names.json').read_text())
    folder = out/'choices'
    folder.mkdir()
    def prices(rows,ledger,wide,tree,local):
        winners = saved(rows,ledger,wide,tree,local)
        box = ledger[0]['box']
        if ledger[0]['branch']=='root':
            units = names[box]['units']
            check(sum(units)==wide,'changed wide region')
            terms = [[(p,str(m),v)for (p,m),v in
                      (local.get(t) or {(0,audit.fitch.leaves[t]):1}).items()]for t in units]
            terms.append([(p,str(m),v)for p,m,v in winners])
            (folder/f'{box}.json').write_text(json.dumps(terms))
        return winners
    audit.verify_prices = prices
    sys.argv = ['audit',str(data),str(data/'larch3-A17-B17.qrfvZtIE/d2-fixed/all')]
    audit.main()
    check(len(list(folder.glob('*.json')))==97,'incomplete terminal capture')


if __name__=='__main__':
    capture(*map(Path,sys.argv[1:]))
