"""Pack inconsistent systems of exact slack equations modulo 2 and 3."""
from collections import Counter
from a19_repack import check
from a19_repack_rows import DEN


def equations(bank, rows, box, dual):
    """Return integral nonnegative deviations with their remaining dual prices."""
    reduced = {i:DEN*c for i,c in bank.copies.items()}
    terms = []
    for j,w in sorted(dual.items()):
        body,bound = rows[j]
        live = []
        for i,a in body:
            reduced[i] -= a*w
            lo,hi = box[i]
            if lo==hi:
                bound -= a*lo
            else:
                live.append((i,a))
        terms.append((w,tuple(live),bound))
    for i,r in sorted(reduced.items()):
        lo,hi = box[i]
        if r and lo<hi:
            terms.append((abs(r),((i,1),),lo if r>0 else hi))
    return terms


def bits(x):
    while x:
        b = x & -x
        yield b.bit_length()-1
        x ^= b


def binary(terms,order):
    basis = {}
    for j in order:
        _,a,b = terms[j]
        row = b&1
        for i,v in a:
            if v&1:
                row ^= 1<<i
        coeff = 1<<j
        while row>1:
            pivot = row.bit_length()
            if pivot not in basis:
                basis[pivot] = row,coeff
                break
            v,w = basis[pivot]
            row ^= v
            coeff ^= w
        if row==1:
            return tuple(i+1 for i in bits(coeff))
    return ()


def add(a,b,c,d):
    """Signed bit planes in F3, with opposite nonzero signs cancelling."""
    return ((a&~(c|d)) | (c&~(a|b)) | (b&d),
            (b&~(c|d)) | (d&~(a|b)) | (a&c))


def ternary(terms,order):
    basis = {}
    for j in order:
        _,body,rhs = terms[j]
        a,b = int(rhs%3==1),int(rhs%3==2)
        for i,v in body:
            if v%3==1:
                a |= 1<<i
            elif v%3==2:
                b |= 1<<i
        x,y = 1<<j,0
        while (a|b)>1:
            pivot = (a|b).bit_length()
            if b.bit_length()==pivot:
                a,b,x,y = b,a,y,x
            if pivot not in basis:
                basis[pivot] = a,b,x,y
                break
            p,q,r,s = basis[pivot]
            a,b = add(a,b,q,p)
            x,y = add(x,y,s,r)
        if (a|b)==1:
            return tuple((i+1 if (x>>i)&1 else -i-1) for i in bits(x|y))
    return ()


def pack(terms,gap):
    """Most valuable bottleneck circuit first. The greedy packing is bounded."""
    left = [w for w,a,b in terms]
    total,proof = 0,[]
    for _ in range(6):
        order = sorted((j for j,v in enumerate(left) if v),key=lambda j:-left[j])
        candidates = []
        for modulus,find in ((2,binary),(3,ternary)):
            support = find(terms,order)
            if support:
                value = min(left[abs(i)-1] for i in support)
                candidates.append((value,-len(support),-modulus,support))
                if total+value>gap:
                    break
        if not candidates:
            break
        value,_,negative,support = max(candidates)
        for i in support:
            left[abs(i)-1] -= value
        total += value
        proof.append(",".join(map(str,(-negative,value,*support))))
        if total>gap:
            break
    return total,";".join(proof) or "-"


def replay(terms,text):
    """Direct sparse integer verification, independent of both eliminators."""
    left = [w for w,a,b in terms]
    total = 0
    for encoded in [] if text=="-" else text.split(";"):
        p,value,*ids = map(int,encoded.split(","))
        check(p in (2,3) and value>0 and ids and len(ids)==len(set(map(abs,ids))),"invalid circuit")
        coeff,rhs = Counter(),0
        for i in ids:
            j = abs(i)-1
            check(0<=j<len(terms) and left[j]>=value,"overspent circuit")
            left[j] -= value
            _,body,b = terms[j]
            sign = 1 if i>0 else -1
            rhs += sign*b
            for k,c in body:
                coeff[k] += sign*c
        check(rhs%p and all(v%p==0 for v in coeff.values()),"no inconsistency")
        total += value
    return total
