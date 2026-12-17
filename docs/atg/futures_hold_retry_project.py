"""Exploratory projection of independent version-two claims into smaller receipts."""

import shutil
from pathlib import Path
from time import thread_time_ns

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require, write
from futures_hold_retry import CAP, cli, inspect_header, prefix, verify_candidate
from stitches_rights import collection, fee, owner, save

BANKS = (
    b"topology_certify_structural_",
    b"topology_certify_weight_",
    b"topology_certify_reprice",
)
FIELDS = ("structural_", "weight_", "weighted_")


def eligible(claim):
    return (
        claim["proof_version"] == "2"
        and claim["incumbent"] == "witness"
        and claim["lower_phase"] in ("cheap", "blocks")
        and int(claim["refinement_rows"]) == 0
        and int(claim.get("continuation_rows", 0)) == 0
        and int(claim["lower_bound"])
        > max(int(claim["structural_lower"]), int(claim["weighted_lower"]))
    )


def project_header(claim):
    require(eligible(claim), "not an independent candidate")
    out = {}
    for key, value in claim.items():
        if key.startswith(FIELDS) or key == "reprice_rows":
            value = "1" if key.endswith("denominator") else "0"
        out[key] = value
    return (
        "topology_certify S " + " ".join(f"{k}={v}" for k, v in out.items()) + "\n"
    ).encode()


def project(stream, size, claim):
    """The verifier must independently support the full original endpoint."""
    data = bytearray(project_header(claim))
    stream.seek(size)
    read_bytes = 0
    for line in stream:
        read_bytes += len(line)
        if line.startswith(BANKS):
            break
        require(not line.startswith(b"topology_certify_end "), "no suffix")
        data.extend(line)
    else:
        raise ValueError("truncated")
    stream.seek(-128, 2)
    trailer = stream.read(128).splitlines(keepends=True)[-1]
    require(trailer.startswith(b"topology_certify_end S work="), "end marker")
    data.extend(trailer)
    return bytes(data), read_bytes + 128


def emit(folder, where, size, claim, check):
    where.mkdir(parents=True, exist_ok=True)
    start = thread_time_ns()
    with (folder / "proof.txt").open("rb") as stream:
        result, read_bytes = project(stream, size, claim)
    path = where / "proof.txt"
    if not check and not path.exists():
        path.write_bytes(result)
    elapsed = thread_time_ns() - start
    stamp = where / "cpu.json"
    if not check and not stamp.exists():
        write(stamp, {"ns": elapsed})
    require(path.read_bytes() == result, "receipt drift")
    for name in ("source.pb", "witness.pb", "verify.l3"):
        dest = where / name
        if not check and not dest.exists():
            shutil.copyfile(folder / name, dest)
        require(digest(dest) == digest(folder / name), "changed identity")
    return {
        "read": read_bytes,
        "issued": len(result),
        "tariff": fee(read(stamp)["ns"]),
        "size": (folder / "proof.txt").stat().st_size,
        "issued_sha": digest(path),
        "stamp": digest(stamp),
    }


def run(archive, cpus, check):
    root = archive / "hold"
    base = root / "retry/project"
    exe = archive / "release/final/bin/larch3"
    verify_pins(root / "retry/dispatch.json")
    verify_pins(root / "retry/ready.json")
    launch = base / "dispatch.json"
    seal(
        launch,
        [
            base / "plan.json",
            root / "retry/dispatch.json",
            root / "retry/ready.json",
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("futures_hold_retry.py"),
            exe,
        ],
        check,
    )
    entries = [collection(root / "rights", p) for p in ("opening", "tbr", "label")]
    controls = {
        (*owner(r), r["policy"]): r
        for r in read_rows(root / "retry/routes.tsv")
        if r["method"] == "full"
    }

    def process(row, cpu):
        g, c = key = owner(row)
        m = row["policy"]
        folder = Path(row["folder"]) / "run"
        out = base / "cases" / g / c / m
        initial, held, pre_work = prefix([s[key] for s in entries], row)
        gross = int(row["total"])
        whole = controls[g, c, m]
        events = {
            e["final_step"]: e
            for e in ledger(folder)
            if e["event"] == "proof" and e["reason"] == "final"
        }
        identity = {"group": g, "case": c, "policy": m}
        cutoff = initial["lower"]
        best = held["lower"]
        proof = held["proof"]
        headers = assembly = work = calls = verified = 0
        trials = []
        small = best
        for index, name in [(2, "small"), (0, "large")]:
            event = events.get(index)
            if not event or event["verified"]:
                continue
            original = folder / event["dir"]
            remaining = CAP - gross - headers - assembly - work
            size, claim = inspect_header(original, remaining, entries[0][key])
            headers += size
            if (
                not claim
                or int(claim.get("lower_bound", 0)) <= cutoff
                or not eligible(claim)
            ):
                continue
            stage = out / name
            stats = emit(original, stage / "candidate", size, claim, check)
            assembly += stats["read"] + stats["issued"] + stats["tariff"]
            grant = min(1_000_000, CAP - gross - headers - assembly - work)
            require(grant > 0, "assembly reserve")
            receipt = verify_candidate(
                exe, stage / "native", stage / "candidate", claim, grant, cpu, check
            )
            work += receipt["work"]
            calls += 1
            verified += receipt["verified"]
            cutoff = max(cutoff, receipt["bound"])
            if receipt["bound"] > best:
                best = receipt["bound"]
                proof = receipt["proof"]
            if index == 2:
                small = best
            trials.append(
                {
                    **identity,
                    "phase": name,
                    "original": str(original),
                    "original_pin": digest(original / "proof.txt"),
                    "claim": int(claim["lower_bound"]),
                    "rank": int(claim["structural_lower"]),
                    "intrinsic": int(claim["structural_intrinsic"]),
                    **stats,
                    **receipt,
                }
            )
        total = gross + headers + work + assembly
        require(total <= CAP and best <= int(row["price"]), "paid outcome")
        return {
            **identity,
            "baseline": held["lower"],
            "full": int(whole["revised"]),
            "small": small,
            "revised": best,
            "gain": best - held["lower"],
            "vs_full": best - int(whole["revised"]),
            "strict": int(best > held["lower"]),
            "attempts": calls,
            "verified": verified,
            "headers": headers,
            "assembly": assembly,
            "work": work,
            "extra": total - gross,
            "total": total,
            "without": cutoff,
            "reduced": total - pre_work,
            "proof": proof,
        }, trials

    cells = lanes(read_rows(root / "live.tsv"), cpus, process)
    rows = [row for row, _ in cells]
    receipts = [item for _, trial in cells for item in trial]
    summary = []
    for g, m in sorted({(r["group"], r["policy"]) for r in rows}):
        matched = [r for r in rows if r["group"] == g and r["policy"] == m]
        summary.append(
            {
                "group": g,
                "policy": m,
                "n": len(matched),
                **{k: sum(r[k] for r in matched) for k in list(rows[0])[3:-1]},
                "peak": max(r["total"] for r in matched),
            }
        )
    files = [launch]
    for name, items in [("receipts", receipts), ("routes", rows), ("summary", summary)]:
        path = base / (name + ".tsv")
        save(path, items, check)
        files.append(path)
    seal(base / "project.json", files, check)
    print(
        "verified",
        sum(r["verified"] for r in receipts),
        "of",
        len(receipts),
        flush=True,
    )


if __name__ == "__main__":
    args = cli().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
