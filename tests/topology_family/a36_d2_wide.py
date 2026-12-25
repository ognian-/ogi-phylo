"""Box 3 wide at slack two using all three 2322 slots."""
from collections import Counter
from pathlib import Path
import sys
from a35_d2 import check, problem, solve_four, table


def wide(data,out):
    mode,floor,raw,free,earned,miss = problem(data,out,'3-wide-2')
    check((mode,floor,earned,miss)==('four',16,(1,1,1,1),[]),'wrong grade')
    for s,bonus,tag in [(raw,earned,'3-wide-2'),(free,(),'3-wide-2-free')]:
        v = list(map(int,s.split()))
        n = v[2]
        counts = Counter(v[10:11+n])
        check(counts=={0:16,1:15,2:15,3:9,4:15,15:3} and v[7]==2,'lane admission')
        check(max(counts.values())+counts[15]+8+v[7]<=31,'lane carry')
        v[:2] = [16<<30,4_000_000_000_000]
        yield tag,bonus,' '.join(map(str,v))+'\n'


def run(data,out,tool):
    (out/'charts').mkdir(parents=True,exist_ok=True)
    costs = []
    for name,bonus,s in wide(data,out):
        dest = out/'charts'/f'{name}.json'
        check(not dest.exists(),'existing wide chart')
        row = solve_four(tool,s,bonus,dest)
        costs.append(row)
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',costs)
        check(row[1]=='ok','failed acquisition')


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
