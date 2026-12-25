"""A four-tip example on the two sides of the 64-join deadline."""
from itertools import product
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode
from u35_census import Panel,alignment,text
from u37_contingent import scan,literal
from u37_witness import prices,pair_charge


def example(build,out):
    panel=Panel(4)
    seed=panel.full[0]
    masks=[[3],[13]]
    p,h=prices(build,panel,seed,masks)
    b,o,_=scan(4,p,h,1)
    f,a,mask,first=literal(p,b,(0,1),0)
    check((f,a)==pair_charge(p,b)==(65,63) and first and p[0,first]!=p[1,first],
          'different deadline')
    candidates=[]
    for i,words in enumerate(masks):
        spent,action=min((int(b[j,i]),j)for j in range(len(b))if j>>(first-1)&1)
        rest=action^(1<<(first-1))
        check(rest.bit_count()<=1,'not a two-step policy')
        candidates.append((words[0],''.join(alignment(4,words)),encode(seed),text(panel.own[0]),text(p[i]),
            text(b[:,i]),int(o[i]),mask,first,int(p[i,first]),rest.bit_length(),spent))
    check(max(r[-1] for r in candidates)==a and min(b.max(axis=1))==f,'counterfactual mismatch')
    table(out/'contingent-deadline.tsv','mask tips tree choices prices bills oracle fixed first answer second spent',
          candidates)


if __name__=='__main__':
    example(*map(Path,sys.argv[1:]))
