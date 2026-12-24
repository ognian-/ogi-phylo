"""Audit U31 work receipts, cumulative estimates, physical returns and named families."""
from argparse import ArgumentParser
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode, volume
from u30_axis import exchange
from u30_joint import BILL
from u30_oracle import decode
from u30_run import rows, STATUS
from u30_suffix import expand
from u31_walk import ARMS, returns
from u31_windows import Local, real


def ints(row, fields):
    return tuple(int(row[k]) for k in fields.split())


def key(row):
    return row["region"], row["arm"], *ints(row, "screened rotate")


def collect(path, get=key):
    groups = defaultdict(list)
    for row in rows(path):
        groups[get(row)].append(row)
    return groups


def family(lines, roots, direction, r):
    raw = [(*ints(row, "node mask count"), row["edges"]) for row in lines]
    trees = expand(raw, roots, r.all)
    mapped = {exchange(t, direction) if direction else t for t in trees}
    check(len(trees) == len(mapped), "colliding directions")
    return mapped


def digest(trees):
    return sha256("".join(k+"\n" for k in sorted(map(encode, trees))).encode()).hexdigest()


def one(folder, data, census):
    inputs = rows(folder/"inputs.tsv")
    from_sources = iter(real(data)) if census is None else None
    if census:
        labels = collect(census/"winners.tsv", lambda r: r["case"])
        examples = {z["case"]: z for z in rows(census/"s31-census-walk.tsv")}
    cases = {z["region"] for z in inputs}
    expected = {(z["region"], *arm) for z in inputs for arm in ARMS}
    oracle = rows(folder/"oracle.tsv")
    check([z["region"] for z in inputs] == [z["region"] for z in oracle] and
          len(inputs) == len(cases) == (28 if census else 24), "wrong input coverage")
    runs, ledgers, clocks, dags = [collect(folder/(k+".tsv")) for k in ("runs", "ledger", "clocks", "dag")]
    check(runs.keys() == ledgers.keys() == clocks.keys() == expected and dags.keys() <= expected,
          "incomplete comparison")
    follow, rec, extra = [collect(folder/(k+".tsv"), lambda z: z["region"])
                          for k in ("returns", "recovery", "recovered")]
    check(follow.keys() == cases and rec.keys() == extra.keys() <= cases, "wrong case IDs")
    previous, physical = {}, {}
    for raw, truth in zip(inputs, oracle, strict=True):
        r = Local(raw)
        name = r.name
        opt, count = ints(truth, "optimum count")
        total = volume((r.all,))
        check((r.score, r.lower, r.quota, total) == ints(raw, "score lower quota total") and
              int(truth["total"]) == total and r.lower <= opt <= int(truth["cap"]) <= r.score,
              "unverified price")
        if census:
            check((opt, count) == ints(examples[name], "optimum count"), "census disagrees")
            canonical = {decode(z["tree"], r.all) for z in labels[name]}
            fresh = "-"
            ident = name
        else:
            window = next(from_sources)
            check(window.name == name and window.base.pin == raw["source"] and
                  window.span == int(raw["spans"], 16) and encode(window.start) == raw["start"],
                  "bad physical window")
            fresh = int(window.fresh)
            ident = name.removesuffix("-shuffled")
            canonical = previous.get(ident)

        def price(t, cost):
            check(r.price(t) == cost, "wrong compact price")
            if not census and (ident, t) not in physical:
                physical[ident, t] = window.full(t)
            if not census:
                check(physical[ident, t] == cost, "wrong physical graft")
        price(r.start, r.score)
        completed = []
        p = None
        for arm, screen, rotate in ARMS:
            key_ = name, arm, screen, rotate
            row, = runs[key_]
            charge = int(row["total"])
            physical_work, setup, proof, returned = ints(row, "physical setup proof return")
            bit = int(row["direction"])
            done = row["status"] == "complete"
            check(done or row["status"] == "refused", "unknown outcome")
            check(sum(ints(row, BILL)) + physical_work + setup + proof + returned == charge and
                  0 < charge <= 216*r.quota and 0 <= physical_work <= r.quota and 0 <= proof <= r.quota,
                  "work imbalance")
            directions = {0: r.above, **r.tips}
            best = min((sum(r.f.join(x, y)[1] for y in directions.values()), b)
                       for b, x in directions.items())[1] if rotate else 0
            has_b = arm in ("PB", "reset")
            check(bit == best and setup == rotate*((r.size+1)**2+r.size+(r.size if has_b and bit else 0))
                  and returned == done*rotate*r.size and (arm != "start" or not physical_work) and
                  (has_b or not proof) and (screen or sum(ints(row, "floor context screen omitted")) == 0)
                  and (arm == "PB" or int(row["domains"]) == 1), "invalid arm")
            steps = (["P"] if arm != "start" else [])+(["B"] if has_b else [])+[row["status"]]
            stage = ledgers[key_]
            check([z["step"] for z in stage] == steps, "wrong stages")
            last, low, high, bill, cpu, wall = r.score, r.lower, total, 0, 0, 0
            for z, k in zip(stage, clocks[key_], strict=True):
                score, lower, strict, upper, known = ints(z, STATUS)
                pay, ns, real_ns = int(z["work"]), *ints(k, "cpu_ns wall_ns")
                check(k["step"] == z["step"] and bill <= pay <= charge and cpu < ns and wall < real_ns,
                      "invalid receipt")
                check(low <= lower <= opt <= score <= last and count <= upper <= high and
                      0 <= strict <= upper and (not strict) == (lower == score) and
                      (score == opt or strict >= count) and
                      1 <= known <= (count if score == opt else upper), "unsafe bounds")
                last, low, high, bill, cpu, wall = score, lower, upper, pay, ns, real_ns
                champ = decode(z["champion"], r.all)
                price(champ, score)
                if z["step"] == "P":
                    snapshot = (score, known, champ, pay)
                    check(pay == physical_work and (p is None or snapshot == p), "changed P")
                    p = snapshot
                elif z["step"] == "B":
                    check(pay == physical_work+setup+proof, "changed B bill")
            lines = dags.get(key_, [])
            check(bill == charge and len(lines) == int(row["nodes"]) and
                  sum(x["edges"].count("/") for x in lines) == int(row["rules"]), "bad chart size")
            if done:
                named = family(lines, row["roots"], bit, r)
                check((score, lower, known, upper, len(named)) == (opt, opt, count, count, count)
                      and champ in named and (canonical is None or named == canonical),
                      "wrong named winners")
                canonical = named
                completed.append(charge)
            else:
                check(not lines and row["roots"] == "-", "published a partial chart")
        check(bool(completed) == (name not in rec), "unexpected recovery")
        if not completed:
            z, = rec[name]
            named = family(extra[name], z["roots"], 0, r)
            check(ints(z, "price count") == (opt, count) and len(named) == count and
                  (canonical is None or named == canonical), "wrong recovery")
            canonical = named
        check(len(canonical) == count, "cardinality mismatch")
        previous[ident] = canonical
        for t in canonical:
            price(t, opt)
        for actual, expected_row in zip(follow[name], returns(r), strict=True):
            check(tuple(actual.values()) == tuple(map(str, expected_row)), "changed return trajectory")
            before, after, paid, used = ints(actual, "before after paid work")
            check(opt <= after <= before <= r.score and 0 <= used <= r.quota and
                  paid <= len(actual["prefix"])*r.quota and
                  (after > opt or int(actual["union"]) <= count), "bad physical return")
            price(decode(actual["champion"], r.all), after)
        print(name, "verified", count, "trees", len(completed), "complete arms", flush=True)
        yield (name, r.panel, r.size, fresh, r.score, r.lower, opt, count, p[0], p[1], p[3],
               int(truth["tested"]), len(completed), min(completed, default="-"),
               "-" if completed else rec[name][0]["work"], digest(canonical))


def run(u, data, census, dest):
    rows_ = []
    for panel in ("synth", "real"):
        rows_.extend(one(u/panel, data, census if panel == "synth" else None))
    table(dest/"u31-verification.tsv",
          "region panel n fresh score lower optimum count P known physical centroid complete cheapest recovery sha256",
          rows_)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    for k in ("u", "data", "census", "dest"):
        p.add_argument(k, type=Path)
    a = p.parse_args()
    run(a.u, a.data, a.census, a.dest)
