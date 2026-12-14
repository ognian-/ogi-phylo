"""Exercise the native optimizer with no tools or interpreter on its PATH."""

import argparse
import gzip
import json
import os
import subprocess
import tempfile
from pathlib import Path


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def invoke(executable, args, directory, expected, *, timeout=10):
    command = [executable, *args]
    result = subprocess.run(command, cwd=directory, text=True, capture_output=True, check=False,
                            stdin=subprocess.DEVNULL, timeout=timeout,
                            env=os.environ | {"PATH": str(directory / "empty-path")})
    accepted = (expected,) if isinstance(expected, int) else expected
    require(result.returncode in accepted,
            f"{command} gave {result.returncode}, expected {expected}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}")
    return result


def available_cpus():
    try:
        return sorted(os.sched_getaffinity(0))
    except (AttributeError, OSError):
        return []


def set_affinity(cpus):
    try:
        os.sched_setaffinity(0, set(cpus))
    except (AttributeError, OSError):
        return False
    return True


def physical_cpus(limit=4):
    distinct = {}
    for cpu in available_cpus():
        topology = Path(f"/sys/devices/system/cpu/cpu{cpu}/topology")
        try:
            core = (int((topology / "physical_package_id").read_text()),
                    int((topology / "core_id").read_text()))
        except (OSError, ValueError):
            continue
        distinct.setdefault(core, cpu)
    return list(distinct.values())[:limit]


def argument_checks(executable, directory):
    help_result = invoke(executable, ["optimize", "--help"], directory, 0)
    require("--plateau-spr-seconds" in help_result.stdout and "--threads" in help_result.stdout,
            "optimizer CLI help missing")
    switches = ["--sparse-chart", "--adaptive-chart", "--paid-first", "--paired-seeds", "--repair",
                "--path-releases", "--clade-exchange", "--exchange-source",
                "--repair-portfolio", "--wide-releases", "--chain-releases"]
    require(all(flag in help_result.stdout for flag in [*switches, "--repair-loss-rows", "--path-work", "--donor"]),
            "optimizer experiment help missing")
    source = directory / "missing.pb"
    output = directory / "unchecked"
    command = ["optimize", "--source", source, "--out", output]
    for invalid in (["--cpus", "0,2,4"], ["--cpus", "0,2,2,4"], ["--seed", "-1"],
                    ["--threads", "0"], ["--threads", "-1"], ["--threads", "18446744073709551616"],
                    ["--threads", "2", "--threads", "3"], ["--threads", "2", "--cpus", "0,2,4,6"],
                    ["--memory-mib", "1023"], ["--plateau-spr-seconds", "9"],
                    ["--seconds", "18446744073709551616"], ["--out", output],
                    ["--wide-releases", "--chain-releases"], ["--repair-portfolio"],
                    ["--sparse-chart", "--adaptive-chart"], ["--path-releases"], ["--exchange-source"],
                    ["--path-work", "500000000"], ["--repair", "--path-releases", "--path-work", "0"],
                    ["--repair", "--path-releases", "--path-work", "18446744073709551615"],
                    ["--repair", "--path-releases", "--path-work", "3", "--path-work", "4"],
                    ["--donor", source], ["--clade-exchange", "--donor"],
                    ["--clade-exchange", "--donor", source, "--donor", source],
                    ["--clade-exchange", *[v for i in range(7) for v in ("--donor", str(i))]],
                    ["--plateau-spr-seconds", "0"], ["--clade-exchange", "--plateau-spr-seconds", "1"],
                    ["--repair-loss-rows", "1"], ["--repair", "--repair-loss-rows", "0"],
                    ["--repair", "--repair-loss-rows", "4"],
                    ["--repair", "--repair-loss-rows", "2", "--repair-loss-rows", "3"],
                    *([flag, flag] for flag in switches)):
        invoke(executable, [*command, *invalid], directory, 2)
        require(not output.exists(), f"rejected CLI option created output: {invalid}")

    script = directory / "commands.l3"
    check = ["--check", "--script-mode", "submission", "--script", script]
    declarations = f'const input="{source}"; const folder="{output}"; const cutoff=20;\n'
    script.write_text(declarations +
                      "optimize(input, folder, cutoff+4, 60, 1024, 7, 0, 2, 4, 6);\n"
                      "optimize(input, folder, 2);\n"
                      "optimize(input, folder, cutoff+4, 60, 1024, 7, cutoff-18);\n")
    invoke(executable, check, directory, 0)
    require(not source.exists() and not output.exists(), "submission checking performed I/O")
    for invalid in ("0", "cutoff,60,1024,7,0", "9,60,1024,7", "cutoff,60,1024,7,0,2,2,6", "cutoff,60,1024",
                    "folder,60,1024,7", "cutoff,60,1024,18446744073709551615+1"):
        script.write_text(declarations + f"optimize(input, folder, {invalid});\n")
        result = invoke(executable, check, directory, 1)
        require("committed_commands=0" in result.stderr and not output.exists(),
                f"invalid optimize submission performed I/O: {invalid}")


def optimize_arguments(source, output, cpus, spr_seconds, seconds, *, unpinned=False, threads=None):
    affinity_args = []
    if cpus is not None:
        affinity_args = ["--cpus", ",".join(map(str, cpus))]
    if unpinned:
        affinity_args.append("--no-affinity")
    if threads is not None:
        affinity_args.extend(["--threads", str(threads)])
    return ["optimize", "--source", source, "--out", output,
            *affinity_args, "--memory-mib", "4096", "--seed", "799403361",
            "--plateau-spr-seconds", str(spr_seconds), "--seconds", str(seconds)]


def read_receipts(output):
    result = json.loads((output / "RESULT.json").read_text())
    ledger = [json.loads(line) for line in (output / "LEDGER.jsonl").read_text().splitlines()]
    require(ledger, "native optimization recorded no ledger events")
    return result, ledger


def verify_tree(oracle, directory, tree, total, ua, retained=None):
    if retained is None:
        args = ["--verify-whole", tree, str(total)]
    else:
        args = ["--verify", tree, retained, str(total)]
    checked = invoke(oracle, args, directory, 0).stdout
    require(f" total={total} actual_ua={ua} " in checked, checked)
    require("observations_verified=1 reference_identity_verified=1" in checked, checked)
    if retained is not None:
        require("source_member=1" in checked, checked)


def check_complete(oracle, directory, output, result, ledger, *, experimental=False):
    require(result["status"] == "checked" and result["plateau"]["status"] == "qualified",
            f"completed CLI did not report a verified menu plateau: {result}")
    require(result["terminal_chart_exact"], "terminal witness has no exact Source chart")
    chart = result["terminal_chart"]
    witness = Path(chart["witness"]["path"])
    retained = Path(result["source"]["path"])
    require(witness == output / "witness.pb" and retained == output / "source.pb",
            f"published paths are outside their owned output: {result}")
    score = chart["score"]
    # Both original columns vary. A tree grouping the two CC observations with
    # AC on one side achieves the one-change-per-column lower bound of 2.
    require(score["TOTAL"] == 2 <= result["handoff"]["latest_exact_total"] < 5,
            f"expected a strict handoff gain and optimum 2 on the tiny tree: {result}")
    verify_tree(oracle, directory, witness, 2, score["actual_UA"], retained)
    workers = [row for row in ledger if row["event"] == "spr-worker" and row["checked"]]
    require(any(row["width"] == 4 and row["seed"] == 2718 for row in workers),
            "checked four-core drift lead is missing from the ledger")
    require(any(row["drift_completed"] > 0 for row in workers),
            "no checked worker completed a neutral drift pulse")
    require(any(row["width"] == 1 for row in workers), "no checked shared drift lane")
    require(any(row["event"] == "spr-offer" and row["accepted"] for row in ledger),
            "SPR improvements never reached the shared Source")
    rounds = [index for index, row in enumerate(ledger) if row["event"] == "plateau-enrichment-round"]
    require(rounds, "qualified result lacks an enrichment round receipt")
    last = ledger[rounds[-1]]
    require(last["menu_complete"] and last["start_generation"] == last["end_generation"] and
            last["start_TOTAL"] == last["end_TOTAL"] == 2,
            f"qualified result lacked an unchanged flat round: {last}")
    start = rounds[-2] + 1 if len(rounds) > 1 else 0
    jobs = [(row["kind"], row["depth"]) for row in ledger[start:rounds[-1]]
            if row["event"] == "enrichment-job" and row["generation"] == last["end_generation"] and row["complete"]]
    regions = [row for row in ledger[start:rounds[-1]] if row.get("kind") == "regional"]
    require(any(r["effective_sparse_chart"] == experimental and not r["adaptive_chart"]
                and r["chart_stop"] == 0 and r["chart_work"] > 0 for r in regions),
            "regional chart did not respect the selected dense or forced sparse profile mode")
    expected = [("pure", 0), ("regional", 0), ("paid", 0), ("paid", 1), ("paid", 2), ("paid", 3)]
    if experimental:
        expected = [("pure", 0), ("paid", 0), ("repair", 0), ("paid", 1), ("repair", 1),
                    ("regional", 0), ("paid", 2), ("repair", 2), ("paid", 3), ("repair", 3),
                    ("paid", 3), ("repair", 3), ("exchange", 0)]
        reports = [r for r in ledger[start:rounds[-1]] if r["event"] == "enrichment-job"]
        require(all(r["wide"] and r["chains"] for r in reports[-3:-1]), "chain pass missing")
        require(all(not r.get("wide") for r in reports[:-3]), "ordinary paid pass widened")
        require(reports[-1]["verified"] and reports[-1]["exchange_inputs"] >= 2,
                "live Source and current witness were not exchanged")
        donors = [r for r in ledger if r["event"] == "spr-donor"]
        require(result["handoff"]["spr_donors"] == len(donors) <= 4 and
                result["handoff"]["spr_donor_work"] > 0 and not result["handoff"]["spr_donor_open"],
                "checked SPR history exceeds its cap or did not complete")
        for donor in donors:
            verify_tree(oracle, directory, Path(donor["path"]), donor["TOTAL"], donor["actual_UA"])
        require(all(not r["tiny_solves"] and not r["pair_quotes"] for r in reports
                    if r["kind"] == "repair"), "repair job repeated the paid menu")
        require(all(r["repair_work"] <= r["work"] and not r["repair_open"] for r in reports
                    if r["kind"] == "repair"), "repair job not fully metered")
        require(any(r.get("regional_seed") for r in reports), "regional seed missing")
    require(jobs == expected,
            f"completed generation skipped or repeated a registered producer: {jobs}")


def check_bounded(executable, oracle, directory, founder, cpus):
    output = directory / "bounded"
    # The 10-second cutoff is below the admission reserve plus minimum lease.
    # A verified founder can be published, but no drift worker can be checked.
    args = optimize_arguments(founder, output, cpus, 10, 26)
    invoke(executable, args, directory, 3, timeout=40)
    result, ledger = read_receipts(output)
    require(result["status"] == "checked" and result["plateau"]["status"] == "unresolved",
            f"zero-drift run was reported as a plateau: {result}")
    require(result["optimizer_stop"] == "plateau_spr_without_checked_endpoint",
            f"zero-drift policy exit was not reported: {result}")
    require(not any(row["event"] == "spr-worker" for row in ledger),
            "short SPR window exceeded its reserve")
    best = result["best_checked"]
    require(best["score"]["TOTAL"] == 5, f"bounded run changed the founder score: {result}")
    verify_tree(oracle, directory, Path(best["witness"]["path"]), 5, best["score"]["actual_UA"])

    # The authored grammar routes through the same bounded optimizer. Script
    # exit success means dispatch committed; the run receipt retains its cap.
    script = directory / "bounded.l3"
    scripted = directory / "bounded script"
    cpu_arguments = ",".join(map(str, cpus))
    script.write_text(f'optimize("{founder}", "{scripted}", 10, 26, 4096, 799403361, {cpu_arguments});\n')
    invoke(executable, ["--script-mode", "submission", "--script", script], directory, 0, timeout=40)
    authored, _ = read_receipts(scripted)
    require(authored["plateau"]["status"] == "unresolved" and
            authored["optimizer_stop"] == result["optimizer_stop"],
            f"authored optimize lost the native bounded status: {authored}")
    authored_best = authored["best_checked"]
    require(authored_best["score"] == best["score"], "authored optimize changed the checked score")
    verify_tree(oracle, directory, Path(authored_best["witness"]["path"]),
                5, authored_best["score"]["actual_UA"])


def write_fixtures(oracle, directory):
    fixtures = [directory / name for name in ("source0.pb", "source1.pb", "input-dag.pb",
                "subset.pb", "changed.pb", "founder.pb")]
    invoke(oracle, ["--write-fixtures", *fixtures], directory, 0)
    return fixtures[2], fixtures[5]


def check_exchange(executable, oracle, directory, founder, dag):
    output = directory / "direct-exchange"
    args = optimize_arguments(founder, output, None, 0, 60, threads=1)
    args += ["--adaptive-chart", "--clade-exchange", "--exchange-source", "--donor", dag,
             "--donor", directory / "source1.pb", "--repair", "--path-releases", "--path-work", "10000000",
             "--repair-portfolio", "--paid-first"]
    invoke(executable, args, directory, 0, timeout=70)
    result, ledger = read_receipts(output)
    settings = result["settings"]
    require(settings["clade_exchange"] and settings["exchange_source"] and settings["adaptive_chart"]
            and settings["path_releases"] and settings["path_work"] == 10_000_000 and not settings["sparse_chart"]
            and settings["donors"] == [str(dag), str(directory / "source1.pb")],
            f"missing exchange policy: {settings}")
    require(result["handoff"]["reason"] == "direct_handoff" and result["handoff"]["checked"] == 0
            and not any(r["event"] == "spr-worker" for r in ledger), "unexpected SPR on direct handoff")
    require((output / "donor-000000.pb").read_bytes() == dag.read_bytes(), "input donor changed")
    jobs = [r for r in ledger if r["event"] == "enrichment-job"]
    require(any(j["kind"] == "regional" and j["adaptive_chart"] and not j["effective_sparse_chart"]
                and j["chart_stop"] == 0 and j["chart_work"] > 0 for j in jobs),
            "regional chart did not independently select a dense profile for the tiny fixture")
    first = jobs[0]
    require(first["kind"] == "exchange" and first["exchange_inputs"] == 4 and first["verified"]
            and first["input_TOTAL"] == 5 and first["offered_TOTAL"] <= 3 and first["work"] > 0,
            f"external exchange failed to produce a checked improvement: {first}")
    first_candidate = Path(next(r["output"] for r in ledger if r["event"] == "exchange-inputs"))
    verify_tree(oracle, directory, first_candidate, first["offered_TOTAL"], first["offered_UA"])
    require(any(j["kind"] == "paths" and j["complete"] and "path_nominated" in j
                and j["repair_work"] <= j["work"] <= settings["path_work"] and j["pair_quotes"] == 0 for j in jobs),
            "indexed path pass missing or not metered")
    kinds = [j["kind"] for j in jobs]
    require(kinds.index("paths") < kinds.index("regional"),
            "paid-first left the indexed path pass behind regional search")
    require(all("chart_combinations" in r and "chart_work" in r and r["settled"]
                for r in ledger if r["event"] == "enrichment-offer"), "missing settlement checks")
    last = [r for r in ledger if r["event"] == "plateau-enrichment-round"][-1]
    require(last["menu_complete"] and last["start_generation"] == last["end_generation"]
            and last["start_TOTAL"] == last["end_TOTAL"], "missing final unchanged exchange round")
    score = result["terminal_chart"]["score"]
    verify_tree(oracle, directory, output / "witness.pb", score["TOTAL"], score["actual_UA"], output / "source.pb")

    wrong = directory / "changed.pb"
    rejected = directory / "incompatible-donor"
    args = optimize_arguments(founder, rejected, None, 0, 30, threads=1)
    invoke(executable, [*args, "--clade-exchange", "--donor", dag, "--donor", wrong], directory, 2)
    failed, rows = read_receipts(rejected)
    require(failed["status"] == "failed" and failed["best_checked"]["score"]["TOTAL"] == 5
            and not any(r["event"] == "enrichment-offer" for r in rows),
            "an exchange with mismatched observations affected the retained owner")

    limited = directory / "capped-path"
    args = optimize_arguments(founder, limited, None, 0, 60, threads=1)
    invoke(executable, [*args, "--clade-exchange", "--donor", dag, "--repair",
                        "--path-releases", "--path-work", "1"], directory, 3)
    bounded, rows = read_receipts(limited)
    require(bounded["plateau"]["status"] == "unresolved" and bounded["terminal_chart_exact"]
            and bounded["best_checked"]["score"]["TOTAL"] <= 3,
            "capped paths lost the admitted tree or incorrectly qualified")
    require(any(r.get("kind") == "paths" and not r["complete"] and r["work"] <= 1 for r in rows),
            "capped path job missing")


def run_checks(executable, oracle, directory, cpus):
    dag, founder = write_fixtures(oracle, directory)
    founder_bytes = founder.read_bytes()
    verify_tree(oracle, directory, founder, 5, 0)
    check_exchange(executable, oracle, directory, founder, dag)

    existing = directory / "existing"
    existing.mkdir()
    sentinel = existing / "keep"
    sentinel.write_bytes(b"caller owns this directory\n")
    invoke(executable, optimize_arguments(founder, existing, cpus, 24, 60), directory, 2)
    require(list(existing.iterdir()) == [sentinel] and sentinel.read_bytes() == b"caller owns this directory\n",
            "native optimizer altered existing output")

    malformed = directory / "malformed.pb"
    malformed.write_bytes(b"\xff" * 10)
    for invalid in (dag, malformed):
        output = directory / f"rejected-{invalid.stem}"
        invoke(executable, optimize_arguments(invalid, output, cpus, 24, 60), directory, 2)
        require(not (output / "witness.pb").exists() and not (output / "source.pb").exists(),
                f"invalid founder published an artifact: {invalid}")
        receipt = output / "RESULT.json"
        if receipt.exists():
            require(json.loads(receipt.read_text())["status"] == "failed",
                    f"invalid founder got a checked result: {invalid}")

    output = directory / 'complete run "quoted"'
    invoke(executable, optimize_arguments(founder, output, cpus, 24, 60), directory, 0, timeout=75)
    result, ledger = read_receipts(output)
    settings = result["settings"]
    require(settings["threads"] == 4 and settings["affinity"] == "pinned" and settings["cpus"] == cpus,
            f"explicit four-core run changed its CPU placement: {settings}")
    check_complete(oracle, directory, output, result, ledger)
    trial = directory / "experimental"
    args = optimize_arguments(founder, trial, cpus, 24, 60)
    args += ["--repair", "--repair-portfolio", "--repair-loss-rows", "3", "--chain-releases",
             "--paid-first", "--paired-seeds", "--sparse-chart", "--clade-exchange", "--exchange-source"]
    invoke(executable, args, directory, 0, timeout=75)
    result, ledger = read_receipts(trial)
    settings = result["settings"]
    require(all(settings[key] for key in ("repair", "repair_portfolio", "paired_seeds", "paid_first",
                                         "sparse_chart", "chain_releases", "clade_exchange", "exchange_source")) and
            settings["repair_loss_rows"] == 3 and not settings["wide_releases"],
            f"missing experimental settings: {settings}")
    check_complete(oracle, directory, trial, result, ledger, experimental=True)
    check_bounded(executable, oracle, directory, founder, cpus)
    require(founder.read_bytes() == founder_bytes, "native optimizer changed founder bytes")


def check_unpinned_arguments(executable, directory):
    help_result = invoke(executable, ["optimize", "--help"], directory, 0)
    require("--no-affinity" in help_result.stdout, "unpinned CLI help missing")
    source = directory / "missing.pb"
    output = directory / "unchecked"
    command = ["optimize", "--source", source, "--out", output, "--no-affinity"]
    invoke(executable, [*command, "--no-affinity"], directory, 2)
    conflict = invoke(executable, [*command, "--cpus", "0,2,4,6"], directory, 2)
    require("affinity disabled" in conflict.stderr and not output.exists(),
            "affinity conflict was not rejected before opening output")

    script = directory / "unpinned-arguments.l3"
    check = ["--check", "--script-mode", "submission", "--script", script]
    declarations = f'const input="{source}"; const folder="{output}"; const cutoff=20;\n'
    script.write_text(declarations +
                      "optimize(input, folder, unpinned);\n"
                      "optimize(input, folder, cutoff+4, 60, 1024, 7, unpinned);\n")
    invoke(executable, check, directory, 0)
    require(not source.exists() and not output.exists(), "submission checking performed I/O")
    for invalid in ("unpin", "cutoff,60,1024,7,0,2,4,6,unpinned"):
        script.write_text(declarations + f"optimize(input, folder, {invalid});\n")
        result = invoke(executable, check, directory, 1)
        require("committed_commands=0" in result.stderr and not output.exists(),
                f"invalid unpinned submission performed I/O: {invalid}")


def check_unpinned_founder(executable, oracle, directory, founder, narrow):
    output = directory / "unpinned-cli"
    invoke(executable, optimize_arguments(founder, output, None, 24, 60, unpinned=True), directory,
           (0, 3), timeout=75)
    result, ledger = read_receipts(output)
    lead = next((row for row in ledger if row["event"] == "spr-worker" and row["seed"] == 2718), None)
    require(lead is not None and lead["checked"] and (not narrow or lead["width"] == 1),
            f"unpinned run lacked the expected checked drift lead: {lead}")

    script = directory / "unpinned.l3"
    scripted = directory / "unpinned-repl"
    script.write_text(f'optimize("{founder}", "{scripted}", 10, 26, 4096, 799403361, unpinned);\n')
    invoke(executable, ["--script", script], directory, 0, timeout=40)
    authored, _ = read_receipts(scripted)
    for record in (result, authored):
        settings = record["settings"]
        require(record["status"] == "checked" and settings["affinity"] == "unpinned" and settings["cpus"] == [],
                f"unpinned run did not record its checked result or CPU policy: {record}")
        if narrow:
            require(settings["threads"] == 1, f"unpinned run ignored the one-CPU process mask: {settings}")
        best = record["best_checked"]
        score = best["score"]
        verify_tree(oracle, directory, Path(best["witness"]["path"]), score["TOTAL"], score["actual_UA"])


def check_automatic_width(executable, directory, founder, width):
    output = directory / f"automatic-{width}"
    spr_seconds, seconds = (10, 26) if width == 1 else (24, 60)
    args = optimize_arguments(founder, output, None, spr_seconds, seconds)
    invoke(executable, args, directory, (0, 3), timeout=75)
    result, ledger = read_receipts(output)
    settings = result["settings"]
    require(settings["threads"] == width and settings["affinity"] == "unpinned" and settings["cpus"] == [],
            f"automatic run ignored its {width}-CPU process mask or placement policy: {settings}")
    if width > 4:
        lead = next((row for row in ledger if row["event"] == "spr-worker" and row["seed"] == 2718), None)
        require(lead is not None and lead["width"] == width and lead["checked"],
                f"automatic run lacked a checked {width}-worker drift lead: {lead}")

        output = directory / "limited"
        invoke(executable, optimize_arguments(founder, output, None, 10, 26, unpinned=True, threads=2),
               directory, 3)
        limited, _ = read_receipts(output)
        require(limited["settings"]["threads"] == 2 and limited["settings"]["affinity"] == "unpinned",
                f"explicit thread cap was not applied to the unpinned run: {limited['settings']}")
        script = directory / "limited.l3"
        scripted = directory / "limited-repl"
        script.write_text(f'optimize("{founder}", "{scripted}", 10, 26, 4096, 799403361, 2);\n')
        invoke(executable, ["--script", script], directory, 0)
        authored, _ = read_receipts(scripted)
        require(authored["settings"] == limited["settings"],
                f"authored thread cap differs from the native CLI: {authored['settings']}")


def check_unpinned(executable, oracle, directory):
    check_unpinned_arguments(executable, directory)
    _, founder = write_fixtures(oracle, directory)
    cpus = available_cpus()
    wide_cpus = physical_cpus(6)
    affinity_changed = False
    try:
        narrow = bool(cpus) and set_affinity(cpus[:1])
        if narrow:
            affinity_changed = True
            check_automatic_width(executable, directory, founder, 1)
        check_unpinned_founder(executable, oracle, directory, founder, narrow)
        if len(wide_cpus) > 4 and set_affinity(wide_cpus):
            affinity_changed = True
            check_automatic_width(executable, directory, founder, len(wide_cpus))
    finally:
        if affinity_changed:
            require(set_affinity(cpus), "could not restore the test process CPU mask")


def check_founder_workflows(executable, oracle, directory):
    dag, _ = write_fixtures(oracle, directory)
    best = directory / 'charted "founder".pb'
    script = directory / "founders.l3"
    args = ["--script-mode", "submission", "--script", script]
    script.write_text(
        'const origin=' + json.dumps(str(dag)) + ';const alias=origin;\n'
        'const output=' + json.dumps(str(best)) + ';\n'
        'const lease=(10+3)*2;load(src,alias);\n'
        'chart_free(\n best, src\n);save(best,output);quit;\n')
    invoke(executable, ["--check", *args], directory, 0)
    require(not best.exists(), "submission check created a graph file")
    checked = invoke(executable, args, directory, 0)
    require("outcome=exact_witness" in checked.stdout, checked.stdout)
    member = invoke(oracle, ["--verify", best, dag, "3"], directory, 0).stdout
    require("source_member=1 observations_verified=1 reference_identity_verified=1" in member, member)

    # One physical line spans descriptor chunks, and the final command ends
    # at physical EOF. Each complete line shares the same resident workspace.
    lines_best = directory / "line-charted.pb"
    script.write_text(
        'load(src,\n' + ' ' * 7000 + json.dumps(str(dag)) + ');\n'
        'chart_free(best,src);\nsave(best,' + json.dumps(str(lines_best)) + ');')
    invoke(executable, ["--script", script], directory, 0)
    require(lines_best.read_bytes() == best.read_bytes(), "line/submission chart outputs differ")
    script.write_text("help;\nload(src,\n")
    incomplete = invoke(executable, ["--script", script], directory, 1)
    require("committed_commands=1; EOF in incomplete command" in incomplete.stderr,
            incomplete.stderr)

    # One small, mutation-free UShER tree. Field 1 holds the preorder Newick;
    # four empty field-2 messages stand for the root and its three leaves.
    newick = b"(alpha,beta,gamma);"
    mat = b"\x0a" + bytes([len(newick)]) + newick + b"\x12\x00" * 4
    raw_mat = directory / "raw.mat.pb"
    gz_mat = directory / "compressed.mat.pb.gz"
    raw_ref = directory / "reference.txt"
    gz_ref = directory / "reference.txt.gz"
    raw_mat.write_bytes(mat)
    gz_mat.write_bytes(gzip.compress(mat, mtime=0))
    raw_ref.write_bytes(b"AAAA\n")
    gz_ref.write_bytes(gzip.compress(raw_ref.read_bytes(), mtime=0))
    plain = directory / "native-plain.pb"
    zipped = directory / "native-zip.pb"
    def quote(path):
        return json.dumps(str(path))
    script.write_text(
        f"load_usher(raw,{quote(raw_mat)},{quote(raw_ref)});save(raw,{quote(plain)});\n"
        f"load_usher(zip,{quote(gz_mat)},{quote(gz_ref)});save(zip,{quote(zipped)});\n"
        "chart_free(plain_witness,raw);chart_free(zip_witness,zip);\n")
    imported = invoke(executable, args, directory, 0)
    require(plain.read_bytes() == zipped.read_bytes(), "gzip/plain native owner mismatch")
    require(imported.stdout.count("outcome=exact_witness total=0 actual_ua=0") == 2, imported.stdout)

    third = directory / "unexpected.pb"
    script.write_text(
        f"load(first,{quote(dag)});quit;save(first,{quote(third)},unrecognized);\n")
    rejected = invoke(executable, args, directory, 1)
    require("committed_commands=0" in rejected.stderr and not third.exists(),
            "unknown post-quit syntax entered dispatch")
    preserved = directory / "preserved.pb"
    script.write_text(
        f"load(first,{quote(dag)});save(first,{quote(preserved)});\n")
    invoke(executable, args, directory, 0)
    original = preserved.read_bytes()
    # The second source has a different graph. Failed exclusive publication
    # cannot truncate the first source saved under the same destination.
    script.write_text(
        f"load(first,{quote(dag)});save(first,{quote(third)});\n"
        f"load(second,{quote(best)});save(second,{quote(preserved)});\n")
    duplicate = invoke(executable, args, directory, 1)
    require("committed_commands=3" in duplicate.stderr and third.read_bytes() == original
            and preserved.read_bytes() == original,
            "exclusive save failure did not preserve the committed prefix and original file")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--oracle", type=Path)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--arguments-only", action="store_true")
    selection.add_argument("--founders-only", action="store_true")
    selection.add_argument("--unpinned-only", action="store_true")
    options = parser.parse_args()
    if not options.arguments_only and options.oracle is None:
        parser.error("--oracle is required for end-to-end checks")
    with tempfile.TemporaryDirectory(prefix="larch3-native-plateau-") as temporary:
        directory = Path(temporary)
        (directory / "empty-path").mkdir()
        if options.arguments_only:
            argument_checks(options.executable.resolve(), directory)
        elif options.founders_only:
            check_founder_workflows(options.executable.resolve(), options.oracle.resolve(), directory)
        elif options.unpinned_only:
            check_unpinned(options.executable.resolve(), options.oracle.resolve(), directory)
        else:
            cpus = physical_cpus()
            if len(cpus) != 4:
                print("Native plateau needs four available physical cores")
                return 77
            run_checks(options.executable.resolve(), options.oracle.resolve(), directory, cpus)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
