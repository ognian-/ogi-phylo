#!/usr/bin/env python3
"""Compare archived d10 arms. Read stored bytes only, without invoking a solver."""
import csv
import hashlib
import json
import shlex
import statistics
import sys
from collections import defaultdict
from pathlib import Path

if not __debug__ or len(sys.argv) != 4 or sys.byteorder != "little":
    sys.exit("usage: python3 benchmark-r19-d10.py ARCHIVE_ROOT D10_ROOT NEW_REPORT (little endian)")
archive, root, report = (Path(arg).resolve() for arg in sys.argv[1:])
r18 = archive / "larch3-r18.5ojYkZo9"
seed = r18 / "cold/d10/solution"
turns = archive / "atg-turns.jvVVmx1v"
here = Path(__file__).resolve().parent
tables = defaultdict(list)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def rows(path):
    with path.open() as stream:
        return [r for r in csv.DictReader(stream, delimiter="\t") if r["case"] == "d10"]


def option(tokens, flag):
    assert tokens.count(flag) == 1, (flag, tokens)
    return tokens[tokens.index(flag) + 1]


def verify_list(path):
    lines = path.read_text().splitlines()
    for line in lines:
        hashed, name = line.split("  ", 1)
        assert digest(path.parent / name) == hashed, name
    return [line.split()[0] for line in lines]


pin, = rows(here / "benchmark-r19-release.tsv")
prefix = {int(r["stage"]): r for r in rows(here / "R18-cold-stages.tsv")}
repeat = {int(r["stage"]): r for r in rows(here / "R18-repeat-stages.tsv")}
for i in [9, 11]:
    assert prefix[i]["cumulative_work"] == repeat[i]["cumulative_work"]
assert digest(archive / pin["source"]) == pin["source_sha256"]
assert digest(seed / "step-9/discovery.bin") == "3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be"
assert digest(seed / "certificate/discovery.bin") == "d7516a40a68d69e9c2bfb90ca33d03289f38ee3b8e866de2953010f5b180e6c6"
frozen = digest(r18 / "final/install/bin/larch3")
prior = digest(archive / "larch3-r17.beSc2vA4/pinned/larch3")
assert digest(root / "second") == "109124b00d029a0de2648dff60a88cbedcf2e44d5386f37153d09ee3c21c2d91"
assert digest(root / "third") == "f4e1654857d80566e6f50cdf6d8d422dd84807cd2c39cb9feda145216878c8cc"


def receipt(path):
    """Unit weight site sets, direct r/t uses, and the union of leaf references."""
    weights, ids, interaction, direct, leaf = {}, defaultdict(list), {}, set(), set()
    cuts = {}
    for line in path.read_text().splitlines():
        if line.startswith("topology_certify S "):
            header = dict(w.split("=", 1) for w in line.split()[2:])
            for k in ("observations_sha256", "reference_sha256"):
                assert header[k] == pin[k]
            assert header["upper_bound"] == pin["tree"] and header["actual_ua"] == "0"
        elif line.startswith("topology_certify_weight_row "):
            v = dict(w.split("=", 1) for w in line.split()[2:])
            if (v["kind"] == "0" and 2 <= int(v["count"]) <= 32 and int(v["numerator"]) > 0
                    and int(v["numerator"]) % int(v["denominator"]) == 0):
                weights[int(v["ordinal"])] = int(v["count"])
        elif line.startswith("topology_certify_weight_site "):
            v = dict(w.split("=", 1) for w in line.split()[2:])
            if v["numerator"] == v["denominator"]:
                ids[int(v["row"])].append(int(v["site"]))
        elif line.startswith("topology_certify_hybrid "):
            v = dict(w.split("=", 1) for w in line.split()[2:])
            kind = v["kind"]
            if kind in ("r", "t"):
                i = int(v["ordinal"])
                op = {int(x) for pair in v["terms"].split(",") for x in pair.split(":")}
                assert len(op) == (2 if kind == "r" else 3)
                interaction[i] = op
                if int(v["n"]):
                    direct.add(i)
            elif kind in ("leaf", "g"):
                refs = {int(pair.split(":")[0]) for pair in v["terms"].split(",")
                        if pair and int(pair.split(":")[1])}
                if kind == "leaf":
                    leaf.update(refs)
                else:
                    cuts[int(v["ordinal"])] = refs
    for i in sorted(cuts, reverse=True):
        if i in leaf:
            leaf.update(cuts[i])
    weights = {i: tuple(sorted(ids[i])) for i, size in weights.items() if len(ids[i]) == size}
    paid = direct if header["proof_version"] == "5" else leaf & interaction.keys()
    uses = [weights[j] for i in paid for j in sorted(interaction[i])]
    return header, weights, uses, sum(len(interaction[i]) == 2 for i in paid)


def checkpoint(path, weights):
    """Read unit supports and interactions using the R16 projection-support layout."""
    data = path.read_bytes()
    assert data[:8] in (b"L3DISC01", b"L3DISC02")
    d = memoryview(data)[:len(data) // 8 * 8].cast("Q")
    assert (d[13], d[14], d[16]) == (297, 667, 375)
    base, np, nc, ns = d[17], d[25], d[27], d[29]
    support = {i: o for i, o in weights.items() if i < base}
    refs, cuts, participants, pos = {}, {}, set(), 37
    for i in range(np):
        kind, index, n = d[pos:pos + 3]
        pos += 3
        v = d[pos:pos + 2*n]
        pos += 2*n
        if kind in (5, 6, 7):
            o = tuple(v[::2])
            assert 2 <= n <= 32 and tuple(sorted(set(o))) == o and all(t == 1 for t in v[1::2])
            support[base+i], refs[i] = o, (base+i,)
        elif kind in (8, 9):
            refs[i] = set(v)
            participants.update(refs[i])
        elif kind == 0:
            refs[i] = (index,)
    for i in range(nc):
        n = d[pos+1]
        pos += 2
        cuts[np+i] = tuple(d[pos:pos + 2*n:2])
        pos += 2*n
    selected = set(d[pos:pos + 3*ns:3])
    assert pos + 3*ns == 37 + 3*np + 2*d[26] + 2*nc + 2*d[28] + 3*ns
    for i in sorted(cuts, reverse=True):
        if i in selected:
            selected.update(cuts[i])
    paid = {j for i in selected for j in refs.get(i, ())}
    return dict(available=set(support.values()), participant={support[i] for i in participants if i in support},
                selected={support[i] for i in paid if i in support})


for name in ("branch/issued", "triples/pass6"):
    owner = turns / name
    assert digest(owner / "proof.txt") == read(owner / "replay.json")["proof"]
historical = set(receipt(turns / "branch/issued/proof.txt")[2])
direct = set(receipt(turns / "triples/pass6/proof.txt")[2])
assert len(historical) == 1620 and len(direct) == 96 and direct <= historical


def blocks(path):
    sites = defaultdict(list)
    for row in path.read_text().splitlines():
        if row.startswith("topology_certify_structural_site "):
            v = dict(word.split("=", 1) for word in row.split()[2:])
            sites[int(v["block"])].append(int(v["site"]))
    return {tuple(sorted(v)) for v in sites.values()}


structures = {601: seed / "step-0", 604: archive / "atg-ab.AcpRA1PF/proofs/d10/lower"}
layouts = {prior: blocks(owner / "proof.txt") for prior, owner in structures.items()}
common = layouts[601] & layouts[604]
assert (len(layouts[601]), len(layouts[604]), len(common)) == (190, 189, 187)
for bound, owner in structures.items():
    h = receipt(owner / "proof.txt")[0]
    assert int(h["structural_rows"]) == len(layouts[bound]) and int(h["lower_bound"]) == bound
    tables["structures"].append(dict(arm="structure" + str(bound), prior=bound, version=h["proof_version"],
        intrinsic=h["structural_intrinsic"], structural=h["structural_lower"], blocks=len(layouts[bound]),
        common=len(common), differing_widths=",".join(map(str, sorted(map(len, layouts[bound] - common)))),
        source_sha256=digest(owner / "source.pb"), proof_sha256=digest(owner / "proof.txt")))


def census(key, run, path):
    h, weights, uses, pairs = receipt(path / "proof.txt")
    assert int(h["lower_bound"]) == run["lower_bound"]
    counts = dict(key, payment={"5": "direct", "6": "leaf"}.get(h["proof_version"], "-"),
                  pairs=pairs, triples=(len(uses) - 2*pairs)//3, uses=len(uses), distinct=len(set(uses)),
                  median_width=statistics.median(map(len, uses)) if uses else "-",
                  uses_27_30=sum(27 <= len(o) <= 30 for o in uses), uses_32=sum(len(o) == 32 for o in uses),
                  match_627=len(set(uses) & direct), match_628=len(set(uses) & historical))
    tables["proofs"].append(dict(counts, n=h.get("hybrid_numerator", "-"), d=h.get("hybrid_denominator", "-"),
                                version=h["proof_version"], proof_sha256=run["proof_sha256"]))
    bank = path / "discovery.bin"
    if bank.exists():
        for scope, pool in checkpoint(bank, weights).items():
            tables["supports"].append(dict(key, scope=scope, supports=len(pool),
                widths_27_30=sum(27 <= len(o) <= 30 for o in pool), width_32=sum(len(o) == 32 for o in pool),
                match_627=len(pool & direct), match_628=len(pool & historical)))
    return digest(bank) if bank.exists() else "-"

def fields(obj, names):
    return {k: obj.get(k, "-") for k in names.split()}


def compare(arm):
    structural = arm.startswith("structure")
    restore = arm in ("upfront", "retry", "accelerated")
    longer = arm == "longer"
    version = "R18" if arm in ("ordinary", "bundle", "upfront", "retry") else "R19"
    parent = seed / ("certificate" if restore else "step-9")
    first = 11 if restore else 9
    start = int(prefix[first]["lower"])
    prefix_work = int(prefix[first]["cumulative_work"])
    prefix_ns = int(prefix[first]["end_ns"])
    if longer:
        parent = root / "edited/b/run"
        edited, = (r for r in tables[""] if r["arm"] == "edited")
        prefix_work = edited["with_prefix_work"]
        prefix_ns = edited["with_prefix_ns"]
        start = edited["best_lower"]
        assert digest(parent / "discovery.bin") == "f85748cece4d515c34e987e8ea6877241a65cbc5665b09e5727ddb5a04b1cc51"
    if structural:
        start = int(arm[-3:])
        parent = structures[start]
    result = dict(arm=arm, build="R19-pilot" if arm == "refresh" else version, prior=start)
    cost = checks = elapsed = replay_work = 0
    best, first_lower, crossing = start, None, "-"
    for trial in ("a", "b"):
        if trial == "b" and (structural or arm in ("upfront", "accelerated")):
            break
        out = root / arm / trial
        name = f"{arm}/{trial}"
        assert (out / "status").read_text().strip() in {"3", "0"}, name
        hashes = verify_list(out / "inputs.sha256")
        candidate = "second" if arm == "refresh" else "third"
        assert hashes[0:2] == ([frozen, prior] if version == "R18" else [digest(root / candidate), frozen])
        source = digest(parent / "source.pb")
        expected = ("9d13e98730fb8ccc2763c34cddcee58e597ebbf23c1fe27d0d35c3a167110aee" if arm == "structure604"
                    else "660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc")
        assert source == expected
        proof = digest(parent / "proof.txt")
        assert hashes[2:4] == [source, proof]
        if structural:
            assert proof == ("e06f578cffe7a87c8e2e252e272b6d06c6a0c4ed78b713f8d9981355c94d19d2" if start == 601
                             else "e19ebcf8397b03bf92897c775278b2c2d5b817298b9bef3d0ca359c04c4a6243")
        if not structural:
            assert hashes[4] == digest(parent / "discovery.bin")
        tokens = shlex.split((out / "command").read_text())
        assert Path(option(tokens, "--resume")) == parent and Path(option(tokens, "--out")) == out / "run"
        assert option(tokens, "--branch-percent") == "0" and option(tokens, "--pilot-rounds") == "16"
        assert "--operands" in tokens and "--stagger-widths" in tokens
        expect_bundle = restore or structural or longer or (trial == "a" and arm != "ordinary")
        assert ("--bundle-slots" in tokens) == expect_bundle
        if expect_bundle:
            assert option(tokens, "--bundle-slots") == "384"
        refresh = arm in ("refresh", "rebuilt")
        assert ("--refresh-challengers" in tokens) == (refresh or structural)
        assert ("--edited-partners" in tokens) == (structural or longer or (trial == "a" and (refresh or arm == "edited")))
        if structural:
            assert option(tokens, "--restore") == "proof"
        else:
            assert int(option(tokens, "--restore-percent")) == (75 if arm == "retry" and trial == "b" else 50)
        if restore or longer:
            assert option(tokens, "--mutation-cursor") == ("32" if longer and trial == "b" else "16")
        cap = int(option(tokens, "--work"))
        assert cap == (20 if structural else 96 if arm == "upfront" else 48) * 10**9
        seconds = int(option(tokens, "--seconds"))
        allowance = 825 if longer else 958
        assert seconds == (600 if structural else allowance - (elapsed + 10**9 - 1)//10**9 if restore or longer else 1200)
        assert option(tokens, "--verify-work") == "120000000000" and option(tokens, "--memory-mib") == "8192"
        j = read(out / "result.json")
        assert (out / "result.json").read_bytes() == (out / "run/RESULT.json").read_bytes()
        replay = read(out / "replayed.json")
        verifier = shlex.split((out / "replay-command").read_text())
        assert Path(option(verifier, "--certificate")) == out / "replay"
        assert digest(Path(verifier[verifier.index("verify") - 1])) == hashes[1]
        assert digest(Path(tokens[tokens.index("certify") - 1])) == hashes[0]
        assert replay["status"] == "verified" and j["verified"] and j["prior_proof_sha256"] == proof
        for k in ("verified", "proof_version", "lower_bound", "upper_bound", "gap", "actual_ua",
                  "observations_sha256", "reference_sha256", "source_sha256", "proof_sha256"):
            assert j[k] == replay[k], (name, k)
        assert j["upper_bound"] == int(pin["tree"]) and j["actual_ua"] == 0
        assert j["starter_lower"] == int(receipt(parent / "proof.txt")[0]["lower_bound"])
        assert j["work"] <= cap and j["verify_work"] <= 120_000_000_000
        assert replay["verify_work"] <= 120_000_000_000 and max(j["peak_bytes"], replay["peak_bytes"]) <= 8192*2**20
        assert digest(out / "run/source.pb") == digest(out / "replay/source.pb") == source == j["source_sha256"]
        assert digest(out / "run/proof.txt") == digest(out / "replay/proof.txt") == j["proof_sha256"]
        verify_list(out / "outputs.sha256")
        key = dict(arm=arm, trial=trial)
        state = census(key, j, out / "run")
        if arm == "compact" or (arm == "bundle" and trial == "a"):
            control = seed / ("step-10" if trial == "a" else "certificate")
            assert state == digest(control / "discovery.bin")
            assert j["proof_sha256"] == digest(control / "proof.txt")
        if arm == "rebuilt":
            control = root / "edited" / trial / "run"
            assert state == digest(control / "discovery.bin")
            assert j["proof_sha256"] == digest(control / "proof.txt")
            assert j["work"] - read(control / "RESULT.json")["work"] == j["discovery"]["widths"]["refresh_work"]
        if arm == "accelerated":
            control = r18 / "repeat/d10/solution"
            assert hashes[4] == digest(control / "step-11/discovery.bin")
            assert state == digest(control / "certificate/discovery.bin")
            assert j["proof_sha256"] == proof
        d = j["discovery"]
        w = d["widths"]
        o = d["operands"]
        assert w["bundle_slots"] == (384 if expect_bundle else 0)
        assert w["bundle_peak"] <= w["bundle_slots"] and w["bundle_paid"] <= w["bundle_kept"]
        if w.get("edited_partners") or w.get("refresh_challengers"):
            assert w["peak_n"] * w["opening_d"] >= w["opening_n"] * w["peak_d"]
            assert w["peak_n"] * d["last_pack_d"] >= d["last_pack_n"] * w["peak_d"]
        cost += j["work"]
        checks += j["verify_work"]
        elapsed += j["elapsed_ns"]
        replay_work += replay["verify_work"]
        if crossing == "-" and j["lower_bound"] > start:
            crossing = cost
        best = max(best, j["lower_bound"])
        tables["stages"].append(dict(key, **fields(j, "starter_lower lower_bound work verify_work peak_bytes elapsed_ns"),
            cap=cap, seconds=seconds, cumulative_work=cost, replay_work=replay["verify_work"],
            **fields(d, "start_pass passes snapshot_pass limited restored restore_limited restore_percent restore_limit restore_work restore_ns "
                      "startup_work startup_rows state_rows solves pivots"),
            **fields(w, "opening_n opening_d peak_n peak_d"),
            **fields(d, "first_pack_n first_pack_d second_pack_n second_pack_d last_pack_n last_pack_d"),
            state_sha256=state))
        tables["growth"].append(dict(key, **fields(d, "pair_probes triple_probes pairs triples survivor_hits"),
            **fields(o, "parents mutations near_kept edited_pairs challengers neighbor_attempts neighbors repaired survivor_wedges integer_kept"),
            **fields(w, "bundle_slots bundle_rounds bundle_overfull bundle_paid_peak bundle_peak "
                        "checked_all kept_all partner_seeds partner_checks partner_kept partner_prefixes "
                        "partner_charts partner_raises refresh_calls refresh_limits refresh_work refresh_before "
                        "refresh_after refresh_repairs refresh_triples")))
        for width in range(27, 33):
            tables["widths"].append(dict(key, width=width, **{
                step: w[step][width - 27] for step in ("checked", "offered", "kept")}))
        for step in ("checked", "offered", "kept"):
            assert len(w[step]) == 6 and sum(w[step]) <= w[step + "_all"]
        if trial == "a":
            first_lower = j["lower_bound"]
            if longer and (d["passes"] != 16 or w["peak_n"] * w["opening_d"] <= w["opening_n"] * w["peak_d"]
                           or elapsed > 735 * 10**9):
                break
        if not restore:
            parent = out / "run"
        elif arm == "retry" and d["restored"]:
            break
    assert cost <= (20_000_000_000 if structural else 96_000_000_000)
    if not structural:
        assert prefix_work + cost <= 360_000_000_000
    routed = prefix_ns + elapsed if not structural else None
    tables[""].append(dict(result, first_lower=first_lower, best_lower=best, upper=j["upper_bound"],
        first_gain_work=crossing, producer_work=cost, verify_work=checks, replay_work=replay_work, elapsed_ns=elapsed,
        with_prefix_work=prefix_work + cost if not structural else "-",
        with_prefix_ns=routed if routed else "-", within_3000s=int(routed <= 3_000_000_000_000) if routed else "-",
        target_shortfall=int(pin["lower"]) - best))


for name in ("ordinary", "bundle", "compact", "edited", "longer", "refresh", "rebuilt", "upfront", "retry", "accelerated",
             "structure601", "structure604"):
    compare(name)
report.mkdir()
for suffix, records in tables.items():
    path = report / ("R19-d10" + ("-" + suffix if suffix else "") + ".tsv")
    with path.open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0], delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)
    print(path, len(records))
