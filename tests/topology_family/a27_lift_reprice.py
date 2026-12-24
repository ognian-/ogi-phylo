"""Exploratory integer retries using prices from all prior branch edges for split choice."""
from argparse import ArgumentParser
from collections import Counter
from fractions import Fraction
from math import floor
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import DEN
from a25_modes_base import writer
from a26_lift_reserve import BRANCH,RESULT
from a27_modes_base import current
from a27_lift_reserve import attempt


class Prior:
    """Transfer only an estimate of left/right gains. All node prices start from scratch."""
    def __init__(self,run):
        gain,count = Counter(),Counter()
        parents = {}
        for r in records(run/"seed-prices.tsv",BRANCH.split()):
            n,p = int(r["rank"]),r["branch"]
            num = int(r["numerator"])
            parents[n,p] = int(r["split"]),num
            if len(p)>1:
                site,previous = parents[n,p[:-1]]
                edge = site,p[-1]
                gain[edge] += min(DEN//10,max(0,num-previous))
                count[edge] += 1
        check(count,"no seed edges")
        mean = max(1,sum(gain.values())//sum(count.values()))
        self.mean = mean
        self.cost = {e:(gain[e]+4*mean)//(count[e]+4) for e in count}
        table(run/"prior.tsv","site child trials gain mean shrunk",
              ((*e,count[e],gain[e],mean,self.cost[e]) for e in sorted(count)))

    def __call__(self,model,box):
        choices = []
        values = model.f.h.getSolution().col_value
        for i,x in zip(model.f.sites,values,strict=True):
            cut = floor(x)
            left,right = x-cut,1+cut-x
            if min(left,right)>1e-7 and box[i][0]<=cut<box[i][1]:
                a = round(left*DEN)*self.cost.get((i,"L"),self.mean)
                b = round(right*DEN)*self.cost.get((i,"R"),self.mean)
                choices.append((10*min(a,b)+max(a,b),i,cut))
        return max(choices)[1:]


def small(run,s,fit):
    prior = Prior(run)
    path = run/"small-prices.tsv"
    stream = writer(path,BRANCH) if fit else records(path,BRANCH.split())
    results = []
    for r in records(run/"seed-results.tsv",RESULT.split()):
        n = int(r["rank"])
        if n not in s.small or int(r["strict"]):
            continue
        s.setup(n)
        gap = Fraction(int(r["gap_num"]),int(r["gap_den"]))
        result = attempt(n,gap,s,"rescue",[],511,stream,fit,prior)
        print(n,*s.k,result[9],result[-1],flush=True)
        results.append(result)
    if not fit:
        check(next(stream,None) is None,"unused small branch")
    table(run/"small-results.tsv",RESULT,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    small(a.run,current(a.run,a.data),a.fit)
