"""Join T30 decisions, literal visits and the corresponding versioned U30 states."""
from collections import defaultdict
from hashlib import sha256

from a15_founder import check, table
from a15_founder_native import read
from t18_policy import price
from t20_menu import encode, decode
from t22_audit import physical
from t28_exchange import INDEX, EDGE
from t28_live_open import flags_for
from t30_forecast import LANES
from t30_live_open import before, GROUPS, save, founders
from t30_live_report import key

FILES = ('t30-exchange.tsv', 'states.tsv', 'menus.tsv', 'rights.tsv', 'paths.tsv',
         'candidates.tsv', 'decisions.tsv', 'triggers.tsv', 't30-exchange-overlap.tsv')
STATES = EDGE.replace('group ', 'group lane replicate ')+' price count payment version trigger payments'
CANDIDATES = ('group lane replicate offer parent install grant1 repair grant2 mask source rank '
              'predicted selected actual fresh')
DECISIONS = 'group lane replicate method offer parent result screen credit'
TRIGGERS = ('group lane stall first_source first_donor second_source second_donor '
            'grammar payment version bank trigger payments bank_names')


def digest(*tokens):
    return sha256('\n'.join(tokens).encode('ascii')).hexdigest()


def address(grammar, held, inherited, bank):
    """Use literal named rules. Local bit positions do not persist across streams."""
    payment = digest(encode(held), encode(inherited))
    return payment, digest(grammar, payment, bank)


def ancestry(archive, g, first, keys, seen):
    folder = archive / f'prefix-{g}'
    seeds = read(folder / 'direct.tsv')
    gates = read(folder / 'gate.tsv')
    check([int(r['seed']) for r in seeds] == list(range(first, first+4)), 'wrong seeds')
    for i, (src, gate) in enumerate(zip(seeds, gates, strict=True)):
        check(src['key'] == gate['source'] == keys[i] and src['key'] not in seen,
              'different founder')
        seen.add(src['key'])
        yield dict(cohort='T30', group=g, seed=src['seed'], construction='de-novo',
                   admitted=gate['admit'], direct=keys[i], first=keys[i+4], second=keys[i+8])


def overlaps(e, visits, selections):
    """Post-acquisition diagnostic. Intersect complete endpoint winner sets."""
    memo = {}

    def pair(g, kind, a, b):
        x, p, n = visits[a]
        y, q, m = visits[b]
        common = 0
        if p == q:
            menu = x & y
            # Every comparison retains the same underlying stall grammar.
            if menu not in memo:
                memo[menu] = price(e, menu)[:2]
            v, count = memo[menu]
            check(v >= p, 'overlap undercut an optimum')
            common = count if v == p else 0
        check(0 <= common <= min(n,m), 'impossible intersection')
        return dict(group=g, kind=kind, left=a, right=b, left_price=p, right_price=q,
                    left_count=n, right_count=m, common=common, only_left=n-common,
                    only_right=m-common, identical=int(n == common == m))

    for g in range(GROUPS):
        for lane in range(2):
            for rep in range(2):
                pick = selections[g,lane,rep]
                yield pair(g, 'offers', pick['first'], pick['second'])
                yield pair(g, 'wait', pick['release'], pick['wait5'])
            yield pair(g, 'replicate', selections[g,lane,0]['release'],
                       selections[g,lane,1]['release'])
        for rep in range(2):
            yield pair(g, 'lane', selections[g,0,rep]['release'], selections[g,1,rep]['release'])


def build(live, root, dest):
    archive = live.parent / 'temporal'
    offers = {(key(r), r['name']): r for r in read(live / 't30-forecast-offers.tsv')}
    labels = {(key(r), r['name']): r for r in read(live / 't30-live-effects.tsv')}
    paths = defaultdict(list)
    for r in read(live / 't30-live-actions.tsv'):
        paths[key(r), r['arm'], r['offer']].append(r)
    edges, summary, rights, menus, sources = [], [], [], [], []
    decisions, candidates, triggers = [], [], []
    links, seen, prior_prefix = {}, set(), {}
    visits, selections = {}, defaultdict(dict)
    for frame in read(live / 't30-live-groups.tsv'):
        g, lane = int(frame['group']), int(frame['lane'])
        e, start, bank, inherited, probe, lineage = before(root, live, g, lane)
        ids = lineage.split(',')
        check(prior_prefix.setdefault(g, lineage) == frame['ancestry'] == lineage, 'wrong prefix')
        if not lane:
            sources.extend(ancestry(archive, g, int(frame['start']), ids, seen))
        flags = flags_for(start, bank)
        pre = {r: 1 << i for i, r in enumerate(sorted(inherited))}
        for kind, index in (('optional', flags), ('inherited', pre)):
            rights.extend((g, lane, kind, format(bit, 'x'), encode([r])) for r, bit in index.items())
        bank_key = digest(encode(bank))
        probes = read(founders.branch(archive,g,lane) / 'runs.tsv')
        stall = founders.timeline(e, archive,g,lane)[-1]['row']['key']
        trigger = digest(encode(start))
        marks = address(trigger, frozenset(), inherited, bank_key)
        endpoint = f'T30/{g}/lane{lane}/2'
        triggers.append([g,lane,stall,*(r[k] for r in probes for k in ('source','donor')),
                         trigger,*marks,bank_key,endpoint,digest(encode(inherited)),encode(bank)])
        donors = {r['source']: r for r in read(live / f'donors-{g}-{lane}/donors.tsv')}
        grants = {k: physical(e, r) for k, r in donors.items()}
        used, addresses, quotes = set(), {}, {}
        witnesses, bills = defaultdict(set), defaultdict(set)
        changed = set()
        calls = histories = 0
        start_index = len(edges)
        for (index, arm, offer), path in paths.items():
            i, j, rep = index
            if (i,j) != (g,lane):
                continue
            histories += 1
            base, prior, held = start, inherited, 0
            parent = '-'
            menu = start
            stages = links[index,offer] = {}
            order = ['base', 'install', 'grant1', 'repair', 'grant2']
            if arm == 'wait5':
                order.remove('install')
            check([r['stage'] for r in path] == order, 'invalid stage order')
            for n, r in enumerate(path):
                stage = r['stage']
                state = f'T30/{g}/{lane}/{rep}/{arm}/{offer}/{stage}'
                trace = source_pb = result_pb = '-'
                buy = int(r['buy'], 16)
                check(r['drop'] == '0' and not buy & held and
                      not (buy and stage not in ('install', 'repair')), 'invalid transaction')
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
                    check(0 <= int(r['rank']) < int(path[n-1]['count']) and
                          r['source_price'] == path[n-1]['price'], 'wrong sampling frame')
                    old = held
                    held &= ~sum(flags.get(x, 0) for x in grant)
                    check((old ^ held).bit_count()+len(prior & grant) == int(r['released']) and
                          len(grant-menu) == int(r['fresh']), 'wrong grant decomposition')
                    prior = prior-grant
                    base = base | grant
                    if arm == 'refill' and stage == 'grant1':
                        label = labels[index,offer]
                        frozen = offers[index,offer]
                        check((r['source'], r['rank'], old ^ held) ==
                              (frozen['source'], frozen['rank'], int(label['actual_mask'], 16)),
                              'unrelated release')
                        if not grant-menu and any(label['neither_'+k] != label['release_'+k]
                                                  for k in ('price','count')):
                            check(old != held, 'same charges should preserve the refill')
                            changed.add(menu)
                elif stage == 'install':
                    frozen = offers[index, offer]
                    check(held == int(frozen['mask'], 16) and
                          encode(x for x, b in flags.items() if held & b) == frozen['rights'].strip('-'),
                          'wrong frozen purchase')
                elif stage == 'base':
                    check(probe['key'] == r['key'], 'unrelated trigger')
                owned = frozenset(x for x, b in flags.items() if held & b)
                check(held == int(r['held'],16) and held.bit_count() == len(owned) <= 5 and
                      len(owned)+len(prior) == int(r['pending']) <= 16 and
                      not owned & base and prior <= base, 'wrong payment mask')
                menu = base | owned
                if menu not in quotes:
                    quotes[menu] = price(e, menu)[:2]
                    code = encode(menu)
                    grammar = digest(code)
                    check(grammar not in addresses.values() and decode(code) == menu, 'ambiguous grammar')
                    addresses[menu] = grammar
                    menus.append((g, lane, grammar, len(menu), *quotes[menu], code))
                check(quotes[menu] == (int(r['price']), int(r['count'])), 'changed named winners')
                payment, version = address(addresses[menu], owned, prior, bank_key)
                witnesses[r['key']].add(menu)
                bills[menu].add((held, prior))
                pending = sum(pre[x] for x in prior)
                edges.append(('T30', g, lane, rep, arm, offer, stage, state, parent, addresses[menu],
                              r['key'], r['held'], format(pending, 'x'), trace, r['source'],
                              r['rank'], r['donor'], source_pb, result_pb, *quotes[menu], payment,
                              version, endpoint, digest(encode(owned | prior))))
                stages[stage] = parent = state
            visits[parent] = menu, *quotes[menu]
            if arm == 'refill':
                o, q = offers[index,offer], labels[index,offer]
                candidates.append((*index, offer, *stages.values(), o['mask'], o['source'], o['rank'],
                                   o['released'], o['selected'], q['freed'], q['fresh']))
        check(set(donors) == used and calls == 2*histories, 'unattributed physical action')
        check(all(len(bills[m]) > 1 for m in changed), 'missing payment collision')
        values = sum(len({quotes[m] for m in choices}) > 1 for choices in witnesses.values())
        summary.append(('T30', g, lane, ','.join(str(int(frame['start'])+k) for k in range(4)),
                        'de-novo', histories, len(edges)-start_index, calls, len(used), len(addresses),
                        len(witnesses), sum(len(v) > 1 for v in witnesses.values()), values,
                        sum(map(len, bills.values())), sum(len(v) > 1 for v in bills.values()), len(changed)))
    for r in read(live / 't30-forecast-choices.tsv'):
        stages = links[key(r), r['selected']]
        selections[key(r)][r['method']] = stages['grant2']
        decisions.append((*key(r), r['method'], r['selected'], stages['base'], stages['grant2'],
                          r['screen'], r['credit']))
    check(len(summary) == GROUPS*LANES and len(edges) == len({r[7] for r in edges}) ==
          sum(len(path) for path in paths.values()), 'incomplete history')
    check(len(candidates) == len(offers) and len(links) == len(paths), 'unlinked choice')
    table(dest / FILES[0], INDEX.replace('group ', 'group lane ')+' changed_refill', summary)
    table(dest / FILES[1], STATES, edges)
    table(dest / FILES[2], 'group lane grammar size price count names', menus)
    table(dest / FILES[3], 'group lane kind bit names', rights)
    save(dest / FILES[4], sources)
    table(dest / FILES[5], CANDIDATES, candidates)
    table(dest / FILES[6], DECISIONS, decisions)
    table(dest / FILES[7], TRIGGERS, triggers)
    save(dest / FILES[8], list(overlaps(e, visits, selections)))
    print('T30 linked', len(seen), 'founders', len(edges), 'states', len(menus), 'named menus',
          len(candidates), 'offers', flush=True)
