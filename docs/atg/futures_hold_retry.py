"""Prospective small-first verification retries on immutable held continuations."""

import argparse
import re
import shutil
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, ledger, require
from stitches_rights import collection, owner, save
from stitches_rights_grade import inspect, verify_call

CAP = 56_000_000
RESERVE = 4_000_000
MAX_RETRY = 7_000_000
POLICIES = ("tbr24", "0100", "0111")
METHODS = ("baseline", "small", "gate", "full")
SOURCES = ("opening", "tbr", "label")


def cli():
    p = argparse.ArgumentParser()
    p.add_argument("archive", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="12,13")
    return p


def fields(line, prefix):
    """Only trust a single response, independent of load diagnostics."""
    first, *items = line.split()
    require(first == prefix and items.pop(0) == "S", "expected native claim")
    data = {}
    for token in items:
        key, sep, value = token.partition("=")
        require(sep and key not in data, "duplicate or missing field")
        data[key] = value
    return data


def admit_replay(raw, claim, grant):
    lines = [line for line in raw.splitlines() if line.startswith("topology_verify ")]
    require(len(lines) == 1, "one native result")
    record = fields(lines[0], "topology_verify")
    paid = int(record["work"])
    require(0 <= paid <= grant, "verification overshoot")
    ok = record["status"] == "verified"
    if ok:
        require(
            record["accepted"]
            == record["lower_available"]
            == record["upper_available"]
            == "1"
            and record["lower_bound"] == claim["lower_bound"]
            and record["upper_bound"] == claim["upper_bound"],
            "winning owner changed",
        )
    return (
        paid,
        int(record["lower_bound"]) if ok else 0,
        record["status"],
        record["stop"],
    )


def script(original, amount):
    pattern = (
        r'load\(S,"source\.pb"\);\nload\(W,"witness\.pb"\);\n'
        r'topology_verify\(S,W,"proof\.txt",(\d+),(\d+)\);\n?'
    )
    match = re.fullmatch(pattern, original)
    require(match is not None and 0 < amount <= MAX_RETRY, "native script")
    a, b = match.span(1)
    return original[:a] + str(amount) + original[b:]


def verify_candidate(exe, where, source, claim, amount, cpu, check):
    """Run one native verifier. Only its charge and actual verified result count."""
    where.mkdir(exist_ok=True, parents=True)
    for name in ("source.pb", "witness.pb", "proof.txt"):
        old = source / name
        dest = where / name
        if not check and not dest.exists():
            shutil.copyfile(old, dest)
        require(digest(dest) == digest(old), "candidate changed")
    text = script((source / "verify.l3").read_text(), amount)
    path = where / "verify.l3"
    if not check and not path.exists():
        path.write_text(text)
    require(path.read_text() == text, "script drift")
    result = call(
        where,
        [exe, "--script-mode", "submission", "--script", "verify.l3"],
        cpu,
        "verify",
        (0, 3),
        check,
    )
    receipt = where / "verify.stdout"
    work, bound, status, stop = admit_replay(receipt.read_text(), claim, amount)
    return {
        "attempts": 1,
        "verified": int(status == "verified"),
        "bound": bound,
        "status": status,
        "stop": stop,
        "grant": amount,
        "work": work,
        "receipt": str(receipt),
        "pin": digest(receipt),
        "proof": str(where / "proof.txt") if status == "verified" else "",
        "cpu": result["cpu_s"],
    }


def inspect_header(folder, remaining, origin):
    """A proposal can trigger work but cannot directly raise a bound."""
    if remaining <= 0 or not (folder / "proof.txt").is_file():
        return 0, None
    with (folder / "proof.txt").open("rb") as stream:
        raw = stream.readline(remaining)
    if not raw.endswith(b"\n"):
        return len(raw), None
    claim = fields(raw.decode(), "topology_certify")
    require(
        claim["scope"] == "all_topologies"
        and claim["scoring"] == "unit_free_internal_fixed_reference_ua"
        and claim["observations_sha256"] == origin["alignment"]
        and claim["reference_sha256"] == origin["reference"],
        "wrong proof identity",
    )
    return len(raw), claim


def retry(step, exe, base, run, events, origin, cutoff, paid, cpu, check):
    require(paid <= CAP, "prefix")
    e = events.get(2 if step == "small" else 0)
    result = {
        "phase": step,
        "cutoff": cutoff,
        "prefix": paid,
        "header": 0,
        "claim": 0,
        "attempts": 0,
        "verified": 0,
        "bound": 0,
        "status": "absent",
        "stop": "",
        "grant": 0,
        "work": 0,
        "proof": "",
        "receipt": "",
        "pin": "",
        "cpu": 0.0,
    }
    if e is None:
        return result
    if e["verified"]:
        return {**result, "status": "already_verified"}
    folder = run / e["dir"]
    size, claim = inspect_header(folder, CAP - paid, origin)
    result["header"] = size
    if not claim:
        return {**result, "status": "no_header"}
    hint = int(claim.get("lower_bound", 0))
    result["claim"] = hint
    if hint <= cutoff:
        return {**result, "status": "weak"}
    amount = min(CAP - paid - size, MAX_RETRY)
    if amount <= 0:
        return {**result, "status": "no_funds"}
    return {
        **result,
        **verify_candidate(exe, base / step, folder, claim, amount, cpu, check),
    }


def billing(method, small, large):
    """Only the fully paid control can use a large response after a failed gate."""
    require(method in METHODS, "method")
    paid = [] if method == "baseline" else [small]
    if method == "full" or (method == "gate" and small["verified"]):
        paid.append(large)
    header = sum(item["header"] for item in paid)
    if method == "gate" and not small["verified"]:
        header += large["header"]
    strong = max(paid, key=lambda r: r["bound"], default={})
    return {
        "extra": header + sum(x["work"] for x in paid),
        "headers": header,
        "attempts": sum(x["attempts"] for x in paid),
        "accepted": sum(x["verified"] for x in paid),
        "candidate": strong.get("bound", 0),
        "candidate_path": strong.get("proof", ""),
    }


def prefix(components, row):
    start, tbr, label = components
    terminal = inspect(row["folder"])
    first, previous = verify_call(start, start), verify_call(tbr, start)
    costs = (
        int(start["generator"])
        + int(start.get("pilot") or 0)
        + first["work"]
        + int(tbr["charge"])
        + previous["work"]
    )
    if row["policy"] != "tbr24":
        costs += int(label["charge"]) + int(label["work"])
        if label["folder"]:
            require(verify_call(label, start)["lower"] == 0, "unexpected label proof")
    require(
        terminal["alignment"] == start["alignment"]
        and terminal["reference"] == start["reference"]
        and terminal["total"] == int(row["price"])
        and terminal["work"] == int(row["work"])
        and costs == int(row["spent"])
        and terminal["work"] + costs + RESERVE == int(row["total"]) <= CAP,
        "prefix identity or charges",
    )
    regular = max(first, terminal, key=lambda r: r["lower"])
    held = max(regular, previous, key=lambda r: r["lower"])
    require(held["lower"] == int(row["floor"]), "prior owner")
    return regular, held, int(tbr["proof_work"]) + int(tbr["verify"])


def run(archive, cpus, check):
    root = archive / "hold"
    base = root / "retry"
    exe = archive / "release/final/bin/larch3"
    verify_pins(base / "code.json")
    inputs = [
        base / "code.json",
        root / "live.tsv",
        *(root / "rights" / (p + ".tsv") for p in SOURCES),
    ]
    launch = base / "dispatch.json"
    seal(launch, inputs, check)
    starters = [collection(root / "rights", p) for p in SOURCES]
    rows = read_rows(root / "live.tsv")
    expected = {
        (g, f"test-{i:03d}", m)
        for g, n in [("base", 64), ("multi", 16)]
        for i in range(n)
        for m in POLICIES
    }
    require(
        len(rows) == len(expected)
        and {(*owner(r), r["policy"]) for r in rows} == expected,
        "incomplete roster",
    )

    def purchase(row, cpu):
        g, c = k = owner(row)
        m = row["policy"]
        identity = {"group": g, "case": c, "policy": m}
        origin = starters[0][k]
        original, previous, pre_work = prefix([s[k] for s in starters], row)
        gross = int(row["total"])
        path = Path(row["folder"]) / "run"
        out = base / "runs" / g / c / m
        events = {
            e["final_step"]: e
            for e in ledger(path)
            if e["event"] == "proof" and e["reason"] == "final"
        }
        tiny = retry(
            "small",
            exe,
            out,
            path,
            events,
            origin,
            original["lower"],
            gross,
            cpu,
            check,
        )
        cutoff = max(original["lower"], tiny["bound"])
        used = gross + tiny["header"] + tiny["work"]
        big = retry("large", exe, out, path, events, origin, cutoff, used, cpu, check)
        result = []
        for method in METHODS:
            paid = billing(method, tiny, big)
            total = gross + paid["extra"]
            revised = max(paid["candidate"], previous["lower"])
            without = max(paid["candidate"], original["lower"])
            require(total <= CAP and revised <= int(row["price"]), "final bracket")
            result.append(
                {
                    **identity,
                    "method": method,
                    **paid,
                    "original": previous["lower"],
                    "revised": revised,
                    "gain": revised - previous["lower"],
                    "strict": int(revised > previous["lower"]),
                    "gross": gross,
                    "total": total,
                    "without": without,
                    "reduced": total - pre_work,
                    "predecessor": revised - without,
                    "proof": paid["candidate_path"]
                    if revised > previous["lower"]
                    else previous["proof"],
                }
            )
        return [{**identity, **item} for item in (tiny, big)], result

    outputs = lanes(rows, cpus, purchase)
    files = [launch]
    for i, name in enumerate(["attempts", "routes"]):
        target = base / (name + ".tsv")
        save(target, [item for group in outputs for item in group[i]], check)
        files.append(target)
    seal(base / "ready.json", files, check)
    print("verified sessions", inspect.cache_info(), flush=True)


def freeze(archive, check):
    base = archive / "hold/retry"
    seal(
        base / "code.json",
        [
            base / "plan.json",
            archive / "release/final/bin/larch3",
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("stitches_rights_grade.py"),
        ],
        check,
    )


if __name__ == "__main__":
    parser = cli()
    parser.add_argument("stage", choices=["freeze", "run"])
    args = parser.parse_args()
    if args.stage == "freeze":
        freeze(args.archive.resolve(), args.check)
    else:
        run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
