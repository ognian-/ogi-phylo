"""Join the T30 donor feed to the walk. Separate reusable charts from
permission to make an actual purchase. No use of post-grant labels in a bid.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from random import Random

from a15_founder import Experiment
from campaign import table
from optimal import check
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode, decode
from t24_predict import distribution
from t28_live_open import Surface
from u29_exchange import rows
from u30_account import Account, key


def digest(*tokens):
    return sha256("\n".join(tokens).encode("ascii")).hexdigest()


def lane(row):
    return row["group"], row["lane"]


def masks(flags, raw):
    value = int(raw, 16)
    rules = frozenset(r for r, b in flags.items() if b & value)
    check(sum(flags[r] for r in rules) == value, "foreign permission")
    return rules


def amount(row):
    return int(row["price"]), int(row["count"])


def vote(e, menus, plans, items, triggers):
    # Only the base and proposed installation are admissible inputs here.
    # A candidate may have multiple later histories.
    polls = defaultdict(list)
    for r in items:
        g, b = lane(r)
        k = g, b, r["replicate"]
        a, t = plans[r["parent"]], plans[r["install"]]
        check(t["parent"] == a["state"] and t["stage"] == "install" and
              a["grammar"] == triggers[g, b]["grammar"] and
              int(t["paid_mask"], 16) == int(r["mask"], 16), "mismatched installation")
        added = menus[t["grammar"]]-menus[a["grammar"]]
        check(len(added) == int(r["mask"], 16).bit_count() <= 4, "overbought")
        p, n, build, _ = distribution(e, menus[t["grammar"]])
        rank = Random(f"T30/live/{g}/{b}/{k[2]}/1").randrange(n)
        donor = build(rank)
        check((p, n) == amount(t) and e.score(donor) == p and
              literal_tree(donor) <= menus[t["grammar"]], "wrong sample support")
        predicted = len(added & literal_tree(donor))
        check((rank, donor.key.hex(), predicted) == (int(r["rank"]), r["source"], int(r["predicted"])),
              "wrong release forecast")
        polls[k].append((-predicted, int(r["mask"], 16), r["offer"], r["parent"]))
    check(len(polls) == 40 and all(1 <= len(v) <= 2 for v in polls.values()), "incomplete vote")
    return {k: min(p)[2:] for k, p in polls.items()}


def load(archive, e):
    exchange = archive/"exchange"
    triggers = {lane(r): r for r in rows(exchange/"triggers.tsv")}
    founders = {r["id"]: r for r in rows(archive/"temporal/founder-release/t30-founder-states.tsv")}
    flags = defaultdict(dict)
    for r in rows(exchange/"rights.tsv"):
        rule, = decode(r["names"])
        flags[lane(r), r["kind"]][rule] = int(r["bit"], 16)
    menus = {}
    for r in rows(exchange/"menus.tsv"):
        code = r["grammar"]
        if code not in menus:
            menus[code] = decode(r["names"])
        check(digest(r["names"]) == code and encode(menus[code]) == r["names"], "menu drift")
    states = rows(exchange/"states.tsv")
    history = {s["state"]: s for s in states}
    check(len(history) == len(states), "duplicate state")
    opening = vote(e, menus, history, rows(exchange/"candidates.tsv"), triggers)
    decisions = [r for r in rows(exchange/"decisions.tsv") if r["method"] == "release"]
    check(len(decisions) == len(opening) and all(opening[*lane(r), r["replicate"]] ==
          (r["offer"], r["parent"]) for r in decisions), "changed registered decision")
    lanes = {}
    for scope, t in triggers.items():
        f = founders[t["trigger"]]
        bank = decode(t["bank_names"])
        optional, inherited = flags[scope, "optional"], flags[scope, "inherited"]
        check(t["grammar"] == f["grammar"] and t["payments"] == f["payments"] and
              t["bank"] == digest(encode(bank)) and set(optional) == bank-menus[t["grammar"]] and
              digest(encode(inherited)) == t["payments"], "unrelated founder")
        lanes[scope] = bank, optional, inherited
    return history, lanes, menus, triggers, decisions


def room(held, inherited):
    return min(5-len(held), 16-len(held)-len(inherited))


def quote(e, archive, out):
    history, lanes, menus, triggers, decisions = load(archive, e)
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
    released = {r["parent"] for r in decisions}
    check(len(released) == 40, "missing releases")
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
    table(out/"u30-payments.tsv", "key requests charts entries repairs choices collisions ambiguous "
          "different_values ordered_pairs stale over_capacity", summary)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    a = parser.parse_args()
    a.out.mkdir()
    quote(Experiment(a.data), a.archive, a.out)
