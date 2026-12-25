"""Mark both additional crossing spans. Verify against complete rebuilt frontiers."""
from pathlib import Path
import sys
from optimal import check
from b36_distance import ANCHORS,HERE,OBS,PICKS,build,inputs,call,rows


def compile_delta(folder):
    src = (HERE/'b31_distance_delta.cpp').read_text()
    for before,after in [('const Mask& target)','const Mask& target,const Mask& second)'),
                         ('span==target','(span==target || span==second)'),
                         ('roots && ordinary<g.nodes.size()', 'ordinary<g.nodes.size()'),
                         ('above.back() && !delta[2].empty()', 'above.back() || delta[2].empty()'),
                         ('s.test(argv[4]', '''if (!s.roots) {
        check(a.total==N(argv[6]) && b.total==N(argv[8]),"changed without a marked path");
    }
    s.test(argv[4]'''),
                         ('argc==13 || argc==14','argc==15'),
                         ('s.update(a,x,mask(argv[3]))','s.update(a,x,mask(argv[3]),mask(argv[14]))'),
                         ('argc==14?argv[13]:""','argv[13]')]:
        check(src.count(before)==1,'delta template')
        src = src.replace(before,after)
    (folder/'delta.cpp').write_text(src)
    build(folder,folder/'delta.cpp','delta')


def verify(folder,data,state,picks=PICKS):
    a,b = folder/'duo',folder/'batch'
    target = {int(r['state']):r['mask'] for r in rows(b/'active.tsv')}
    x,y = (target[i] for i in picks[2:])
    l,r = int(x,16),int(y,16)
    check(l&r and l&~r and r&~l,'marks must cross')
    u,v = inputs(a,state),inputs(b,state)
    check(u[0]==v[0] and not (int(u[0],16)&(l|r)),'wrong exterior')
    path = b/str(state)
    call(path/'delta.tsv',[folder/'delta',data/OBS,u[0],x,a/str(state),*u[1:],*v[1:],path,y],
         path/'delta.log')


if __name__=='__main__':
    folder,data = map(Path,sys.argv[1:3])
    for key in sys.argv[3:]:
        if key=='build':compile_delta(folder)
        else:verify(folder,data,int(key))
