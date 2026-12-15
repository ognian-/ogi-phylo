"""Freeze and run the paired post-request gate study.

python3 -B docs/atg/frontier_gate.py FOLDER --prior OBLIGATION --freeze
python3 -B docs/atg/frontier_gate.py FOLDER --prior OBLIGATION --install INSTALL --freeze
python3 -B docs/atg/frontier_gate.py FOLDER --prior OBLIGATION --install INSTALL --workers 4
python3 -B docs/atg/frontier_gate_report.py FOLDER

--pilot selects two disjoint pilot founders and the two earlier control policies.
"""

import argparse
import json
import shutil
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_trials import AUGMENT, FIRST, generate
from obligation_trials import (
    ACCESS_WORK,
    CAP,
    CHARGES,
    PROOF,
    VERIFY,
    digest,
    invoke,
    jobs,
    read,
    save,
    tools,
)
from retention_frozen import mix

OFFSET = 1_731_462
PPM = 100_000
SEED, DRAWS = 853613, 10_000


def freeze(folder, prior, install, pilot):
    study = prior / "study"
    baseline = read(prior / "reserve/PLAN.json")
    old = read(study / "PLAN.json")
    if baseline["study"] != digest(study / "PLAN.json") or len(old["cases"]) != 60:
        raise ValueError("unexpected historical controls")
    opts = {
        "exchange": baseline["options"]["exchange-reserve"],
        "always": baseline["options"]["exchange-single-reserve"],
    }
    if not pilot:
        opts["novelty"] = [*opts["always"], "--access-gate", "novelty"]
        opts["transfer"] = [*opts["always"], "--access-gate", "transfer"]
        opts["transfer-explore"] = [*opts["transfer"], "--access-explore", str(PPM)]
    tag = "pilot" if pilot else "frontier"
    offset = OFFSET + (600 if pilot else 0)
    fresh = [f"{tag}{f}-{i:03d}" for i in range(1 if pilot else 30) for f in (5, 7)]
    controls = [] if pilot else old["cases"]
    if not (folder / "DESIGN.json").exists():
        for j, c in enumerate(fresh):
            generate(folder / "inputs" / c, offset + j // 2, j % 2 == 1)
        for c in controls:
            shutil.copytree(study / "inputs" / c, folder / "inputs" / c)
    pins = {
        f"inputs/{case}/{k}.pb": digest(folder / "inputs" / case / f"{k}.pb")
        for case in fresh + controls
        for k in range(3)
    }
    if len(set(pins.values())) != len(pins) or any(
        pins[f"inputs/{c}/{k}.pb"] != old["pins"][f"inputs/{c}/{k}.pb"]
        for c in controls
        for k in range(3)
    ):
        raise ValueError("changed or duplicated inputs")
    lock = {
        "rules": {
            "novelty": "novel and (new_roots > 0 or opportunities > 0)",
            "transfer": "novelty and lost >= max(1, opportunities)",
            "lost": "sum(max(0, score_after_i - score_before_i)) over original sites",
            "explore": "on completed negative transfer draw < 100000 out of 1000000",
            "draw": "mix(first 64 bits of observation SHA256 ^ seed ^ mix(request+1)) mod 1000000",
            "incomplete": "attempt ordinary pricing from unspent budget",
            "gate_cost": "capture in exchange plus access_gate.work, no double count",
        },
        "prior": str(prior),
        "pilot": pilot,
        "prior_lock": digest(prior / "reserve/PLAN.json"),
        "settings": baseline["settings"],
        "options": opts,
        "first": FIRST + offset,
        "augment": AUGMENT + offset,
        "fresh": fresh,
        "prior_cases": controls,
        "cases": fresh + controls,
        "pins": pins,
        "sources": {
            name: digest(Path(__file__).with_name(name))
            for name in (
                "directed_trials.py",
                "obligation_trials.py",
                "expand_generated.py",
                "retention_frozen.py",
            )
        },
        "primary": {
            "cohort": "fresh",
            "arm": "transfer",
            "reference": "always",
            "outcomes": [
                "retained eligible offers",
                "gate and quote work saved",
                "net route work saved",
                "certified gap saved",
                "checked TOTAL saved",
            ],
            "missing": "unknown when always incomplete or unmatched source",
            "inference": "paired bootstrap of complete trajectories by founder, family stratified",
            "seed": SEED,
            "draws": DRAWS,
        },
        "secondary": [
            "novelty gate",
            "explore 10 percent",
            "exchange no quote",
            "historical cohort diagnostics",
        ],
    }
    if not (folder / "DESIGN.json").exists():
        save(folder / "DESIGN.json", lock)
    if read(folder / "DESIGN.json") != lock:
        raise ValueError("changed preregistered design")
    if install is None:
        return lock
    lock.update(
        tools=tools(install),
        design=digest(folder / "DESIGN.json"),
        driver=digest(Path(__file__)),
    )
    if not (folder / "PLAN.json").exists():
        save(folder / "PLAN.json", lock)
    if read(folder / "PLAN.json") != lock:
        raise ValueError("changed design")
    return lock


def run(folder, plan, job):
    case, arm = job
    path = folder / "runs" / case / arm
    src = folder / "inputs" / case
    pins = plan["tools"]
    cmd = [
        pins["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(src / "0.pb"),
        "--donor",
        str(src / "1.pb"),
        "--donor",
        str(src / "2.pb"),
        "--out",
        str(path),
        *plan["settings"],
        *plan["options"][arm],
    ]
    check = [sys.executable, "-B", pins["helper"], str(path), "--larch3", pins["exe"]]
    return path, cmd, check


def execute(folder, plan, job):
    path, cmd, check = run(folder, plan, job)
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        _, stats = invoke(cmd, (0, 3))
        save(path / "solve.json", stats)
        save(path / "argv.json", cmd)
    if not (path / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(path / "check.json", stats)
        save(path / "replay.json", json.loads(data))
    receipt(folder, plan, *job)
    return job


def receipt(folder, plan, case, arm):
    path, cmd, check = run(folder, plan, (case, arm))
    solve, replay = (read(path / name) for name in ("solve.json", "check.json"))
    if (
        read(path / "argv.json") != cmd
        or solve["argv"] != cmd
        or replay["argv"][1:] != check[1:]
        or solve["returncode"] not in (0, 3)
        or replay["returncode"]
    ):
        raise ValueError(f"unmatched command {path}")
    r = read(path / "RESULT.json")
    proof = read(path / "replay.json")
    events = [
        json.loads(line) for line in (path / "LEDGER.jsonl").read_text().splitlines()
    ]
    if (
        r["pending"]
        or r["searches"] != 4
        or r["stop"] != "round_limit"
        or any(
            proof[k] != r[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "status",
                "globally_optimal",
                "observations_sha256",
                "reference_sha256",
                "grammar",
            )
        )
        or any(
            proof["best_checked"][k] != r["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        )
        or proof["proofs"] != len(r["proofs"])
        or len(proof["evidence"]) != proof["proofs"]
    ):
        raise ValueError(f"unmatched replay {path}")
    for e, p in zip(
        (e for e in events if e["event"] == "proof" and e["verified"]),
        proof["evidence"],
        strict=True,
    ):
        if any(e[k] != p[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")):
            raise ValueError(f"evidence {path}")
    settings = r["settings"]
    args = iter([*plan["settings"], *plan["options"][arm]])
    for key in args:
        token = (
            "True"
            if key in ("--access-screen", "--access-request-only", "--proof-reserve")
            else next(args)
        )
        expected = True if token == "True" else int(token) if token.isdigit() else token
        if settings[key[2:].replace("-", "_")] != expected:
            raise ValueError((path, key))
    charge(path, r, events)
    return r, events, solve, replay


def route(path, r, events):
    balance = CAP
    route = -1
    calls = novelty = buys = explorations = 0
    gate = {}
    settings = r["settings"]
    charges = {**CHARGES, "access_gate": "access_gate"}
    for e in events:
        k = e["event"]
        if k not in charges:
            continue
        if k == "route":
            route += 1
            if e["id"] != route or e["budget"] != balance:
                raise ValueError((path, e))
        elif k == "access_gate":
            if (
                gate
                or calls
                or route
                or e["round"]
                or e["route"]
                or e["request"]
                or e["id"]
                or e["mode"] != settings.get("access_gate")
                or e["allowance"] != min(ACCESS_WORK, balance)
                or e["work"] > e["allowance"]
                or e["remaining"] != balance - e["work"]
                or not 0 <= e["draw"] < 1000000
            ):
                raise ValueError((path, "gate timing", e))
            expected = (
                mix(
                    int(r["observations_sha256"][:16], 16)
                    ^ settings["seed"]
                    ^ mix(e["request"] + 1)
                )
                % 1_000_000
            )
            if e["draw"] != expected:
                raise ValueError((path, "seeded gate draw", expected, e))
            passes = e["novel"] and bool(e["new_roots"] or e["opportunities"])
            if e["mode"] == "transfer":
                passes = passes and e["lost"] >= max(1, e["opportunities"])
            sample = (
                e["complete"]
                and not passes
                and expected < settings.get("access_explore", 0)
            )
            purchase = e["work"] < e["allowance"] and (
                not e["complete"] or passes or sample
            )
            if sample != e["explore"] or purchase != e["buy"]:
                raise ValueError((path, "gate policy", e))
            gate = e
            buys = int(e["buy"])
            explorations = int(purchase and sample)
        elif k == "access":
            calls += 1
            if (
                route
                or e["stage"] != "request"
                or not e["screened"]
                or e["prior"]
                or e["mode"] != "single"
                or ("access_gate" in settings and not buys)
                or e["allowance"] != min(ACCESS_WORK - gate.get("work", 0), balance)
                or e["work"] > e["allowance"]
                or calls > 1
            ):
                raise ValueError((path, e))
            if (
                e["complete"]
                and e["curve"] != read(path / e["trace"])["envelope"]["curve"]
            ):
                raise ValueError((path, e))
            if e["eligible"] and not (
                e["verified"]
                and e["complete"]
                and e["curve"][1] == e["total"] < e["incumbent"]
            ):
                raise ValueError((path, e))
        elif e["route"] != route or e["allowance"] != balance:
            raise ValueError((path, e))
        if k == "exchange":
            novelty += e.get("novelty_work", 0)
            if e.get("novelty_work", 0) > e["work"]:
                raise ValueError((path, "novelty charge", e))
        if not 0 <= e["work"] <= balance:
            raise ValueError((path, e))
        balance -= e["work"]
    if (
        balance != r["route_remaining"]
        or r["route_work"] != CAP - balance
        or r["routes"] != 1 + route
        or r.get("access_calls", 0) != calls
        or (gate and buys != calls)
        or r.get("novelty_work", 0) != novelty
        or r.get("access_gates", 0) != int(bool(gate))
        or r.get("access_buys", 0) != buys
        or r.get("access_explorations", 0) != explorations
        or any(
            sum(e["work"] for e in events if e["event"] == k) != r.get(v + "_work", 0)
            for k, v in charges.items()
        )
    ):
        raise ValueError(f"route accounting {path}")


def charge(path, r, events):
    route(path, r, events)
    settings = r["settings"]
    reserve = True
    if bool(settings.get("proof_reserve")) != reserve:
        raise ValueError(f"unmatched reserve option {path}")
    production = verification = high = calls = skips = deferrals = finals = 0
    for e in events:
        kind = e["event"]
        if kind not in ("proof", "proof_skip", "proof_defer"):
            continue
        p, v = PROOF - production, VERIFY - verification
        final = e["reason"] == "final"
        hold = reserve and calls and not final
        hp = settings["proof_work"] if hold else 0
        hv = max(1, min(settings["verify_work"], (5 * high + 3) // 4)) if hold else 0
        if not p or not v:
            if kind != "proof_skip" or e["stop"] != (
                "proof_total_work" if not p else "verify_total_work"
            ):
                raise ValueError((path, "skip", e))
            skips += 1
        elif p < 2 * hp or v < 2 * hv:
            if (
                kind != "proof_defer"
                or e["stop"]
                != ("production_reserve" if p < 2 * hp else "verification_reserve")
                or (e["production_reserve"], e["verification_reserve"]) != (hp, hv)
            ):
                raise ValueError((path, "defer", hp, hv, e))
            deferrals += 1
        else:
            if (
                kind != "proof"
                or e.get("production_reserve", 0) != hp
                or e.get("verification_reserve", 0) != hv
                or e["proof_allowance"] != min(settings["proof_work"], p - hp)
                or e["verify_allowance"] != min(settings["verify_work"], v - hv)
                or not 0 <= e["work"] <= e["proof_allowance"]
                or not 0
                <= e["guide_work"]
                <= e["guide_allowance"]
                <= p - hp - e["work"]
                or not 0 <= e["verify_work"] <= e["verify_allowance"]
            ):
                raise ValueError((path, "proof", hp, hv, e))
            if final:
                if (
                    not reserve
                    or not deferrals
                    or finals
                    or e["guided"]
                    or e["guide_work"]
                ):
                    raise ValueError((path, "final proof", e))
                finals += 1
            high = max(high, e["verify_work"])
            calls += 1
            production += e["work"] + e["guide_work"]
            verification += e["verify_work"]
        if (
            e["fresh_proof_work"] != production
            or e["fresh_verify_work"] != verification
        ):
            raise ValueError(f"bad cumulative spend {path}")
    if (
        r["proof_skips"] != skips
        or r.get("proof_deferrals", 0) != deferrals
        or r["fresh_proof_work"] != production
        or r["fresh_verify_work"] != verification
        or r["attempts"] != calls
    ):
        raise ValueError(f"bad lifetime spend {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--prior", type=Path, required=True)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--pilot", action="store_true")
    parser.add_argument("--freeze", action="store_true")
    parser.add_argument("--workers", type=int, default=4)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if not args.freeze and (not args.install or not (folder / "PLAN.json").exists()):
        parser.error("run --freeze before execution")
    plan = freeze(
        folder,
        args.prior.resolve(),
        args.install.resolve() if args.install else None,
        args.pilot,
    )
    if args.freeze:
        print(digest(folder / ("PLAN.json" if args.install else "DESIGN.json")))
        return
    pool = ThreadPoolExecutor(args.workers)
    try:
        # Keep fresh and diagnostic inputs in separate output strata.
        for i, job in enumerate(
            pool.map(
                lambda j: execute(folder, plan, j), jobs(plan["cases"], plan["options"])
            ),
            1,
        ):
            print(i, *job, flush=True)
    finally:
        pool.shutdown(cancel_futures=True)
    freeze(folder, args.prior.resolve(), args.install.resolve(), args.pilot)


if __name__ == "__main__":
    main()
