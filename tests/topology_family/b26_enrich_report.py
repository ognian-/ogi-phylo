"""B26 d10 receipt reconciliation and independent checks of the policy ledgers."""
from collections import defaultdict
import csv
from heapq import merge
from itertools import groupby
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, numbers, source, table, tsv
from b26_enrich_remote import match


def base_checks(x, root, check):
    old = root / "larch3-A25-B25.utnRMJaI/enrichment/full"
    history = [numbers(table(old / "batches.tsv")[0])]
    meters = []
    summary = []
    inv = numbers(table(x / "preinventory.tsv")[0])
    assert inv["b25_active"] + inv["b25_dormant"] == inv["prepaid"] == history[0]["splits"]
    growth = [inv["b25_active"], inv["b25_dormant"]]
    inputs = [old / "restricted.tsv", x / "dormant.tsv"]
    for phase in ("prefix", "full"):
        here = x / phase
        batch = numbers(table(here / "batches.tsv")[0])
        result = json.loads((here / "RESULT.json").read_bytes())
        assert result["complete"] and not result["global_coverage"]
        assert result["score"] == batch["best"] == history[0]["best"] == 629
        assert int(result["named_count"]) == batch["optimum"] > history[-1]["optimum"]
        ranks, key, columns = source(root, result)
        sample = here / "restricted.pb"
        assert digest(sample) == result["witness_sha256"]
        assert measurements(sample, ranks, key, columns)[0] == 629
        pre = "pre" if phase == "prefix" else ""
        draws = [numbers(r) for r in table(x / (pre + "draws.tsv"))]
        assert len(draws) == (1 if pre else 28)
        last = 0
        for i, d in enumerate(draws):
            assert (d["seed"], d["arm"]) == ((0, 1) if pre else divmod(i, 7))
            assert d["draws"] == (2000000 if pre else 500000)
            assert d["neutral"] == d["paid"] + d["singles"] + d["pairs"]
            assert d["neutral"] + d["uphill_paid"] <= d["draws"]
            last += d["new_in_union"]
            assert last == d["cumulative"]
        growth.append(last)
        inputs.append(x / (pre + "claims.tsv"))
        assert batch["splits"] == sum(growth)
        manifest = table(here / "menu-inputs.tsv")
        assert [int(r["added"]) for r in manifest] == growth
        for r, path in zip(manifest, inputs):
            assert r["sha256"] == digest(path)
        p = list(map(int, (x / (pre + "product.tsv")).read_text().split()))
        assert p[15:18] == [history[-1]["optimum"], 0, batch["optimum"] - history[-1]["optimum"]]
        for op, name in (("produce", "symbolic-topologies"), ("verify", "verify-symbolic")):
            m = json.loads((x / f"{phase}.{op}.json").read_bytes())
            assert m["complete"] and m["operation"] == name
            meters.append([phase, op, m["work"], m["peak_bytes"], m["elapsed_ns"]])
        summary.append([phase, 629, *p[15:18], batch["optimum"], batch["splits"], batch["joins"],
                        batch["live_states"], batch["live_rules"], meters[-2][2], meters[-1][2]])
        history.append(batch)
    a, b, c = history
    inv2 = numbers(table(x / "inventory.tsv")[0])
    assert inv2["prepaid"] == b["splits"]
    product = list(map(int, (x / "complete-product.tsv").read_text().split()))
    assert product[15:18] == [a["optimum"], 0, c["optimum"] - a["optimum"]]
    summary.append(["direct", 629, *product[15:18], *summary[-1][5:]])
    scope = numbers(table(x / "scope.tsv")[0])
    assert scope["rights"] == growth[-1] and scope["placements"] >= growth[-1]
    assert (scope["count"], scope["states"], scope["products"]) == (
        c["optimum"], c["live_states"], c["live_rules"])
    tsv(x, "meters.tsv", "phase op work bytes elapsed_ns", meters, check)
    tsv(x, "result.tsv", "phase score common lost new total paid joins states products build_work verify_work",
        summary, check)
    return b["optimum"], c["optimum"], scope


def mixtures(x, menus, old, full, check):
    z = x / "mix"
    assert (z / "scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    rows = table(z / "counts.tsv")
    assert len(rows) == 33 and int(table(z / "prices.tsv")[0]["scans"]) == 66
    expected = {(k,) * 4 for k in range(7)}
    for rotation in range(4):
        fixed = tuple((j + rotation) % 4 for j in range(4))
        expected.update((fixed, tuple(a + 3 if a else 0 for a in fixed)))
    for arm in (1, 2, 3):
        for mask in range(16):
            if mask.bit_count() == 2:
                expected.add(tuple(arm + 3 * ((mask >> j) & 1) for j in range(4)))
    with (z / "buys.tsv").open("rb") as stream:
        next(stream)
        for i, row in enumerate(rows):
            r = numbers(row, "class")
            arms = tuple(r[f"seed{j}"] for j in range(4))
            expected.remove(arms)
            assert r["portfolio"] == i and old + r["cap_gain"] <= old + r["all_gain"] <= full
            panels = [menus[7 * j + a] for j, a in enumerate(arms)]
            assert r["offers"] == sum(n for n, _, _ in panels)
            assert r["all_rights"] == len(set().union(*(s for _, s, _ in panels)))
            used = set()
            for visited, (_, probe, l, u) in enumerate(merge(*(q for _, _, q in panels)), 1):
                if l in used or u in used or len(used) + 1 + bool(l and u) > 32768:
                    continue
                assert tuple(map(int, next(stream).split())) == (i, probe, l, u)
                used.update(t for t in (l, u) if t)
                if len(used) == 32768:
                    break
            assert visited == r["visited"] and len(used) == r["slots"] == 32768
        assert not stream.read(1) and not expected
    out = x / "mixtures.tsv"
    raw = (z / "counts.tsv").read_bytes()
    if check:
        assert raw == out.read_bytes()
    else:
        out.write_bytes(raw)


def portfolios(x, old, full, scope, check):
    draws = [numbers(r) for r in table(x / "draws.tsv")]
    panels = {}
    overlap = {(int(r["seed"]), int(r["fixed"]), int(r["limit"])): numbers(r)
               for r in table(x / "overlap.tsv")}
    assert len(overlap) == 24
    for row in table(x / "counts.tsv"):
        r = numbers(row)
        key = r["seed"], r["arm"], r["limit"]
        assert key not in panels and old < r["count"] == old + r["gain"] <= full
        panels[key] = r
    assert len(panels) == 112
    scans = numbers(table(x / "prices.tsv")[0])
    assert scans["forward_scans"] == 2 + len(panels) + 2 * len(overlap)
    assert scans["products_per_scan"] == scope["products"]
    doubles = set()
    paid = set()
    keep = max(int(r["visited"]) for r in table(x / "mix/counts.tsv"))
    menus = []
    total = 0
    with (x / "packets.tsv").open("rb") as pf, (x / "buys.tsv").open("rb") as bf:
        next(pf)
        next(bf)
        groups = groupby(pf, lambda line: int(line.split(b"\t", 2)[1]) // 500000)
        for index, (panel, rows) in enumerate(groups):
            assert index == panel and panel < 28
            seed, arm = divmod(panel, 7)
            if not arm:
                fixed = {}
            d = draws[panel]
            rank = []
            rights, distinct = set(), set()
            two = 0
            for line in rows:
                source_id, j, l, u, key = map(int, line.split())
                assert source_id == 0 and j // 500000 == panel and l != u
                assert max(l, u) <= scope["rights"]
                if l and u:
                    two += 1
                    doubles.add((l, u))
                    key -= 1 << 52
                distinct.add((l, u))
                rights.update((l, u))
                rank.append((-key, j % 500000, l, u))
            rights.discard(0)
            total += len(rank)
            prior = len(paid)
            paid.update(rights)
            assert len(paid) - prior == d["new_in_union"]
            assert len(rank) == d["singles"] + d["pairs"] and two == d["pairs"]
            rank.sort()
            menus.append((len(rank), rights, [(v, j + panel * 500000, l, u) for v, j, l, u in rank[:keep]]))
            for limit in (1024, 8192, 32768, 0):
                r = panels[seed, arm, limit]
                assert (len(rank), len(distinct), len(rank) + two, len(rights)) == (
                    r["offers"], r["distinct_packets"], r["raw_slots"], r["distinct_rights"])
                bought = set()
                if limit:
                    singles = pairs = 0
                    for visited, (_, j, l, u) in enumerate(rank, 1):
                        if l in bought or u in bought or len(bought) + 1 + bool(l and u) > limit:
                            continue
                        assert tuple(map(int, next(bf).split())) == (seed, arm, limit, j, l, u)
                        bought.update(t for t in (l, u) if t)
                        singles += not (l and u)
                        pairs += bool(l and u)
                        if len(bought) == limit:
                            break
                    assert (visited, singles, pairs) == (r["visited"], r["singles"], r["pairs"])
                else:
                    bought = rights
                assert len(bought) == r["slots"]
                if arm and limit in (32768, 0):
                    if arm <= 3:
                        fixed[arm, limit] = bought
                    else:
                        f = fixed[arm - 3, limit]
                        o = overlap[seed, arm - 3, limit]
                        assert len(f & bought) == o["shared_rights"]
                        assert len(f | bought) == o["union_rights"]
                        assert min(o.values()) >= 0
                        assert o["shared_gain"] + o["fixed_only"] == panels[seed, arm - 3, limit]["gain"]
                        assert o["shared_gain"] + o["refreshed_only"] == r["gain"]
                        assert old + r["gain"] + o["fixed_only"] + o["recombination"] == o["union_count"] <= full
        assert not bf.read(1)
    assert total == scope["packets"] and len(paid) == scope["rights"]
    summary = []
    for limit in (1024, 8192, 32768, 0):
        for arm in range(7):
            values = [panels[i, arm, limit] for i in range(4)]
            base = [panels[i, arm - 3 if arm >= 4 else 0, limit] for i in range(4)]
            gains = [r["gain"] for r in values]
            charges = [r["slots"] for r in values]
            summary.append([limit, arm, min(charges), max(charges), sum(charges), min(gains), max(gains),
                            sum(gains), sum(g > r["gain"] for g, r in zip(gains, base)),
                            sum(r["offers"] for r in values), sum(r["offers"] - r["distinct_packets"] for r in values),
                            sum(r["raw_slots"] - r["distinct_rights"] for r in values)])
    tsv(x, "samplers.tsv", "limit arm min_slots max_slots slots min_gain max_gain gain wins_vs_base "
        "offers repeated_packets repeated_slots", summary, check)
    mixtures(x, menus, old, full, check)
    return doubles


def scan_ties(x, doubles, check):
    z = x / "roles"
    assert (z / "scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    index = numbers(table(z / "index.tsv")[0])
    assert index["distinct_doubles"] == len(doubles) and index["incidences"] == 2 * len(doubles)
    leads = defaultdict(list)
    for r in table(z / "prices.tsv"):
        item = numbers(r, "middle")
        item["middle"] = r["middle"]
        leads[item["case"]].append(item)
    assert len(leads) == index["selected_ties"]
    lower, upper = {a for a, _ in doubles}, {b for _, b in doubles}
    assert len(lower & upper) == index["dual_role"]
    wanted = {r[k] for arms in leads.values() for r in arms for k in ("lower", "upper")}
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
    for case, (a, b) in leads.items():
        m = a["middle"]
        assert m == b["middle"] and (a["lead"], b["lead"]) == (0, 1)
        assert a["tied_value"] == b["tied_value"]
        i = a["lower"], a["upper"]
        c = b["lower"], b["upper"]
        group = by_middle[m]
        assert i in group and c not in group and parent[c[0]] == m
        assert any(e[1] == c[1] for e in group)
        assert a["role"] == any(u in lower and u in upper for u in i + c)
        incidences += sum(len(reverse[u]) for u in i + c)
        change = ((reverse[i[0]] | reverse[i[1]]) ^ (reverse[c[0]] | reverse[c[1]])) - {i}
        assert len(change & group) == a["local_change"]
        assert len(change - group) == a["remote_change"]
        rights = {u for e in group for u in e}
        assert a["retained"] == reserved.isdisjoint(rights)
        if a["retained"]:
            reserved.update(rights)
        for row, first in ((a, i), (b, c)):
            allowed = {q for q in group - {i} if set(q).isdisjoint(first)}
            assert len(allowed) == row["legal"] and len(group) - 1 == row["tested"]
            assert row["best_gain"] >= row["first_gain"] >= row["tied_value"]
            for kind in ("first", "best"):
                pair = row[kind + "_l"], row[kind + "_u"]
                assert (pair in allowed) if allowed else (pair == (0, 0))
    assert incidences == index["incidences_read"]
    summary = []
    for tag in ("all", "retained", "balanced", "leading"):
        subset = [(a, b) for a, b in leads.values() if
                  tag == "all" or (a["retained"] and (tag == "retained" or
                  (tag == "leading" and a["leading"]) or (tag == "balanced" and min(a["legal"], b["legal"]))))]
        rows = [len(subset)]
        for field in ("leading", "role", "local_change", "remote_change"):
            rows.append(sum(bool(a[field]) for a, _ in subset))
        rows += [sum(a["legal"] != b["legal"] for a, b in subset),
                 sum(not a["legal"] for a, b in subset), sum(not b["legal"] for a, b in subset),
                 sum(b["best_gain"] > a["best_gain"] for a, b in subset),
                 sum(max(a["best_gain"], b["best_gain"]) > a["first_gain"] for a, b in subset)]
        summary.append([tag, *rows])
    tsv(x, "ambiguity.tsv", "group cases leading dual_role local_change remote_change different_sizes "
        "intact_stops cross_stops switch_lead direct_loss", summary, check)
    return leads


def check_policies(x, old, full, leads, check):
    z = x / "roles"
    controls = {(r["group"], r["policy"]): numbers(r, "group", "policy") for r in table(z / "counts.tsv")}
    assert len(controls) == 20
    with (z / "buys.tsv").open() as f:
        seen = set()
        for key, rows in groupby(csv.DictReader(f, delimiter="\t"), key=lambda r: (r["group"], r["policy"])):
            assert key not in seen
            seen.add(key)
            group, policy = key
            row = controls[key]
            rights = set()
            scans = quotes = isolated = changed = replaced = probed = 0
            done = set()
            for buy in rows:
                case = int(buy["case"])
                assert case not in done
                done.add(case)
                a, b = leads[case]
                assert a["retained"] and (group == "all" or min(a["legal"], b["legal"]))
                test = policy in ("one", "broad", "broad25", "broad-same") or (
                    policy == "same" and a["local_change"] and a["legal"] == b["legal"]) or (
                    policy == "role" and a["role"]) or (
                    policy.startswith("degree") and (a["role"] or a["legal"] != b["legal"])) or (
                    policy == "menu" and (a["role"] or a["local_change"]))
                bill = [a] if policy == "one" else [a, b]
                moves = sum(v["tested"] for v in bill)
                prices = sum(2 * v["legal"] for v in bill)
                test = bool(test and scans + quotes + moves + prices <= row["cap"])
                if test:
                    probed += 1
                    scans += moves
                    quotes += prices
                use = int(test and policy != "one" and b["best_gain"] > a["best_gain"])
                first = leads[case][use]
                k = "best" if test else "first"
                second = first[k + "_l"], first[k + "_u"]
                assert (int(buy["lead"]), int(buy["second_l"]), int(buy["second_u"])) == (use, *second)
                changed += use
                replaced += second != (a["first_l"], a["first_u"])
                isolated += first[k + "_gain"]
                for u in (first["lower"], first["upper"], *second):
                    if u:
                        assert u not in rights
                        rights.add(u)
            assert (len(done), len(rights), scans, quotes, isolated, changed, replaced, probed) == tuple(
                row[k] for k in ("cases", "slots", "scan", "quotes", "isolated", "changed_lead", "changed_second", "probed"))
            assert row["cap"] >= scans + quotes and min(row.values()) >= 0
            assert row["gain"] == row["isolated"] + row["between_cases"] == row["common_direct"] + row["new_vs_direct"]
            assert row["common_direct"] + row["lost_direct"] == controls[group, "direct"]["gain"]
            assert old + row["gain"] == row["count"] <= full
        assert seen == controls.keys()
    for r in table(z / "orders.tsv"):
        item = numbers(r, "kind")
        assert item["first"] + item["second"] + item["extra"] == item["joint"]
        assert item["first"] == leads[item["case"]][item["leader"]]["tied_value"]
    for group in ("all", "balanced"):
        same = controls[group, "same"]
        assert same["cap"] == same["scan"] + same["quotes"] == controls[group, "broad-same"]["cap"]
    for filename in ("index", "counts", "orders"):
        path = x / ("lookahead-" + filename + ".tsv")
        raw = (z / (filename + ".tsv")).read_bytes()
        if check:
            assert raw == path.read_bytes()
        else:
            path.write_bytes(raw)


def remote(x, check):
    match(x, True)
    z = x / "remote"
    assert (z / "scope.tsv").read_bytes() == (x / "scope.tsv").read_bytes()
    totals = numbers(table(z / "counts.tsv")[0])
    assert totals["slots"] == 4 * totals["cases"] and totals["scans"] == 3 * totals["cases"] + 3
    assert totals["shared_gain"] + totals["lost_direct"] == totals["direct_gain"]
    assert totals["shared_gain"] + totals["new_vs_direct"] == totals["look_gain"]
    tests = [numbers(t) for t in table(x / "remote.tsv")]
    decisions = [numbers(t) for t in table(z / "prices.tsv")]
    assert len(decisions) == len(tests) == totals["cases"]
    for t, d in zip(tests, decisions):
        assert t["case"] == d["case"]
        assert d["direct_first"] == d["alternative_first"] == t["first_gain"] + t["fallback_gain"]
        assert d["role_path"] == t["joint_gain"]
        assert d["chosen_second"] == (t["joint_gain"] > d["direct_first"])
        assert d["chosen_lead"] == d["chosen_second"] * t["legal_lead"]
    out = x / "remote-counts.tsv"
    raw = (z / "counts.tsv").read_bytes()
    if check:
        assert out.read_bytes() == raw
    else:
        out.write_bytes(raw)


def run(x, root, check):
    old, full, scope = base_checks(x, root, check)
    doubles = portfolios(x, old, full, scope, check)
    leads = scan_ties(x, doubles, check)
    check_policies(x, old, full, leads, check)
    remote(x, check)
    files = [p.name for p in x.glob("*.tsv") if p.name not in ("pins.tsv", "meters.tsv")]
    files += [folder + "/" + p.name for folder in ("roles", "mix", "remote")
              for p in (x / folder).glob("*.tsv") if p.name not in ("claims.tsv", "packets.tsv")]
    files += ["protocol.txt", "pre.sha256", "lock.sha256", "holdout.sha256"]
    files += [f"{phase}/{name}" for phase in ("prefix", "full") for name in (
        "menu-inputs.tsv", "batches.tsv", "restricted.tsv", "restricted.pb", "RESULT.json")]
    hashes = {name: digest(x / name) for name in sorted(files)}
    for manifest in ("pre.sha256", "lock.sha256", "holdout.sha256"):
        for line in (x / manifest).read_text().splitlines():
            expected, name = line.split()
            assert hashes[name] == expected
    tsv(x, "pins.tsv", "file sha256", hashes.items(), check)
    print("B26 d10", full, "ratio to prefix", full / old)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
