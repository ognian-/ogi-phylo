"""Repeat every deletion at which Select would suppress further search."""
from pathlib import Path
import sys
from unittest.mock import patch
from campaign import table
from optimal import check
from u30_run import rows
from u31_windows import Local
import u38_stall as stall
from u38_walk import policy


def force(r,arm,entry):
    path,depth,_,_=policy(r,arm,entry)
    return path,depth if r.size>=8 else 1,0,{'short2':2,'short4':4}[arm]if entry>r.lower else 0


def run(build,out):
    tests=[]
    starts=[]
    pending=[]
    def address(r):
        return r.start,r.above,tuple(r.tips.values()),r.width
    seen={}
    def submit(r):
        tag=address(r)
        if tag not in seen:
            seen[tag]=len(pending)
            pending.append(r)
        return seen[tag]
    for j,z in enumerate(rows(out/'stall.tsv')):
        r=Local(dict(z,region=stall.CASE,panel='random',offset=0,above=z['reference']))
        check(j==submit(r)==int(z['level']),'repeat case')
    initial=len(seen)
    with patch.object(stall,'policy',force):
        for j,r in enumerate(pending):
            for cut,s in stall.drops(r):
                if s.size>=11 and s.width>=16:
                    continue
                line,held=stall.scan(build,s,[])
                child=submit(s)if held else '-'
                tests.append((j,cut,child,*line))
                if held:
                    print(j,cut,child,*line,flush=True)
                    if child==initial+len(starts):
                        starts.append((child,stall.encode(s.start),format(s.above,'x'),
                                       ','.join(format(v,'x') for v in s.tips.values()),*line))
    fields='n width depth quota initial prefix entry cost2 cap2 cost4 cap4 spent2 spent4 optimum names strict'
    check(len(starts)+initial==len(pending),'lost extension')
    table(out/'ungated-check.tsv','level cut next '+fields,tests)
    table(out/'ungated.tsv','level start reference tips '+fields,starts)
    print(len(tests),'off gate',len(starts),'additional witnesses',flush=True)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
