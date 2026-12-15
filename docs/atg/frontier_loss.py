"""Fresh replication comparing a lost-site threshold against structural transfer.

python3 -B docs/atg/frontier_loss.py FOLDER --gate PRIMARY --freeze
python3 -B docs/atg/frontier_loss.py FOLDER --gate PRIMARY --install INSTALL --freeze
python3 -B docs/atg/frontier_loss.py FOLDER --gate PRIMARY --install INSTALL --workers 6
python3 -B docs/atg/frontier_loss.py FOLDER --gate PRIMARY --install INSTALL --report

Each arm receives the same lifetime allowances. Pricing cost includes capture
inside exchange plus the access gate and quote. Compute recall only against
completed always calls on the matched post-request grammar and literal.
"""

import argparse
import json
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path

import frontier_gate as g
import frontier_gate_report as audit
from directed_report import write
from expand_generated import native
from frontier_gate import digest, read, save

OFFSET = 2_851_679


def freeze(folder, primary, install=None):
    old = read(primary / "PLAN.json")
    cases = [f"loss{k}-{i:03d}" for i in range(30) for k in (5, 7)]
    options = {k: old["options"][k] for k in ("always", "transfer")}
    options["loss"] = [*options["always"], "--access-gate", "loss"]
    design = folder / "DESIGN.json"
    if not design.exists():
        for i, case in enumerate(cases):
            g.generate(folder / "inputs" / case, OFFSET + i // 2, i % 2 == 1)
    pins = {
        f"inputs/{case}/{k}.pb": digest(folder / "inputs" / case / f"{k}.pb")
        for case in cases
        for k in range(3)
    }
    if len(set(pins.values())) != 180 or set(pins.values()) & set(old["pins"].values()):
        raise ValueError("unmatched or repeated input")
    spec = {
        "settings": old["settings"],
        "cases": cases,
        "options": options,
        "offset": OFFSET,
        "first": g.FIRST + OFFSET,
        "augment": g.AUGMENT + OFFSET,
        "pins": pins,
        "prior": digest(primary / "PLAN.json"),
        "rules": {
            **old["rules"],
            "explore": "disabled",
            "loss": "lost >= 4, no structural check or capture",
        },
        "primary": {
            **old["primary"],
            "arm": "loss",
            "reference": "transfer",
            "label": "eligible post-request singleton under always",
            "secondary": "loss and transfer vs always",
        },
        "sources": {
            name: digest(Path(__file__).with_name(name))
            for name in (*old["sources"], "frontier_gate.py", "frontier_gate_report.py")
        },
    }
    if not design.exists():
        save(design, spec)
    if read(design) != spec:
        raise ValueError("changed preregistered inputs")
    if install is not None:
        spec.update(
            design=digest(design),
            tools=g.tools(install),
            runner=sha256(
                Path(__file__).read_bytes().split(b"\n# Analysis begins")[0]
            ).hexdigest(),
        )
        plan = folder / "PLAN.json"
        if not plan.exists():
            save(plan, spec)
        if read(plan) != spec:
            raise ValueError("changed plan")
    return spec


def execute(folder, plan, job):
    path, cmd, check = g.run(folder, plan, job)
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        _, stats = g.invoke(cmd, (0, 3))
        save(path / "solve.json", stats)
        save(path / "argv.json", cmd)
    if not (path / "replay.json").exists():
        data, stats = g.invoke(check, (0,))
        save(path / "check.json", stats)
        save(path / "replay.json", json.loads(data))
    return job


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--gate", type=Path, required=True)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--workers", type=int, default=6)
    parser.add_argument("--freeze", action="store_true")
    parser.add_argument("--report", action="store_true")
    args = parser.parse_args()
    folder = args.folder.resolve()
    if not args.freeze and (not args.install or not (folder / "PLAN.json").exists()):
        parser.error("freeze with install before execution")
    install = args.install.resolve() if args.install else None
    plan = freeze(folder, args.gate.resolve(), install)
    if args.freeze:
        print(digest(folder / ("PLAN.json" if install else "DESIGN.json")))
        return
    if not args.report:
        with ThreadPoolExecutor(args.workers) as pool:
            jobs = g.jobs(plan["cases"], plan["options"])
            for i, job in enumerate(
                pool.map(lambda j: execute(folder, plan, j), jobs), 1
            ):
                print(i, *job, flush=True)
        freeze(folder, args.gate.resolve(), install)
    report(folder, plan)


# Analysis begins


def loss_checks(path, plan, case):
    _, cmd, check = g.run(path.parents[2], plan, (case, path.name))
    result = read(path / "RESULT.json")
    proof = read(path / "replay.json")
    ev = list(map(json.loads, (path / "LEDGER.jsonl").read_text().splitlines()))
    solve, replay = read(path / "solve.json"), read(path / "check.json")

    def require(ok, label):
        if not ok:
            raise ValueError((path, label))

    require(
        read(path / "argv.json") == solve["argv"] == cmd
        and replay["argv"][1:] == check[1:]
        and solve["returncode"] in (0, 3)
        and not replay["returncode"],
        "command",
    )
    require(
        (
            (result["searches"] == 4 and result["stop"] == "round_limit")
            or (
                result["stop"] == "optimum"
                and result["globally_optimal"]
                and not result["gap"]
            )
        )
        and not result["pending"],
        "trajectory",
    )
    for k in (
        "lower_bound",
        "upper_bound",
        "gap",
        "status",
        "globally_optimal",
        "grammar",
        "observations_sha256",
        "reference_sha256",
    ):
        require(proof[k] == result[k], k)
    for k in ("TOTAL", "actual_UA", "literal_sha256"):
        require(proof["best_checked"][k] == result["best_checked"][k], k)
    require(
        proof["proofs"] == len(result["proofs"]) == len(proof["evidence"]), "proofs"
    )
    for a, b in zip(
        (e for e in ev if e["event"] == "proof" and e["verified"]),
        proof["evidence"],
        strict=True,
    ):
        require(
            all(
                a[k] == b[k] for k in ("dir", "snapshot", "lower_bound", "upper_bound")
            ),
            "evidence",
        )
    if result["stop"] == "optimum" and not result["searches"]:
        require(
            not result.get("access_gates", 0) and not result.get("access_calls", 0),
            "terminal",
        )
        g.charge(path, result, ev)
        return result, ev, solve, replay
    settings = result["settings"]
    require(
        settings["access_gate"] == "loss"
        and settings["proof_reserve"]
        and settings["access_screen"]
        and settings["access_request_only"]
        and not settings["access_explore"],
        "settings",
    )
    costs = {**g.CHARGES, "access_gate": "access_gate"}
    balance = g.CAP
    route = -1
    production = verification = 0
    gate = {}
    for e in ev:
        k = e["event"]
        if k == "proof":
            production += e["work"] + e["guide_work"]
            verification += e["verify_work"]
            require(
                production == e["fresh_proof_work"] <= g.PROOF
                and verification == e["fresh_verify_work"] <= g.VERIFY,
                "proof caps",
            )
        if k not in costs:
            continue
        if k == "route":
            route += 1
            require(e["id"] == route and e["budget"] == balance, "decision")
        elif k == "access_gate":
            gate = e
            require(
                e["complete"]
                and e["mode"] == "loss"
                and not any(
                    e[x]
                    for x in (
                        "round",
                        "route",
                        "request",
                        "id",
                        "new_rules",
                        "new_roots",
                        "opportunities",
                        "novel",
                        "explore",
                    )
                ),
                "loss",
            )
            require(
                e["allowance"] == min(g.ACCESS_WORK, balance)
                and e["work"] == e["profile_work"] + 12
                and e["remaining"] == balance - e["work"],
                "gate work",
            )
            require(
                e["buy"] == (e["lost"] >= 4 and e["work"] < e["allowance"]), "threshold"
            )
        elif k == "access":
            require(
                gate["buy"]
                and not route
                and e["mode"] == "single"
                and e["screened"]
                and e["stage"] == "request"
                and e["allowance"] == min(g.ACCESS_WORK - gate["work"], balance),
                "quote",
            )
            require(
                not e["eligible"]
                or e["verified"]
                and e["curve"][1] == e["total"] < e["incumbent"],
                "eligibility",
            )
        else:
            require(
                e["route"] == route
                and e["allowance"] == balance
                and not e.get("novelty_work"),
                "allowance",
            )
        require(0 <= e["work"] <= balance, "balance")
        balance -= e["work"]
    require(
        production == result["fresh_proof_work"]
        and verification == result["fresh_verify_work"],
        "fresh work",
    )
    require(
        gate
        and result["access_gates"] == 1
        and result["access_buys"] == result["access_calls"] == int(gate["buy"])
        and result["novelty_work"] == 0,
        "capture",
    )
    require(
        result["route_work"] == g.CAP - balance
        and result["route_remaining"] == balance,
        "route work",
    )
    for k, v in costs.items():
        require(
            sum(e["work"] for e in ev if e["event"] == k) == result.get(v + "_work", 0),
            k,
        )
    profiles = {e["index"]: e for e in ev if e["event"] == "profile"}

    def sites(i):
        tree = native(
            path
            / Path(profiles[i]["file"]).relative_to(Path(profiles[0]["file"]).parent)
        )
        counts = Counter(j for _, _, _, edits in tree.edges for j, _ in edits)
        require(
            len(tree.reference) == gate["profile_work"]
            and sum(counts.values()) == profiles[i]["total"],
            "site counts",
        )
        return counts

    before, after = sites(gate["prior_candidate"]), sites(gate["candidate"])
    require(
        sum((before - after).values()) == gate["gained"]
        and sum((after - before).values()) == gate["lost"],
        "transfer",
    )
    return result, ev, solve, replay


def collect(folder, plan, c, a):
    path = folder / "runs" / c / a
    if a == "loss" or read(path / "RESULT.json")["stop"] == "optimum":
        r, ev, solve, replay = loss_checks(path, plan, c)
    else:
        r, ev, solve, replay = g.receipt(folder, plan, c, a)

    def first(k, **filters):
        return next(
            (
                e
                for e in ev
                if e["event"] == k and all(e.get(f) == v for f, v in filters.items())
            ),
            {},
        )

    initial = first("commit", snapshot=first("route")["snapshot"])
    req = first("request", route=0)
    snapshot = first("commit", reason="request", request=0)
    post = first("commit", reason="post_request")
    gate = first("access_gate")
    quote = first("access")
    if (
        a == "transfer"
        and r["searches"]
        and not audit.verify_gate(
            path,
            gate,
            {e["index"]: e for e in ev if e["event"] == "profile"},
            first("exchange"),
            req,
        )
    ):
        raise ValueError((path, "missing transfer"))
    if (
        bool(quote.get("eligible")) != bool(post)
        or post
        and post["total"] > quote["total"]
    ):
        raise ValueError((path, "admission"))
    cost = r.get("novelty_work", 0) + gate.get("work", 0)
    price = quote.get("work", 0)
    return {
        "cohort": "fresh",
        "family": c.split("-")[0],
        "case": c,
        "arm": a,
        "observation": r["observations_sha256"],
        "initial_source": initial["source_sha256"],
        "initial_tree": initial["witness_sha256"],
        "incumbent": first("route")["incumbent"],
        "request": req.get("total"),
        "request_cut": req.get("cut"),
        "request_tree": snapshot.get("witness_sha256"),
        "request_source": snapshot.get("source_sha256"),
        "committed": int(snapshot.get("accepted", False)),
        "lost": gate.get("lost"),
        "gained": gate.get("gained"),
        "opportunities": gate.get("opportunities"),
        "called": int(bool(quote)),
        "complete": int(quote.get("complete", False)),
        "curve": quote.get("curve"),
        "quote": quote.get("total"),
        "eligible": int(quote.get("eligible", False)),
        "accepted": int(post.get("accepted", False)),
        "realized_gain": quote["incumbent"] - post["total"]
        if post.get("accepted")
        else 0,
        "gate_work": cost,
        "access_work": price,
        "combined_work": price + cost,
        "work": r["route_work"],
        "proof_work": r["fresh_proof_work"],
        "verify_work": r["fresh_verify_work"],
        "proofs": len(r["proofs"]),
        "searches": r["searches"],
        "search_start": first("search").get("start_total", r["best_checked"]["TOTAL"]),
        "search_1": first("search").get("total", r["best_checked"]["TOTAL"]),
        "total": r["best_checked"]["TOTAL"],
        "upper": r["upper_bound"],
        "floor": r["lower_bound"],
        "gap": r["gap"],
        "lag": r["upper_bound"] - r["best_checked"]["TOTAL"],
        "source": r["grammar"]["source_sha256"],
        "literal": r["best_checked"]["literal_sha256"],
        "solve_cpu": solve["cpu_s"],
        "replay_cpu": replay["cpu_s"],
        "peak_rss": solve["rss_kib"],
    }


def report(folder, plan):
    rows, summary, contrasts = [], [], []
    data = {
        a: [collect(folder, plan, c, a) for c in plan["cases"]] for a in plan["options"]
    }
    for group in zip(*data.values(), strict=True):
        control, transfer, loss = group
        if any(
            transfer[k] != loss[k]
            for k in ("request_tree", "request_source", "lost", "gained")
        ):
            raise ValueError(("mismatched gate input", control["case"]))
        for row in group:
            row.update(audit.label(row, control))
            row["different_from_transfer"] = int(row["called"] != transfer["called"])
            rows.append(row)
    if len({r["observation"] for r in rows}) != 60:
        raise ValueError("duplicate observation")
    audit.summarize(data, "fresh", summary, contrasts)
    for name, records in (
        ("runs", rows),
        ("totals", summary),
        ("contrasts", contrasts),
        (
            "targets",
            [
                r
                for r in rows
                if r["targets"]
                or r["misses"]
                or r["unknown"]
                or r["arm"] == "loss"
                and r["different_from_transfer"]
            ],
        ),
    ):
        write(folder / (name + ".tsv"), records)
    receipt = {
        "plan": digest(folder / "PLAN.json"),
        "driver": digest(Path(__file__)),
        "runs": len(rows),
        "founders": len(plan["cases"]),
        "proofs": sum(r["proofs"] for r in rows),
        "searches": sum(r["searches"] for r in rows),
    }
    record = folder / "audit.json"
    if record.exists():
        if read(record) != receipt:
            raise ValueError("changed audit record")
    else:
        save(record, receipt)
    print(json.dumps(receipt))


if __name__ == "__main__":
    main()
