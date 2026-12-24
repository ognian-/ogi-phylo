"""U31 replay of T31 offers, permissions, funded transitions and reuse limits."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import Experiment, check, table
from a15_founder_native import read
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode, decode
from t22_audit import physical
from t24_predict import distribution, exposed
from t28_founders import manifest, seal
from t28_live_open import Surface
from t29_live_open import save
from u30_account import Account, key
from u30_payments import digest, lane, masks, amount, room

PUBLIC = Path(__file__).resolve().parents[2]/'publication/A31-B31'
FILES = ('t31-payments.tsv','t31-payment-grants.tsv','t31-payment-budgets.tsv',
         'proposals.tsv','repairs.tsv','transactions.tsv','votes.tsv')
PIN = 't31-payments.sha256'
DIMS = ('tbr','profile','grammar')


def trial(r):
    return (*lane(r),r['replicate'])


def vote(e, menus, plans, items, triggers, out):
    """Sample from the literal installation before using any donor result."""
    polls = defaultdict(list)
    for r in items:
        g,b,rep = idx = trial(r)
        a,t = plans[r['parent']],plans[r['install']]
        check(t['parent']==a['state'] and t['stage']=='install' and
              a['grammar']==triggers[g,b]['grammar'] and
              int(t['paid_mask'],16)==int(r['mask'],16), 'invalid opening')
        added = menus[t['grammar']]-menus[a['grammar']]
        check(len(added)==int(r['mask'],16).bit_count()<=4, 'wrong installation size')
        menu = menus[t['grammar']]
        p,n,build,_ = distribution(e,menu)
        stream = 'common' if int(rep)<2 else r['origin']
        rank = Random(f'T31/live/{g}/{b}/{rep}/1/{stream}').randrange(n)
        donor = build(rank)
        rules = literal_tree(donor)
        check((p,n)==amount(t) and e.score(donor)==p and rules<=menu, 'wrong draw')
        predicted = len(added & rules)
        neutral = exposed(e,donor,p,menu,set())[2]
        check((rank,donor.key.hex(),predicted,neutral) ==
              (int(r['rank']),r['source'],int(r['predicted']),int(r['neutral'])), 'wrong vote')
        polls[idx].append((int(r['mask'],16),r['origin'],r['offer'],r['parent'],predicted,neutral))
    check(len(polls)==80 and all(1<=len(v)<=2 for v in polls.values()), 'incomplete vote')
    votes,log = {},[]
    for idx,items in polls.items():
        g,b,rep = idx
        coin = Random(f'T31/order/{g}/{b}/{int(rep)//2}').randrange(2)
        ordered = sorted(items,reverse=(coin != int(rep)%2))
        check([q[2] for q in ordered]==list('ab'[:len(ordered)]) and
              [q[1] for q in sorted(items)]==['low','high'][:len(ordered)],'wrong order')
        a,z = ordered[0],ordered[-1]
        switch = z[4]>a[4]
        veto = switch and a[5]-z[5]>=2
        winner = z if switch and not veto else a
        votes[idx] = winner[2:4]
        log.append((*idx,a[4],z[4],a[5],z[5],int(switch),int(veto),*winner[2:4]))
    table(out/'votes.tsv','group lane replicate a b a_neutral b_neutral switch veto offer parent',log)
    return votes


def load(archive,e,out):
    exchange = archive/'exchange'
    triggers = {lane(r):r for r in read(exchange/'triggers.tsv')}
    records = archive/'temporal/founder-release'
    founders = {r['id']:r for r in read(records/'t31-founder-states.tsv')}
    draws = {r['state']:r for r in read(records/'t31-founder-grants.tsv')}
    banks = {r['group']:r['bank'] for r in read(records/'t31-founder-lanes.tsv')}
    check(len(triggers)==20 and len(draws)==40 and len(banks)==10, 'missing trigger')
    flags = defaultdict(dict)
    for r in read(exchange/'rights.tsv'):
        rule, = decode(r['names'])
        flags[lane(r),r['kind']][rule] = int(r['bit'],16)
    menus = {}
    for r in read(exchange/'menus.tsv'):
        code = r['grammar']
        if code not in menus:
            menus[code] = decode(r['names'])
        check(digest(r['names'])==code and encode(menus[code])==r['names'], 'menu drift')
    states = read(exchange/'states.tsv')
    history = {s['state']:s for s in states}
    check(len(history)==len(states), 'duplicate state')
    opening = vote(e,menus,history,read(exchange/'candidates.tsv'),triggers,out)
    decisions = read(exchange/'decisions.tsv')
    chosen = [r for r in decisions if r['method']=='veto']
    check(len(chosen)==len(opening) and all(opening[trial(r)]==(r['offer'],r['parent'])
          for r in chosen), 'changed registered decision')
    lanes = {}
    for scope,t in triggers.items():
        f = founders[t['trigger']]
        g,b = scope
        earlier = founders[f['parent']]
        start = founders[earlier['parent']]
        check(f['id']==f'T31/{g}/lane{b}/2' and earlier['id']==f'T31/{g}/lane{b}/1' and
              start['arm']=='shortcut' and start['group']==g and start['witness']==t['stall']
              and banks[g]==t['bank'], 'unrelated probe path')
        for mark,record in [('first',earlier),('second',f)]:
            draw = draws[record['id']]
            check(draw['sampled']==t[mark+'_source'] and draw['donor']==t[mark+'_donor'],
                  'wrong probe identity')
        bank = decode(t['bank_names'])
        optional,inherited = flags[scope,'optional'],flags[scope,'inherited']
        check(t['grammar']==f['grammar'] and t['payments']==f['payments'] and
              t['bank']==digest(encode(bank)) and set(optional)==bank-menus[t['grammar']] and
              digest(encode(inherited))==t['payments'], 'unrelated founder')
        lanes[scope] = bank,optional,inherited
    return history,lanes,menus,triggers,decisions


def grants(archive, e, history, states, out):
    """Replay the actual donations also under other obligations at the same room."""
    donors,by_room = {},defaultdict(list)
    for state,r in history.items():
        menu,held,due,account = states[state]
        by_room[lane(r),r['grammar'],room(held,due)].append(state)
    changes = defaultdict(Counter)
    for state,r in history.items():
        if not r['stage'].startswith('grant'):
            continue
        scope = g,b = lane(r)
        if scope not in donors:
            src = archive/'live'/f'donors-{g}-{b}'/'donors.tsv'
            donors[scope] = {d['source']:physical(e,d) for d in read(src)}
        grant = donors[scope][r['source']]
        before,held,due,acct = states[r['parent']]
        check(states[state][:3]==(before|grant,held-grant,due-grant), 'incorrect permission update')
        bucket = scope,acct.grammar,room(held,due)
        for previous in by_room[bucket]:
            if previous==r['parent']:
                continue
            _,other,inherited,_ = states[previous]
            a = (held-grant,due-grant)
            b = (other-grant,inherited-grant)
            q = changes[scope]
            q['reuse'] += 1
            q['different'] += (held,due)!=(other,inherited)
            q['release'] += (held&grant,due&grant)!=(other&grant,inherited&grant)
            q['after'] += a!=b
            q['room'] += room(*a)!=room(*b)
    fields = ('reuse','different','release','after','room')
    records = [(*name,*(stats[k] for k in fields)) for name,stats in sorted(changes.items())]
    totals = sum(changes.values(),Counter())
    records.append(('all','all',*(totals[k] for k in fields)))
    table(out/'t31-payment-grants.tsv','group lane '+' '.join(fields),records)


def transactions(archive,history,decisions,out):
    """An authorization binds a particular method, grant, payment state and budget."""
    bills = {}
    for r in read(archive/'live/t31-live-actions.tsv'):
        bills[trial(r),r['offer'],r['stage']] = tuple(int(r[k]) for k in DIMS)
    plans = {}
    for d in decisions:
        trace = []
        next_id = d['result']
        while next_id!='-':
            r = history[next_id]
            check(trial(r)==trial(d) and r['offer']==d['offer'],'unrelated proposal')
            t,p,g = bills[trial(d),d['offer'],r['stage']]
            if r['stage'] != 'base':
                g += int(d['screen'])
            if r['stage'] in ('grant1','repair','grant2'):
                g -= int(d['credit'])
            trace.append((r,(t,p,g)))
            next_id = r['parent']
        check(trace[-1][0]['state']==d['parent'],'wrong opening')
        plans[trial(d),d['method']] = trace[::-1]
    paid, checks = [],defaultdict(Counter)
    for row in read(archive/'live/t31-live-budgets.tsv'):
        idx,method,cap = trial(row),row['method'],row['cap']
        plan = plans[idx,method]
        if cap in ('release','first'):
            limit = plans[idx,cap][-1][1]
        elif cap=='all':
            limit = plan[-1][1]
        else:
            factor = {'quarter':1,'half':2,'full':4}[cap]
            limit = tuple(factor*v for v in (1000000,750000,16000000))
        stats = checks[cap,method]
        stats['paths'] += 1
        def account(r,cost):
            return Account(r['state'],r['grammar'],r['payment'],
                           key('T31',r['version'],method,cap,limit,cost))
        prev,spent = plan[0]
        ready = account(prev,spent)
        for r,current in plan[1:]:
            delta = [c-s for c,s in zip(current,spent,strict=True)]
            remaining = [v-s for v,s in zip(limit,spent,strict=True)]
            check(min(delta)>=0 and min(remaining)>=0,'invalid resource vector')
            receipt = ready.address()
            # A transaction must fail when short on any positive component.
            for use in delta:
                if use:
                    try:
                        ready.accept(receipt,use,use-1)
                    except AssertionError:
                        stats['short'] += 1
                    else:
                        raise AssertionError('unfunded component accepted')
            if any(d>v for d,v in zip(delta,remaining,strict=True)):
                stats['stopped'] += 1
                break
            for d,v in zip(delta,remaining,strict=True):
                ready.accept(receipt,d,v)
            ready = account(r,current)
            try:
                ready.accept(receipt,0,0)
            except AssertionError:
                stats['stale'] += 1
            else:
                raise AssertionError('stale state accepted')
            stats['committed'] += 1
            if cap=='full':
                paid.append((*idx,method,prev['state'],receipt,r['state'],ready.address(),*delta,*current))
            prev,spent = r,current
        check((prev['stage'],amount(prev),spent)==
              (row['stage'],amount(row),tuple(int(row[k]) for k in DIMS)), 'wrong funded checkpoint')
    table(out/'transactions.tsv','group lane replicate method source account target receipt '
          'add_tbr add_profile add_grammar tbr profile grammar',paid)
    fields = ('paths','stopped','committed','short','stale')
    table(out/'t31-payment-budgets.tsv','cap method '+' '.join(fields),
          [(*name,*(stats[k] for k in fields)) for name,stats in sorted(checks.items())])


def quote(e, archive, out):
    history, lanes, menus, triggers, decisions = load(archive, e, out)
    charts, cache, requests, checks = {}, {}, [], []
    states = {}
    for state, r in history.items():
        k = lane(r)
        bank, opt, pre = lanes[k]
        t, code = triggers[k], r["grammar"]
        menu = menus[code]
        held, due = masks(opt, r["paid_mask"]), masks(pre, r["inherited_mask"])
        payment = digest(encode(held), encode(due))
        check(r["trigger"] == t["trigger"] and r["payment"] == payment and
              r["payments"] == digest(encode(held | due)) and
              r["version"] == digest(code, payment, t["bank"]) and not held & due and
              (held | due) <= menu and room(held, due) >= 0, "orphan or overdrawn payment")
        if r["stage"] == "base":
            check(r["version"] == t["version"] and not held, "foreign base")
        else:
            before, owned, pending, _ = states[r["parent"]]
            check(before <= menu, "discarded production")
            if r["stage"].startswith("grant"):
                check(held <= owned and due <= pending, "borrowed on grant")
            else:
                check(owned <= held and held-owned == menu-before and due == pending, "unpaid offer")
        account = Account(state, code, payment, t["bank"])
        states[state] = menu, held, due, account
        # The frozen surface is keyed by literal support and optional rights.
        # Held rights are already in the support. New purchases are disjoint.
        domain = (k, code)
        if domain not in charts:
            charts[domain] = Surface(e, menu, bank, opt, 5)
        surface = charts[domain]
        seats = room(held, due)
        check(surface.value(0) == amount(r), "unrelated incumbents")
        address = account.address()
        query = domain, seats
        if query not in cache:
            buy = surface.fix(cap=seats)
            target = surface.value(buy)
            added = surface.decode(buy)
            check(not added & menu and price(e, menu | added)[:2] == target, "invalid optimum")
            cache[query] = buy, target
        buy, target = cache[query]
        account.accept(address, buy.bit_count(), seats)
        requests.append((state, address, *k, r["replicate"], r["stage"], code, payment,
                         len(held), len(due), seats, format(buy, "x"), *target))
    # Only now read the observed repairs and deployment outcomes.
    for r in history.values():
        if r["stage"] != "repair":
            continue
        parent = history[r["parent"]]
        k = lane(parent)
        menu, held, due, acct = states[r["parent"]]
        buy, target = cache[(k, parent["grammar"]), room(held, due)]
        check((int(parent["paid_mask"], 16) | buy) == int(r["paid_mask"], 16)
              and target == amount(r), "unmatched repair")
        checks.append((r["parent"], acct.address(), format(buy, "x"), r["state"], *target))
    released = {r["parent"] for r in decisions if r["method"] == "veto"}
    check(len(released) == 80, "missing veto actions")
    table(out/"proposals.tsv", "state account group lane replicate stage grammar payment optional "
          "inherited remaining buy score count", requests)
    table(out/"repairs.tsv", "parent account buy result score count", checks)
    summary = []
    for label, fields in (("grammar", (6,)), ("payment", (7,)), ("grammar_room", (6, 10)),
                          ("both", (6, 7))):
        buckets = defaultdict(list)
        for q in requests:
            buckets[q[2:4]+tuple(q[j] for j in fields)].append(q)
        stats = Counter()
        for vals in buckets.values():
            stats["collision"] += len({v[6:8] for v in vals}) > 1
            stats["choice"] += len({v[11:] for v in vals}) > 1
            stats["value"] += len({v[12:] for v in vals}) > 1
            # Every ordered state pair is a possible attempt to reuse a
            # cached response. Count proposals a deployment must reject.
            for x in vals:
                for y in vals:
                    if x[0] == y[0]:
                        continue
                    stats["reuse"] += 1
                    stats["stale"] += x[11:] != y[11:]
                    stats["over"] += int(x[11], 16).bit_count() > y[10]
        summary.append((label, len(requests), len(charts), len(buckets), len(checks), len(released),
                        *(stats[f] for f in "collision choice value reuse stale over".split())))
        if label in ("grammar_room", "both"):
            check(not stats["stale"], "insufficient query signature")
    table(out/"t31-payments.tsv", "key requests charts entries repairs choices collisions ambiguous "
          "different_values ordered_pairs stale over_capacity", summary)
    grants(archive,e,history,states,out)
    transactions(archive,history,decisions,out)
    print('U31 payments', len(requests), 'proposals', len(released), 'veto decisions',
          len(checks), 'repairs', flush=True)


def run(archive,root,mode):
    dest = archive/'payments'
    with TemporaryDirectory() as work:
        tmp = Path(work)
        quote(Experiment(root),archive,tmp)
        pins = manifest(tmp,FILES)
        if mode=='run':
            dest.mkdir()
            for f in FILES:
                copyfile(tmp/f,dest/f)
            seal(dest/PIN,pins)
        check((dest/PIN).read_text()==pins==manifest(dest,FILES), 'changed payments')
        if mode!='run':
            for f in (*FILES,PIN):
                if f.startswith('t31-'):
                    if mode=='publish':
                        copyfile(dest/f,PUBLIC/f)
                    check((PUBLIC/f).read_bytes()==(dest/f).read_bytes(), 'wrong public payments')


if __name__=='__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('data',type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--publish',action='store_true')
    a = parser.parse_args()
    run(a.archive.resolve(),a.data.resolve(),'check' if a.check else 'publish' if a.publish else 'run')
