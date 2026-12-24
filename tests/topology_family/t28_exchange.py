"""Reconstruct the T28 history and grammar joins after unsealing all outcomes."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder import check,table
from a15_founder_native import read
from t18_policy import price
from t20_menu import encode,decode
from t22_audit import physical
from t28_live_open import before,flags_for,GROUPS

TABLES = Path(__file__).resolve().parents[2]/'publication/A28-B28'
INDEX = ('cohort group seeds construction paths states grants physical menus winning_keys ambiguous_keys '
         'changed_values paid_states ambiguous_menus')
EDGE = ('cohort group arm offer stage state parent grammar winning_tree_key paid_mask inherited_mask '
        'source_history source rank donor native_input native_output')
FILES = ('t28-exchange.tsv','states.tsv','menus.tsv','rights.tsv')


def build(live,root,dest):
    archive = live.parent/'temporal'
    direct = [r for r in read(archive/'founder-release/t28-founder-ancestry.tsv') if r['stage']=='direct']
    offers = {(r['group'],r['name']):r for r in read(live/'t28-live-offers.tsv') if r['matched']=='1'}
    paths = defaultdict(list)
    for r in read(live/'t28-live-actions.tsv'):
        paths[int(r['group']),r['arm'],r['offer']].append(r)
    edges,summary,rights,menus = [],[],[],[]
    seen = set()
    for g,frame in enumerate(read(live/'t28-live-groups.tsv')):
        e,start,bank,inherited,probe,ancestry = before(root,live,g)
        check((int(frame['group']),frame['ancestry'])==(g,ancestry),'wrong prefix')
        seeds = [r for r in direct if int(r['group'])==g]
        first = int(frame['start'])
        keys = {r['key'] for r in seeds}
        check([int(r['seed']) for r in seeds]==list(range(first,first+4)) and
              len(keys)==4 and not seen&keys and {r['cohort'] for r in seeds}=={'T28'},'founder overlap')
        seen.update(keys)
        names = {r['construction'] for r in seeds}
        flags = flags_for(start,bank)
        pre = {r:1<<i for i,r in enumerate(sorted(inherited))}
        for kind,index in (('optional',flags),('inherited',pre)):
            rights.extend((g,kind,format(bit,'x'),encode([r])) for r,bit in index.items())
        donors = {r['source']:r for r in read(live/f'donors-{g}/donors.tsv')}
        grants = {k:physical(e,r) for k,r in donors.items()}
        used,addresses,quotes = set(),{},{}
        witnesses = defaultdict(set)
        bills = defaultdict(set)
        calls = histories = 0
        start_index = len(edges)
        common = {}
        for (i,arm,offer),path in paths.items():
            if i!=g:
                continue
            histories += 1
            base,prior,held = start,inherited,0
            parent = '-'
            for j,r in enumerate(path):
                stage = r['stage']
                state = f'T28/{g}/{arm}/{offer}/{stage}'
                trace = source_pb = result_pb = '-'
                buy,drop = int(r['buy'],16),int(r['drop'],16)
                check(not drop & ~held and not buy & held,'invalid transaction')
                held = (held | buy) & ~drop
                if stage.startswith('grant'):
                    calls += 1
                    s = r['source']
                    grant = grants[s]
                    used.add(s)
                    d = donors[s]
                    check((r['donor'],r['donor_price'],r['source_price'])==(d['key'],d['after'],d['price']),
                          'unrelated donor')
                    source_pb,result_pb = d['start_pb'],d['witness_pb']
                    if arm=='skip':
                        common[stage] = parent,s,r['rank']
                    if arm=='fixed':
                        trace,tree,rank = common[stage]
                        check((tree,rank)==(s,r['rank']),'fixed stream drift')
                    else:
                        trace = parent
                        check(0<=int(r['rank'])<int(path[j-1]['count']) and
                              r['source_price']==path[j-1]['price'],'draw indexed in wrong menu')
                    old = held
                    held &= ~sum(flags.get(x,0) for x in grant)
                    check((old^held).bit_count()+len(prior&grant)==int(r['released']),'wrong release')
                    prior = prior-grant
                    base = base|grant
                elif stage=='install' and offer!='-':
                    frozen = offers[str(g),offer]
                    check(held==int(frozen['mask'],16) and frozen['key']==r['key'] and
                          frozenset(x for x,b in flags.items() if held&b)==decode(frozen['rights']),
                          'wrong frozen purchase')
                elif stage=='base':
                    check(j==0 and probe['key']==r['key'],'unrelated trigger')
                check(held==int(r['held'],16) and held.bit_count()+len(prior)==int(r['pending']),
                      'wrong payment mask')
                menu = base | frozenset(x for x,b in flags.items() if held&b)
                if menu not in quotes:
                    quotes[menu] = price(e,menu)[:2]
                    code = encode(menu)
                    grammar = sha256(code.encode('ascii')).hexdigest()
                    check(grammar not in addresses.values() and decode(code)==menu,'ambiguous grammar')
                    addresses[menu] = grammar
                    menus.append((g,grammar,len(menu),*quotes[menu],code))
                check(quotes[menu]==(int(r['price']),int(r['count'])),'changed named winner count')
                witnesses[r['key']].add(menu)
                bills[menu].add((held,prior))
                pending = sum(pre[x] for x in prior)
                edges.append(('T28',g,arm,offer,stage,state,parent,addresses[menu],r['key'],r['held'],
                              format(pending,'x'),trace,r['source'],r['rank'],r['donor'],source_pb,result_pb))
                parent = state
        check(set(donors)==used and calls==2*histories,'unattributed physical action')
        values = sum(len({quotes[m] for m in choices})>1 for choices in witnesses.values())
        summary.append(('T28',g,','.join(r['seed'] for r in seeds),','.join(sorted(names)),histories,
                        len(edges)-start_index,calls,len(used),len(addresses),len(witnesses),
                        sum(len(v)>1 for v in witnesses.values()),values,sum(map(len,bills.values())),
                        sum(len(v)>1 for v in bills.values())))
    check(len(summary)==GROUPS and len(edges)==len({r[5] for r in edges})==708,'incomplete history')
    table(dest/FILES[0],INDEX,summary)
    table(dest/FILES[1],EDGE,edges)
    table(dest/FILES[2],'group grammar size price count names',menus)
    table(dest/FILES[3],'group kind bit names',rights)
    print('T28 linked',len(seen),'founders',len(edges),'states',len(menus),'named menus')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('run',type=Path)
    parser.add_argument('data',type=Path)
    parser.add_argument('--check',action='store_true')
    a = parser.parse_args()
    out = a.run.resolve()/'exchange'
    with TemporaryDirectory() as name:
        target = Path(name) if a.check else out
        if not a.check:
            out.mkdir()
        build(a.run.resolve()/'live',a.data.resolve(),target)
        if a.check:
            for file in FILES:
                check((target/file).read_bytes()==(out/file).read_bytes(),'changed '+file)
            check((TABLES/FILES[0]).read_bytes()==(out/FILES[0]).read_bytes(),'wrong release')


if __name__=='__main__':
    main()
