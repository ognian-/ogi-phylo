"""Price the next disjoint target slice and preserve enclosing caps throughout."""
from pathlib import Path
import sys
from a19_repack import check
from a28_reprice import Results
from a36_balance import balance
from a36_campaign import search
from a36_words import Study
from a37_bands import run
from a37_proof import first,incoming,init,PANEL,BUDGET,SPLITS


def sweep(root,data,mode,start=first,bands=run,source=incoming,reset=init,ranks=PANEL,
          study=Study,work=BUDGET,splits=SPLITS,waves=8):
    states,(panel,_,roots,one,signed,_)=start(root,data,'fit'if mode=='fit'else'check')
    post=bands(root,data,states,panel,roots,signed,'fit'if mode in ('fit','bands')else'check')
    early,updated,late=search(root,data,states,panel,roots,post,'check'if mode=='check'else'fit',
                              study,work,waves)
    summary=Results(root/'d10-targets.tsv','rank box piece path groups surviving pending point prior seed '
                    'roots signed bands shallow start integer finish inner',mode=='check')
    for n in panel.ranks:
        cap=panel.limits[n]
        surviving=[t for a,t in roots.items()if a[0]==n]
        values=[cap,cap if surviving else 0,one[n],signed[n],post[n],early[0][n],early[-1][n],
                updated[n],late[1][n],late[-1][n]]
        check(all(l>=r>=0 for l,r in zip(values,values[1:])),'increased final bound')
        summary.add((n,*panel.keys[n],len(surviving),sum(t.upper()>0 for t in surviving),
                     len(states[n].pending),int(states[n].cover.terminal is not None),*values))
    summary.finish()
    balance(root,data,mode=='check',ranks,source,reset,63,work,splits)


if __name__=='__main__':
    sweep(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3])
