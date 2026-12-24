"""Reconcile B27 d10 acquisition, role scheduling, receipts and native witnesses."""
from collections import defaultdict
from functools import lru_cache
import json
from pathlib import Path
import sys

from b23_enrich_orphans import chart
from b25_enrich_report import digest, measurements, numbers, source, table, tsv


def rows(x, path):
    return [numbers(row) for row in table(x / path)]


def native(x, root, check):
    old = root / "larch3-A26-B26.aSa3Lwr5/enrichment/full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv["b26_active"] + inv["b26_dormant"] == inv["prepaid"] == a["splits"]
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
    files = [old / "restricted.tsv", x / "dormant.tsv", x / "claims.tsv"]
    growth = [inv["b26_active"], inv["b26_dormant"], scope["rights"]]
    assert [int(r["added"]) for r in manifest] == growth
    assert [r["sha256"] for r in manifest] == [digest(path) for path in files]
    packed = rows(x, "packing.tsv")[0]
    assert packed["splits"] == b["splits"]
    assert packed["clades"] == b["parents"] + 297
    assert packed["descending_comparisons"] == b["splits"] - b["parents"]
    meters = []
    for op, name in (("produce", "symbolic-topologies"), ("verify", "verify-symbolic")):
        m = json.loads((x / f"full.{op}.json").read_bytes())
        assert m["complete"] and m["operation"] == name
        meters.append(["full", op, m["work"], m["peak_bytes"], m["elapsed_ns"]])
    p = list(map(int, (x / "product.tsv").read_text().split()))
    assert p[15:18] == [a["optimum"], 0, b["optimum"] - a["optimum"]]
    result = ["direct", 629, *p[15:18], b["optimum"], b["splits"], b["joins"],
              b["live_states"], b["live_rules"], meters[0][2], meters[1][2]]
    tsv(x, "meters.tsv", "phase op work bytes elapsed_ns", meters, check)
    tsv(x, "result.tsv", "phase score common lost new total paid joins states products build_work verify_work",
        [result], check)
    return old, a["optimum"], b["optimum"], scope, columns


def witness_check(x, old, sample, columns, check):
    # Literal representatives for the first single and double from each stream.
    labels, first, up = chart(old / "restricted.tsv")
    active = [j for j, c in enumerate(columns) if len(set(c)) > 1]
    assert len(active) == 312
    def tip(k):
        return 0, bytes(columns[j][k] for j in active)

    def join(one, two):
        a, b = one[1], two[1]
        mask = bytes((x & y) or (x | y) for x, y in zip(a, b))
        return one[0] + two[0] + sum(not (x & y) for x, y in zip(a, b)), mask

    @lru_cache(None)
    def inside(i):
        if first[i] is None:
            return tip(labels[i].bit_length())
        a, b = first[i]
        return join(inside(a), inside(b))

    def exterior(p, tree):
        while up[p] is not None:
            p, other = up[p]
            tree = join(tree, inside(other))
        return join(tree, tip(0))[0]

    records = []
    for (stream, double), data in sorted(sample.items()):
        j, p, c, a, y, z = data
        assert labels[a] | labels[y] == labels[c] and labels[c] | labels[z] == labels[p]
        aa, yy, zz = map(inside, (a, y, z))
        before = exterior(p, join(join(aa, yy), zz))
        after = exterior(p, join(join(aa, zz), yy))
        assert before == after == 629
        records.append([stream, int(double), *data, before, after])
    tsv(x, "anchors.tsv", "stream double probe p c x y z before after", records, check)


def acquisition(x, old, full, scope, grammar, check):
    panels = {}
    overlap = {(r["panel"], r["limit"]): r for r in rows(x, "overlap.tsv")}
    assert len(overlap) == 7
    for r in rows(x, "counts.tsv"):
        key = r["panel"], r["limit"]
        assert key not in panels and old < r["count"] == old + r["gain"] <= full
        panels[key] = r
    assert len(panels) == 45 and (16, 8192) not in panels
    scans = rows(x, "prices.tsv")[0]
    assert scans["forward_scans"] == 2 + len(panels) + 2 * len(overlap)
    assert scans["products_per_scan"] == scope["products"]
    base, sample = {}, {}
    pool = [[] for _ in range(4)]
    doubles = set()
    paid = set()
    labels = []
    claims = [None]
    with (grammar / "restricted.tsv").open("rb") as f:
        next(f)
        for line in f:
            labels.append(int(line.split(b"\t", 2)[1], 16))
    with (x / "claims.tsv").open("rb") as f:
        next(f)
        for line in f:
            m, a, b = [int(y, 16) for y in line.split()]
            assert 0 < a < b and not a & b and m == a | b
            claims.append((a, b))
    assert len(claims) == 1 + scope["rights"]

    def audit(panel, arm, n, rank):
        rank.sort()
        distinct = {(l, u) for _, _, l, u in rank}
        rights = {r for pair in distinct for r in pair if r}
        n2 = sum(bool(l and u) for _, _, l, u in rank)
        for limit in ((0,) if len(rights) < 8192 else (8192, 0)):
            info = panels[panel, limit]
            assert info["arm"] == arm and info["attempts"] == n
            assert (len(rank), len(distinct), len(rank) + n2, len(rights)) == (
                info["offers"], info["distinct_packets"], info["raw_slots"], info["distinct_rights"])
            if limit:
                bought = set()
                singles = pairs = 0
                for visited, (_, j, l, u) in enumerate(rank, 1):
                    if l in bought or u in bought or len(bought) + 1 + bool(l and u) > limit:
                        continue
                    assert tuple(map(int, next(bf).split())) == (panel, arm, limit, j, l, u)
                    bought.update(t for t in (l, u) if t)
                    singles += not (l and u)
                    pairs += bool(l and u)
                    if len(bought) == limit:
                        break
                assert len(bought) == limit
                assert (visited, singles, pairs) == (info["visited"], info["singles"], info["pairs"])
            else:
                bought = rights
                assert info["visited"] == len(rank)
            assert len(bought) == info["slots"]
            if n == 2000000:
                if arm == 0:
                    base[limit] = bought
                else:
                    f = base[limit]
                    o = overlap[panel, limit]
                    assert len(f & bought) == o["shared_rights"]
                    assert len(f | bought) == o["union_rights"]
                    assert min(o.values()) >= 0
                    assert o["shared_gain"] + o["proportional_only"] == panels[19, limit]["gain"]
                    assert o["shared_gain"] + o["challenger_only"] == info["gain"]
                    assert old + info["gain"] + o["proportional_only"] + o["recombination"] == o["union_count"] <= full
        return n2, rights

    first = 0
    draws = rows(x, "draws.tsv")
    waves = rows(x, "waves.tsv")
    assert len(draws) == 19 and len(waves) == 320
    count, previous = 0, -1
    with (x / "packets.tsv").open("rb") as pf, (x / "buys.tsv").open("rb") as bf, \
         (x / "donors.tsv").open("rb") as df:
        next(pf)
        next(bf)
        next(df)
        for k, d in enumerate(draws):
            if k == 16:
                for a, offers in enumerate(pool):
                    audit(19 + a, a, 2000000, offers)
                    offers.clear()
            assert d["stream"] == k and d["first_probe"] == first
            seed, arm = (divmod(k, 4) if k < 16 else [(0, 4), (4, 3), (5, 2)][k - 16])
            assert (d["seed"], d["arm"]) == (seed, arm)
            n = d["draws"]
            assert n == (500000 if k < 16 else 2000000 if k == 16 else 3000000)
            assert d["cdf_builds"] == (n // 50000 if arm in (1, 2) else 0 if arm == 4 else 1)
            assert d["neutral"] == d["paid"] + d["singles"] + d["pairs"] <= n
            rank = []
            seen = set()
            novel = 0
            for _ in range(d["singles"] + d["pairs"]):
                source_id, j, l, u, key = map(int, next(pf).split())
                assert source_id == 0 and first <= j < first + n and j > previous and l != u
                previous = j
                probe, p, c, a, y, z, route = map(int, next(df).split())
                assert probe == j and 0 < route <= key
                m, b, aa, yy, zz = (labels[i] for i in (p, c, a, y, z))
                assert aa | yy == b and b | zz == m and not (aa & yy or b & zz)
                if l:
                    assert claims[l] == (min(aa, zz), max(aa, zz))
                if u:
                    assert claims[u] == (min(aa | zz, yy), max(aa | zz, yy))
                if l and u:
                    doubles.add((l, u))
                    key -= 1 << 52
                sample.setdefault((k, bool(l and u)), (j, p, c, a, y, z))
                if (l and l not in seen) or (u and u not in seen):
                    novel += 1
                seen.update((l, u))
                rank.append((-key, j, l, u))
            prior = len(paid)
            count += len(rank)
            n2, rights = audit(k, arm, n, rank)
            assert n2 == d["pairs"] and novel == d["novel"] and len(rights) == d["rights"]
            paid.update(rights)
            assert len(paid) - prior == d["new_in_union"] and len(paid) == d["cumulative"]
            if k < 16:
                pool[arm].extend(rank)
            first += n
            last = waves[first // 50000 - 1]
            assert last["end"] == n and all(last[key] == d[key] for key in last if key != "end")
        assert not pf.read(1) and not bf.read(1) and not df.read(1)
    assert count == scope["packets"] and len(paid) == scope["rights"]
    summary = []
    for mode in ("paired", "pooled", "extra"):
        for limit in (8192, 0):
            for arm in range(5):
                selected = [k for k in range(23) if (k, limit) in panels and panels[k, limit]["arm"] == arm
                            and mode == ("paired" if k < 16 else "extra" if k in (17, 18) else "pooled")]
                if not selected:
                    continue
                values = [panels[k, limit] for k in selected]
                gains = [r["gain"] for r in values]
                ref = [panels[k - arm if k < 16 else 19, limit] for k in selected] if mode != "extra" else []
                attempts = sum(r["attempts"] for r in values)
                summary.append([mode, arm, limit, len(gains), attempts, sum(r["slots"] for r in values),
                                min(gains), max(gains), sum(gains), sum(gains) // attempts,
                                sum(gains) // len(gains), sum(g > r["gain"] for g, r in zip(gains, ref))
                                if ref else "-"])
    tsv(x, "samplers.tsv", "scope arm limit reprices attempts slots min_gain max_gain total_gain "
        "per_attempt_floor per_reprice_floor wins_vs_proportional", summary, check)
    return doubles, sample


def roles(x, old, full, doubles, check):
    z = x / "roles"
    assert (z / "scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    index = rows(z, "index.tsv")[0]
    assert index["distinct_doubles"] == len(doubles) and index["incidences"] == 2 * len(doubles)
    trials = []
    for r in table(z / "trials.tsv"):
        item = numbers(r, "middle")
        item["middle"] = r["middle"]
        assert item["trial"] == len(trials)
        trials.append(item)
    assert len(trials) == index["selected_ties"]
    lower, upper = {a for a, _ in doubles}, {b for _, b in doubles}
    assert len(lower & upper) == index["dual_role"]
    wanted = {r[k] for r in trials for k in ("l0", "u0", "l1", "u1")}
    reverse = defaultdict(set)
    by_middle = defaultdict(set)
    parent = {}
    with (x / "claims.tsv").open("rb") as stream:
        next(stream)
        for i, line in enumerate(stream, 1):
            if i in lower:
                parent[i] = line.split(b"\t", 1)[0].decode()
    for q in doubles:
        by_middle[parent[q[0]]].add(q)
        for a in q:
            if a in wanted:
                reverse[a].add(q)
    assert len(by_middle) == index["groups"]
    incidences = 0
    reserved = set()
    direct = {}
    hidden = set()
    prices = rows(z, "prices.tsv")
    assert len(prices) == index["paths"]
    rights = []
    for n, t in enumerate(trials):
        m = t["middle"]
        i = t["l0"], t["u0"]
        c = t["l1"], t["u1"]
        group = by_middle[m]
        assert i in group and c not in group and parent[c[0]] == m
        assert any(e[1] == c[1] for e in group)
        assert t["role"] == any(u in lower and u in upper for u in i + c)
        incidences += sum(len(reverse[u]) for u in i + c)
        change = ((reverse[i[0]] | reverse[i[1]]) ^ (reverse[c[0]] | reverse[c[1]])) - {i}
        assert len(change & group) == t["local_change"]
        assert len(change - group) == t["remote_change"]
        slots = {u for e in group for u in e}
        assert t["retained"] == reserved.isdisjoint(slots)
        if t["retained"]:
            reserved.update(slots)
        if t["local_change"] and t["legal0"] == t["legal1"]:
            hidden.add(n)
        assert (t["first"] != -1) == bool(t["retained"] and t["legal0"] and t["legal1"])
        if t["first"] != -1:
            direct[n] = t["first"]
            assert len(rights) == t["first"]
        for a, lead in enumerate((i, c)):
            legal = {q for q in group - {i} if set(q).isdisjoint(lead)}
            assert len(legal) == t[f"legal{a}"] and len(group) - 1 == t["tested_each"]
            if n not in direct:
                continue
            start = len(rights)
            order = []
            while legal:
                h = prices[len(rights)]
                assert h["path"] == len(rights) and h["trial"] == n and h["lead"] == a
                q = h["lower"], h["upper"]
                legal.remove(q)
                order.append((-h["standalone"], *q))
                assert h["bound"] >= h["gain"] >= t["tied_value"] + h["standalone"]
                rights.append(lead + q)
            assert len(rights) > start and order == sorted(order)
    assert len(prices) == len(rights) and incidences == index["incidences_read"]
    assert sum(r["tested_each"] * 2 for r in trials) == index["legality_tests"]
    assert sum(r["bound"] > r["gain"] for r in prices) == index["loose"]
    assert sum(prices[i]["state_tests"] for i in direct.values()) == index["direct_state_tests"]
    options = [i for i, p in enumerate(prices) if direct[p["trial"]] != i]
    def delta(i):
        p = prices[i]
        return p["bound"] - prices[direct[p["trial"]]]["gain"]
    menu = sorted(options, key=lambda i: prices[i]["trial"] not in hidden)
    bound = sorted(options, key=lambda i: -delta(i))
    assert index["positive_cap"] == sum(delta(i) > 0 for i in options)
    assert index["same_cap"] == sum(prices[i]["trial"] in hidden for i in options)
    for k, q in enumerate(rows(z, "queue.tsv")):
        assert tuple(q.values()) == (k, options[k], menu[k], bound[k], delta(bound[k]))
    assert k + 1 == len(options)
    choices = {}
    summary = []
    with (z / "buys.tsv").open() as f:
        next(f)
        for raw in table(z / "counts.tsv"):
            name = raw["policy"]
            row = numbers(raw, "policy")
            if name == "direct":
                original = row["gain"]
            order = menu if name.startswith("same") else bound if name.startswith("bound") else options
            quota = (0 if name == "direct" else len(options) if name == "all"
                     else index["positive_cap"] if name.endswith("positive") else index["same_cap"])
            assert 2 * quota == row["mixed_terms"] == 2 * row["reprices"]
            probes = set()
            tests = 0
            chosen = direct.copy()
            for i in order[:quota]:
                p = prices[i]
                n = p["trial"]
                probes.add(n)
                tests += p["state_tests"]
                if (p["gain"], -i) > (prices[chosen[n]]["gain"], -chosen[n]):
                    chosen[n] = i
            assert row["state_tests"] == tests and row["probed"] == len(probes)
            assert len(chosen) == row["cases"]
            purchased = set()
            leaders = seconds = improved = isolated = 0
            for n, i in chosen.items():
                policy, trial, path = next(f).split()
                assert (policy, int(trial), int(path)) == (name, n, i)
                base = direct[n]
                leaders += prices[i]["lead"]
                seconds += rights[i][2:] != rights[base][2:]
                improved += prices[i]["gain"] > prices[base]["gain"]
                isolated += prices[i]["gain"]
                purchased.update(rights[i])
            assert len(purchased) == 4 * len(chosen) == row["slots"]
            assert (leaders, seconds, improved) == (row["changed_lead"], row["changed_second"], row["improved"])
            assert row["isolated"] == isolated and min(row.values()) >= 0
            assert isolated + row["between_cases"] == row["gain"] == row["count"] - old
            assert row["count"] <= full
            assert row["new_vs_direct"] + row["common_direct"] == row["gain"]
            assert row["lost_direct"] + row["common_direct"] == original
            assert name not in choices
            choices[name] = chosen
            net = row["gain"] - original
            summary.append([name, quota, row["new_vs_direct"], row["lost_direct"], net,
                            row["new_vs_direct"] // quota if quota else "-", net // quota if quota else "-"])
        assert not f.read(1)
    assert len(choices) == 8 and choices["bound-positive"] == choices["all"]
    orders = rows(z, "orders.tsv")
    assert len(orders) == 2 and orders[0]["both"] < orders[1]["both"]
    for row in orders:
        i = row["path"]
        assert row["trial"] == prices[i]["trial"]
        assert row["lead_only"] == trials[row["trial"]]["tied_value"]
        assert row["second_only"] == prices[i]["standalone"] and row["both"] == prices[i]["gain"]
    tsv(x, "returns.tsv", "policy reprices gross lost net gross_per_reprice_floor net_per_reprice_floor",
        summary, check)
    events = []
    for group, subset in (("all", set(range(len(trials)))), ("balanced", set(direct)),
                          ("same", set(direct) & hidden)):
        events.append([group, len(subset), *(sum(bool(trials[i][k]) for i in subset)
                      for k in ("retained", "leading", "role", "local_change", "remote_change")),
                      sum(choices["all"][i] != direct[i] for i in subset & set(direct))])
    tsv(x, "ambiguity.tsv", "group cases retained leading role local_change remote_change changed_in_balanced",
        events, check)
    for filename in ("index", "counts", "orders"):
        path = x / ("lookahead-" + filename + ".tsv")
        raw = (z / (filename + ".tsv")).read_bytes()
        if check:
            assert path.read_bytes() == raw
        else:
            path.write_bytes(raw)


def supports(x, check):
    multiplicity = defaultdict(int)
    with (x / "full/restricted.tsv").open("rb") as f:
        next(f)
        for line in f:
            multiplicity[line.split(b"\t", 2)[1].decode()] += 1
    support = defaultdict(lambda: [0]*5)
    for t in table(x / "roles/trials.tsv"):
        k = multiplicity[t["middle"]]
        assert k
        r = support[k]
        r[0] += 1
        if int(t["first"]) < 0:
            continue
        r[1] += 1
        r[2] += int(t["legal0"]) + int(t["legal1"])
        r[3] += int(t["legal0"]) == int(t["legal1"]) and bool(int(t["local_change"]))
        r[4] += bool(int(t["remote_change"]))
    tsv(x, "support.tsv", "states tied_cases balanced paths hidden remote",
        [[k, *support[k]] for k in sorted(support)], check)


def small_caps(x, old, full, check):
    z = x / "short"
    assert (z / "scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    prices = rows(z, "prices.tsv")[0]
    assert prices["forward_scans"] == 2 + 4 + 2 * 3 and prices["probes"] == 8000000
    assert prices["products_per_scan"] == rows(x, "scope.tsv")[0]["products"]
    pooled = {r["panel"]: r for r in rows(x, "counts.tsv") if r["attempts"] == 2000000 and not r["limit"]}
    assert pooled[16]["slots"] == 3212
    offers = [[] for _ in range(4)]
    with (z / "packets.tsv").open("rb") as f:
        next(f)
        for line in f:
            _, j, l, u, key = map(int, line.split())
            if j >= 8000000:
                break
            offers[(j // 500000) % 4].append(((bool(l and u) << 52) - key, j, l, u))
    overlap = {r["panel"]: r for r in rows(z, "overlap.tsv")}
    totals = []
    with (z / "buys.tsv").open("rb") as f:
        next(f)
        for a, r in enumerate(rows(z, "counts.tsv")):
            k = 19 + a
            assert r["panel"] == k and r["arm"] == a and r["limit"] == r["slots"] == 3212
            assert r["offers"] == len(offers[a]) == pooled[k]["offers"]
            assert old < r["count"] == old + r["gain"] <= pooled[k]["count"]
            offers[a].sort()
            bought = set()
            for n, (_, j, l, u) in enumerate(offers[a], 1):
                if l in bought or u in bought or len(bought) + 1 + bool(l and u) > 3212:
                    continue
                assert tuple(map(int, next(f).split())) == (k, a, 3212, j, l, u)
                bought.update(t for t in (l, u) if t)
                if len(bought) == 3212:
                    break
            assert len(bought) == 3212 and n == r["visited"]
            if a:
                o = overlap[k]
                assert len(base & bought) == o["shared_rights"]
                assert len(base | bought) == o["union_rights"]
                assert min(o.values()) >= 0
                assert o["shared_gain"] + o["proportional_only"] == totals[0][-2]
                assert o["shared_gain"] + o["challenger_only"] == r["gain"]
                assert old + r["gain"] + o["proportional_only"] + o["recombination"] == o["union_count"] <= full
            else:
                base = bought
            totals.append([k, a, 2000000, 3212, r["gain"], r["count"]])
        assert len(totals) == 4 and not f.read(1)
    totals.append([16, 4, 2000000, 3212, pooled[16]["gain"], pooled[16]["count"]])
    tsv(x, "short.tsv", "panel arm attempts slots gain count", totals, check)


def run(x, root, check):
    grammar, old, full, scope, columns = native(x, root, check)
    doubles, sample = acquisition(x, old, full, scope, grammar, check)
    witness_check(x, grammar, sample, columns, check)
    roles(x, old, full, doubles, check)
    supports(x, check)
    small_caps(x, old, full, check)
    pins(x, check)
    print("B27 d10", full, "ratio to B26", full / old)


def pins(x, check):
    files = [p.name for p in x.glob("*.tsv") if p.name not in ("pins.tsv", "meters.tsv")]
    files += [folder + "/" + p.name for folder in ("roles", "short")
              for p in (x / folder).glob("*.tsv") if p.name not in ("claims.tsv", "packets.tsv")]
    files += ["protocol.txt", "pricing.txt", "lock.sha256", "holdout.sha256", "pricing.sha256"]
    files += ["full/" + name for name in (
        "menu-inputs.tsv", "batches.tsv", "restricted.tsv", "restricted.pb", "RESULT.json")]
    hashes = {name: digest(x / name) for name in sorted(files)}
    for manifest in ("lock.sha256", "holdout.sha256", "pricing.sha256"):
        for line in (x / manifest).read_text().splitlines():
            expected, name = line.split()
            assert hashes[name] == expected
    tsv(x, "pins.tsv", "file sha256", hashes.items(), check)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
