"""Diagnostic for the two historical contact misses. All optimal exterior profiles."""
from collections import Counter,defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from a15_founder import check,table
from a15_founder_native import digest
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical
from t26_response_core import conditional
from t27_response_frame import HERE,OLD,t26_live,load

OUT='t27-response-boundary.tsv'
WITNESSES=(('T26',46101,0,6),('primary',49101,6,7))


def keep(chart,key,q,n):
    if key not in chart or q<chart[key][0]:
        chart[key]=(q,n)
    elif q==chart[key][0]:
        chart[key]=(q,n+chart[key][1])


def contexts(e,menu,region):
    """Orient the UA path toward region, carrying exact exterior price and count."""
    inside=defaultdict(dict)
    for m,t in e.tips.items():
        if not m&region:inside[m][t.profile]=(0,1)
    for m,(a,b) in sorted(menu):
        if m&region:continue
        for x,(p,n) in inside[a].items():
            for y,(q,k) in inside[b].items():
                z,h=e.fitch.join(x,y)
                keep(inside[m],z,p+q+h,n*k)
    out=defaultdict(dict)
    out[e.full][e.fitch.leaves[0]]=(0,1)
    for m,(a,b) in sorted(menu,reverse=True):
        if m&region!=region or m==region:continue
        if a&region!=region:a,b=b,a
        if a&region!=region:continue
        for x,(p,n) in out[m].items():
            for y,(q,k) in inside[b].items():
                z,h=e.fitch.join(x,y)
                keep(out[a],z,p+q+h,n*k)
    return out[region]


def local(e,source,region,shared):
    nodes=e.tips.copy()
    for m,(x,y) in sorted(source):
        if m&region==m:nodes[m]=e.join(nodes[x],nodes[y])
    original=nodes[region]
    for m,(x,y) in sorted(shared):nodes[m]=e.join(nodes[x],nodes[y])
    changed=nodes[region]
    check(original.cost==changed.cost==10 and
          literal_tree(changed)-literal_tree(original)==shared,'wrong six-tip exchange')
    return original,changed


def case(e,name,folder,g,j,group,family):
    source=t26_live.timeline(e,folder,g)
    packet=uncode(group['items'][j]['packet'])
    region=max(m for m,v in family)
    check(region.bit_count()==6,'wrong region')
    current=literal_tree(source[0]['tree'])
    a,b=local(e,current,region,family)
    base=uncode(group['base'])
    grants=frozenset()
    site=e.active.index(152)
    def mask(x):
        return (x>>(4*(len(e.active)-1-site)))&15
    check((mask(a.profile),mask(b.profile))==(10,2),'wrong inside masks')
    for h in range(3):
        if h:grants|=literal_tree(source[h]['donor'])
        free=base|(grants if h else current)
        menu=free|packet
        check(not free&packet,'packet was supplied')
        check(literal_tree(a)<=(current if not h else literal_tree(source[h]['donor'])),
              'changed six-tip context')
        prices=contexts(e,menu,region)
        def charge(t,x):
            return prices[x][0]+t.cost+e.fitch.join(t.profile,x)[1]
        def winner(t):
            best=min(charge(t,z) for z in prices)
            return best,{z:n for z,(u,n) in prices.items() if charge(t,z)==best}
        direct,contexts_a=winner(a)
        alternate,contexts_b=winner(b)
        check(alternate==direct+int(h==2),'wrong profile surcharge')
        for z in contexts_a:
            left=e.fitch.empty(a.profile&z)
            right=e.fitch.empty(b.profile&z)
            expected=8 if h==2 else 10
            check(mask(z)==expected and
                  right-left==(1<<(4*(len(e.active)-1-site)) if h==2 else 0),
                  'different exterior response')
        # A complete count agreement excludes bypassing optimal derivations.
        q,n,hist,_=conditional(e,menu,packet,Counter(),True)
        ca,cb=sum(contexts_a.values()),sum(contexts_b.values())
        check(direct==q and n==ca+(cb if alternate==q else 0),'nonexhaustive exchange')
        bg,count,w=price(e,free)
        histogram=Counter()
        for bitfield,volume in hist.items():
            used={r for k,r in enumerate(sorted(packet)) if bitfield>>k&1}
            key=int(bool(used&family))+2*int(bool(used-family))
            check(len(used)==2*key.bit_count(),'unpaired permission')
            histogram[key]+=volume
        check(bg==q and count==histogram[0] and histogram[1]+histogram[3]==
              (cb if alternate==q else 0),'wrong usage accounting')
        yield [name,g,j,h,region.bit_count(),153,a.cost,b.cost,'CT','C',
               'T' if h==2 else 'CT',direct,alternate,len(contexts_a),len(contexts_b),
               ca,cb,n,*[histogram[k] for k in range(4)],n-count,encode(family)]


def proof(root,archive,tables):
    e=Physical(root,'d10')
    groups=[load(archive/'train.json')[0][0],load(archive/'prefix.json')[6]]
    family=frozenset.intersection(*(uncode(group['items'][j]['packet'])
                  for (name,start,g,j),group in zip(WITNESSES,groups,strict=True)))
    check(len(family)==2,'missing shared pair')
    output=[]
    for (name,start,g,j),row in zip(WITNESSES,groups,strict=True):
        t26_live.START=start
        folder=(root/OLD if name=='T26' else archive.parent)/'temporal'
        output.extend(case(e,name,folder,g,j,row,family))
    table(tables/OUT,'panel group packet h tips site inside_old inside_new mask_old mask_new '
          'exterior score_old score_new outside_old outside_new count_old count_new total '
          'neither shared_only other_only both extra shared',output)


def main(phase,root,campaign,tables):
    archive=campaign/'response'
    path=archive/'boundary.sha256'
    def manifest():
        return ''.join(f'{digest(folder/k)}  {k}\n' for folder,k in
                       [(HERE,'t27_response_boundary.py'),(archive,'train.json'),
                        (archive,'prefix.json'),(tables,OUT)])
    if phase=='run':
        proof(root,archive,tables)
        path.write_text(manifest())
    else:
        check(phase=='check' and path.read_text()==manifest(),'boundary receipt drift')
        with TemporaryDirectory(dir=archive) as tmp:
            proof(root,archive,Path(tmp))
            check(digest(Path(tmp)/OUT)==digest(tables/OUT),'context drift')
    print('T27 exterior contexts verified')


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
