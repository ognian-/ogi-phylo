"""Submit frozen partner choices to the native shared grammar.

    python3 -B docs/atg/frontier_actions.py ARCHIVE --install INSTALL --cpus 8,9
    python3 -B docs/atg/frontier_actions.py ARCHIVE --check
    python3 -B docs/atg/frontier_actions.py ARCHIVE --install INSTALL --separate --cpus 8,9

Use --pilot for separate commissioning founders. A held run consumes only the
sealed choices for t=2 and the named action interface. It commits the current
prefix, then zero, one or two literal action donors, then the common exogenous
donor. All actions are pinned before launching the first native process.
The controller stages inputs together, so only committed chart values are
used for pre-arrival comparisons. Scores after arrival and after identical
search allowances are reported separately from the independently replayed
all-topology bracket. Repeated actions share an execution within one case.

The --separate sensitivity reuses the same nominations and changes only the
physical submission. It always sends anchor first and then partner, repeating
the first tree for anchor-only. Identical ordered inputs reuse prior runs.
"""

import argparse
import contextlib
import csv
import io
import json
import os
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from pathlib import Path

from directed_oracle import catalog, fields, menu_for, native, parse_tree
from qualify_joint import digest, ledger, read, require, write
from temporal_frozen import invoke

MODELS = ("random", "carry", "direct", "history", "first", "spectral")
SETTINGS = [
    "--unguided",
    "--rounds",
    "2",
    "--slice-jobs",
    "1",
    "--proof-candidates",
    "0",
    "--proof-work",
    "250000",
    "--seconds",
    "120",
    "--search-seconds",
    "16",
    "--seed",
    "788039",
]


def table(path, rows, check=False):
    cols = list(dict.fromkeys(k for r in rows for k in r))
    buffer = io.StringIO()
    writer = csv.DictWriter(buffer, cols, delimiter="\t", lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    if check:
        require(path.read_text() == buffer.getvalue(), "changed table " + path.name)
    else:
        with path.open("x") as f:
            f.write(buffer.getvalue())


def domain(paths):
    """Fingerprint installed and optional contacts, keeping named partitions."""
    with contextlib.redirect_stdout(io.StringIO()):
        edges, tokens = catalog(menu_for(paths))
    return {k: d for k, (mark, d) in edges.items() if mark is None}, set(
        tokens.values()
    )


def pending(case, prefix, pilot, choices):
    import frontier_trials as gen

    # All nominations use the current catalog. No exogenous menu is consulted.
    _, open_now = domain(prefix)
    names = {k: tuple(v) for k, v in gen.lineage(case).items() if tuple(v) in open_now}
    require(
        len(names) == len(set(names.values())) >= 2, "ambiguous or empty action catalog"
    )
    if pilot:
        a, b = sorted(names)[:2]
        arms = {"pilot": (a, b, False)}
    else:
        arms = {}
        for model in MODELS:
            r = choices[case, model]
            a, b = r["anchor"], r["partner"]
            override = b not in names or b == a
            if override:
                b = r["fallback_partner"]
            require(a in names and b in names and a != b, "unavailable frozen fallback")
            arms[model] = a, b, override
        require(
            len({x for x, _, _ in arms.values()}) == 1,
            "anchor changed between policies",
        )
    for model, (x, y, override) in {
        "hold": (None, None, False),
        "anchor": (a, None, False),
        **arms,
    }.items():
        contacts = [n for n in (x, y) if n is not None]
        yield {
            "case": case,
            "arm": model,
            "fallback": override,
            "contacts": contacts,
            "tokens": [names[n] for n in contacts],
        }


def prepare(archive, out, install, pilot):
    import frontier_trials as gen

    out.mkdir(exist_ok=False)
    shutil.copyfile(Path(__file__), out / "driver.py")
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    pins = {}

    def pin(path):
        pins[str(path)] = digest(path)
        return str(path)

    choices = {}
    if not pilot:
        path = archive / "geometry/choices.tsv"
        freeze = archive / "geometry/freeze.json"
        require(read(freeze)["choices_sha256"] == digest(path), "choices seal")
        for f in (freeze, path):
            pin(f)
            shutil.copyfile(f, out / f.name)
        with path.open() as stream:
            for r in csv.DictReader(stream, delimiter="\t"):
                if int(r["t"]) == 2 and r["model"] in MODELS:
                    key = r["case"], r["model"]
                    require(key not in choices, "duplicate proposal")
                    choices[key] = r
    cases = (
        [f"pilot-{i:03d}" for i in range(2)]
        if pilot
        else [f"test-{i:03d}" for i in range(80)]
    )
    nominations = []
    jobs = {}
    for case in cases:
        current = gen.inputs(case, 2)
        base = archive / "temporal/native" / case
        prefix = [base / f"{i}.pb" for i in current]
        for r in pending(case, prefix, pilot, choices):
            key = next(
                (
                    k
                    for k, j in jobs.items()
                    if j["case"] == case and j["contacts"] == r["contacts"]
                ),
                None,
            )
            if key is None:
                key = case + "/" + r["arm"]
                dest = out / "inputs" / key
                dest.mkdir(parents=True)
                files = (
                    gen.action(case, 2, r["contacts"], dest) if r["contacts"] else []
                )
                require(
                    len(files) <= len(r["contacts"])
                    and bool(files) == bool(r["contacts"]),
                    "wrong donor count",
                )
                jobs[key] = {
                    "case": case,
                    "contacts": r["contacts"],
                    "tokens": r["tokens"],
                    "prefix": [pin(p) for p in prefix],
                    "actions": [pin(p) for p in files],
                }
            nominations.append({**r, "job": key})
    # Seal the donor set first, then attach the common continuation.
    write(out / "nominations.json", nominations)
    pin(out / "nominations.json")
    for job in jobs.values():
        case = job["case"]
        current, future = gen.inputs(case, 2), gen.inputs(case, 3)
        require(future == [*current, 4], "unexpected exogenous schedule")
        job["next"] = pin(archive / "temporal/native" / case / "4.pb")
        require(len(job["prefix"]) + len(job["actions"]) <= 6, "native donor limit")
    plan = {
        "exe": pin(exe),
        "helper": pin(helper),
        "pilot": pilot,
        "settings": SETTINGS,
        "generator": pin(Path(gen.__file__)),
        "driver": digest(Path(__file__)),
        "jobs": jobs,
        "pins": pins,
    }
    write(out / "PLAN.json", plan)
    return plan


def split_plan(archive, out, install):
    """Keep proposals frozen. Change physical packing only."""
    import frontier_trials as gen

    base = archive / "interventions"
    original = read(base / "PLAN.json")
    require(
        original["settings"] == SETTINGS
        and install / "bin/larch3" == Path(original["exe"]),
        "changed controls",
    )
    plan = {**original, "jobs": {}, "separate": True, "driver": digest(Path(__file__))}
    pins = plan["pins"]
    for path, pin in pins.items():
        require(digest(Path(path)) == pin, "source changed")
    out.mkdir(exist_ok=False)
    shutil.copyfile(Path(__file__), out / "driver.py")
    shutil.copyfile(base / "nominations.json", out / "nominations.json")
    for path in (base / "PLAN.json", out / "nominations.json"):
        pins[str(path)] = digest(path)
    for key, job in original["jobs"].items():
        files = []
        for i, name in enumerate(job["contacts"]):
            (path,) = gen.action(job["case"], 2, [name], out / "inputs" / key / str(i))
            pins[str(path)] = digest(path)
            files.append(str(path))
        if len(files) == 1:
            files *= 2
        reuse = [pins[p] for p in job["actions"]] == [pins[p] for p in files]
        plan["jobs"][key] = {
            **job,
            "actions": job["actions"] if reuse else files,
            "reuse": reuse,
        }
    write(out / "PLAN.json", plan)
    return plan


def command(folder, plan, job):
    source, *others = job["prefix"]
    cmd = [
        plan["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--out",
        folder / "run",
        *plan["settings"],
    ]
    for f in [*others, *job["actions"], job["next"]]:
        cmd += ["--donor", f]
    return cmd


def execute(out, plan, cpus):
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(cpus) == len(set(cpus)) > 0,
        "cpu list",
    )
    tasks = [(k, j) for k, j in plan["jobs"].items() if not j.get("reuse")]

    def lane(i):
        for key, job in tasks[i :: len(cpus)]:
            folder = out / "runs" / key
            folder.mkdir(parents=True)
            try:
                invoke(folder, command(folder, plan, job), cpus[i], "solve", (0, 3))
                invoke(
                    folder,
                    [
                        sys.executable,
                        "-B",
                        plan["helper"],
                        folder / "run",
                        "--larch3",
                        plan["exe"],
                    ],
                    cpus[i],
                    "check",
                    (0,),
                )
            except (AssertionError, OSError, RuntimeError, ValueError) as exc:
                write(folder / "failure.json", {"reason": str(exc)})
            print(key, flush=True)

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, range(len(cpus))))


def inspect(out, plan, key, job):
    folder = out / "runs" / key
    run = folder / "run"
    solve, check = read(folder / "solve.json"), read(folder / "check.json")
    require(
        solve["returncode"] in (0, 3) and not check["returncode"],
        "controller or replay failed",
    )
    cmd = list(map(str, command(folder, plan, job)))
    require(solve["argv"][-len(cmd) :] == cmd, "solver command changed")
    result, proof = read(run / "RESULT.json"), read(folder / "check.stdout")
    fields(
        proof,
        {
            k: result[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "grammar",
                "observations_sha256",
                "reference_sha256",
                "globally_optimal",
            )
        },
        "replay mismatch",
    )
    best = result["best_checked"]
    fields(
        proof["best_checked"],
        {
            "file_sha256": digest(run / "witness.pb"),
            **{k: best[k] for k in ("TOTAL", "actual_UA", "literal_sha256")},
        },
        "checked literal",
    )
    leaves, _, _, score, ua = parse_tree(native(run / "witness.pb"), literal=True)
    source = native(Path(job["prefix"][0]))
    require(
        (score, ua) == (best["TOTAL"], best["actual_UA"])
        and leaves == parse_tree(source, literal=True)[0],
        "literal or leaves changed",
    )
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    donors = [*job["prefix"][1:], *job["actions"], job["next"]]
    require(
        not result["pending"]
        and not result["deferred_donors"]
        and [e["donor"] for e in commits if e["reason"] == "donor"]
        == list(range(1, len(donors) + 1)),
        "admission sequence",
    )
    require(
        all(e["reason"] in ("bootstrap", "donor", "search") for e in commits),
        "unexpected policy",
    )
    require(proof["grammar_commits"] == len(commits), "unreplayed commit")
    require(digest(run / "source.pb") == plan["pins"][job["prefix"][0]], "founder pin")
    for i, f in enumerate(donors):
        require(digest(run / f"donor-{i:06d}.pb") == plan["pins"][f], "donor pin")
    start = len(job["prefix"]) - 1
    before = commits[start]
    submitted = commits[start + 1 : len(donors)]
    applied = commits[len(donors) - 1]
    arrival = commits[len(donors)]

    def snap(e):
        p = run / e["snapshot"] / "source.pb"
        require(digest(p) == e["source_sha256"], "snapshot pin")
        return p

    def commit(e):
        with contextlib.redirect_stdout(io.StringIO()):
            menu = menu_for([snap(e)])
            physical = menu.u.chart("stored")[0]
            require(physical == e["total"], "physical committed price")
            edges, tokens = catalog(menu)
            return {k: d for k, (m, d) in edges.items() if m is None}, set(
                tokens.values()
            )

    base, missing = commit(before)
    active, _ = commit(applied)
    later, _ = commit(arrival)
    require(active.keys() <= later.keys(), "installed contact lost")
    expected = set(map(tuple, job["tokens"]))
    require(expected <= missing, "unknown action edge")
    added = active.keys() - base.keys()
    require(
        base.keys() <= active.keys() and added <= expected, "extraneous action edge"
    )
    require(all(base[k] == active[k] for k in base), "contact identity collision")
    require(
        before["total"] >= applied["total"] >= arrival["total"] >= score,
        "lost admitted option",
    )
    searches = [e for e in events if e["event"] == "search"]
    require(
        len(searches) == result["searches"] <= 2
        and not any(e["guided"] for e in searches),
        "search settings",
    )
    if searches:
        require(searches[0]["start_total"] == arrival["total"], "wrong continuation")
    proofs = [e for e in events if e["event"] == "proof"]
    require(
        len([e for e in proofs if e["verified"]]) == proof["proofs"], "proof counts"
    )
    return {
        "ok": 1,
        "donors": len(submitted),
        "accepted": sum(e["accepted"] for e in submitted),
        "installed": len(added),
        "complete": int(added == expected),
        "next_accepted": int(arrival["accepted"]),
        "prefix_sha": before["source_sha256"],
        "prefix": before["total"],
        "action": applied["total"],
        "arrival": arrival["total"],
        "action_gain": before["total"] - applied["total"],
        "next_gain": applied["total"] - arrival["total"],
        "searches": len(searches),
        "search1": searches[0]["total"] if searches else None,
        "literal": score,
        "ua": ua,
        "floor": proof["lower_bound"],
        "upper": proof["upper_bound"],
        "gap": proof["gap"],
        "proofs": proof["proofs"],
        "jobs": commits[-1]["jobs"],
        "profile_work": result["profile_work"],
        "proof_work": sum(p["work"] + p["guide_work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
        "chart_work": commits[-1]["chart_work"],
        "membership_work": commits[-1]["membership_work"],
        "producer_work": commits[-1]["producer_work"],
        "wall_ns": result["wall_ns"],
        "solve_cpu": solve["cpu_s"],
        "check_cpu": check["cpu_s"],
    }


def folded(stage, contacts):
    """Price a previously sealed bundle after folding equal parent partitions."""
    ids = sorted(
        stage["contacts"].index(x) for x in contacts if x not in stage["installed"]
    )
    if len(ids) == 2:
        return next(v for i, j, v in stage["pairs"] if [i, j] == ids)
    return stage["single"][ids[0]] if ids else stage["B"]


def grade(job):
    out, key, plan, stages = job
    j = plan["jobs"][key]
    if j.get("reuse"):
        out = out.parent / "interventions"
    folder = out / "runs" / key
    if (folder / "failure.json").exists():
        return key, {"ok": 0, "error": read(folder / "failure.json")["reason"]}
    row = inspect(out, plan, key, j)
    if "reuse" in j:
        row["reuse"] = int(j["reuse"])
        if j["contacts"]:
            events = [e for e in ledger(folder / "run") if e["event"] == "commit"]
            first = events[len(j["prefix"])]
            require(
                first["accepted"] and first["total"] >= row["action"],
                "anchor admission",
            )
            row["anchor_sha"] = first["source_sha256"]
            row["anchor_price"] = first["total"]
    for k, i, contacts in (
        ("prefix", 2, ()),
        ("action", 2, j["contacts"]),
        ("arrival", 3, j["contacts"]),
    ):
        p = folded(stages[i], contacts)
        require(p <= row[k], "folded optimum above physical chart")
        row["folded_" + k] = p
        row[k + "_slack"] = row[k] - p
    return key, row


def summarize(rows):
    by_arm = {}
    for row in rows:
        by_arm.setdefault(row["arm"], {})[row["case"]] = row
    for name, current in by_arm.items():
        for base in ("hold", "anchor", "random", "carry", "direct", "first", "history"):
            if base not in by_arm or name == base:
                continue
            for subgroup in ("all", "retired", "nested"):
                pairs = [
                    (r, by_arm[base][c])
                    for c, r in current.items()
                    if subgroup in ("all", r["lineage"])
                ]
                good = [(a, b) for a, b in pairs if a["ok"] and b["ok"]]
                if not pairs:
                    continue
                out = {
                    "arm": name,
                    "base": base,
                    "lineage": subgroup,
                    "n": len(pairs),
                    "checked": len(good),
                    "different": sum(a["job"] != b["job"] for a, b in pairs),
                }
                for k in (
                    "folded_action",
                    "action",
                    "folded_arrival",
                    "arrival",
                    "literal",
                    "upper",
                    "gap",
                ):
                    effect = [b[k] - a[k] for a, b in good]
                    out[k + "_saved"] = sum(effect)
                    out[k + "_wins"] = sum(x > 0 for x in effect)
                    out[k + "_losses"] = sum(x < 0 for x in effect)
                yield out


def report(archive, out, plan, workers, check=False):
    for name, pin in plan["pins"].items():
        require(digest(Path(name)) == pin, "changed pin " + name)
    require(digest(out / "driver.py") == plan["driver"], "driver pin")
    truth = archive / "temporal" / ("pilot.jsonl" if plan["pilot"] else "test.jsonl")
    stages = {
        r["case"]: r["stages"] for r in map(json.loads, truth.read_text().splitlines())
    }
    jobs = [
        (
            out,
            k,
            {
                "pins": plan["pins"],
                "exe": plan["exe"],
                "settings": plan["settings"],
                "jobs": {k: j},
            },
            stages[j["case"]],
        )
        for k, j in plan["jobs"].items()
    ]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        results = dict(pool.map(grade, jobs, chunksize=4))
    rows = []
    prefix = {}
    for r in read(out / "nominations.json"):
        case, key = r["case"], r["job"]
        v = results[key]
        if v["ok"]:
            require(
                v["prefix_sha"] == prefix.setdefault(case, v["prefix_sha"]),
                "prefix mismatch",
            )
        rows.append(
            {
                "case": case,
                "arm": r["arm"],
                "job": key,
                "lineage": "retired" if int(case[-1]) % 2 else "nested",
                "contacts": ",".join(r["contacts"]),
                "fallback": int(r["fallback"]),
                **v,
            }
        )
    if plan.get("separate"):
        with (archive / "interventions/runs.tsv").open() as f:
            primary = {
                (r["case"], r["arm"]): r for r in csv.DictReader(f, delimiter="\t")
            }
        for r in rows:
            if not r["ok"]:
                continue
            base = primary[r["case"], r["arm"]]
            require(
                r["contacts"] == base["contacts"]
                and r["prefix_sha"] == base["prefix_sha"],
                "proposal drift",
            )
            for k in ("action", "arrival", "literal", "gap"):
                r[k + "_packing_saved"] = int(base[k]) - r[k]
        anchor = {r["case"]: r for r in rows if r["ok"] and r["arm"] == "anchor"}
        for r in rows:
            if r["ok"] and r["arm"] != "hold" and r["case"] in anchor:
                a = anchor[r["case"]]
                require(
                    r["donors"] == 2
                    and a["anchor_sha"] == r["anchor_sha"]
                    and a["action"] == a["anchor_price"],
                    "matched anchor",
                )
    table(out / "runs.tsv", rows, check)
    contrasts = list(summarize(rows))
    old = read(out / "SUMMARY.json") if check else None
    if old and "reused" not in old:
        # Original packed study predates the carry comparator column group.
        contrasts = [r for r in contrasts if r["base"] != "carry"]
    table(out / "contrasts.tsv", contrasts, check)
    summary = []
    for arm in dict.fromkeys(r["arm"] for r in rows):
        block = [r for r in rows if r["arm"] == arm]
        good = [r for r in block if r["ok"]]
        summary.append(
            {
                "arm": arm,
                "n": len(block),
                "checked": len(good),
                "fold_gap_t2": sum(r["action_slack"] > 0 for r in good),
                "fold_gap_t3": sum(r["arrival_slack"] > 0 for r in good),
                **{
                    k: sum(r[k] for r in good)
                    for k in (
                        "fallback",
                        "donors",
                        "accepted",
                        "installed",
                        "complete",
                        "next_accepted",
                        "prefix",
                        "action",
                        "arrival",
                        "literal",
                        "upper",
                        "floor",
                        "gap",
                        "folded_action",
                        "folded_arrival",
                        "searches",
                        "wall_ns",
                        "proof_work",
                        "verify_work",
                    )
                },
            }
        )
    table(out / "totals.tsv", summary, check)
    report = {
        "driver": digest(Path(__file__)),
        "truth": digest(truth),
        "plan": digest(out / "PLAN.json"),
        "arms": len(rows),
        "physical_runs": len(results),
        "reused": sum(j.get("reuse", False) for j in plan["jobs"].values()),
        "failures": sum(not r["ok"] for r in results.values()),
        "replayed_proofs": sum(r.get("proofs", 0) for r in results.values()),
        "pins": {
            f: digest(out / f) for f in ("runs.tsv", "contrasts.tsv", "totals.tsv")
        },
    }
    if check:
        fields(report, {k: v for k, v in old.items() if k != "driver"}, "audit summary")
    else:
        write(out / "SUMMARY.json", report)
    print(report)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--pilot", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--separate", action="store_true")
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    archive = args.archive.resolve()
    out = archive / ("pilot-actions" if args.pilot else "interventions")
    if args.separate:
        require(not args.pilot, "--separate requires the frozen held run")
        out = archive / "interventions-split"
    cpus = list(map(int, args.cpus.split(",")))
    os.sched_setaffinity(0, cpus)
    if args.check:
        plan = read(out / "PLAN.json")
    else:
        require(args.install, "need --install for launch")
        plan = (
            split_plan(archive, out, args.install.resolve())
            if args.separate
            else prepare(archive, out, args.install.resolve(), args.pilot)
        )
        execute(out, plan, cpus)
    report(archive, out, plan, len(cpus), args.check)


if __name__ == "__main__":
    main()
