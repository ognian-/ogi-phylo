"""Small independent controls for non-nested, fractional and mixed cover improvements."""
from pathlib import Path
from random import Random
import sys
from optimal import check
from campaign import table
from a38_cover import groups,code,compute,METHODS
from a38_counter import alternatives,corrupt

FIELDS='method vertices constraints pivots mass weight numerator denominator'


def run(out):
    examples=[]
    domains=[]
    answers=[]
    for seed in (291,292,589):
        rng=Random(seed)
        offers={'root':100}
        flat={'root':100}
        for k in groups(3):
            name=code(k)
            offers['g'+name]=[rng.randint(1,63//(1<<(len(k)-1)))for _ in range(1<<len(k))]
            if len(k)>1:offers['s'+name]=[rng.randint(1,63)for _ in range(2)]
        for name,values in offers.items():
            if name=='root':continue
            for i,v in enumerate(values):
                flat[f'{name}.{i}']=v
        values,receipts=compute(3,offers)
        cert={r[0]:dict(zip(FIELDS.split(),map(str,r),strict=True))for r in receipts}
        check(values==alternatives(flat,cert),'contradictory covers')
        if seed==291:check(values['mixed']<values['best'],'ineffective sums')
        if seed==292:check(values['fractional']<values['cover']<values['cube'],'missing strict covers')
        if seed==589:check(int(cert['mixed']['denominator'])>1,'lost rounding example')
        refused=corrupt(flat,cert)
        examples.append((seed,*(values[k]for k in METHODS),refused))
        domains.extend((seed,k,v)for k,v in flat.items())
        answers.extend((seed,*r)for r in receipts)
    table(out/'cover.tsv','seed '+' '.join(METHODS)+' rejected',examples)
    table(out/'cover-cells.tsv','seed cell cap',domains)
    table(out/'cover-dual.tsv','seed '+FIELDS,answers)


if __name__=='__main__':
    run(Path(sys.argv[1]))
