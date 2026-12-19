#!/usr/bin/env python3
"""Read archived d1 trials. No generation, fitting or native commands."""
import csv
import hashlib
import json
import shlex
import struct
import sys
from collections import Counter
from functools import lru_cache
from pathlib import Path

if len(sys.argv) != 4 or not __debug__:
    sys.exit("usage: python3 benchmark-r19-d1.py ARCHIVE_ROOT D1_ROOT NEW_REPORT")
archive, root, report = (Path(arg).resolve() for arg in sys.argv[1:])
report.mkdir()
r18 = archive / "larch3-r18.5ojYkZo9"
prefix = r18 / "cold/d1/solution"
checker = r18 / "final/install/bin/larch3"
pub = Path(__file__).resolve().parent


@lru_cache(maxsize=None)
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_manifest(path):
    for line in path.read_text().splitlines():
        sha, name = line.split("  ", 1)
        assert sha == digest(path.parent / name), (path, name)


def read(path):
    return json.loads(path.read_bytes())


def rows(path):
    with path.open() as handle:
        return list(csv.DictReader(handle, delimiter="\t"))


def table(suffix, keys, records):
    with (report / ("R19-d1" + suffix + ".tsv")).open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(keys.split())
        for row in records:
            def scalar(val):
                if val is None:
                    return "-"
                return int(val) if isinstance(val, bool) else val
            writer.writerow(scalar(row.get(k)) for k in keys.split())


def terms(text):
    return tuple(tuple(map(int, t.split(":"))) for t in text.split(","))


def weighted(shapes):
    return {tuple((site, weight) for site, weight in recipe if site) for recipe in shapes}


def supports(shapes):
    return {tuple(site for site, _ in recipe) for recipe in weighted(shapes)}


def proof(path):
    payments = Counter()
    shapes = set()
    blocks = hashlib.sha256()
    sites = {}
    with path.open("rb") as stream:
        for line in stream:
            if line.startswith(b"topology_certify_structural_site "):
                blocks.update(line)
                site = int(line.rsplit(b"site=", 1)[1])
                sites.setdefault(line.split()[2], set()).add(site)
            if line.startswith(b"topology_certify_hybrid "):
                f = dict(word.split("=", 1) for word in line.decode().split()[2:])
                if int(f["n"]):
                    payments[f["kind"]] += 1
                    if f["kind"] == "q":
                        shapes.add(tuple(sorted(terms(f["terms"]))))
    return blocks.hexdigest(), payments, shapes, {frozenset(x) for x in sites.values() if len(x) > 1}


def bank(path):
    data = path.read_bytes()
    assert data[:8] in (b"L3DISC01", b"L3DISC02")
    assert hashlib.sha256(data[:-32]).digest() == data[-32:]
    assert data[8:72].hex() == pin["observations_sha256"] + pin["reference_sha256"]
    n, labels, cuts, inputs, paid, mask, keys = struct.unpack_from("<7Q", data, 200)
    pos = 296

    def pairs(size):
        nonlocal pos
        pos += 16 * size
        return tuple(struct.iter_unpack("<QQ", data[pos - 16 * size:pos]))

    shapes = {}
    for i in range(n):
        kind, index, length = struct.unpack_from("<3Q", data, pos)
        pos += 24
        if kind == 4:
            recipe = tuple(sorted(pairs(length)))
            assert sum(k == 0 for k, _ in recipe) == index
            shapes[i] = recipe
        else:
            pos += 16 * length
    assert pos == 296 + 24 * n + 16 * labels
    parents = {}
    for i in range(n, n + cuts):
        divisor, length = struct.unpack_from("<2Q", data, pos)
        pos += 16
        parents[i] = {j for j, mass in pairs(length) if mass}
        assert divisor >= 2 and all(j < n for j in parents[i])
    assert pos == 296 + 24 * n + 16 * (labels + cuts + inputs)
    # The checked row recipes and cut dependencies precede the mutable search state.
    row_hash = hashlib.sha256(data[296:pos]).hexdigest()
    selected = {i for i, m, d in struct.iter_unpack("<3Q", data[pos:pos + 24 * paid]) if m and d}
    pos += 24 * paid
    assert len(selected) == paid and mask in (0, n + cuts)
    active = {i for i in shapes if not mask or data[pos + i]}
    pos += mask
    basic = {i for i, _ in pairs(keys)}
    assert len(basic) == keys
    via = {j for i in selected if i >= n for j in parents[i]}
    return dict(rows=n + cuts, cuts=cuts, row_sha256=row_hash, basis=keys, zero=len(basic - selected),
                mask=bool(mask),
                shapes=set(shapes.values()), active={shapes[i] for i in active},
                paid={shapes[i] for i in selected if i in shapes},
                via={shapes[i] for i in via if i in shapes},
                basic={shapes[i] for i in basic if i in shapes}, state_sha256=digest(path))


def history(path, trial, parent, j, summary):
    """Reconstruct every rational packing and check each reported residual."""
    assert digest(path) == j["history_sha256"]
    mass, price, rhs, factors, shape, depends, first = {}, {}, {}, {}, {}, {}, {}
    dual = {}
    imports, donor, donor_paid = {}, {}, set()
    emitted = []
    with path.open() as stream:
        for line in stream:
            k, *f = line.rstrip().split("\t")
            if k == "H":
                assert f[2:4] == [pin["observations_sha256"], pin["reference_sha256"]]
                assert f[1] == j["mode"]
                sites, base = int(f[4]), int(f[6])
            elif k == "P":
                if f[0] == "1":
                    assert f[1] == digest(historical)
                    continue
                assert f[1] == digest(parent / "proof.txt")
                cols = int(f[2])
            elif k == "R":
                frame, side, row, kind, _, debit, divisor, coeff, operands, labels = f
                if side == "1":
                    assert frame == "-1" and row not in donor
                    donor[row] = int(kind)
                    continue
                assert side == "0" and row not in rhs
                rhs[row] = (int(debit), int(divisor))
                factors[row] = terms(coeff)
                if kind == "4":
                    shape[row] = int(frame)
                if kind == "14":
                    depends[row] = {p.split(":")[0] for p in operands.split(",")}
            elif k == "M":
                frame, side, row, num, den = f
                if side == "1":
                    assert frame == "-1" and row in donor and int(num) > 0
                    donor_paid.add(row)
                    continue
                assert side == "0" and row in rhs
                if frame != "-1":
                    mass[int(frame)][row] = (int(num), int(den))
            elif k == "X":
                key, receipt = f
                assert key in donor and key not in imports
                imports[key] = receipt
            elif k == "D":
                frame, side, col, bits, residual = f
                assert side == "0" and int(col) == len(price[int(frame)])
                price[int(frame)].append(int(residual))
                if int(col) < sites:
                    dual[int(frame)].append(struct.unpack("<d", struct.pack("<Q", int(bits)))[0])
            elif k == "F":
                t, work, pivots, fit, converged, limited, num, den, lower, sides = map(int, f)
                assert sides == 1 and t == len(emitted)
                mass[t], price[t], dual[t] = {}, [], []
                emitted.append(dict(trial=trial, frame=t, through_fit=work, pivots=pivots,
                                    pricing=fit, converged=converged, limited=limited,
                                    pack_n=num, pack_d=den, lower=lower))
    assert len(emitted) == j["history_frames"]
    assert sites == len(old_sites) and base == 4934
    for key in shape:
        assert rhs[key][1] > 0 and all(0 <= col < sites and a > 0 for col, a in factors[key])
    for row in emitted:
        t, d = row["frame"], row["pack_d"]
        assert len(price[t]) == cols
        residual = [d] * sites + [0] * (cols - sites)
        value = base * d
        for key, (num, den) in mass[t].items():
            debit, div = rhs[key]
            pay, rem = divmod(d * num, den * div)
            assert rem == 0 and pay > 0
            value += debit * pay
            for col, coeff in factors[key]:
                residual[col] -= coeff * pay
        assert min(residual) >= 0 and residual == price[t]
        assert value == row["pack_n"] and (value + d - 1) // d == row["lower"]
        direct = shape.keys() & mass[t].keys()
        cuts = depends.keys() & mass[t].keys()
        via = {p for key in cuts for p in depends[key] if p in shape}
        gained = {p for p in direct | via if shape[p] >= 0}
        for p in gained:
            first.setdefault(p, t)
        introduced = {p for p, frame in shape.items() if 0 <= frame <= t}
        slack = [sum(old_sites[col] * a for col, a in factors[p]) - rhs[p][0] for p in introduced]
        available = sum(all(residual[col] > 0 for col, _ in factors[p]) for p in introduced)
        # A price violation can disappear when the dual moves. It is not a payment.
        def deficit(key, prices):
            return rhs[key][0] - sum(prices[col] * a for col, a in factors[key])
        before = [deficit(p, dual[t-1]) for p in introduced if shape[p] == t] if t else []
        after = [deficit(p, dual[t]) for p in introduced]
        tolerance = 1e-7
        row.update(paid=len(mass[t]), paid_cuts=len(cuts), paid_shapes=len(direct), cut_shapes=len(via),
                   new_shapes=len(introduced), new_in_use=len(gained), free_to_add=available,
                   batch=len(before), violated_before=sum(s > tolerance for s in before),
                   tight_before=sum(abs(s) <= tolerance for s in before),
                   violated_after=sum(s > tolerance for s in after),
                   tight_after=sum(abs(s) <= tolerance for s in after),
                   violates_11007=sum(s < 0 for s in slack), tight_11007=slack.count(0),
                   slack_11007=sum(s > 0 for s in slack),
                   first_use=sum(x == t for x in first.values()), saturated_sites=residual[:sites].count(0),
                   sites=sites, free_sites=residual[:sites].count(d), tight_signed=residual[sites:].count(0),
                   signed=cols - sites)
    assert (value, d) == (j["numerator"], j["denominator"])
    if j.get("dual_shapes") or j.get("star_shapes"):
        assert j["shape_added"] == len(introduced) and j["shape_paid"] == len(first)
    if donor:
        assert donor.keys() == imports.keys() and len(donor) == j["donor_rows"]
        assert j["donor_prior"] == 11015 and j["deduplicate"] and j["mode"] in ("shapes", "transfer")
        mapped = {k for k, v in imports.items() if v != "-"}
        assert all(imports[k] in rhs for k in mapped)
        assert len(donor) - len(mapped) == sum(j[k] for k in (
            "dropped_bridges", "dropped_incidence", "dropped_cuts", "dropped_other"))
        mapped_paid = mapped & donor_paid
        mapped_used = {k for k in mapped if imports[k] in mass[t]}
        q = {p for p in donor if donor[p] == 4}
        assert len(q & donor_paid) == len(target) and q <= mapped
        if j["mode"] == "shapes":
            assert mapped == q
        item = {key: j[key] for key in ("mode cold target_rows donor_rows shared_blocks connectors duplicate_primitives "
                "duplicate_cuts dropped_bridges dropped_incidence dropped_cuts dropped_other final_rows "
                "converged limited violations numerator denominator lower_bound work verify_work").split()}
        item.update(trial=trial, donor_paid=len(donor_paid), mapped=len(mapped), mapped_paid=len(mapped_paid),
                    donor_shapes=len(q), paid_shapes=len(q & donor_paid), reused_paid=len(mapped_paid & mapped_used),
                    mapped_used=len(mapped_used), shapes_used=len(q & mapped_used), replay=summary["replay"],
                    proof_sha256=summary["proof_sha256"])
        assisted.append(item)
    return emitted


pin, = (r for r in rows(pub / "R18-cold-runs.tsv") if r["case"] == "d1")
assert digest(checker) == pin["binary_sha256"]
historical = r18 / "receipts/d1/historical/proof.txt"
assert digest(historical) == "e035190495869af5a803e3e3bcf22cb6fe222ad3e8c7d51686c5672dbc9f215f"
assert digest(historical.with_name("source.pb")) == "e886502604a6644925d36a8d1329da69ca77cdc228c57eb0b6d64dada150757f"
_, _, target, old_blocks = proof(historical)
assert len(target) == len(supports(target)) == 457 and len(old_blocks) == 341
assignment = archive / "atg-shift.vh99z6DD/points/refresh/round-2/answer.txt"
assert digest(assignment) == "b5ecd5915bd6b528d044200341c5d84dd29b4e5905255c6ade33d669e3f7431c"
header, values = assignment.read_text().splitlines()
point = list(map(int, values.split()))
assert header == "POINTS2 1 21409" and len(point) == 21409 and min(point) >= 0
old_sites = point[:10649]
assert sum(old_sites) + 4934 == 11007
control = prefix / "step-1"
stage, = (r for r in rows(pub / "R18-cold-stages.tsv") if r["case"] == "d1" and r["stage"] == "1")
prior = read(prefix / "RUN.json")
baseline = (int(stage["cumulative_work"]), int(stage["cumulative_verify_work"]))
before = tuple(x - sum(a[k] for a in prior["campaign"][:2]) for x, k in zip(baseline, ("work", "verify_work")))
root_cost = {"stage-1": baseline, "literal": before, "prepared": (0, 0)}
opening = prior["campaign"][0]
prefix_ns = {"stage-1": int(stage["end_ns"]), "literal": opening["end_ns"] - opening["elapsed_ns"], "prepared": 0}
totals, shape_rows, frames, assisted = [], [], [], []
banks = {}
parents = {"stage-1": control, "prepared": archive / "larch3-r15.yQd8R5mf/contact/complements/run"}
for key, parent in parents.items():
    banks[key] = bank(parent / "discovery.bin")
expected = set(("classic prepared-depth prepared-release classic-first-base classic-first-dual classic-fit-first-base "
                "classic-fit-first-dual classic-old-long-transfer "
                "challenger-depth challenger-release "
                "challenger-fit-dual-depth challenger-fit-dual-release").split())
for opening_name in ("classic", "challenger"):
    for method in ("base dual fit-base fit-dual fit-base-cold fit-base-warm fit-dual-cold fit-dual-warm "
                   "old-shapes old-transfer old-cold-shapes old-cold-transfer star star-control star2 star3").split():
        expected.add(f"{opening_name}-{method}")
pilot = "196f1ed07d604c7c5b8ddd25b7bec2d2d830720ff38ac8f14ece9eb4753eb9ce"
star = "f4e1654857d80566e6f50cdf6d8d422dd84807cd2c39cb9feda145216878c8cc"
star2 = "49bc4510ab0336fdc32371a3099e79e26160849ea6880444ac668a864c06090b"
star3 = "21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55"
for directory in sorted(root.glob("*/producer.cmd"), key=lambda f: (f.parent.name.count("-"), f.parent.name)):
    trial = directory.parent.name
    folder = directory.parent
    args = shlex.split(directory.read_text())
    executable = Path(args[args.index("LC_ALL=C") + 1])
    cap = int(args[args.index("--work") + 1])
    fitted = "refit" in args
    expected_hash = (star3 if trial.endswith("-star3") else star2 if trial.endswith("-star2") else
                     star if "-star" in trial else
                     pilot if trial.endswith(("-dual", "-warm", "-cold")) or "-old-" in trial else
                     pin["binary_sha256"])
    assert digest(executable) == expected_hash
    assert args[args.index("--verify-work") + 1] == "120000000000"
    seconds = 600 if "-old-cold-" in trial else 1200
    assert int(args[args.index("--seconds") + 1]) == seconds and args[args.index("--memory-mib") + 1] == "8192"
    if trial == "classic":
        prev = "literal"
    elif trial.endswith(("-cold", "-warm", "-fit-dual-depth", "-fit-dual-release")):
        prev = trial.rsplit("-", 1)[0]
    else:
        prev = {"classic": "classic", "challenger": "stage-1", "prepared": "prepared"}[trial.split("-")[0]]
    pw, pv = root_cost[prev]
    if not (folder / "producer.exit").exists():
        sys.exit(f"unfinished trial {trial}")
    rc = int((folder / "producer.exit").read_text())
    track = "assisted" if "--donor" in args else "prepared" if prev == "prepared" else "warm"
    check_manifest(folder / "inputs.sha256")
    if prev != "literal":
        parent = parents[prev]
        assert str(parent) == args[args.index("--resume") + 1]
    else:
        assert args[args.index("--source") + 1] == str(prefix / "witness.pb")
    if track == "assisted":
        assert args[args.index("--donor") + 1] == str(historical.parent)
        assert not (historical.parent / "discovery.bin").exists()
    summary = dict(trial=trial, track=track, parent=prev, cap=cap, seconds=seconds, code=rc, binary_sha256=digest(executable),
                   prefix=pw, prefix_verify=pv, cpu=args[2])
    totals.append(summary)
    if rc not in ((0,) if fitted else (0, 3)):
        summary.update(failure=(folder / "producer.err").read_text().strip().replace("\n", " "))
        if (folder / "producer.time").is_file():
            summary["failed_seconds"] = (folder / "producer.time").read_text().split()[0]
        continue
    manifest = (folder / "audit.sha256") if fitted or trial.endswith("-dual") else folder / "files.sha256"
    check_manifest(manifest)
    run = folder / "run"
    j = read(run / "RESULT.json")
    assert (folder / "producer.json").read_bytes() == (run / "RESULT.json").read_bytes()
    assert (folder / "checked.exit").read_text().strip() == "0"
    replay = read(folder / "checked.json")
    replays = [replay]
    check_cmd = shlex.split((folder / "checked.cmd").read_text())
    if not fitted and executable != checker:
        assert check_cmd[check_cmd.index("LC_ALL=C") + 1] == str(executable)
        check_cmd = shlex.split((folder / "installed.cmd").read_text())
    assert check_cmd[check_cmd.index("LC_ALL=C") + 1] == str(checker)
    assert sorted(p.name for p in (folder / "replay").iterdir()) == ["proof.txt", "source.pb"]
    if (folder / "installed.json").is_file():
        replays.append(read(folder / "installed.json"))
        assert (folder / "installed.exit").read_text().strip() == "0"
    for v in replays:
        assert v["status"] == "verified" and v["verified"] and j["verified"]
        assert v["upper_bound"] == 11870 and v["actual_ua"] == 0
        assert v["verify_work"] <= 120_000_000_000 and v["peak_bytes"] <= 8192 << 20
        for key in ("lower_bound", "upper_bound", "proof_version", "gap"):
            assert j[key] == v[key]
        for key in ("observations_sha256", "reference_sha256"):
            assert pin[key] == v[key]
        for key, filename in (("source_sha256", "source.pb"), ("proof_sha256", "proof.txt")):
            assert digest(run / filename) == digest(folder / "replay" / filename) == v[key]
            if not fitted:
                assert j[key] == v[key]
    if prev != "prepared":
        assert replay["source_sha256"] == pin["witness_sha256"]
    if prev != "literal":
        assert digest(parent / "source.pb") == replay["source_sha256"]
        assert j["lower_bound"] >= read(parent / "RESULT.json")["lower_bound"]
        if not fitted:
            assert j["prior_proof_sha256"] == digest(parent / "proof.txt")
    assert j["work"] <= cap and j["verify_work"] <= 120_000_000_000 and j["peak_bytes"] <= 8192 << 20
    root_cost[trial] = (pw + j["work"], pv + j["verify_work"])
    assert root_cost[trial][0] <= int(pin["work_limit"]) and root_cost[trial][1] <= int(pin["verify_limit"])
    prefix_ns[trial] = prefix_ns[prev] + j["elapsed_ns"]
    parents[trial] = run
    d = j.get("discovery", {})
    p = j if fitted else d.get("portfolios", {})
    state = bank(run / "discovery.bin")
    banks[trial] = state
    assert state["rows"] == (j["final_rows"] if fitted else d["state_rows"])
    if trial.endswith(("-warm", "-cold")):
        assert state["row_sha256"] == banks[prev]["row_sha256"]
        warm = trial.endswith("-warm")
        assert j["cold"] != warm and j["basis_used"] == warm
        assert j["basis"] == (banks[prev]["basis"] if warm else 0)
        assert j["zero_basics"] == (banks[prev]["zero"] if warm else 0)
    if "-old-cold-" in trial:
        ordinary = trial.replace("-cold-", "-")
        if ordinary in banks:
            assert state["row_sha256"] == banks[ordinary]["row_sha256"]
    block_hash, paid, paid_shapes, multi = proof(run / "proof.txt")
    divisor = j.get("denominator", d.get("last_pack_d")) or None
    summary.update(lower=j["lower_bound"], status=j["status"], discovery=d.get("status"),
                   prior=j.get("prior", j.get("starter_lower")),
                   pack_n=j.get("numerator", d.get("last_pack_n")) if divisor else None, pack_d=divisor,
                   work=j["work"], verify=j["verify_work"], replay=replays[-1]["verify_work"],
                   path_work=root_cost[trial][0], path_verify=root_cost[trial][1], elapsed_ns=j["elapsed_ns"],
                   path_ns=prefix_ns[trial], multi=len(multi), shared_multi=len(multi & old_blocks),
                   peak_bytes=j["peak_bytes"], rounds=j.get("rounds", d.get("passes")),
                   pivots=j.get("pivots", d.get("pivots")) + j.get("round_pivots", 0),
                   converged=j.get("converged"), limited=j.get("limited", d.get("status") == "limited"),
                   violations=j.get("violations"),
                   first_round_work=d.get("first_round_work"), first_round_lower=d.get("first_round_lower"),
                   basis_in=j.get("basis", d.get("restore_keys")), basis_used=j.get("basis_used"),
                   zero_in=j.get("zero_basics"), proof_sha256=replay["proof_sha256"], partition_sha256=block_hash)
    if fitted:
        frames.extend(history(run / "HISTORY.tsv", trial, parent, j, summary))
    for k in "rows cuts basis zero row_sha256 state_sha256".split():
        summary[k] = state[k]
    shapes = state["shapes"]
    novel = shapes - banks[prev]["shapes"] if prev in banks else set()
    types = Counter(len(w) for w in weighted(novel))
    overlaps = Counter(len(w) for w in weighted(shapes) & weighted(target))
    audit = dict(trial=trial, shapes=len(shapes), mask=state["mask"], active=len(state["active"]), basic=len(state["basic"]),
                 direct=len(state["paid"]), via=len(state["via"]), receipt=len(paid_shapes), paid_cuts=paid["g"],
                 gained=len(novel) if prev in banks else None, gained_active=len(novel & state["active"]),
                 gained_basic=len(novel & state["basic"]), gained_paid=len(novel & (state["paid"] | state["via"])),
                 gained_proof=len(novel & paid_shapes),
                 pairs=types[2], triples_kept=types[3], fours_kept=types[4],
                 fives_kept=types[5], sixes_kept=types[6],
                 old_pairs=overlaps[2], old_triples=overlaps[3], old_fours=overlaps[4],
                 old_exact=len(shapes & target), old_weighted=len(weighted(shapes) & weighted(target)),
                 old_sites=len(supports(shapes) & supports(target)), old_active=len(supports(state["active"]) & supports(target)))
    for a, b in ((432, 560), (944, 3437)):
        audit[f"sites_{a}_{b}"] = (a, b) in supports(shapes)
        audit[f"paid_{a}_{b}"] = (a, b) in supports(paid_shapes)
    audit["shape_rounds"] = p.get("shape_rounds" if fitted else "rounds")
    audit["shape_limited"] = p.get("shape_limited" if fitted else "limited")
    for k in ("shape_work shape_offered shape_added shape_paid dual_candidates dual_scans dual_guards "
              "hint_vectors fractional_scans challenger_scans incidence_added "
              "triples near weighted four five six cut_passes cut_candidates cut_added cut_refits "
              "release_work release_neutral release_pairs release_saved release_added release_paid").split():
        audit[k] = p.get(k)
    shape_rows.append(audit)

seen = {r["trial"] for r in totals}
assert seen == expected, sorted(expected ^ seen)
for a, b in (("challenger-depth", "challenger-release"),
             ("challenger-fit-dual-depth", "challenger-fit-dual-release"),
             ("classic-star2", "classic-star3"), ("challenger-star2", "challenger-star3")):
    if a in banks and b in banks:
        assert banks[a]["state_sha256"] == banks[b]["state_sha256"]
        assert digest(parents[a] / "proof.txt") == digest(parents[b] / "proof.txt")
if "classic-old-cold-transfer" in banks and "classic-old-long-transfer" in banks:
    assert banks["classic-old-cold-transfer"]["row_sha256"] == banks["classic-old-long-transfer"]["row_sha256"]
table("", "trial track parent cpu cap seconds code status discovery prior lower pack_n pack_d rounds rows cuts pivots basis_in basis_used zero_in "
      "basis zero converged limited violations first_round_work first_round_lower work verify replay prefix prefix_verify "
      "path_work path_verify elapsed_ns path_ns peak_bytes multi shared_multi "
      "binary_sha256 proof_sha256 partition_sha256 row_sha256 state_sha256 failed_seconds failure", totals)
table("-shapes", "trial shape_work shape_rounds shape_limited dual_candidates dual_scans dual_guards hint_vectors "
      "fractional_scans challenger_scans shape_offered shape_added shape_paid incidence_added near "
      "triples weighted four five six shapes mask active basic direct via receipt gained gained_active gained_basic "
      "gained_paid gained_proof "
      "pairs triples_kept fours_kept fives_kept sixes_kept cut_passes cut_candidates cut_added cut_refits "
      "paid_cuts release_work release_neutral "
      "release_pairs release_saved release_added release_paid old_exact old_weighted old_pairs old_triples old_fours "
      "old_sites old_active "
      "sites_432_560 paid_432_560 sites_944_3437 paid_944_3437",
      shape_rows)
table("-fits", "trial frame through_fit pivots pricing converged limited pack_n pack_d lower paid paid_cuts paid_shapes "
      "cut_shapes new_shapes new_in_use first_use free_to_add batch violated_before tight_before violated_after tight_after "
      "violates_11007 tight_11007 slack_11007 "
      "saturated_sites sites free_sites tight_signed signed", frames)
table("-assisted", "trial mode cold target_rows donor_rows donor_paid donor_shapes paid_shapes shared_blocks connectors "
      "mapped mapped_paid mapped_used reused_paid shapes_used duplicate_primitives duplicate_cuts "
      "dropped_bridges dropped_incidence dropped_cuts dropped_other final_rows converged limited violations numerator denominator "
      "lower_bound work verify_work replay proof_sha256", assisted)
