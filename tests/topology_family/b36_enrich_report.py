"""Audit the full price, independently seeded repeats and paired credit trials."""
import gc
from hashlib import sha256
from fractions import Fraction
from itertools import chain
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, source, table, tsv
from b27_enrich_report import roles, rows, supports, witness_check
from b28_enrich_report import endpoints, pins
from b35_enrich_report import remote_changes
from b36_enrich import BONUSES, PREV
from b30_enrich_report import SEEDS, ATTEMPTS, BLOCK, CAP, charges

PREFIX = BLOCK
FIRST = 4*SEEDS


def native(x, root, check, prior, number):
    old = prior / "full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv[f"b{number-1}_active"] + inv[f"b{number-1}_dormant"] == inv["prepaid"] == a["splits"]
    scope = rows(x, "scope.tsv")[0]
    assert (scope["count"], scope["states"], scope["products"]) == (
        b["optimum"], b["live_states"], b["live_rules"])
    assert b["splits"] == a["splits"] + scope["rights"] and scope["placements"] >= scope["rights"]
    assert a["best"] == b["best"] == 629 and a["optimum"] < b["optimum"]
    here = x / "full"
    result = json.loads((here / "RESULT.json").read_bytes())
    assert result["complete"] and not result["global_coverage"]
    assert result["score"] == 629 and int(result["named_count"]) == b["optimum"]
    ranks, key, columns = source(root, result)
    assert digest(here / "restricted.pb") == result["witness_sha256"]
    assert measurements(here / "restricted.pb", ranks, key, columns)[0] == 629
    manifest = table(here / "menu-inputs.tsv")
    packed_hash = sha256()
    with (x / "packed.tsv").open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            packed_hash.update(chunk)
    growth = [b["splits"]]
    assert [int(r["added"]) for r in manifest] == growth
    assert [r["sha256"] for r in manifest] == [packed_hash.hexdigest()]
    packed = rows(x, "packing.tsv")[0]
    assert packed["splits"] == b["splits"]
    assert packed["clades"] == b["parents"] + 297
    assert packed["descending_comparisons"] == b["splits"] - b["parents"]
    audit = rows(x, "audit.tsv")[0]
    assert audit["offers"] == scope["packets"] >= audit["old_middle"]
    assert audit["packed"] == packed["splits"] and audit["new_rights"] == scope["rights"]
    assert audit["route_sum"] > 0
    meters = []
    for op, name in (("produce", "symbolic-topologies"), ("verify", "verify-symbolic")):
        m = json.loads((x / f"full.{op}.json").read_bytes())
        assert m["complete"] and m["operation"] == name
        meters.append(["full", op, m["work"], m["peak_bytes"], m["elapsed_ns"]])
    p = list(map(int, (x / "product.tsv").read_text().split()))
    assert len(p) == 22 and p[:2] == [a["live_states"], b["live_states"]]
    assert p[2] == sum(p[11:15])
    assert p[15:18] == [a["optimum"], 0, b["optimum"] - a["optimum"]]
    assert p[18] == p[19] == 0 and p[20] + p[21] == 295 * p[17]
    result = ["direct", 629, *p[15:18], b["optimum"], b["splits"], b["joins"],
              b["live_states"], b["live_rules"], meters[0][2], meters[1][2]]
    tsv(x, "meters.tsv", "phase op work bytes elapsed_ns", meters, check)
    tsv(x, "result.tsv", "phase score common lost new total paid joins states products build_work verify_work",
        [result], check)
    return old, a["optimum"], b["optimum"], scope, columns


def histories(x, grammar, scope, old, check, BONUS):
    # Reconstruct each named permission and each stream-local novelty bit
    # directly from old physical donor IDs and the sealed packet order.
    with (grammar / "restricted.tsv").open("rb") as f:
        next(f)
        labels = [int(line.split(b"\t", 2)[1], 16) for line in f]
    assert len(labels) == rows(grammar, "batches.tsv")[0]["live_states"]
    eligible = sum(m.bit_count() >= 3 for m in labels)
    claims = [None]
    with (x / "claims.tsv").open("rb") as f:
        next(f)
        for line in f:
            m, a, b = [int(y, 16) for y in line.split()]
            assert 0 < a < b and not a & b and m == a | b
            claims.append((a, b))
    assert len(claims) == 1 + scope["rights"]
    draws, work = rows(x, "draws.tsv"), rows(x, "drawing.tsv")
    waves = iter(rows(x, "waves.tsv"))
    assert len(draws) == len(work) == 8 * SEEDS
    common_end = draws[FIRST-1]["cumulative"]
    ledgers, streams, grants, credits = [], [], [], []
    prefixes, matched, prefix_work, matched_work = {}, {}, {}, {}
    sample, doubles, paid = {}, set(), set()
    snapshots, saturation = [], []
    first, previous = 0, -1
    with (x / "packets.tsv").open("rb") as pf, (x / "donors.tsv").open("rb") as df, \
            (x / "parent-credit.tsv").open("rb") as cf, \
            (x / "buys.tsv").open("rb") as bf:
        assert next(cf).split() == [b"stream", b"end", b"parent", b"credit"]
        next(pf)
        next(df)
        assert next(bf).split() == [b"stream", b"probe", b"right"]
        for k, (d, w) in enumerate(zip(draws, work)):
            seed, arm = k//4, BONUS[k%4]
            assert k == d["stream"] == w["stream"] and (seed, arm) == (d["seed"], d["arm"])
            assert d["first_probe"] == first and 0 < d["draws"] < 750000
            assert w["parents"] == work[0]["parents"] == eligible
            stream, seen, prefix_offers = [], set(), {}
            # In second histories, count repeated rights against the frozen
            # first grant at the same bonus. No acquisition depends on this.
            prior_menu = grants[k-FIRST] if k >= FIRST else set()
            repeated = 0
            previous_block = [0]*6
            pairs = novel = n = neutral = paid_before = last_end = last_comps = 0
            actual = {}
            exposure = [0]*4
            two = 0
            for b in range((d["draws"] + BLOCK - 1) // BLOCK):
                wave = next(waves)
                end = wave["end"]
                assert wave["stream"] == k and end == min((b+1)*BLOCK, d["draws"])
                assert 18*(end-last_end) <= wave["comparisons"]-last_comps <= 19*(end-last_end)
                assert 0 <= wave["paid"]-paid_before <= wave["neutral"]-neutral <= end-last_end
                neutral, paid_before = wave["neutral"], wave["paid"]
                assert neutral == paid_before + wave["singles"] + wave["pairs"]
                while n < neutral-paid_before:
                    source_id, j, l, u, key = map(int, next(pf).split())
                    assert source_id == 0 and j > previous and l != u and min(l, u) >= 0
                    previous = j
                    offset = j - first
                    assert last_end <= offset < end
                    probe, p, c, a, y, z, route = map(int, next(df).split())
                    assert probe == j and 0 < route <= key
                    m, sub, aa, yy, zz = (labels[i] for i in (p, c, a, y, z))
                    assert aa | yy == sub and sub | zz == m and not (aa & yy or sub & zz)
                    if l:
                        assert claims[l] == (min(aa, zz), max(aa, zz))
                    if u:
                        assert claims[u] == (min(aa | zz, yy), max(aa | zz, yy))
                    if offset < PREFIX:
                        prefix_offers[offset] = l, u, key, p, c, a, y, z, route
                    else:
                        sample.setdefault((k, bool(l and u)), (j, p, c, a, y, z))
                    if l and u:
                        doubles.add((l, u))
                        pairs += 1
                    if (l and l not in seen) or (u and u not in seen):
                        novel += 1
                        bonus = 1 << max(0, min(6, 23-old.bit_length()+(key >> 52)))
                        # All four possible credit totals on the realized packet.
                        both = all(r and r not in seen for r in (l, u))
                        two += both
                        for idx, amount in enumerate(BONUS):
                            exposure[idx] += bonus * (amount if both else 1)
                        actual[p] = actual.get(p, 0) + (arm if both else 1)*bonus
                    for right in (l, u):
                        if right and right not in seen:
                            assert tuple(map(int, next(bf).split())) == (k, j, right)
                            seen.add(right)
                            repeated += right in prior_menu
                    stream.append((key, j, l, u))
                    n += 1
                assert n == neutral-paid_before and pairs == wave["pairs"]
                assert novel == wave["novel"] and len(seen) == wave["rights"]
                assert len(seen) == novel + two
                for parent, value in sorted(actual.items()):
                    assert tuple(map(int, next(cf).split())) == (k, end, parent, value)
                snapshots.append([k, end, len(actual), sum(actual.values())])
                assert (0, novel+(arm-1)*two, exposure[k%4]) == (
                    wave["extra"], wave["credited"], wave["reward"])
                bill = charges(wave, w["parents"])
                assert wave["units"] == sum(bill)
                assert wave["units"] <= CAP
                totals = [wave["units"], neutral, paid_before, wave["singles"] + 2*pairs, len(seen), repeated]
                units, active, covered, slots, unique, first_hits = (v-u for v, u in zip(totals, previous_block))
                assert 0 <= first_hits <= unique <= slots and active-covered <= slots <= 2*(active-covered)
                saturation.append([k, seed, arm, b, last_end, end, end-last_end, units, active, covered,
                                   slots, unique, slots-unique, first_hits, unique-first_hits])
                previous_block = totals
                if end in (PREFIX, ATTEMPTS, d["draws"]):
                    credits.append([k, seed, arm, end, len(seen), novel, two, *exposure])
                if end == ATTEMPTS:
                    matched[k] = seen.copy()
                    matched_work[k] = wave["units"]
                if end == PREFIX:
                    prefixes[k] = seen.copy()
                    prefix_work[k] = wave["units"]
                    control = {field: value for field, value in wave.items()
                               if field not in ("stream", "credited", "reward")}
                    if arm == BONUS[0]:
                        shared, base_bill = prefix_offers, control
                    else:
                        assert shared == prefix_offers and base_bill == control
                        assert prefix_work[k] == prefix_work[k-1] and prefixes[k] == prefixes[k-1]
                last_end, last_comps = end, wave["comparisons"]
            assert (d["cdf_builds"], w["cdf_writes"], w["comparisons"]) == tuple(bill[3:6])
            assert w["words"] == bill[1] and w["units"] == sum(bill)
            assert ATTEMPTS <= end < ATTEMPTS+BLOCK
            fixed = w["parents"] + 1 if end % BLOCK == 0 else 0
            assert 0 <= CAP - w["units"] == w["remaining"] < 38 + fixed
            assert all(d[key] == wave[key] for key in ("neutral", "paid", "singles", "pairs", "novel", "rights"))
            assert repeated == len(prior_menu & seen)
            prior = len(paid)
            paid.update(seen)
            if k == FIRST - 1:
                assert paid == set(range(1, common_end+1))
            assert len(paid)-prior == d["new_in_union"] and len(paid) == d["cumulative"]
            streams.append(stream)
            grants.append(seen)
            ledgers.append([k, seed, arm, *bill, sum(bill), w["remaining"]])
            first += d["draws"]
        assert not cf.read(1) and not pf.read(1) and not df.read(1) and not bf.read(1) and next(waves, None) is None
    assert len(sample) == 2*len(draws)
    assert len(paid) == scope["rights"] and sum(map(len, streams)) == scope["packets"]
    tsv(x, "credits.tsv", "stream seed arm end rights novel two_new " +
        " ".join(f"credit{a}" for a in BONUS), credits, check)
    tsv(x, "work.tsv", "stream seed arm attempts words joins builds cdf_writes search_comparisons "
        "permission_checks offers raw_slots distinct extra units remaining", ledgers, check)
    tsv(x, "snapshots.tsv", "stream end active_parents total_credit", snapshots, check)
    tsv(x, "saturation.tsv", "stream seed arm block start end attempts units neutral paid "
        "raw_slots rights repeat_draw repeat_first added", saturation, check)
    # Verify exact membership, including rights shared by several panels.
    frozen = []
    with (x / "first.tsv").open("rb") as f:
        assert next(f).split() == [b"stream", b"right"]
        for i, first_menu in enumerate(grants[:FIRST]):
            for r in sorted(first_menu):
                assert tuple(map(int, next(f).split())) == (i, r)
            for k in range(FIRST+4*(i//4), FIRST+4*(i//4)+4):
                rights = grants[k]
                same = len(rights & first_menu)
                other = sum(r <= common_end and r not in first_menu for r in rights)
                frozen.append([i//4, i, BONUS[i%4], k, BONUS[k%4], len(first_menu), len(rights), same, other, len(rights)-same])
        assert not f.read(1)
    tsv(x, "frozen.tsv", "panel first_stream first_arm second_stream second_arm first second same_menu other_menus_only marginal",
        frozen, check)
    remote_changes(x, claims, doubles, check)
    return streams, doubles, sample, grants, draws, work, prefixes, matched, prefix_work, matched_work


def market(x, old, full, scope, grants, draws, work, prefixes, matched, prefix_work, matched_work, check, BONUS):
    SINGLE = [*zip(BONUS[1:], BONUS), (BONUS[-1], BONUS[0])]
    PAIRS = ([(10000*a+k, 10000*b+k) for a,b in SINGLE for k in BONUS] +
             [(10000*k+a, 10000*k+b) for a,b in SINGLE for k in BONUS] +
             [(10001*a, 10001*b) for a,b in SINGLE])
    prices, = rows(x, "prices.tsv")
    counts, matched_counts, prefix, cross, removed = (rows(x, name) for name in (
        "counts.tsv", "control.tsv", "prefix.tsv", "cross.tsv", "removed.tsv"))
    assert [len(r) for r in (counts, matched_counts, prefix, cross, removed)] == [168, 168, 14, 112, 8]
    diversity = rows(x, "diversity.tsv")
    assert len(diversity) == 3
    assert prices["forward_scans"] == (2+len(counts)+len(matched_counts)+len(prefix)+
                                        len(cross)+len(removed)+2*len(diversity)+152) == 630
    products = scope["products"]
    assert prices["products_per_scan"] == products
    assert prices["streams"] == len(draws) and prices["probes"] == sum(r["draws"] for r in draws)
    counts, matched_counts, prefix, cross = map(iter, (counts, matched_counts, prefix, cross))
    actions, comparisons, effects, breakdown = [], [], [], []
    results = {}
    origin = set(), old

    def advance(stage, panel, arm, streams, start, grant, cut):
        before, prior = start
        r = next(counts)
        assert tuple(r[k] for k in ("stage", "panel", "arm", "stream")) == (stage, panel, arm, streams[-1])
        assert r["prior_rights"] == len(before) and len(grant) == r["offered"]
        bought = before | grant
        assert r["rights"] == len(bought) and r["added"] == len(bought)-len(before)
        assert r["prior"] == prior and prior < r["count"] == prior+r["gain"] <= full
        units = sum(work[k]["units"] for k in streams)
        actions.append([stage, panel, arm, streams[-1], units, products, units+products,
                        r["added"], r["gain"], r["gain"]//units, r["gain"]//(units+products)])
        q = next(matched_counts)
        assert tuple(q[k] for k in ("stage", "panel", "arm")) == (stage, panel, arm)
        assert q["rights"] == len(cut) and cut <= bought
        assert old <= q["count"] == old+q["gain"] <= r["count"]
        return bought, r["count"], q["count"]

    pooled, trunks = {}, [None, None]
    panels = []
    for i in range(SEEDS):
        keys = [4*i+j for j in range(4)] + [FIRST+4*i+k for k in range(4)]
        panels.append(keys)
        singles, pairs = {}, {}
        for cumulative in range(1+bool(i)):
            batch = panels if cumulative else [keys]
            label = ("pooled" if cumulative else "panel", i)

            def record(price, part, arm, keys_used, rights, gain, skip=False):
                attempts = sum(ATTEMPTS if price == "matched" else draws[k]["draws"] for k in keys_used)
                units = sum(matched_work[k] if price == "matched" else work[k]["units"] for k in keys_used)
                if skip:
                    attempts -= PREFIX*len(keys_used)
                    units -= sum(prefix_work[k] for k in keys_used)
                assert units > 0 and gain >= 0
                results.setdefault(label, {})[price, part, arm] = (
                    attempts, units, len(keys_used), rights, gain)

            local_cuts = {}
            for k, key in enumerate(keys):
                arm, side = BONUS[k%4], int(k>=4)
                stage = ((0, 5), (6, 7))[cumulative][side]
                streams = [panel[k] for panel in batch]
                cut = local_cuts[k] = set.union(*(matched[v] for v in streams))
                first = pooled[k][:2] if cumulative else origin
                r = advance(stage, i, arm, [key], first, grants[key], cut)
                if cumulative or i == 0:
                    pooled[k] = r
                singles[k] = r
                if arm == BONUS[0]:
                    trunk = set.union(*(prefixes[v] for v in streams))
                    p = next(prefix)
                    assert (p["stage"], p["panel"], p["rights"]) == (stage, i, len(trunk))
                    assert old <= p["count"] == old + p["gain"] <= r[2]
                    trunks[side] = trunk, p["count"]
                trunk, count = trunks[side]
                assert trunk <= cut and count <= r[2]
                tag = "second" if side else "first"
                record("paid", tag, arm, streams, len(r[0]), r[1]-old)
                record("matched", tag, arm, streams, len(cut), r[2]-old)
                record("paid", tag+"_tail", arm, streams, len(r[0]-trunk), r[1]-count, True)
            components = {}
            for j in range(4):
                for k in range(4, 8):
                    stage, arm = 1+cumulative, 10000*BONUS[j]+BONUS[k-4]
                    left, right = singles[j], singles[k]
                    if cumulative:
                        start, grant, steps = pooled[j, k][:2], pairs[j, k][0], [keys[j], keys[k]]
                    else:
                        start, grant, steps = left[:2], right[0], [keys[k]]
                    cut = local_cuts[j] | local_cuts[k]
                    q = advance(stage, i, arm, steps, start, grant, cut)
                    if cumulative or i == 0:
                        pooled[j, k] = q
                    pairs[j, k] = q
                    assert q[0] == left[0] | right[0] and q[2] >= max(left[2], right[2])
                    a = next(cross)
                    assert (a["stage"], a["panel"], a["arm"]) == (stage, i, arm)
                    assert min(a.values()) >= 0 and a["shared_rights"] == len(left[0] & right[0])
                    both = a["shared_gain"]
                    assert old+both+a["first_only"] == left[1] and old+both+a["second_only"] == right[1]
                    assert q[1]-left[1] == a["gain"] == a["second_only"]+a["recombination"]
                    components[arm] = left[1]-old, right[1]-old, both, a["recombination"], q[1]-old
                    aa, bb = [panel[j] for panel in batch], [panel[k] for panel in batch]
                    record("paid", "both", arm, aa+bb, len(q[0]), q[1]-old)
                    record("matched", "both", arm, aa+bb, len(cut), q[2]-old)
                    record("paid", "marginal", arm, bb, len(q[0])-len(left[0]), q[1]-left[1])
                    record("matched", "marginal", arm, bb, len(cut)-len(local_cuts[j]), q[2]-left[2])
            for new, base in PAIRS:
                delta = [a-b for a, b in zip(components[new], components[base])]
                assert sum(delta[:2])-delta[2]+delta[3] == delta[4]
                breakdown.append([1+cumulative, i, new, base, *delta])
    assert len(set.union(*(pooled[k][0] for k in range(8)))) == scope["rights"]
    for k, r in enumerate(removed):
        assert (r["stage"], r["arm"]) == (6 if k<4 else 7, BONUS[k%4])
        keep = set.union(*(pooled[j][0] for j in range(8) if j!=k))
        assert len(keep) == r["rights"] == scope["rights"]-r["removed_rights"]
        assert max(pooled[j][1] for j in range(8) if j!=k) <= r["count"] == full-r["lost"] <= full
    high, value, _ = pooled[3, 7]
    for j, r in enumerate(diversity):
        alternative, low, _ = pooled[j, j+4]
        assert (r["base"], r["alternative"]) == (10001*BONUS[-1], 10001*BONUS[j]) and min(r.values()) >= 0
        assert r["shared_rights"] == len(high & alternative)
        assert r["added_rights"] == len(alternative-high)
        assert old+r["shared_gain"]+r["base_only"] == value
        assert old+r["shared_gain"]+r["other_only"] == low
        assert r["other_only"]+r["recombination"] == r["added_gain"]
        assert r["base_only"]+r["recombination"] == r["reverse_gain"]
        assert value+r["added_gain"] == low+r["reverse_gain"] == r["union_count"] <= full
    assert all(next(it, None) is None for it in (counts, matched_counts, prefix, cross))
    tsv(x, "actions.tsv", "stage panel arm stream acquisition products charged added gain "
        "per_acquisition_floor per_charged_floor", actions, check)
    tsv(x, "decomposition.tsv", "stage panel new base first_delta second_delta shared_delta "
        "recombination_delta gain_delta", breakdown, check)

    results["paired", -1] = {
        tag: tuple(map(sum, zip(*(results["panel", i][tag] for i in range(SEEDS)))))
        for tag in results["panel", 0]}
    for (mode, panel), choices in results.items():
        scans = SEEDS if mode=="paired" else 1
        for (price, part, arm), (n, units, histories, rights, gain) in choices.items():
            charged, serial = units+scans*products, units+histories*products
            comparisons.append([price, mode, panel, part, arm, n, units, scans, histories, charged, serial,
                                rights, gain, gain//scans, gain//n, gain//units, gain//charged, gain//serial])
            contrasts = PAIRS if part in ("both", "marginal") else SINGLE
            for new, base in contrasts:
                if new != arm:
                    continue
                m, cost, terms, before, previous = choices[price, part, base]
                assert histories == terms and (price != "matched" or m == n)
                row = [price, mode, panel, part, new, base, rights-before, gain-previous]
                for adj in (0, scans*products, histories*products):
                    difference = Fraction(gain, units+adj)-Fraction(previous, cost+adj)
                    row.extend([difference.numerator, difference.denominator])
                effects.append(row)
    tsv(x, "samplers.tsv", "price mode panel scope arm attempts acquisition scans histories "
        "charged serial added gain mean_floor per_attempt_floor per_acquisition_floor "
        "per_charged_floor per_serial_floor", comparisons, check)
    tsv(x, "effects.tsv", "price mode panel scope new base added_delta gain_delta per_acquisition_num "
        "per_acquisition_den per_charged_num per_charged_den per_serial_num per_serial_den", effects, check)


def repeats(x, old, full, grants, charges, products, check, bonuses):
    observations = {}
    singles = {}
    menus = {}
    for mask in (1, 2, 4, 8, 3, 12):
        for j, b in enumerate(bonuses):
            ids = [base+4*i+j for i in range(4) if (1<<i) & mask for base in (0, FIRST)]
            menus[mask,b] = set.union(*(grants[k] for k in ids)), sum(charges[k]["units"] for k in ids)
    independent = {}
    for r in rows(x, "counts.tsv"):
        if r["stage"] not in (1,2):
            continue
        a, b = divmod(r["arm"], 10000)
        if a == b and (r["stage"] == 1 or r["panel"] == 1):
            independent[(1<<r["panel"]) if r["stage"] == 1 else 3,a] = r["count"]
    for r in rows(x, "repeat.tsv"):
        a = r["mask"], r["bonus"]
        b = r["other_mask"], r["other_bonus"]
        assert a != b and (a,b) not in observations and min(r.values()) >= 0
        left, work = menus[a]
        right, extra = menus[b]
        assert len(left) == r["left_rights"] and len(right) == r["right_rights"]
        assert len(left & right) == r["common_rights"]
        assert r["work_each"] == 44000000*a[0].bit_count() >= max(work,extra)
        same = old + r["common_gain"]
        current, added = same+r["left_only"], same+r["right_only"]
        for key, price in ((a,current), (b,added)):
            assert price == singles.setdefault(key, price) == independent.get(key, price)
        assert current+r["marginal"] == r["union"] <= full
        assert r["marginal"] == r["right_only"]+r["mixed"]
        observations[a,b] = r
    expect = {(a,b) for a in menus for b in menus if a!=b and a[0].bit_count()==b[0].bit_count()
              and (a[0]==b[0] or a[1]==b[1])}
    assert observations.keys() == expect and len(expect) == 128 and len(independent) == 20
    results = []
    for (a,b), r in observations.items():
        other = observations[b,a]
        assert all(r[k] == other[k] for k in ("union","mixed","common_gain","common_rights"))
        if a[0]!=b[0]:
            continue
        for (c,d), fresh in observations.items():
            if c!=a or d[0]==c[0]:
                continue
            assert r["work_each"] == fresh["work_each"]
            change = r["marginal"] - fresh["marginal"]
            assert change == r["union"]-fresh["union"]
            rate = Fraction(r["marginal"],menus[b][1]+products)-Fraction(fresh["marginal"],menus[d][1]+products)
            results.append([*a,b[1],d[0],r["work_each"],menus[b][1],menus[d][1],products,
                            r["marginal"],fresh["marginal"],change,r["mixed"]-fresh["mixed"],
                            rate.numerator,rate.denominator])
    assert len(results) == 168
    tsv(x, "fresh.tsv", "mask bonus alternative repeat_mask budget alternative_units repeat_units "
        "products alternative_gain repeat_gain gain_delta mixed_delta charged_rate_num charged_rate_den",
        results, check)


def run(x, root, check, prior, number, bonuses):
    assert len(bonuses) == len(set(bonuses)) == 4 and 0 < min(bonuses) <= max(bonuses) < 10000
    replay = table(x / "replay.tsv")
    assert len({r["file"] for r in replay}) == len(replay) == 8
    for r in replay:
        assert digest(x / r["file"]) == r["sha256"]
    grammar, old, full, scope, columns = native(x, root, check, prior, number)
    streams, doubles, sample, *ledgers = histories(x, grammar, scope, old, check, bonuses)
    market(x, old, full, scope, *ledgers, check, bonuses)
    repeats(x, old, full, ledgers[0], ledgers[2], scope["products"], check, bonuses)
    del ledgers
    # Only the linear probe order matters to the B28 endpoint audit.
    # Partition 32 contiguous streams into the twelve chunks used
    # by the independent endpoint reader without reordering a probe.
    groups = {divmod(i, 3): chain.from_iterable(streams[i*len(streams)//12:(i+1)*len(streams)//12])
              for i in range(12)}
    endpoints(x, groups, old, full, scope, check)
    del groups
    del streams
    # The incoming arc index repeatedly replaces acyclic tuples across
    # tens of millions of products. Avoid repeated whole index GC scans.
    enabled = gc.isenabled()
    gc.disable()
    try:
        witness_check(x, grammar, sample, columns, check)
    finally:
        if enabled:
            gc.enable()
    roles(x, old, full, doubles, check)
    supports(x, check)
    pins(x, check)
    print("B", number, "d10", full, "ratio to predecessor", full/old)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    x, root = map(Path, sys.argv[2:] if check else sys.argv[1:])
    run(x, root, check, root/PREV/'enrichment', 36, BONUSES)
