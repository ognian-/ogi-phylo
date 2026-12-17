"""Reconcile hard allowances, merge prices and all-topology proof owners."""

from functools import cache
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require
from preserve_panel_owners import credential
from realize_actions import SESSION
from response_work import intake
from stitches_rights import SCAN, collection, configuration, owner, save
from stitches_rights_choices import generator
from stitches_rights_run import MAIN, NATIVE, proposal


@cache
def inspect(path):
    """Charge each operation once. Imported files are a new intake expense."""
    folder = Path(path)
    run = folder / "run"
    result = read(run / "RESULT.json")
    report = read(folder / "check.stdout")
    events = ledger(run)
    profile = proof = verify = construction = session = 0
    floor = 0
    witness = ""
    proof_path = ""
    count = 0
    for e in events:
        kind = e["event"]
        if kind == "profile":
            profile += e["work"]
        elif kind == "restore":
            profile += intake(run, [], [{**e, "snapshot": "import"}])
            manifest = run / "import/COMMIT.txt"
            require(
                manifest.read_text().splitlines()[-1] == e["commit_sha256"], "restore"
            )
            profile += manifest.stat().st_size
        elif kind == "construct":
            construction += e["work"]
        elif kind == "proof":
            proof += e["work"]
            verify += e["verify_work"]
            require(
                e["work"] <= e["proof_allowance"]
                and e["verify_work"] <= e["verify_allowance"],
                "proof cap",
            )
            if e["verified"]:
                count += 1
                path = run / e["dir"] / "proof.txt"
                bound, _ = credential(
                    path, result["observations_sha256"], result["reference_sha256"]
                )
                require(bound == e["lower_bound"], "wrong proof")
                if bound > floor:
                    floor = bound
                    proof_path = str(path)
        elif kind == "commit":
            profile += intake(run, [], [e])
            total = sum(e[k] for k in SESSION)
            require(total >= session, "decreasing meter")
            session = total
            witness = str(run / e["snapshot"] / "witness.pb")
            require(
                profile + session + construction + proof + verify == e["online_used"],
                ("commit", folder, e["snapshot"]),
            )
    cost = profile + session + construction + proof + verify
    require(
        cost == result["online_used"] <= result["online_work"]
        and profile == result["profile_work"]
        and construction == result.get("construction_paid", 0)
        and proof == result["fresh_proof_work"]
        and verify == result["fresh_verify_work"],
        "unbalanced",
    )
    require(
        floor == (report["lower_bound"] or 0)
        and report["proofs"] == count
        and floor <= report["best_checked"]["TOTAL"],
        "owners",
    )
    return {
        "lower": floor,
        "proof": proof_path,
        "work": cost,
        "limit": result["online_work"],
        "witness": witness,
        "total": report["best_checked"]["TOTAL"],
        "receipt": digest(folder / "check.stdout"),
        "alignment": report["observations_sha256"],
        "reference": report["reference_sha256"],
    }


def verify_call(row, source):
    info = inspect(row["folder"])
    for key in ("work", "limit", "price", "lower", "receipt", "alignment", "reference"):
        actual = info["total" if key == "price" else key]
        require(str(actual) == (str(row[key]) or "0"), ("changed", key, row["folder"]))
    require(
        all(row[k] == source[k] for k in ("group", "case", "alignment", "reference")),
        "observation key",
    )
    require(digest(Path(row["checkpoint"]) / "COMMIT.txt") == row["pin"], "commit")
    return info


def grade(start, choices, scans, r):
    mode = r["mode"]
    cap = int(r["cap"])
    t, l = choices["tbr"], choices["label"]
    plan = proposal(mode, start, l, t, scans["original"], scans["serial"], cap)
    require(all(str(v) == r[k] for k, v in plan.items()), "route")
    prefix = generator(start)
    fees = prefix
    selected = [start]
    require(prefix + int(start["limit"]) <= cap, "opening cap")
    prefix += int(start["work"])
    if plan["label"]:
        prefix += int(l["charge"])
        fees += int(l["charge"])
        if l["folder"]:
            require(prefix + int(l["limit"]) <= cap, "label cap")
            prefix += int(l["work"])
            selected.append(l)
    raw = 0
    if plan["tbr"] or mode == "serial":
        scan = scans["serial" if mode == "serial" else "original"]
        raw = int(scan["work"])
        require(
            raw <= SCAN
            and prefix + SCAN <= cap
            and digest(Path(scan["path"])) == scan["pin"],
            "standalone TBR cap",
        )
        prefix += raw
        if plan["tbr"]:
            require(raw == int(t["charge"]), "scan charge")
            if t["folder"]:
                require(prefix + int(t["limit"]) <= cap, "TBR admission cap")
                prefix += int(t["work"])
                selected.append(t)
    require(prefix == plan["spent"] and prefix + int(r["limit"]) == cap, "spending cap")
    selected.append(r)
    receipts = [verify_call(v, start) for v in selected]
    best = min(receipts, key=lambda q: q["total"])
    low = max(receipts, key=lambda q: q["lower"])
    paid = sum(int(q["work"]) for q in receipts) + fees + raw
    require(
        best["total"] == int(r["job8"])
        and best["total"] >= low["lower"]
        and paid == int(r["total"]) <= cap,
        "account",
    )
    numeric = (
        "opening",
        "admission",
        "job2",
        "job4",
        "job6",
        "job8",
        "jobs",
        "total",
        "cap",
    )
    return {
        "group": r["group"],
        "case": r["case"],
        "mode": mode,
        **{k: int(r[k]) for k in numeric},
        "chosen": r["chosen"],
        "order": r["order"],
        "floor": low["lower"],
        "retained": int(low["lower"] > int(r["lower"] or 0)),
        "final_floor": int(r["lower"] or 0),
        "proof_path": low["proof"],
        "tree_path": best["witness"],
        "fees": fees,
        "scanner": raw + int(r["construction"]),
        **{
            k: sum(int(v[k]) for v in selected)
            for k in ("producer", "proof_work", "verify", "other")
        },
        "cpu": sum(float(v["paid_cpu"]) for v in selected),
        "replay": sum(float(v["replay_cpu"]) for v in selected),
    }


def parity(r, other, scan):
    run = Path(r["folder"]) / "run"
    (event,) = [e for e in ledger(run) if e["event"] == "construct"]
    same = {
        "terminal": "best",
        "expanded": "expanded",
        "start": "start",
        "work": "work",
        "cuts": "cuts",
        "pairs": "pairs",
        "evaluated": "evaluated",
        "pruned": "pruned",
        "skipped": "skipped",
        "cut": "cut",
        "first": "first",
        "second": "second",
        "both": "both",
    }
    require(
        all(int(event[k]) == int(scan[h]) for k, h in same.items()),
        ("scan parity", r["case"], r["mode"]),
    )
    if event["status"] == "offered":
        require(
            digest(run / "construct-000000.pb") == scan["pin"], "different TBR donor"
        )
    p = Path(r["checkpoint"])
    q = Path(other["checkpoint"])
    return {
        "group": r["group"],
        "case": r["case"],
        "mode": r["mode"],
        "price": event["terminal"],
        "status": event["status"],
        "opening": int(other["admission"]) - int(r["admission"]),
        "score": int(other["price"]) - int(r["price"]),
        "source": int(digest(p / "source.pb") == digest(q / "source.pb")),
        "witness": int(digest(p / "witness.pb") == digest(q / "witness.pb")),
        "saved": int(other["total"]) - int(r["total"]),
    }


def run(archive, suite, check):
    root = archive / "rights"
    if suite == "tight":
        root = root / "tight/rights"
    base = root / "grade"
    base.mkdir(exist_ok=True)
    inputs = [root / "choices.json", root / "primary/ready.json"]
    integrated = suite == "all"
    if integrated:
        inputs.append(root / "integrated/ready.json")
    for f in inputs:
        verify_pins(f)
    names = ["primary"] + (["integrated"] if integrated else [])
    methods = MAIN + (NATIVE if integrated else ())
    opening = collection(root, "opening")
    calls = [r for k in names for r in read_rows(root / k / "runs.tsv")]
    attributes = [read_rows(root / (n + ".tsv")) for n in ("choices", "scans")]
    prices = []
    checked = []
    for key, start in opening.items():
        choices, scans, runs = [
            {r["mode"]: r for r in group if owner(r) == key}
            for group in (*attributes, calls)
        ]
        require(len(runs) == len(methods), "incomplete")
        for m in methods:
            r = runs[m]
            scored = grade(start, choices, scans, r)
            require(
                scored["total"]
                == sum(
                    scored[k]
                    for k in (
                        "fees",
                        "scanner",
                        "producer",
                        "proof_work",
                        "verify",
                        "other",
                    )
                ),
                "fees",
            )
            prices.append(scored)
            if m in NATIVE:
                seq = m == "native_serial"
                checked.append(
                    parity(
                        r,
                        runs["serial" if seq else "tbr"],
                        scans["serial" if seq else "original"],
                    )
                )
    for label, records in [("trials", prices), ("parity", checked)]:
        if not records:
            continue
        out = base / (suite + "-" + label + ".tsv")
        save(out, records, check)
        inputs.append(out)
    seal(base / (suite + ".json"), [Path(__file__).resolve(), *inputs], check)
    print(suite, len(prices), len(checked), inspect.cache_info(), flush=True)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("suite", choices=["tight", "primary", "all"])
    args = cli.parse_args()
    run(args.archive.resolve(), args.suite, args.check)
