"""Reconstruct the T30 sampling streams, state histories and grant ownership."""

from functools import partial
from hashlib import sha256
from random import Random
from unittest.mock import patch

from a15_founder import check, proper, tags
from a15_founder_native import read
from t19_replan import merged
from t20_menu import encode, decode
from t22_audit import physical
from t24_predict import distribution
from t26_audit import hash_rules, intersect
from t26_live import MODES, SEATS
from t28_founder_report import donations, endpoint
from t30_founders import LANES, branch, manifest
import t27_audit

STATE = ("group arm wave id parent price count witness version grammar rules payments outstanding "
         "profile tbr screen quotes chart probe")
GRANT = ("group lane order state seed rank sampled donor donor_score existing released additions "
         "inherited new_free price_before price_after count_before count_after tbr profile chart draw")
LANE = ("group bank n_bank common_sources common_donors same_order same_grammar same_payments "
        "same_witness same_value price0 price1 count0 count1 common only0 only1")
NAMES = "hash size productions"


def audit_draw(e, g, view, lane):
    """Repeat the rank stream independently before reading the proposal records."""
    p, count, sample, cost = distribution(e, view["menu"])
    check((p, count) == (view["price"], view["count"]), "wrong sampling grammar")
    seed = f"T30/{g}/{lane}/fixed"
    rng = Random(int(sha256(seed.encode("ascii")).hexdigest(), 16))
    rows, seen = [], set()
    for i in range(1, min(2, count-1)+1):
        while True:
            k = rng.randrange(count)
            if k not in seen:
                seen.add(k)
                cost += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
                v = sample(k)
                if proper(v) != proper(view["tree"]):
                    break
        check(e.score(v) == p, "wrong sample score")
        rows.append([g, i, k, v.key.hex(), p, cost, tags(proper(v))])
    return rows, cost


def insert(names, rules):
    """Store canonical literal names once, checking equality on every repeated key."""
    key = hash_rules(rules)
    if key not in names:
        text = encode(rules)
        check((decode(text) if text else frozenset()) == rules, "changed grammar")
        names[key] = (rules, text)
    check(names[key][0] == rules, "different productions with the same digest")
    return key


def state(e, g, arm, current, previous, results, names):
    row, menu, held = current
    uid = f"T30/{g}/{arm}/{row['wave']}"
    old, parent, version = previous
    check(held <= menu and len(held) <= SEATS and old <= menu, "lost grant or excess payment")
    check(physical(e, row) <= menu and (len(held), len(menu)) ==
          (int(row["pending"]), int(row["rules"])), "unsupported state")
    version += int(old != menu)
    results["states"].append([g, arm, row["wave"], uid, parent, row["price"], row["count"],
                              row["key"], version, insert(names, menu), len(menu),
                              insert(names, held), len(held),
                              *(row[k] for k in ("profile", "tbr", "screen", "quotes", "chart", "probe"))])
    return menu, uid, version


def audit_lane(e, out, g, lane, start, previous, results, names):
    folder = branch(out, g, lane)
    check((folder/"draw.sha256").read_text() == manifest(folder, ["draw.tsv"]), "rank digest")
    ledger = donations(e, folder)
    with patch.object(t27_audit, "draws", partial(audit_draw, lane=lane)):
        path, report = t27_audit.probe_path(e, folder, g, start)
    check(len(report) == min(2, start["count"]-1), "premature or extra probe")
    ranks = read(folder/"draw.tsv")
    sources, returns = [], []
    for i, (draw, rec, now) in enumerate(zip(ranks, report, path[1:], strict=True)):
        old, before, obligations = path[i]
        row, menu, held = now
        d = ledger[draw["key"]]
        rules = physical(e, d)
        already = rules & (before-obligations)
        released = rules & obligations
        added = rules-before
        check(already | released | added == rules and menu == before | added and
              held == obligations-released and len(released) == int(rec[6]) and
              len(added)+len(released) == int(rec[5]), "mixed grants and obligations")
        previous = state(e, g, f"lane{lane}", now, previous, results, names)
        _, uid, _ = previous
        delta = [int(row[k])-int(old[k]) for k in ("tbr", "profile", "chart", "probe")]
        check(delta[:2] == [int(d["tbr"]), int(d["profile"])] and min(delta) >= 0,
              "wrong standalone charge")
        results["grants"].append([g, lane, i+1, uid, f"T30/{g}/{lane}/fixed", draw["rank"],
                                  draw["key"], d["key"], d["after"], len(already), len(released),
                                  len(added), len(obligations), len(added)+len(released),
                                  old["price"], row["price"], old["count"], row["count"], *delta])
        sources.append(draw["key"])
        returns.append(d["key"])
        results["probes"].append([lane, *rec])
        results["endpoints"].append([lane, *endpoint(*now)])
    check(len(sources) == len(set(sources)), "repeated sample within a lane")
    return sources, returns, path[-1]


def histories(e, out, g, paths, history, results, names):
    at = {}
    for mode in MODES:
        previous = (frozenset(), "-", 0)
        for x in paths[mode]:
            current = x["row"], x["menu"], x["held"]
            previous = state(e, g, mode, current, previous, results, names)
        at[mode] = previous
        results["endpoints"].append(["-", *endpoint(*current)])
    start = paths["shortcut"][-1]
    lanes = [audit_lane(e, out, g, lane, start, at["shortcut"], results, names) for lane in LANES]
    (x, u, (a, m, p)), (y, v, (b, n, q)) = lanes
    same_price = a["price"] == b["price"]
    common = intersect(e, m, n, int(a["price"]))[0] if same_price else 0
    left, right = int(a["count"]), int(b["count"])
    check(0 <= common <= min(left, right) and (m != n or common == left == right),
          "wrong endpoint intersection")
    bank = merged(history[-2:])
    results["lanes"].append([g, insert(names, bank), len(bank), len(set(x) & set(y)),
                             len(set(u) & set(v)), int(x == y), int(m == n), int(p == q),
                             int(a["key"] == b["key"]), int(same_price and left == right),
                             a["price"], b["price"], left, right, common, left-common, right-common])
    print("verified group", g, "stall", start["price"], "triggers", a["price"], left,
          b["price"], right, "shared", common, flush=True)
