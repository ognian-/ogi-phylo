"""Exploratory verification sensitivity, kept separate from predictive grading."""

import os
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights import CAP, RESERVE, configuration, installed
from futures_rights_report import sumrows
from stitches_rights import owner, save

LIMIT = 7_000_000


def fields(line, tag):
    kind, name, *entries = line.splitlines()[-1].split()
    require(kind == tag and name == "S", "format")
    return dict(v.split("=", 1) for v in entries)


def grant(spent, extra):
    return min(CAP - RESERVE - spent - extra, LIMIT)


def verify(pre, folder, source, claim, limit, cpu, check):
    folder.mkdir(parents=True, exist_ok=True)
    for k in ("source.pb", "witness.pb", "proof.txt"):
        output = folder / k
        if not check and not output.exists():
            os.link(source / k, output)
        require(digest(output) == digest(source / k), "owner bytes")
    raw = (source / "verify.l3").read_text()
    script = raw.replace('"proof.txt",1000000,', f'"proof.txt",{limit},')
    require(raw != script, "grant substitution")
    path = folder / "verify.l3"
    if not check and not path.exists():
        path.write_text(script)
    require(path.read_text() == script, "verification script")
    cmd = [pre / "bin/larch3", "--script-mode", "submission", "--script", "verify.l3"]
    received = call(folder, cmd, cpu, "retry", (0, 3), check)
    report = fields((folder / "retry.stdout").read_text().strip(), "topology_verify")
    success = report["status"] == "verified"
    if success:
        require(
            report["accepted"]
            == report["lower_available"]
            == report["upper_available"]
            == "1"
            and report["lower_bound"] == claim["lower_bound"]
            and report["upper_bound"] == claim["upper_bound"],
            "unsigned result",
        )
    require(int(report["work"]) <= limit, "verifier overrun")
    return {
        "path": str(path),
        "pin": digest(folder / "retry.stdout"),
        "cpu": received["cpu_s"],
        "allowance": limit,
        "work": int(report["work"]),
        "proposal": int(claim["lower_bound"]),
        "status": report["status"],
        "stop": report["stop"],
        "verified": int(success),
        "floor": int(report["lower_bound"]) if success else 0,
    }


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "retry"
    pre = installed(archive)
    verify_pins(root / "grade.json")
    launch = base / "dispatch-verified.json"
    seal(
        launch,
        [
            base / "plan.json",
            root / "grade.json",
            pre / "bin/larch3",
            Path(__file__).resolve(),
        ],
        check,
    )

    def retry(r, cpu):
        g, c = owner(r)
        run = Path(r["folder"]) / "run"
        path = base / g / c / r["mode"]
        events = {e["final_step"]: e for e in ledger(run) if e["event"] == "proof"}
        key = {"group": g, "case": c, "mode": r["mode"]}
        paid = int(r["total"])
        prior = int(r["floor"])
        alternate = max(int(r["opening_floor"]), int(r["final_floor"]))
        initial = alternate
        extras = []
        header = used = inspected = 0
        record = {}
        for i, k in [(2, "small"), (0, "large")]:
            event = events[i]
            if not event["verified"]:
                source = run / event["dir"]
                with (source / "proof.txt").open("rb") as stream:
                    line = stream.readline()
                header += len(line)
                inspected += 1
                claim = fields(line.decode().strip(), "topology_certify")
                amount = grant(paid, used + header)
                require(amount > 0, "header fee")
                if int(claim["lower_bound"]) > alternate:
                    check_result = verify(
                        pre, path / k, source, claim, amount, cpu, check
                    )
                    used += check_result["work"]
                    alternate = max(alternate, check_result["floor"])
                    extras.append({**key, "phase": k, **check_result})
            record[k] = alternate
        high = max(alternate, prior)
        gross = paid + header + used
        require(high <= int(r["price"]) and gross + RESERVE <= CAP, "joint cap")
        return {
            **key,
            "prior": prior,
            "without": initial,
            "small": record["small"],
            "revised": high,
            "alternative": alternate,
            "gain": high - prior,
            "forgone": high - alternate,
            "loss": max(0, prior - alternate),
            "losses": int(prior > alternate),
            "scanned": inspected,
            "attempts": len(extras),
            "accepted": sum(v["verified"] for v in extras),
            "paid": paid,
            "headers": header,
            "verify": used,
            "gross": gross,
            "reduced": gross - int(r["predecessor_work"]),
            "saved": int(r["predecessor_work"]) - used - header,
        }, extras

    deliveries = lanes(read_rows(root / "contrasts.tsv"), cpus, retry)
    rows = [r for r, _ in deliveries]
    trials = [t for _, ts in deliveries for t in ts]
    groups = sorted({(r["group"], r["mode"]) for r in rows})
    summary = []
    for group, mode in groups:
        subset = [r for r in rows if r["group"] == group and r["mode"] == mode]
        summary.append(
            {
                "group": group,
                "mode": mode,
                "n": len(subset),
                **sumrows(subset, list(subset[0])[3:]),
                "peak": max(r["gross"] for r in subset),
            }
        )
    files = [launch]
    for name, data in [("responses", trials), ("owners", rows), ("summary", summary)]:
        path = base / (name + ".tsv")
        save(path, data, check)
        files.append(path)
    seal(base / "retry.json", files, check)
    print("verified", sum(t["verified"] for t in trials), "of", len(trials), flush=True)


if __name__ == "__main__":
    cli = configuration()
    cli.set_defaults(cpus="9")
    args = cli.parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
