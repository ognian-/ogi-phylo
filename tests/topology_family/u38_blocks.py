"""Retain the installed bits while tolerating a faulty triple address."""
from itertools import combinations
from optimal import check
from t29_live_open import save
from u38_damage import bits
from u38_tips import explicit,losses,shrink


def run(dest,tool,pool,old,unblocked,demands,gather,spr,checks):
    # A query stays binary. Calling two orientations of one triple
    # twice exposes both answers to the same possible faulty address.
    groups={}
    for i,q in enumerate(pool):
        label=q if type(q)==int else tuple(sorted(q))
        groups[label]=groups.get(label,0)|1<<i
    repeated=[x for x in groups.values()if x.bit_count()>1]
    check(len(pool)==61 and len(groups)==59 and len(repeated)==2,'changed addresses')

    def width(x):
        return x.bit_count()-sum(max(0,(x&t).bit_count()-1)for t in repeated)

    erased=shrink({x&~v for v in losses(pool)for x in demands},len(pool))
    def missed(panel):
        return [v for v in demands if width(v&panel)<3]

    check(old.bit_count()==24 and min(width(old&v)for v in demands)==1,
          'missing lower bound on additions')
    extra=((1<<len(pool))-1)^old
    history=[]
    options=[]
    for n in (2,3):
        current=missed(old)
        lost=[x for x in erased if not x&old]
        extensions=[]
        for add in combinations(bits(extra),n):
            v=sum(add)
            if all(x&v for x in lost) and all(width(x&(old|v))>=3 for x in current):
                extensions.append(v)
        # One removal loses at most one address. Even deleting all n-1
        # old bits cannot violate any of the omitted requirements.
        near=[x for x in demands if width(x&old)<n+2]
        critical=[x for x in erased if (x&old).bit_count()<n]
        for drop in combinations(bits(old),n-1):
            keep=old^sum(drop)
            need=[x for x in near if width(x&keep)<3]
            required=[x for x in critical if not x&keep]
            for v in extensions:
                use=v|keep
                if all(v&x for x in required)and all(width(use&x)>=3 for x in need):
                    check(not missed(use) and all(x&use for x in erased),'false transfer')
                    options.append(use)
        history.append(dict(new=n,drop=n-1,extensions=len(extensions),valid=len(options)))
        if options:break
    check(n==3 and len(set(options))==len(options)==2,'different exchange count')
    report=[]
    for index,key in enumerate([unblocked,*options]):
        chosen=[q for i,q in enumerate(pool)if key>>i&1]
        def names(v):
            return ','.join(str(x.bit_length()-1)for x in bits(v))
        distances=[]
        for group in (gather,spr):
            distances.append(min(width(x&key)for x in group))
        report.append(dict(test=index,size=len(chosen),addresses=width(key),
            removed=names(old&~key),added=names(key&~old),gather=distances[0],spr=distances[1]))
        if not index:
            check(min(distances)==2,'lost common fault')
            continue
        check(width(key)==25 and min(distances)>=3,'unsupported joint panel')
        result=explicit(dest,tool,'distinct'+str(index),chosen,1,checks,{})
        check(min(map(int.bit_count,result))==distances[0],'gather verification')
    save(dest/'spr-common.tsv',report)
    save(dest/'spr-common-search.tsv',history)
