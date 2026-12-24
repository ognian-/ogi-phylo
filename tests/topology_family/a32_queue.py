"""Compare immediate and delayed integer moments over exactly the same decision tree."""
from argparse import ArgumentParser
from dataclasses import dataclass
from pathlib import Path
from types import SimpleNamespace
from functools import lru_cache

from a19_repack import check, records
from a24_volume import Factors
from a28_reprice import Results
from a30_data import ADDR
from a31_audit import panel_walks
from a31_data import Panel
from a31_groups import RANKS, common, minimum
from a31_refine import Node
from a31_report import owner
from a31_screen import screen
from a32_join import A31, MAIN, LIFTS, lift, incoming, TRANSFER
from a32_moment import Pay

ACTIONS = 'arm step '+ADDR+' route kind mark members prior first second after total'
CARDS = ADDR+' route kind marks members tail moment'
BASES = ADDR+' members live mass previous'
ARMS = ('delayed','online')
BUDGET = 80


@lru_cache(maxsize=1)
def frozen(root,data):
    caps,_ = incoming(data)
    p = Panel(data,RANKS)
    src = data/A31
    walks = panel_walks(src,data,p)
    entries,_ = common(src,data,p,walks,'ledger')
    cells,caps0,_ = screen(src,p,entries,'ledger')
    return caps,p,src,walks,entries,cells,caps0


def setup(root,data,targets=MAIN):
    caps,p,src,saved,entries,cells,caps0 = frozen(root,data)
    walks = saved.copy()
    prior = {owner(r):int(r['final']) for r in records(src/'d10-groups.tsv') if int(r['rank']) in targets}
    p.limits = {int(r['rank']):int(r['effective']) for r in caps}
    groups = {g.address:g for g in p.groups if g.address[0] in targets}
    check(prior.keys()==groups.keys(),'unmatched U31 group')
    transfers = {int(r['rank']):r for r in records(root/'d10-transfer.tsv',TRANSFER.split())}
    for n in targets:
        row = transfers[n]
        bank = list(walks[n].bank)
        for g in LIFTS:
            if int(row[f'free_{g[-1]}'])==0 and lift(*g) not in bank:
                bank.append(lift(*g))
        walks[n] = SimpleNamespace(bank=bank)
        check(p.limits[n]<=sum(prior[a] for a in groups if a[0]==n),'excessive U31 cap')
    for a,g in groups.items():
        check(prior[a]<=caps0.get(a,entries[a].cap) and
              (not prior[a] or cells[a]),'lost U31 hierarchy')
    return p,groups,prior,cells,walks


def aggregate(p,counts):
    return {n:min(p.limits[n],sum(v for a,v in counts.items() if a[0]==n)) for n in MAIN}


def fold(children,roots,ledger,moments):
    """Recover the entire descent from independent per-quote caps at used paths."""
    raw = {k:min(row) if moments else row[0] for k,row in ledger.items()}
    for k in sorted(children,key=lambda item:-len(item[1])):
        raw[k] = min(raw[k],sum(raw[t] for t in children[k]))
    return {a:min(v,raw.get((a,'r'),v)) for a,v in roots.items()}


def commit(result, key, value):
    check(key not in result or result[key]==value,'inconsistent shared work')
    result[key] = value


@dataclass
class Study:
    base:dict
    raw:dict
    arms:dict
    joined:dict
    used:dict
    tickets:Pay


def run(root,data,mode):
    p,groups,previous,cells,walks = setup(root,data)
    price = Pay(root,data,p,walks,'queue-',mode)
    checking = mode in ('check','ledger')
    initial = Results(root/'d10-base.tsv',BASES,checking)
    cards = Results(root/'nodes.tsv',CARDS,checking)
    actions = Results(root/'actions.tsv',ACTIONS,checking)
    both = {}
    merged = {}
    quotes = set()
    arms,used = {},{}

    def issue(a,path,kind,live,u,v):
        key = *a,0,path
        raw,moment,fees = price.request(key,kind,u,v)
        if key not in quotes:
            cards.add((*a,path,kind,len(fees),len(live),'-' if raw is None else raw,moment))
            quotes.add(key)
        paths.add(key)
        return raw,moment,fees

    for a,g in groups.items():
        initial.add((*a,g.pieces,len(cells.get(a,())),g.mass,previous[a]))
    initial.finish()
    for arm in ARMS:
        online = arm=='online'
        roots,children,caps = {},{},{}
        paths = used[arm] = set()
        for a,g in groups.items():
            if not previous[a]:
                continue
            live = tuple(cells[a])
            raw,moment,fees = issue(a,'r','root',live,g.need,g.ban)
            bound0 = minimum(previous[a],raw)
            caps[a,'r'] = bound0,moment
            roots[a] = Node(live,g.need,g.ban,min(bound0,moment) if online else bound0,fees)
        def totals():
            return aggregate(p,{a:node.upper() for a,node in roots.items()})

        for step in range(1,BUDGET+1):
            current = totals()
            queue = ((x,y,d,a,path,node,act) for a,family in roots.items()
                     for x,y,d,path,node,act in family.priorities('r',current[a[0]]))
            best = min(queue,default=None)
            if best is None:
                break
            _,_,_,a,path,node,act = best
            kind,mark = act
            kids,links = [],[]
            for digit,(members,u,v) in enumerate(node.children(act)):
                check(members and node.need<=u and node.ban<=v and not u&v,'illegal refinement')
                branch = path+str(digit)
                bound0 = min(sum(c.upper for c in members), Factors(297,u,frozenset()).total)
                moment = bound0
                fees = node.fees
                if (u,v)!=(node.need,node.ban):
                    tail,moment,fees = issue(a,branch,kind,members,u,v)
                    bound0 = minimum(bound0,tail)
                caps[a,branch] = bound0,moment
                active = min(node.cap,bound0,moment) if online else min(node.cap,bound0)
                kids.append(Node(members,u,v,active,fees))
                links.append((a,branch))
            children[a,path] = links
            node.kids = tuple(kids)
            new = sum(totals().values())
            check(new<=sum(current.values()),'lost existing reading')
            actions.add((arm,step,*a,path,kind,mark,len(node.cells),node.cap,
                         kids[0].cap,kids[1].cap if len(kids)==2 else '-',node.upper(),new))
        before = fold(children,previous,caps,False)
        after = fold(children,previous,caps,True)
        check(aggregate(p,after if online else before)==totals(),'failed independent recombination')
        arms[arm] = (before,after)
        for k,r in children.items():
            commit(both,k,r)
        for k,r in caps.items():
            commit(merged,k,r)
        print(arm,'decisions',len(children),'fits',len(paths),'prefix',
              str(sum(totals().values()))[:12],flush=True)
    cards.finish()
    actions.finish()
    price.finish()
    joint = fold(both,previous,merged,True)
    check(all(joint[a]<=min(arms[t][1][a] for t in ARMS) for a in joint),'lost union cap')
    used['joint'] = set.union(*used.values())
    check(used['joint']==quotes,'orphan queue price')
    return Study(previous,fold(both,previous,merged,False),arms,joint,used,price)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','ledger'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
