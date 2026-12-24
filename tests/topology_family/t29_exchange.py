"""Reconstruct the T29 marked histories from literal donor grants and purchases."""
from collections import defaultdict
from hashlib import sha256

from a15_founder import check, table
from a15_founder_native import read
from t18_policy import price
from t20_menu import encode, decode
from t22_audit import physical
from t28_exchange import INDEX, EDGE
from t28_live_open import flags_for
from t29_live_open import before, GROUPS, save

FILES = ('t29-exchange.tsv', 'states.tsv', 'menus.tsv', 'rights.tsv', 'paths.tsv')


def build(live, root, dest):
    archive = live.parent / 'temporal'
    offers = {(r['group'], r['name']): r for r in read(live / 't29-forecast-offers.tsv')}
    labels = {(r['group'], r['name']): r for r in read(live / 't29-live-effects.tsv')}
    paths = defaultdict(list)
    for r in read(live / 't29-live-actions.tsv'):
        paths[int(r['group']), r['arm'], r['offer']].append(r)
    edges, summary, rights, menus, sources = [], [], [], [], []
    seen = set()
    for g, frame in enumerate(read(live / 't29-live-groups.tsv')):
        e, start, bank, inherited, probe, ancestry = before(root, live, g)
        ids = ancestry.split(',')
        check((int(frame['group']), frame['ancestry']) == (g, ancestry), 'wrong prefix')
        folder = archive / f'prefix-{g}'
        seeds = read(folder / 'direct.tsv')
        gates = read(folder / 'gate.tsv')
        check([int(r['seed']) for r in seeds] == list(range(int(frame['start']), int(frame['start'])+4)),
              'wrong seeds')
        for i, (src, gate) in enumerate(zip(seeds, gates, strict=True)):
            check(src['key'] == gate['source'] == ids[i] and src['key'] not in seen,
                  'different founder')
            seen.add(src['key'])
            sources.append(dict(cohort='T29', group=g, seed=src['seed'], construction='de-novo',
                                admitted=gate['admit'], direct=ids[i], first=ids[i+4], second=ids[i+8]))
        flags = flags_for(start, bank)
        pre = {r: 1 << i for i, r in enumerate(sorted(inherited))}
        for kind, index in (('optional', flags), ('inherited', pre)):
            rights.extend((g, kind, format(bit, 'x'), encode([r])) for r, bit in index.items())
        donors = {r['source']: r for r in read(live / f'donors-{g}/donors.tsv')}
        grants = {k: physical(e, r) for k, r in donors.items()}
        used, addresses, quotes = set(), {}, {}
        witnesses, bills = defaultdict(set), defaultdict(set)
        changed = set()
        calls = histories = 0
        start_index = len(edges)
        for (i, arm, offer), path in paths.items():
            if i != g:
                continue
            histories += 1
            base, prior, held = start, inherited, 0
            parent = '-'
            menu = start
            for j, r in enumerate(path):
                stage = r['stage']
                state = f'T29/{g}/{arm}/{offer}/{stage}'
                trace = source_pb = result_pb = '-'
                buy = int(r['buy'], 16)
                check(r['drop'] == '0' and not buy & held, 'invalid transaction')
                held |= buy
                if stage.startswith('grant'):
                    calls += 1
                    s = r['source']
                    grant = grants[s]
                    used.add(s)
                    d = donors[s]
                    check((r['donor'], r['donor_price'], r['source_price']) ==
                          (d['key'], d['after'], d['price']), 'unrelated donor')
                    source_pb, result_pb = d['start_pb'], d['witness_pb']
                    trace = parent
                    check(0 <= int(r['rank']) < int(path[j-1]['count']) and
                          r['source_price'] == path[j-1]['price'], 'wrong sampling frame')
                    old = held
                    held &= ~sum(flags.get(x, 0) for x in grant)
                    check((old ^ held).bit_count()+len(prior & grant) == int(r['released']) and
                          len(grant-menu) == int(r['fresh']), 'wrong grant decomposition')
                    prior = prior-grant
                    base = base | grant
                    if arm == 'refill' and stage == 'grant1' and not grant-menu:
                        label = labels[str(g), offer]
                        if any(label['neither_'+k] != label['release_'+k] for k in ('price', 'count')):
                            check(old != held, 'same charges should preserve the refill')
                            changed.add(menu)
                elif stage == 'install' and offer != '-':
                    frozen = offers[str(g), offer]
                    check(held == int(frozen['mask'], 16) and frozen['key'] in ('-', r['key']) and
                          encode(x for x, b in flags.items() if held & b) == frozen['rights'].strip('-'),
                          'wrong frozen purchase')
                elif stage == 'base':
                    check(j == 0 and probe['key'] == r['key'], 'unrelated trigger')
                check(held == int(r['held'], 16) and held.bit_count()+len(prior) == int(r['pending']),
                      'wrong payment mask')
                menu = base | frozenset(x for x, b in flags.items() if held & b)
                if menu not in quotes:
                    quotes[menu] = price(e, menu)[:2]
                    code = encode(menu)
                    grammar = sha256(code.encode('ascii')).hexdigest()
                    check(grammar not in addresses.values() and decode(code) == menu, 'ambiguous grammar')
                    addresses[menu] = grammar
                    menus.append((g, grammar, len(menu), *quotes[menu], code))
                check(quotes[menu] == (int(r['price']), int(r['count'])), 'changed named winners')
                witnesses[r['key']].add(menu)
                bills[menu].add((held, prior))
                pending = sum(pre[x] for x in prior)
                edges.append(('T29', g, arm, offer, stage, state, parent, addresses[menu], r['key'],
                              r['held'], format(pending, 'x'), trace, r['source'], r['rank'], r['donor'],
                              source_pb, result_pb))
                parent = state
        check(set(donors) == used and calls == 2*histories, 'unattributed physical action')
        check(all(len(bills[m]) > 1 for m in changed), 'missing payment collision')
        values = sum(len({quotes[m] for m in choices}) > 1 for choices in witnesses.values())
        summary.append(('T29', g, ','.join(r['seed'] for r in seeds), 'de-novo', histories,
                        len(edges)-start_index, calls, len(used), len(addresses), len(witnesses),
                        sum(len(v) > 1 for v in witnesses.values()), values, sum(map(len, bills.values())),
                        sum(len(v) > 1 for v in bills.values()), len(changed)))
    check(len(summary) == GROUPS and len(edges) == len({r[5] for r in edges}) ==
          sum(len(path) for path in paths.values()), 'incomplete history')
    table(dest / FILES[0], INDEX+' changed_refill', summary)
    table(dest / FILES[1], EDGE, edges)
    table(dest / FILES[2], 'group grammar size price count names', menus)
    table(dest / FILES[3], 'group kind bit names', rights)
    save(dest / FILES[4], sources)
    print('T29 linked', len(seen), 'founders', len(edges), 'states', len(menus), 'named menus')
