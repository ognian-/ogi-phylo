#!/usr/bin/env python3
"""Check R21 d10 development continuations and their proof-only replays."""

import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import shlex
import struct
import sys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def pins(folder, name):
    lines = (folder / name).read_text().splitlines()
    result = {}
    for line in lines:
        expected, text = line.split("  ", 1)
        path = folder / text
        require(digest(path) == expected, path)
        result[path] = expected
    return result


def snapshot(path):
    # A limited call may finish a fit after the last durable checkpoint.
    data = path.read_bytes()
    require(data[:8] in (b"L3DISC01", b"L3DISC02"), path)
    require(hashlib.sha256(memoryview(data)[:-32]).digest() == data[-32:], path)
    header = struct.unpack_from("<32Q", data)
    return header[18], header[23], header[24], header[25] + header[27]


def audit(folder, target, checker):
    closing = (folder / "close.sha256").is_file()
    inputs = pins(folder, "inputs.sha256")
    outputs = pins(folder, "close.sha256" if closing else "outputs.sha256")
    raw = folder / "result.json"
    run = folder / "run"
    replay = folder / "replay"
    args = shlex.split((folder / "command").read_text())

    def option(key):
        return args[args.index(key) + 1]

    seed = Path(option("--resume"))
    binary = Path(args[args.index("certify") - 1])
    require(Path(option("--out")) == run and binary in inputs, folder)
    require((folder / "status").read_text().strip() in {"0", "3"}, folder)
    require(raw.read_bytes() == (run / "RESULT.json").read_bytes(), raw)
    require(sorted(p.name for p in replay.iterdir()) == ["proof.txt", "source.pb"], replay)
    result = json.loads(raw.read_text())
    require(result["verified"] and result["upper_bound"] == int(target["tree"]), raw)
    require(result["actual_ua"] == 0 and result["work"] <= int(option("--work")), raw)
    require(result["prior_proof_sha256"] == inputs[seed / "proof.txt"], seed)
    require(result["source_sha256"] == inputs[seed / "source.pb"], seed)
    for k in ("observations_sha256", "reference_sha256"):
        require(result[k] == target[k], raw)
    for name in ("source.pb", "proof.txt"):
        expected = result[name.split(".")[0] + "_sha256"]
        require(digest(replay / name) == outputs[run / name] == expected, folder)
    verify = shlex.split((folder / "replay-command").read_text())
    require(Path(verify[verify.index("--certificate") + 1]) == replay, folder)
    verifier = Path(verify[verify.index("verify") - 1])
    receipt = folder / "replayed.json"
    # An exploratory wider chart had a separate replay on R20.
    if inputs[verifier] != checker:
        require(folder.name == "warm10-warm-16" and binary == verifier, folder)
        receipt = folder / "replay-r20.json"
    check = json.loads(receipt.read_text())
    for k in ("verified", "proof_version", "lower_bound", "upper_bound", "actual_ua",
              "proof_sha256", "source_sha256", "observations_sha256", "reference_sha256"):
        require(check[k] == result[k], receipt)
    paid = Counter()
    numerator = denominator = ""
    if check["proof_version"] == 5:
        with (replay / "proof.txt").open() as stream:
            header = dict(field.split("=", 1) for field in next(stream).split()[2:])
            numerator = int(header["hybrid_numerator"])
            denominator = int(header["hybrid_denominator"])
            require(int(header["hybrid_extra_numerator"]) == 0, folder)
            require(-(-numerator // denominator) == check["lower_bound"], folder)
            for line in stream:
                if line.startswith("topology_certify_hybrid "):
                    fields = dict(field.split("=", 1) for field in line.split()[2:])
                    if int(fields["n"]):
                        paid[fields["kind"]] += 1
    d = result["discovery"]
    w = d["widths"]
    before = snapshot(seed / "discovery.bin")
    after = snapshot(run / "discovery.bin")
    require(before[0] == d["start_pass"] and after[0] == d["snapshot_pass"], folder)
    require(after[3] == d["state_rows"], folder)
    if closing:
        require("--strong" in args and option("--branch-percent") == "100", folder)
    else:
        require(w["wide_edits"] and option("--branch-percent") == "0", folder)
    return dict(
        arm=folder.name, producer=inputs[binary], input_bank=inputs[seed / "discovery.bin"],
        initial=before[0], requested=0 if closing else int(option("--pilot-rounds")), completed=d["passes"],
        saved=after[0], initial_rows=before[3], saved_rows=after[3],
        opening_n=w.get("opening_n", ""), opening_d=w.get("opening_d", ""),
        last_n=d["last_pack_n"], last_d=d["last_pack_d"], saved_n=after[1], saved_d=after[2],
        lower=result["lower_bound"], upper=result["upper_bound"], version=result["proof_version"],
        proof_n=numerator, proof_d=denominator,
        paid_pairs=paid["r"] if paid else "", paid_triples=paid["t"] if paid else "",
        limited=int(d["limited"]), work_cap=int(option("--work")), work=result["work"],
        internal=result["verify_work"], replay=check["verify_work"], elapsed_ns=result["elapsed_ns"],
        probes=w.get("wide_probes", 0), offers=w.get("wide_offers", 0), kept=w.get("wide_kept", 0),
        lifts=w.get("partner_raises", 0), pair_tests=d["pair_probes"], pairs=d["pairs"],
        triples=d["triples"], overflow=w.get("bundle_overfull", 0), checked_points=w.get("refresh_after", 0),
        nodes=d["branch_nodes"], leaves=d["branch_leaves"], pivots=d["branch_pivots"],
        survivors=d["survivors"], hits=d["survivor_hits"],
        proof=result["proof_sha256"], output_bank=outputs[run / "discovery.bin"],
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("arms", nargs="*")
    opt = parser.parse_args()
    base = opt.archive.resolve()
    with Path(__file__).with_name("benchmark-r20-release.tsv").open() as stream:
        target = next(r for r in csv.DictReader(stream, delimiter="\t") if r["case"] == "d10")
    checker = "610c059a02f64c4c28cfd7e8588750485070367f0c4bf822324902dc3d5e1fa1"
    _, recorded = (base / "setup/baseline.sha256").read_text().splitlines()
    expected, path = recorded.split("  ", 1)
    require(expected == checker == digest(Path(path)), "R20 checker")
    root = base / "pricing"
    names = opt.arms or sorted(p.parent.name for log in ("outputs.sha256", "close.sha256")
                               for p in root.glob("*/" + log))
    require(names, "no completed trials")
    writer = None
    for name in names:
        row = audit(root / name, target, checker)
        if not writer:
            writer = csv.DictWriter(sys.stdout, row, delimiter="\t", lineterminator="\n")
            writer.writeheader()
        writer.writerow(row)


if __name__ == "__main__":
    main()
