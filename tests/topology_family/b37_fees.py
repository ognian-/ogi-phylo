"""Price all initial siblings and certify the sparse flag pass at every state."""
from pathlib import Path
import csv
import sys
import shutil
from b36_siblings import inputs,native,choose,budgets,eligibility
from b29_reply_verify import record,rows
from optimal import check


def receipt(sparse,times,dense):
    z=record(sparse)
    n=z['products']
    q=record(dense)
    check(z['jobs']==q['jobs'] and n==q['products'] and z['setup']==2*n==z['dense_visits']
          and z['visits']==n+z['outside'] and z['cold_visits']==z['visits']+z['setup']
          and z['upper']<=z['outside']<=n and z['inside']<=z['eligible']<=n
          and z['packed_joins']==2*z['inside']+3*z['upper']<=z['dense_joins']==5*n
          and z['flips']==1,'changed sparse credit')
    times=list(rows(times))
    check(len(times)==6 and all(q['first']==('dense','subset')[i%2]and i==int(q['repeat'])
          and min(int(q[k])for k in ('setup_ns','dense_ns','subset_ns'))>0 for i,q in enumerate(times)),
          'timings')


def run(binary,source,log,out,tmp,verify):
    check(__debug__,'assertions required')
    csv.field_size_limit(2**25)
    out.mkdir(parents=True,exist_ok=True)
    tmp.mkdir(parents=True,exist_ok=True)
    p=inputs(source,log,tmp)
    print(log.name,len(p[0]),'markets',len(p[3]),'sibling paths',flush=True)
    native(binary,'test',source,tmp)
    first=choose(tmp,out,log.name,*p,verify)
    native(binary,'buy',source,tmp)
    budgets(tmp,out,first,p[5],verify)
    receipt(tmp/'subset.tsv',tmp/'subset-time.tsv',tmp/'dependency-bill.tsv')
    if verify:
        check((out/'subset.tsv').read_bytes()==(tmp/'subset.tsv').read_bytes(),'changed subset')
        receipt(out/'subset.tsv',out/'subset-time.tsv',out/'passes.tsv')
    else:
        for name in ('subset','subset-time'):
            shutil.copyfile(tmp/(name+'.tsv'),out/(name+'.tsv'))
    with (tmp/'settled.txt').open('w')as f:
        for r in rows(out/'budgets.tsv'):
            if r['name'].endswith('_equal'):
                who=r['name'].split('_')[0]
                ids=first[r['name']][0]
                print(who,r['total'],len(ids),*sorted(ids),file=f)
    eligibility(log,tmp,out,p,verify)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:6]),'--check'in sys.argv)
