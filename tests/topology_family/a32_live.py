"""One capped round of survivor pricing with all the newly earned support rows."""
from argparse import ArgumentParser
from pathlib import Path

from a19_repack import check
from a24_volume import Factors
from a28_reprice import Results, key
from a30_data import ADDR
from a31_groups import minimum
from a31_refine import Node
from a32_audit import all_visits
from a32_boxes import ledger
from a32_join import MAIN, incoming
from a32_moment import Pay
from a32_queue import run as selection, setup, fold

STEPS = 32
TARGETS = MAIN+(499,)
ACTIONS = 'step '+ADDR+' route kind mark members prior first second after total'
RESULT = ADDR+' previous root final'
CHARGES = 'decisions fits fit_ns tail_ns moment_ns products scans slots refused paid_rows'


def endpoint(root,data,states,study,boxes,mode):
    p,groups,prior,cells,_ = setup(root,data,TARGETS)
    checking = mode in ('check','ledger')
    charges = Pay(root,data,p,states,'live-',mode)
    actions = Results(root/'live-actions.tsv',ACTIONS,checking)
    receipt = Results(root/'d10-live.tsv',RESULT,checking)
    roots,children,caps = {},{},{}
    previous = {}
    for a,g in groups.items():
        n = a[0]
        if not states[n].pending or not prior[a]:
            continue
        initial = previous[a] = min(prior[a],study.joined.get(a,prior[a]))
        if not initial:
            continue
        tail,moment,fees = charges.request((*a,0,'r'),'root',g.need,g.ban)
        caps[a,'r'] = minimum(initial,tail),moment
        roots[a] = Node(tuple(cells[a]),g.need,g.ban,min(caps[a,'r']),fees)
    def totals():
        return {n:min(boxes[n][-2],sum(node.upper() for a,node in roots.items() if a[0]==n))
                for n in TARGETS if n in boxes}
    at_root = {a:node.cap for a,node in roots.items()}
    for step in range(1,STEPS+1):
        parent = totals()
        queue = ((x,y,d,a,path,node,act) for a,node0 in roots.items()
                 for x,y,d,path,node,act in node0.priorities('r',parent[a[0]]))
        best = min(queue,default=None)
        if best is None:
            break
        _,_,_,a,path,node,act = best
        kind,mark = act
        links,kids = [],[]
        for digit,(members,u,v) in enumerate(node.children(act)):
            check(members and node.need<=u and node.ban<=v and not u&v,'illegal refinement')
            branch = path+str(digit)
            cap = min(sum(c.upper for c in members),Factors(297,u,frozenset()).total)
            moment = cap
            fees = node.fees
            if (u,v)!=(node.need,node.ban):
                tail,moment,fees = charges.request((*a,0,branch),kind,u,v)
                cap = minimum(cap,tail)
            caps[a,branch] = cap,moment
            kids.append(Node(members,u,v,min(node.cap,cap,moment),fees))
            links.append((a,branch))
        children[a,path] = links
        node.kids = tuple(kids)
        actions.add((step,*a,path,kind,mark,len(node.cells),node.cap,
                     kids[0].cap,kids[1].cap if len(kids)==2 else '-',node.upper(),sum(totals().values())))
    final = fold(children,previous,caps,True)
    check(all(final[a]==node.upper() for a,node in roots.items()),'different survivor recombination')
    for a,z in previous.items():
        receipt.add((*a,z,at_root.get(a,0),final[a]))
    receipt.finish()
    actions.finish()
    charges.finish()
    cost = (len(children),len(charges.memo),*map(sum,zip(*charges.charges.values(),strict=True)))
    return {n:totals().get(n,r[-2]) for n,r in boxes.items()},cost


def run(root,data,mode):
    study = selection(root,data,'ledger')
    first,carry = all_visits(root,data)
    states = {**first,**carry}
    limits,_ = incoming(data)
    caps = {int(r['rank']):int(r['effective']) for r in limits}
    keys = {int(r['rank']):key(r) for r in limits}
    boxes,_ = ledger(root,states,study,caps,keys)
    return endpoint(root,data,states,study,boxes,mode)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','ledger'))
    a = cli.parse_args()
    print(run(a.out,a.data,a.mode))
