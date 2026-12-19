#!/usr/bin/env python3
"""Check archived d1 trials and summarize exact payments on classic blocks."""
import csv
import hashlib
import json
import shlex
import sys
from functools import lru_cache
from pathlib import Path


if len(sys.argv) != 4 or not __debug__:
    sys.exit("usage: benchmark-r20-d1.py R19_DIR D1_DIR NEW_REPORT")
old, root, report = (Path(arg).resolve() for arg in sys.argv[1:])
report.mkdir()
pub = Path(__file__).resolve().parent
checker = old / "final/install/bin/larch3"
classic = old / "d1/classic/run"
obs = "bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6"
ref = "8d41bcc69d254a3b87a7981adc23195f299500afb56d512ba64848f43587ea2c"
literal = "5c3b8323043d03fed0c3da2f3585f50d3ff42f89345fb83d4f64d8db2a34de19"


@lru_cache(maxsize=None)
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def check_manifest(path):
    for line in path.read_text().splitlines():
        sha, name = line.split("  ", 1)
        assert sha == digest(path.parent / name), (path, name)


def table(name, keys, records):
    with (report / ("R20-d1-" + name + ".tsv")).open("x") as handle:
        out = csv.writer(handle, delimiter="\t", lineterminator="\n")
        out.writerow(keys.split())
        for row in records:
            def scalar(value):
                if value is None:
                    return "-"
                return int(value) if isinstance(value, bool) else value
            out.writerow(scalar(row.get(k)) for k in keys.split())


def parent_charge():
    """Charge the shared upstream R19 screen and the saved classic opening."""
    costs = []
    for trial in ("cold", "repeat"):
        with (pub / f"R19-{trial}-stages.tsv").open() as handle:
            first, = [r for r in csv.DictReader(handle, delimiter="\t")
                      if r["case"] == "d1" and r["stage"] == "0"]
        costs.append([int(first["cumulative_" + k]) - int(first[k]) for k in ("work", "verify_work")])
    opening = read(classic / "RESULT.json")
    assert opening["verified"] and opening["lower_bound"] == 10992 and digest(classic / "source.pb") == literal
    return tuple(max(a, b) + opening[k] for (a, b), k in zip(zip(*costs), ("work", "verify_work")))


def terms(field):
    return tuple(tuple(map(int, x.split(":"))) for x in field.split(","))


def baseline(key):
    return int(key[1:]) < {"p": 17731, "g": 546}[key[0]]


def base_rows(path):
    rows = {}
    for line in path.read_text().splitlines():
        if line.startswith("R\t"):
            f = line.split("\t")
            assert f[2] == "0" and baseline(f[3])
            rows[f[3]] = f[4:]
    assert len(rows) == 18277
    return rows


def history(path, trial, parent, p, initial, target):
    """Check all rational objectives and residuals. Trace each cut one level."""
    assert digest(path) == p["history_sha256"]
    data, groups, operands, mass, residual, frames = {}, {}, {}, {}, {}, []
    for line in path.read_text().splitlines():
        k, *f = line.split("\t")
        if k == "H":
            assert f == ["1", "full", obs, ref, "10649", "244", "4934", "1"]
        elif k == "P":
            assert f[:3] == ["0", digest(parent / "proof.txt"), "21409"]
        elif k == "R":
            frame, side, key, kind, _, debit, divisor, coeff, parents, _ = f
            assert key not in data and side == "0"
            data[key] = (int(debit), int(divisor), terms(coeff))
            if kind == "14":
                operands[key] = {x.split(":")[0] for x in parents.split(",")}
            if baseline(key):
                assert f[3:] == initial[key]
            else:
                family = {"4": "q", "3": "m", "14": "g"}[kind]
                groups[key] = (int(frame), family)
        elif k == "F":
            t, work, pivots, fit, done, limited, n, d, lower, sides = map(int, f)
            assert t == len(frames) and d > 0 and sides == 1
            mass[t], residual[t] = {}, []
            frames.append(dict(trial=trial, frame=t, through_fit=work, pivots=pivots, pricing=fit,
                               converged=done, limited=limited, numerator=n, denominator=d, lower=lower))
        elif k == "M":
            frame, side, key, n, d = f
            assert side == "0" and key in data
            if int(frame) >= 0:
                assert key not in mass[int(frame)] and int(d) > 0
                mass[int(frame)][key] = (int(n), int(d))
        elif k == "D":
            frame, side, col, _, value = f
            assert side == "0" and int(col) == len(residual[int(frame)])
            residual[int(frame)].append(int(value))
    assert len(data) == p["final_rows"] and len(frames) == p["history_frames"]
    assert len(data) - len(groups) == len(initial)
    if trial == "full-fresh":
        for key, (_, family) in groups.items():
            target[family].add(data[key])
    for row in frames:
        t, d = row["frame"], row["denominator"]
        capacities = [d] * 10649 + [0] * (21409 - 10649)
        value = 4934 * d
        for key, (numerator, denominator) in mass[t].items():
            debit, div, coeff = data[key]
            pay, rem = divmod(d * numerator, denominator * div)
            assert not rem and pay > 0
            value += debit * pay
            for col, a in coeff:
                capacities[col] -= pay * a
        assert min(capacities) >= 0 and capacities == residual[t]
        assert value == row["numerator"] and (value + d - 1) // d == row["lower"]
        direct = set(mass[t])
        via = {key for cut in direct & operands.keys() for key in operands[cut]}
        assert via <= data.keys() and via.isdisjoint(operands)
        assert all(groups[key][0] <= t for key in (direct | via) & groups.keys())
        row["paid"] = len(direct)
        for family in ("q", "m", "g"):
            subset = {key for key, (start, name) in groups.items() if name == family and start <= t}
            row["added_" + family] = len(subset)
            row["paid_" + family] = len(subset & direct)
            row["via_only_" + family] = len((subset & via) - direct)
            row["matched_" + family] = len(target[family] & {data[k] for k in subset})
            row["paid_matched_" + family] = len(target[family] & {data[k] for k in subset & direct})
            if family == "q":
                for category in ("pairs", "unit_triples", "weighted_triples", "four"):
                    row["added_" + category] = 0
                    row["paid_" + category] = 0
                for key in subset:
                    coeff = data[key][2]
                    width = len(coeff)
                    weighted = max(a for _, a in coeff) > 1
                    category = {2: "pairs", 3: "weighted_triples" if weighted else "unit_triples",
                                4: "four"}[width]
                    row["added_" + category] += 1
                    row["paid_" + category] += int(key in direct)
    assert (value, d) == (p["numerator"], p["denominator"])
    return frames


def checked_trial(directory):
    check_manifest(directory / "inputs.sha256")
    check_manifest(directory / "files.sha256")
    p, v = (read(directory / (mode + ".json")) for mode in ("producer", "checked"))
    assert not int((directory / "checked.exit").read_text())
    assert p["verified"] and v["verified"] and v["status"] == "verified"
    assert p == read(directory / "run/RESULT.json")
    for k in ("proof_version", "lower_bound", "upper_bound", "gap"):
        assert p[k] == v[k]
    assert v["proof_version"] == 5 and v["actual_ua"] == 0 and v["upper_bound"] == 11870
    assert (v["observations_sha256"], v["reference_sha256"]) == (obs, ref)
    assert v["source_sha256"] == digest(directory / "run/source.pb") == literal
    assert v["proof_sha256"] == digest(directory / "run/proof.txt")
    assert {x.name for x in (directory / "replay").iterdir()} == {"source.pb", "proof.txt"}
    for x in (directory / "replay").iterdir():
        assert digest(x) == digest(directory / "run" / x.name)
    argv = shlex.split((directory / "checked.cmd").read_text())
    assert argv[7:11] == [str(checker), "verify", "--certificate", str(directory / "replay")]
    assert max(p["peak_bytes"], v["peak_bytes"]) <= 8192 << 20
    assert max(p["verify_work"], v["verify_work"]) <= 120000000000
    return p, v


def summarize(directory, assisted):
    trial = directory.name
    args = shlex.split((directory / "producer.cmd").read_text())
    assert args[8:10] == ["refit", "--resume"]
    parent, exe = Path(args[10]), Path(args[7])
    cap = int(args[args.index("--work") + 1])
    if assisted:
        arm, method = trial.rsplit("-", 1)
        bank = root / ("subsets" if directory.parent.name == "width" else "banks") / (arm + ".bank")
        assert args[args.index("--append") + 1] == str(bank)
        assert ("--cold" in args) == (method == "fresh") and exe == checker and parent == classic
    else:
        assert not ({"--append", "--donor", "--bank"} & set(args))
        assert parent == classic or parent.parent.parent == root / "native"
    rc = int((directory / "producer.exit").read_text())
    elapsed, user, system = (directory / "producer.time").read_text().split()
    parent_id = "classic" if parent == classic else parent.parent.name
    row = dict(trial=trial, parent=parent_id, exit=rc, cap=cap, seconds=int(args[args.index("--seconds") + 1]),
               elapsed_s=elapsed, user_s=user, system_s=system,
               binary_sha256=digest(exe), args=" ".join(args[13:args.index("--work")]))
    if rc:
        check_manifest(directory / "inputs.sha256")
        check_manifest(directory / "files.sha256")
        assert int((directory / "wrapper.exit").read_text())
        row["error"] = " ".join((directory / "producer.err").read_text().split())[:160]
        assert rc == 2 and row["error"] == "larch3: refit or verification limit reached"
        return row
    assert not int((directory / "wrapper.exit").read_text())
    p, v = checked_trial(directory)
    assert p["work"] <= cap
    if assisted:
        assert digest(directory / "run/BANK1") == digest(bank)
    row.update(p)
    row.update(check_work=v["verify_work"], proof_sha256=v["proof_sha256"],
               bank_sha256=digest(directory / "run/BANK1"))
    if p.get("history"):
        fits = history(directory / "run/HISTORY.tsv", trial, parent, p, initial, target)
        all_fits.extend(fits)
        row.update({k: val for k, val in fits[-1].items() if k.startswith(
            ("paid_", "via_only_", "matched_", "added_"))})
    return row


assert digest(checker) == "21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55"
assert checked_trial(root / "catalog/classic")[0]["lower_bound"] == 10992
assert checked_trial(root / "catalog/classic-old-cold-transfer")[0]["lower_bound"] == 11015
initial = base_rows(root / "catalog/classic/run/HISTORY.tsv")
target = {k: set() for k in "qmg"}
all_fits = []
ablation = [summarize(path, True) for path in sorted((root / "assisted").iterdir()) if path.is_dir()]
assert len(ablation) == 10 and ablation[0]["trial"] == "full-fresh"
assert [len(target[k]) for k in "qmg"] == [547, 67, 47]
width = [summarize(path, True) for path in sorted((root / "width").iterdir()) if path.is_dir()]
assert {row["trial"] for row in width} == {"pairs-fresh", "unit-triples-fresh", "all-triples-fresh"}
ablation.extend(width)
native = [summarize(path, False) for path in sorted((root / "native").iterdir()) if path.is_dir()]
prefix = parent_charge()
by_name = {r["trial"]: r for r in native}
for record in native:
    if record["exit"]:
        continue
    prod, verify = prefix
    r = record
    seen = set()
    while True:
        assert r["trial"] not in seen
        seen.add(r["trial"])
        prod += r["work"]
        verify += r["verify_work"]
        if r["parent"] == "classic":
            break
        r = by_name[r["parent"]]
    record.update(with_prefix_work=prod, with_prefix_verify=verify, within_work=prod <= 248000000000 and verify <= 120000000000)
payments = "added_q added_m added_g paid_q paid_m paid_g via_only_q via_only_m"
match = "matched_q matched_m matched_g paid_matched_q paid_matched_m paid_matched_g"
timing = "work verify_work check_work cap seconds elapsed_s user_s system_s elapsed_ns peak_bytes"
receipts = "binary_sha256 bank_sha256 proof_sha256 error"
common = "trial exit lower_bound packing_lower numerator denominator converged limited violations basis_used"
table("ablation", common + " " + payments + " pivots pricing_work " + timing + " " + receipts, ablation)
table("native", common + " parent args " + payments + " " + match +
      " rounds compact_groups shape_offered shape_limited cut_candidates generation_work round_pricing_work " +
      timing + " with_prefix_work with_prefix_verify within_work " + receipts, native)
table("fits", "trial frame through_fit pivots pricing converged limited numerator denominator lower paid " +
      payments + " " + match + " added_pairs added_unit_triples added_weighted_triples added_four " +
      "paid_pairs paid_unit_triples paid_weighted_triples paid_four", all_fits)
