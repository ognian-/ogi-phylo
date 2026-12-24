"""Feed integral joint witnesses back into projected conditional site inequalities."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import records,check,table
from a19_repack_rows import terms,parse_terms,CAP
from a20_separate import UNIT
from a27_modes_base import current
from a27_soft import Layers
from a28_cut_branch import Memory,stream
from a28_cut_support import Support,CUT
from a28_cut_display import visit,PROOF,RESULT

# Large uncapped addresses outside the original leading panel, and the
# first display witness at rank 502. Freeze before these extra solves.
TRIALS = (502,952,1241,1107,1194)
WITNESS = 'rank wave vector'
REPORT = RESULT+' wave newcuts separated'


def run(src,data,fit):
    w = src/'bridge'
    w.mkdir(exist_ok=True)
    s = current(w,data)
    if not fit:
        from a28_tight import install
        install(s.b)
    model = Layers(s.b.proof.n,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    prior = Memory(src/'first/memory.tsv',None)
    output = stream(w/'prices.tsv',PROOF,fit)
    points = stream(w/'points.tsv',WITNESS,fit)
    if fit:
        rows = stream(w/'cuts.tsv',CUT,True)
    else:
        claimed = {}
        for r in records(w/'cuts.tsv',CUT.split()):
            claimed.setdefault((int(r['rank']),int(r['wave'])),[]).append(r)
    results = []
    for n in TRIALS:
        s.setup(n)
        guard = Support(s)
        bank = {}
        for wave in range(4):
            candidate = {}

            def terminal(p,box,site,x):
                if fit:
                    vector = terms({j:round(v) for j,v in enumerate(x) if round(v)})
                    points.writerow((n,wave,vector))
                else:
                    point = next(points)
                    check((int(point['rank']),int(point['wave']))==(n,wave),'wrong display witness')
                    vector = point['vector']
                full = parse_terms(vector)
                check(all(0<=j<len(box) for j in full)
                      and all(a<=full.get(j,0)<=b for j,(a,b) in enumerate(box)),'invalid support')
                check(all(sum(full.get(j,0)*c for j,c in row)>=b for row,b in p.rows),
                      'violated display or score row')
                check(s.b.base+sum(s.b.copies[i]*full.get(j,0) for j,i in site.items())<=CAP,
                      'unaffordable display witness')
                candidate.update({i:UNIT*full[j] for j,i in site.items() if j in full})

            budget = (255 if wave==0 else 511) if n==502 else 191
            result = visit(n,s,model,prior,list(bank),budget,fit,output,terminal=terminal)
            old = len(bank)
            if candidate and wave<3:
                if fit:
                    for q,tag in guard.discover(candidate):
                        if q not in bank:
                            bank[q] = tag
                            rows.writerow((n,wave,*tag))
                else:
                    for r in claimed.pop((n,wave),()):
                        q = guard.replay(r)
                        check(q not in bank,'duplicate cut')
                        bank[q] = r
            fresh = list(bank)[old:]
            hit = sum(sum(candidate.get(i,0)*c for i,c in body)<UNIT*rhs for body,rhs in fresh)
            results.append((*result,wave,len(fresh),hit))
            print(*results[-1],flush=True)
            if not hit:
                break
    if not fit:
        check(not claimed and next(points,None) is None and next(output,None) is None,'unread history')
    table(w/'d10-cuts-bridge.tsv',REPORT,results)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('run',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    run(a.run,a.data,a.fit)
