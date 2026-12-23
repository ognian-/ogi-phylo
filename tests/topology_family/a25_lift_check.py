"""Small exhaustive integer controls and malformed proof tests for A25."""
from itertools import product
from a19_repack import check
from a25_lift import Face,Ledger,eliminate


def reject(fn):
    try:
        fn()
    except AssertionError:
        return
    raise AssertionError("accepted malformed proof")


def exercise(p,premises,coefficients,result):
    ledger = Ledger.__new__(Ledger)
    ledger.faces = {j:Face(tuple((i,1) for i in sites),rhs,0,10) for j,(sites,rhs) in enumerate(premises)}
    proof = (p,*enumerate(coefficients))
    got = ledger.prove(proof,False)
    check(got==result,"wrong integer rounding")
    tested = 0
    for x in product(range(4),repeat=4):
        if all(sum(x[i-1] for i in sites)>=b for sites,b in premises):
            check(sum(x[i-1]*a for i,a in got[0])>=got[1],"lost an integer point")
            tested += 1
    check(tested>0,"vacuous control")
    reject(lambda:ledger.prove(proof[:-1],False))
    reject(lambda:ledger.prove((*proof,proof[1]),False))
    reject(lambda:ledger.prove((*proof[:-1],(proof[-1][0],-1)),False))
    reject(lambda:ledger.prove((4,*proof[1:]),False))
    return tested


def main():
    full = tuple((i,1) for i in range(1,5))
    trio = [((1,2),1),((1,3,4),1),((2,3,4),1)]
    tested = exercise(2,trio,[1,1,1],(full,2))
    # One conflicting pair and two missing triples, as at A24 rank 89.
    binary = {j:(1+sum(1<<i for i in body),0) for j,(body,b) in enumerate(trio)}
    check(list(eliminate(2,binary,range(3)))==[((0,1),(1,1),(2,1))],"missed unequal F2 support")
    children = [(tuple(i for i in range(1,5) if i!=k),2) for k in range(1,5)]
    tested += exercise(3,children,[1]*4,(full,3))
    tested += exercise(3,children,[2]*4,(tuple((i,2) for i,a in full),6))
    ternary = {j:(sum(1<<i for i in body),1) for j,(body,b) in enumerate(children)}
    lifts = set(eliminate(3,ternary,range(4)))
    check(lifts=={tuple(enumerate([t]*4)) for t in (1,2)},"wrong F3 scalings")
    print("integer controls",tested,"malformed proofs rejected",12)


if __name__=="__main__":
    main()
