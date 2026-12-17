"""Reconcile every hard lease and cursor history against the paid stopping controls."""

from collections import Counter
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require
from futures_tail_fit import probe
from horizons_panel_live import orders, schedule
from horizons_panel_start import install, parser
from reversals_panel_audit import compare, evaluate, lineage, shared
from stitches_rights import collection, owner, save


def bind(folder, pre):
    paid = read(folder / "solve.json")
    replay = read(folder / "check.json")
    native = str(pre / "bin/larch3")
    script = str(pre / "share/larch3/larch3_joint_replay.py")
    require(
        native in paid["argv"]
        and "--compact-proofs" in paid["argv"]
        and script in replay["argv"]
        and native in replay["argv"]
        and replay["returncode"] == 0,
        "unpinned native call",
    )
    root = folder / "run"
    report = read(root / "RESULT.json")
    require(report["settings"]["compact_proofs"], "full proof option")
    proofs = [e for e in ledger(root) if e["event"] == "proof"]
    require(
        all(
            e["compact_proofs"]
            and (
                e["reason"] == "final"
                or (
                    folder.name == "label"
                    and e["reason"] == "incumbent"
                    and e["work"] == 1
                    and not e["verified"]
                )
            )
            and not e["guide_work"]
            for e in proofs
        ),
        "unexpected proof",
    )
    status = Counter(x["compact_status"] for x in proofs)
    require(status.keys() <= {"full", "compact"}, "missing compact status")
    return {
        "folder": str(folder),
        "native": paid["cpu_s"],
        "replay": replay["cpu_s"],
        "attempts": len(proofs),
        "compact": status["compact"],
        "full": status["full"],
        "verified": sum(int(e["verified"]) for e in proofs),
        "proof_work": sum(e["work"] for e in proofs),
        "verify_work": sum(e["verify_work"] for e in proofs),
        "work": report["online_used"],
        "limit": report["online_work"],
        "pin": digest(folder / "check.stdout"),
    }


def matches(reference, path):
    require(len(reference) <= len(path), "shorter than reference")
    return all(shared(x, y) for x, y in zip(reference, path, strict=False))


def common(groups, data, histories, policies):
    checks = []
    for g, c in groups:
        for i, k in enumerate(policies[:3]):
            prefix = (g, c, k)
            anchor = data[prefix]
            marks = histories[prefix]
            expected = (
                [policies[1], policies[2], *policies[3:7]]
                if i == 0
                else [policies[2 + i], policies[4 + i]]
            )
            for p in expected:
                require(p.startswith(k), "not a prefix")
                tail = (g, c, p)
                r = data[tail]
                require(
                    all(
                        anchor[v] == r[v]
                        for v in ("limit", "spent", "alignment", "reference", "cursors")
                    )
                    and probe(r["folder"]) == probe(anchor["folder"]),
                    "different design",
                )
                require(matches(marks, histories[tail]), "unmatched history")
                require(marks[-1]["price"] == int(anchor["price"]), "stopped owner")
                checks.append(
                    {
                        "group": g,
                        "case": c,
                        "stop": k,
                        "extension": p,
                        "jobs": marks[-1]["jobs"],
                        "before_proof": marks[-1]["used"],
                        "stop_price": anchor["price"],
                        "stop_floor": anchor["floor"],
                        "stop_work": anchor["total"],
                        "value": int(anchor["price"]) - int(r["price"]),
                        "floor_change": int(r["floor"]) - int(anchor["floor"]),
                        "extra_work": int(r["total"]) - int(anchor["total"]),
                        "source": marks[-1]["source"],
                        "witness": marks[-1]["witness"],
                    }
                )
    return checks


def run(h, long, check):
    root = h / "long" if long else h
    policies = orders(long)
    files = [root / (k + ".json") for k in ("paid", "launch", "probes", "stops")]
    files.extend(
        [
            h / "admitted.json",
            h / "registered.json",
            *(
                h / "rights" / (k + ".json")
                for k in ("start", "opening", "menu", "tbr", "label")
            ),
        ]
    )
    for f in files:
        verify_pins(f)
    plans, starts = schedule(h, long)
    data = {(*owner(r), r["policy"]): r for r in read_rows(root / "live-all.tsv")}
    require(len(data) == len(plans) == 640, "coverage")
    accounts = []
    history = {}
    cache = {}
    catalogs = [
        *starts,
        collection(h / "rights", "scans"),
        collection(h / "rights", "entry/timing"),
    ]
    keys = []
    for p in plans:
        k = owner(p)
        if p["policy"] == policies[0]:
            keys.append(k)
        label = (*k, p["policy"])
        r = data[label]
        accounts.append(evaluate(p, r, [x[k] for x in catalogs], cache))
        history[label] = lineage(p, r)
    require(len(keys) == len(set(keys)) == 80, "duplicate owner")
    pairs = compare(keys, data, policies[3:], history)
    checkpoints = common(keys, data, history, policies)
    native = [bind(Path(f), install(h)) for f in cache]
    for name, batch in [
        ("accounts", accounts),
        ("marks", [r for trail in history.values() for r in trail]),
        ("switches", pairs),
        ("common", checkpoints),
        ("receipts", native),
    ]:
        path = root / (name + ".tsv")
        save(path, batch, check)
        files.append(path)
    seal(
        root / "audit.json",
        [
            *files,
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("reversals_panel_audit.py"),
            Path(__file__).resolve().with_name("stitches_rights_grade.py"),
        ],
        check,
    )
    print(
        root,
        len(accounts),
        len(cache),
        len(pairs),
        len(checkpoints),
        digest(root / "audit.json"),
    )


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.long, a.check)
