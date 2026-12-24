"""Reconcile B28 d10 paired streams, exact menu algebra and named witnesses."""
from collections import defaultdict
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, source, table, tsv
from b27_enrich_report import roles, rows, supports, witness_check


SEEDS = 4
ATTEMPTS = 500000
BLOCK = 50000
CAP = 8192


def native(x, root, check):
    old = root / "larch3-A27-B27.vrbzyRru/enrichment/full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv["b27_active"] + inv["b27_dormant"] == inv["prepaid"] == a["splits"]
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
    files = [x / "packed.tsv"]
    growth = [b["splits"]]
    assert [int(r["added"]) for r in manifest] == growth
    assert [r["sha256"] for r in manifest] == [digest(path) for path in files]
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


def acquisition(x, grammar, scope):
    # B28's separate native audit checks the donor arcs and both literal
    # scores. Check their named rotations and the cross-stream pairing here.
    with (grammar / "restricted.tsv").open("rb") as f:
        next(f)
        labels = [int(line.split(b"\t", 2)[1], 16) for line in f]
    claims = [None]
    with (x / "claims.tsv").open("rb") as f:
        next(f)
        for line in f:
            m, a, b = [int(y, 16) for y in line.split()]
            assert 0 < a < b and not a & b and m == a | b
            claims.append((a, b))
    assert len(claims) == 1 + scope["rights"]
    draws, work, waves = (rows(x, name + ".tsv") for name in ("draws", "drawing", "waves"))
    assert len(draws) == len(work) == 3 * SEEDS
    per = ATTEMPTS // BLOCK
    assert len(waves) == per * len(draws)
    groups = defaultdict(list)
    sample, doubles, paid = {}, set(), set()
    previous = -1
    with (x / "packets.tsv").open("rb") as pf, (x / "donors.tsv").open("rb") as df:
        next(pf)
        next(df)
        for k, (d, w) in enumerate(zip(draws, work)):
            seed, arm = divmod(k, 3)
            first = ATTEMPTS * k
            assert k == d["stream"] == w["stream"] and (seed, arm) == (d["seed"], d["arm"])
            assert d["first_probe"] == first and d["draws"] == ATTEMPTS
            assert d["cdf_builds"] == (per if arm else 1)
            assert w["cdf_writes"] == w["parents"] * d["cdf_builds"]
            assert w["parents"] == work[0]["parents"] and w["words"] == 5 * ATTEMPTS
            assert w["proportional"] == (ATTEMPTS, 0, ATTEMPTS // 4)[arm]
            assert w["adaptive"] + w["proportional"] == ATTEMPTS
            depth = w["parents"].bit_length()
            assert (depth - 1) * ATTEMPTS <= w["comparisons"] <= depth * ATTEMPTS
            shared, reserved = {}, {}
            seen = set()
            pairs = novel = n = 0
            neutral = paid_before = 0
            for b in range(per):
                wave = waves[k * per + b]
                assert wave["stream"] == k and wave["end"] == BLOCK * (b + 1)
                assert 0 <= wave["paid"] - paid_before <= wave["neutral"] - neutral <= BLOCK
                neutral, paid_before = wave["neutral"], wave["paid"]
                assert neutral == paid_before + wave["singles"] + wave["pairs"]
                while n < neutral - paid_before:
                    source_id, j, l, u, key = map(int, next(pf).split())
                    assert source_id == 0 and j > previous and l != u and min(l, u) >= 0
                    previous = j
                    offset = j - first
                    assert offset // BLOCK == b
                    probe, p, c, a, y, z, route = map(int, next(df).split())
                    assert probe == j and 0 < route <= key
                    m, sub, aa, yy, zz = (labels[i] for i in (p, c, a, y, z))
                    assert aa | yy == sub and sub | zz == m and not (aa & yy or sub & zz)
                    if l:
                        assert claims[l] == (min(aa, zz), max(aa, zz))
                    if u:
                        assert claims[u] == (min(aa | zz, yy), max(aa | zz, yy))
                    if b == 0:
                        shared[offset] = l, u, key, p, c, a, y, z, route
                    else:
                        sample.setdefault((k, bool(l and u)), (j, p, c, a, y, z))
                    if offset % 4 == 3:
                        reserved[offset] = l, u, key, p, c, a, y, z, route
                    if l and u:
                        doubles.add((l, u))
                        key -= 1 << 52
                        pairs += 1
                    if (l and l not in seen) or (u and u not in seen):
                        novel += 1
                    seen.update((l, u))
                    groups[seed, arm].append((-key, j, l, u))
                    n += 1
                seen.discard(0)
                assert n == neutral - paid_before and pairs == wave["pairs"]
                assert novel == wave["novel"] and len(seen) == wave["rights"]
            if arm == 0:
                common, fixed = shared, reserved
            else:
                assert common == shared
                if arm == 2:
                    assert fixed == reserved
            prior = len(paid)
            paid.update(seen)
            assert len(paid) - prior == d["new_in_union"] and len(paid) == d["cumulative"]
            assert all(d[key] == wave[key] for key in wave if key != "end")
        assert not pf.read(1) and not df.read(1)
    assert len(sample) == 2 * len(draws)
    assert len(paid) == scope["rights"] and sum(map(len, groups.values())) == scope["packets"]
    for arm in range(3):
        groups[SEEDS, arm] = [o for k in range(SEEDS) for o in groups[k, arm]]
    return groups, doubles, sample, draws, work


def comparisons(offers, ordered):
    # A merge copies the tail of the nonempty list without comparisons.
    # Count ranks at or below the last key from the side that empties first.
    ranks = {probe: i for i, (_, probe, _, _) in enumerate(ordered)}
    values = [ranks[j] for _, j, _, _ in offers]
    count, width = 0, 1
    while width < len(values):
        for start in range(0, len(values) - width, 2 * width):
            batch = values[start:start + 2 * width]
            cutoff = min(max(batch[:width]), max(batch[width:]))
            count += sum(k <= cutoff for k in batch)
        width *= 2
    return count


def select(bf, ordered, info):
    arm, panel, limit = info["arm"], info["panel"], info["limit"]
    bought = set()
    visited = singles = pairs = reserved = prop = 0
    for target, reserve in ([(CAP // 4, 1), (CAP, 0)] if arm == 3 else [(CAP, 0)]):
        for _, j, l, u in ordered:
            visited += 1
            proportional = arm == 0 or (arm >= 2 and j % 4 == 3)
            if reserve and not proportional:
                continue
            cost = 1 + bool(l and u)
            if l in bought or u in bought or len(bought) + cost > target:
                continue
            assert tuple(map(int, next(bf).split())) == (panel, arm, limit, j, l, u, reserve)
            bought.update(t for t in (l, u) if t)
            singles += cost == 1
            pairs += cost == 2
            prop += cost * proportional
            if len(bought) == target:
                break
        if reserve:
            reserved = len(bought)
    assert len(bought) == limit == singles + 2 * pairs
    assert visited == info["visited"] and singles == info["singles"] and pairs == info["pairs"]
    assert reserved == info["reserved"] and prop == info["from_p"]
    return bought


def endpoints(x, groups, old, full, scope, check):
    # Collapse opposite single roles onto the same permission. A paired
    # donation is keyed by both permissions in lower, upper order.
    receipt, = rows(x, "incidence.tsv")
    assert (x / "endpoint/scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    n = receipt["rights"]
    assert n == scope["rights"] and (receipt["forward"], receipt["reverse"]) == (5, 2)
    singles, first = [0] * (n + 1), [-1] * (n + 1)
    pairs = {}
    for k in range(3 * SEEDS):
        for _, j, l, u in groups[divmod(k, 3)]:
            if l and u:
                copies, earliest = pairs.get((l, u), (0, j))
                pairs[l, u] = copies + 1, earliest
            else:
                if not singles[l + u]:
                    first[l + u] = j
                singles[l + u] += 1
    assert len(pairs) == receipt["doubles"]
    assert sum(bool(c) for c in singles) == receipt["single_donors"]
    incidence, values = [0], [0]
    placements = 0
    with (x / "endpoints.tsv").open("rb") as f:
        next(f)
        for line in f:
            r, places, copies, probe, gain, hits = map(int, line.split())
            assert r == len(values) and places > 0 and (copies, probe) == (singles[r], first[r])
            assert 0 < hits <= full - old and hits >= gain >= int(bool(copies))
            placements += places
            values.append(gain)
            incidence.append(hits)
    assert len(values) == n + 1 and placements == scope["placements"]
    assert sum(values) == receipt["one"] and values.count(0) - 1 == receipt["zero_marginal"]
    assert sum(incidence) == receipt["marks"]
    assert 2 * (full - old) - sum(values) <= sum(incidence) <= 296 * (full - old)
    buckets = [[name, 0, 0, 0] for name in ("single-offered", "pair-only-positive", "pair-only-zero")]
    for r in range(1, n + 1):
        bucket = buckets[0 if singles[r] else 1 if values[r] else 2]
        bucket[1] += 1
        bucket[2] += values[r]
        bucket[3] += incidence[r]
    tsv(x, "standalone.tsv", "group rights exclusive_winners union_marks", buckets, check)
    joint = {}
    with (x / "interactions.tsv").open("rb") as f:
        next(f)
        for line in f:
            l, u, copies, first_probe, both, gain, together = map(int, line.split())
            assert pairs.pop((l, u)) == (copies, first_probe)
            assert 0 < both <= together <= min(incidence[l], incidence[u])
            assert values[l] + values[u] + both == gain <= full - old
            joint[l, u] = both
    assert not pairs and sum(joint.values()) == receipt["offered_two"]
    assert max(joint.values()) == receipt["peak_joint"] == joint[receipt["peak_lower"], receipt["peak_upper"]]
    assert full - old - sum(values) - sum(joint.values()) == receipt["other"] >= 0
    for t in table(x / "roles/trials.tsv"):
        l, u = int(t["l0"]), int(t["u0"])
        assert int(t["tied_value"]) == values[l] + values[u] + joint[l, u]


def portfolios(x, groups, old, full, scope):
    prices, = rows(x, "prices.tsv")
    panels, pairs = {}, {}
    sequence = [(k, arm, limit) for k in range(SEEDS + 1) for limit in (CAP, 0)
                for arm in (1, 0, 2, 3) if arm != 3 or limit]
    for info in rows(x, "counts.tsv"):
        key = info["panel"], info["arm"], info["limit"]
        assert key not in panels and old < info["count"] == old + info["gain"] <= full
        panels[key] = info
    for row in rows(x, "overlap.tsv"):
        key = row["panel"], row["arm"], row["limit"]
        assert key not in pairs and min(row.values()) >= 0
        pairs[key] = row
    assert list(panels) == sequence and list(pairs) == [key for key in sequence if key[1] != 1]
    assert prices["forward_scans"] == 2 + len(panels) + 2 * len(pairs)
    assert prices["products_per_scan"] == scope["products"]
    assert prices["panels"] == SEEDS + 1 and prices["probes"] == ATTEMPTS * 3 * SEEDS
    with (x / "buys.tsv").open("rb") as bf:
        next(bf)
        for k in range(SEEDS + 1):
            ranks = {}
            for arm in range(3):
                offers = groups[k, arm]
                ordered = sorted(offers)
                distinct = {(l, u) for _, _, l, u in offers}
                rights = {r for pair in distinct for r in pair if r}
                raw = len(offers) + sum(bool(l and u) for _, _, l, u in offers)
                ranks[arm] = ordered, len(distinct), rights, raw, comparisons(offers, ordered)
            for limit in (CAP, 0):
                for arm in (1, 0, 2, 3) if limit else (1, 0, 2):
                    info = panels[k, arm, limit]
                    assert info["attempts"] == ATTEMPTS * (SEEDS if k == SEEDS else 1)
                    ordered, distinct, rights, raw, cost = ranks[min(arm, 2)]
                    assert (len(ordered), distinct, raw, len(rights)) == (
                        info["offers"], info["distinct_packets"], info["raw_slots"], info["distinct_rights"])
                    if limit:
                        assert info["comparisons"] == cost
                        bought = select(bf, ordered, info)
                    else:
                        bought = rights
                        assert all(info[s] == 0 for s in (
                            "comparisons", "visited", "singles", "pairs", "reserved", "from_p"))
                        for i in ((2, 3) if arm == 2 else (arm,)):
                            assert info["count"] >= panels[k, i, CAP]["count"]
                    assert info["slots"] == len(bought)
                    if arm == 1:
                        y = bought
                        continue
                    o = pairs[k, arm, limit]
                    assert len(y & bought) == o["shared_rights"]
                    assert len(y | bought) == o["union_rights"]
                    assert o["shared_gain"] + o["y_only"] == panels[k, 1, limit]["gain"]
                    assert o["shared_gain"] + o["challenger_only"] == info["gain"]
                    assert info["count"] + o["y_only"] + o["recombination"] == o["union_count"] <= full
        assert not bf.read(1)
    return panels


def ledger(x, panels, draws, work, products, check):
    quantities = {}
    detail = []
    for (panel, arm, limit), r in panels.items():
        seeds = range(SEEDS) if panel == SEEDS else [panel]
        streams = [3 * k + min(arm, 2) for k in seeds]
        n, g = r["attempts"], r["gain"]
        charges = [n, sum(work[k]["words"] for k in streams), 6 * n,
                   sum(draws[k]["cdf_builds"] for k in streams),
                   sum(work[k]["cdf_writes"] for k in streams),
                   sum(work[k]["comparisons"] for k in streams),
                   2 * sum(draws[k]["neutral"] for k in streams),
                   r["offers"], r["raw_slots"], r["comparisons"], r["visited"], r["slots"], products]
        units = sum(charges)
        quantities[panel, arm, limit] = units
        reference = panels[panel, 1, limit]["gain"]
        reference_units = quantities[panel, 1, limit]
        precise_win = g * reference_units > units * reference
        detail.append([panel, arm, limit, *charges, units, g, g // n, g // units, g - reference,
                       int(g > reference), int(precise_win)])
    tsv(x, "work.tsv", "panel arm limit attempts words joins builds cdf_writes search_comparisons "
        "permission_checks offers raw_slots ranking_comparisons visits purchases products units gain "
        "per_attempt_floor per_unit_floor net_vs_y beats_y beats_y_per_unit", detail, check)
    summary = []
    for mode, keys in (("paired", range(SEEDS)), ("pooled", [SEEDS])):
        for limit in (CAP, 0):
            for arm in (0, 1, 2, 3) if limit else (0, 1, 2):
                info = [r for r in detail if r[0] in keys and (r[1], r[2]) == (arm, limit)]
                gain = sum(r[-6] for r in info)
                attempts, units = sum(r[3] for r in info), sum(r[-7] for r in info)
                summary.append([mode, arm, limit, len(info), attempts, units, gain, gain // len(info),
                                gain // attempts, gain // units, *(sum(r[i] for r in info) for i in (-3, -2, -1))])
    tsv(x, "samplers.tsv", "mode arm limit runs attempts units gain mean_floor per_attempt_floor "
        "per_unit_floor net_vs_y beats_y beats_y_per_unit", summary, check)


def run(x, root, check):
    grammar, old, full, scope, columns = native(x, root, check)
    groups, doubles, sample, draws, work = acquisition(x, grammar, scope)
    panels = portfolios(x, groups, old, full, scope)
    ledger(x, panels, draws, work, scope["products"], check)
    endpoints(x, groups, old, full, scope, check)
    del groups
    witness_check(x, grammar, sample, columns, check)
    roles(x, old, full, doubles, check)
    supports(x, check)
    pins(x, check)
    print("B28 d10", full, "ratio to B27", full / old)


def pins(x, check):
    files = [p.name for p in x.glob("*.tsv") if p.name not in ("pins.tsv", "meters.tsv")]
    files += ["roles/" + p.name for p in (x / "roles").glob("*.tsv")
              if p.name not in ("claims.tsv", "packets.tsv")]
    for name in ("claims.tsv", "packets.tsv"):
        assert (x / "roles" / name).samefile(x / name)
    files += ["protocol.txt", "lock.sha256", "holdout.sha256"]
    files += ["full/" + name for name in (
        "menu-inputs.tsv", "batches.tsv", "restricted.tsv", "restricted.pb", "RESULT.json")]
    hashes = {name: digest(x / name) for name in sorted(files)}
    for manifest in ("lock.sha256", "holdout.sha256"):
        for line in (x / manifest).read_text().splitlines():
            expected, name = line.split()
            assert hashes[name] == expected
    tsv(x, "pins.tsv", "file sha256", hashes.items(), check)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
