"""Small checks supplementing the frozen A21 shared-index controls."""
from itertools import product

from a19_repack import check
from a21_modes_checks import check_parity, check_permutation, differential
from a22_modes import CHILD_METHODS, combine, lottery
from a22_modes_paid import necessary
from a22_modes_paired import DRAWS, plan


def check_certificates():
    # Each endpoint violates a different retained rule. Only the exact
    # midpoint satisfies both. At that point rule 3 remains necessary.
    points = {'left':{1:1,2:-1,3:1},'right':{1:-1,2:1,3:2}}
    selected = necessary(points,{1,2,3},3)
    check(selected==('left','right',1,2,3), 'bad rational witness')
    check(necessary(points,{1,2,3},2) is None,'unearned row necessity')
    old = [(i,i+1,i+2) for i in range(32)]
    new = old[6:]+[(60,61,62)]
    before = {(1,'direct'):old,(1,'modes'):old[::-1]}
    after = {(1,m):v for m,v in combine({'direct':old},{'direct':new,'modes':new},1).items()}
    draws = {(1,'draw'+str(i)):lottery(1,i,old) for i in range(15)}
    paired = plan(1,before,after,draws)
    check(paired['paired4']==after[1,'mix4'] and paired['paired7']==after[1,'mix7'],'quota difference')
    check(all(set(paired[m])<=set(paired['paired-union']) for m in DRAWS),'missed auxiliary draw')


def main():
    check_certificates()
    check_parity()
    check_permutation()
    differential()
    for x,y in product((0,2,4,7,9,27,32), repeat=2):
        before = [(i,i+1,i+2) for i in range(x)]
        after = [(i,i+1,i+2) for i in reversed(range(3,3+y))]
        choices = combine({'direct':before},{'direct':after,'modes':after[::-1]},11)
        check(tuple(choices)==CHILD_METHODS,'method mismatch')
        check(choices['direct']==after and choices['modes']==after[::-1], 'base order changed')
        for method, quota in (('mix4',4),('mix7',7),('rand4',4)):
            head = before[:quota] if method != 'rand4' else lottery(11,0,before)
            order = choices[method]
            check(len(head)==min(x,quota) and set(head)<=set(before),'bad retention')
            check(order==head+[q for q in after if q not in head][:32-len(head)],'fill or budget')
    print('49 retention cases checked')


if __name__ == '__main__':
    main()
