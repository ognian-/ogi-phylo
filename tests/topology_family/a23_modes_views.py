"""Two pre-split observations of each signed wave-13 parent."""
from pathlib import Path
import json
import sys
import time

from a19_repack import check, records
from a19_repack_rows import Bank, Conditions
from a20_crossprice import Atlas
from a20_separate import verify_primal
from a21_inputs import parents
from a21_modes import Supports, rank
from a21_modes_grade import row_gaps
from a22_modes import location
from a23_inputs import predecessor


def receive(path, ordered, matched):
    deadline = time.monotonic()+1200
    def delay():
        check(time.monotonic() < deadline, 'waiting for pre-split points')
        time.sleep(1)
    while not path.exists() or path.stat().st_size==0:
        delay()
    with path.open() as stream:
        fields = stream.readline().rstrip().split('\t')
        for p,k in enumerate(ordered,1):
            offset = stream.tell()
            line = stream.readline()
            while not line.endswith('\n'):
                delay()
                stream.seek(offset)
                line = stream.readline()
            row = dict(zip(fields,line.rstrip().split('\t'),strict=True))
            check(location(row)==k and (not matched or int(row['parent'])==p),'wrong parent')
            yield p,k,row


def build(data,run,out,view):
    matched = view=='matched'
    check(view in ('base','matched'), 'unknown relaxation')
    source = run/('forecast/parent-pairs-prices.tsv' if matched else 'proof/parents.tsv')
    old = predecessor(data)
    ordered = parents(old)
    out.mkdir(exist_ok=True,parents=True)
    atlas = Atlas(Bank(data))
    supports = Supports(atlas)
    with (out/(view+'.jsonl')).open('x') as stream:
        for p,k,r in receive(source,ordered,matched):
            item = dict(parent=p,key=k,witness=r['witness'])
            if r["witness"]=="-":
                check((matched and r.get("strict")=="1") or (not matched and p==84),'unexpected price')
            else:
                cond = Conditions(atlas.b,*old[k][:2])
                cond.strengthen()
                x = verify_primal(atlas.b,cond,r['witness'])
                order, detail = rank(supports,cond,x,p)
                # Full all-pair license is separately checked by the
                # producer, including absent indexed conflict pairs.
                item.update(order=order, detail=detail, gaps=row_gaps(atlas,x), work={k:int(v) for k,v in supports.last.items()})
            stream.write(json.dumps(item,separators=(',',':'))+'\n')
            stream.flush()
            print(view,p,len(item.get('detail',[])),flush=True)


if __name__ == '__main__':
    build(*map(Path,sys.argv[1:4]),sys.argv[4])
