"""Test the four-tip payment mechanism one quote beyond the T35 local experiment."""
from argparse import ArgumentParser
from collections import defaultdict
from itertools import combinations
from pathlib import Path

from a15_founder import Experiment
from a15_founder_native import read
from campaign import table
from optimal import check
from t18_policy import price
from t20_menu import decode
from t28_live_open import Surface, rank
from t33_audit import scope
from t34_audit import permissions
from u30_payments import amount, digest, room


def quote(e, menu, bank, flags, paid, due, value):
    """Allow only the remaining bank. No withdrawals, donor or future score information."""
    slots = room(paid, due)
    direct = Surface(e, menu, bank, flags, slots)
    chosen = direct.fix()
    new = direct.decode(chosen)
    result = direct.value(chosen)
    check(direct.value(0) == value and new <= bank-menu and len(new) <= slots, "wrong local offer")

    # Alternatively start before paying for the held permissions. Require them all.
    full = Surface(e, menu-paid, bank, flags, min(5, 16-len(due)))
    selected = full.fix(full.mask(paid))
    check(full.decode(selected) == paid | new and full.value(selected) == result, "wrong mandatory quote")
    p, n, work = price(e, menu | new)
    check(result == (p, n), "wrong named count")
    for x in new:
        q, k, joins = price(e, menu | (new-{x}))
        check(rank(result) < rank((q, k)), "unnecessary payment")
        work += joins
    return (format(chosen, "x"), len(new), p, n, direct.tariff(), full.tariff(), work)


def census(data, src, dest):
    e = Experiment(data)
    live = src/"live"
    start = {scope(z): z for z in read(live/"t35-triggers.tsv")}
    bank = {scope(z): decode(z["productions"]) for z in read(live/"banks.tsv")
            if digest(z["productions"]) == z["bank"] == start[scope(z)]["bank"]}
    flags = defaultdict(lambda: defaultdict(dict))
    for z in read(live/"rights.tsv"):
        rule, = decode(z["production"])
        flags[scope(z)][z["kind"]][rule] = int(z["bit"], 16)
    menus = {(scope(z), z["grammar"]): decode(z["names"]) for z in read(live/"menus.tsv")
             if digest(z["names"]) == z["grammar"]}
    states = defaultdict(dict)
    for z in read(live/"states.tsv"):
        states[z["trial"]][z["stage"], int(z["ordinal"])] = z
    reference = {(z["trial"], int(z["left"]), int(z["right"])): int(z["third_room_diff"])
                 for z in read(src/"analysis/t35-identities.tsv")
                 if z["panel"] == "local" and z["paid_diff"] == "1" and z["room_diff"] == "0"}
    check(len(states) == 80 and len(bank) == len(start) == 20 and len(reference) == 57, "changed cohort")
    offers, pairs = {}, []
    for trial, events in sorted(states.items()):
        for i, j in combinations(range(1, 5), 2):
            a, b = (events["grant2", k] for k in (i, j))
            if a["payment"] == b["payment"] or a["grammar"] != b["grammar"] or a["room"] != b["room"]:
                continue
            c, d = (events["purchase", k] for k in (i, j))
            g, h = (events["grant3", k] for k in (i, j))
            check(c["buy"] == d["buy"] and c["grammar"] == d["grammar"] and
                  c["room"] == d["room"] and c["payment"] != d["payment"], "different purchase")
            check(g["source"] == h["source"] and g["after"] == h["after"] and
                  g["grammar"] == h["grammar"] and amount(g) == amount(h), "different draw or language")
            check(reference.pop((trial, i, j)) == (g["room"] != h["room"]), "unmatched pair")
            for z in (g, h):
                if z["state"] in offers:
                    continue
                key = scope(z)
                menu = menus[key, z["grammar"]]
                paid, due, _ = permissions(z, start[key], flags[key], menu)
                offers[z["state"]] = quote(e, menu, bank[key], flags[key]["optional"], paid, due, amount(z))
            low, high = sorted((g, h), key=lambda r: int(r["room"]))
            x, y = (offers[z["state"]] for z in (low, high))
            check(rank(y[2:4]) <= rank(x[2:4]) <= rank(amount(g)), "extra room regressed")
            check(low["room"] != high["room"] or x[:4] == y[:4], "equal room changed the answer")
            pairs.append((trial, low["ordinal"], high["ordinal"], c["room"], *amount(g),
                          low["room"], high["room"], *x[:4], *y[:4]))
    check(not reference, "lost siblings")
    table(dest/"u35-refill.tsv", "trial left right before score count lower higher "
          "left_mask left_need left_price left_count right_mask right_need right_price right_count", pairs)
    table(dest/"u35-quotes.tsv", "state mask need score count direct explicit check_joins",
          ((k, *offers[k]) for k in sorted(offers)))
    print("U35 paired histories", len(pairs), "distinct quotes", len(offers), flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for name in ("data", "temporal", "dest"):
        p.add_argument(name, type=Path)
    a = p.parse_args()
    census(a.data, a.temporal, a.dest)
