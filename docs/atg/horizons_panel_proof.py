"""Exploratory supplemental use of slack for one receipt on a paid witness.

The five branches are alternatives. Their proof owners must never be pooled.
"""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from futures_tail_fit import probe
from horizons_panel_audit import bind
from horizons_panel_live import orders
from horizons_panel_start import command, install, parser
from reversals_panel_grade import key
from stitches_rights import MINIMUM, purchase, save
from stitches_rights_grade import inspect

# (treatment, last search stage paid, proof witness stage)
TREATMENTS = (
    ("probe", 0, 0),
    ("review", 1, 1),
    ("finish", 2, 2),
    ("prior", 2, 1),
    ("first", 2, 0),
)


def grant(room):
    if room < 10_000_000:
        return 0
    return min(12_000_000, room // 2 - 2_000_000)


def proof_command(pre, folder, source, room):
    p = grant(room)
    require(p >= 3_000_000 and 2 * (p + 2_000_000) <= room, "infeasible proof")
    cmd = command(pre, folder, source, None, 0, max(MINIMUM, room))
    cmd[cmd.index("--online-work") + 1] = room
    cmd[cmd.index("--final-proofs") + 1] = f"{p}/2000000"
    return cmd


def design(h):
    plans = []
    for long in (False, True):
        root = h / "long" if long else h
        verify_pins(root / "audit.json")
        cap = 88_000_000 if long else 56_000_000
        data = {key(r): r for r in read_rows(root / "live-all.tsv")}
        labels = orders(long)
        for g, c in sorted({(g, c) for g, c, _ in data}):
            initial = data[g, c, labels[0]]
            left, right = probe(initial["folder"])
            side = int(left[0] > right[0])
            rows = [initial, data[g, c, labels[1 + side]], data[g, c, labels[3 + side]]]
            for t, terminal, stage in TREATMENTS:
                r = rows[terminal]
                witness = rows[stage]
                i = len(witness["order"]) - 1
                source = Path(r["folder"]) / "run" / f"search-{i:06d}" / "witness.pb"
                require(
                    r["order"].startswith(witness["order"])
                    and digest(source)
                    == digest(Path(witness["checkpoint"]) / "witness.pb"),
                    "counterfactual witness",
                )
                room = cap - int(r["total"])
                plans.append(
                    {
                        "horizon": "long" if long else "short",
                        "group": g,
                        "case": c,
                        "policy": t,
                        "side": side,
                        "path": r["policy"],
                        "issued": witness["policy"],
                        "budget": cap,
                        "used": int(r["total"]),
                        "room": room,
                        "production": grant(room),
                        "source": str(source),
                        "pin": digest(source),
                        "source_price": int(witness["price"]),
                        "price": int(r["price"]),
                        "floor": int(r["floor"]),
                        "witness": str(Path(r["checkpoint"]) / "witness.pb"),
                        "issuer": r["issuer"],
                        "alignment": r["alignment"],
                        "reference": r["reference"],
                    }
                )
    require(len(plans) == 800, "missing founder")
    return plans


def issue(h, x, cpu, check):
    folder = h / "boost" / x["horizon"] / x["group"] / x["case"] / x["policy"]
    owner = x["issuer"]
    current = inspect(owner) if owner else {"proof": "", "lower": 0}
    require(current["lower"] == x["floor"], "missing starting receipt")
    attempts = compacted = verified = work = proof = verify = lower = 0
    native = replay = 0.0
    receipt = ""
    if x["production"]:
        pre = install(h)
        cmd = proof_command(pre, folder, x["source"], x["room"])
        data, _ = purchase(pre, folder, cmd, cpu, check, x)
        audited = bind(folder, pre)
        r = inspect(str(folder))
        lower = r["lower"]
        require(
            r["alignment"] == x["alignment"]
            and r["reference"] == x["reference"]
            and r["total"] == x["source_price"] >= x["price"]
            and data["jobs"] == 0
            and r["work"] == data["work"]
            and lower <= x["price"],
            "mismatched extra proof",
        )
        if lower > x["floor"]:
            owner = str(folder)
            current = r
        attempts = audited["attempts"]
        compacted = audited["compact"]
        verified = audited["verified"]
        native = audited["native"]
        replay = audited["replay"]
        work = r["work"]
        proof = audited["proof_work"]
        verify = audited["verify_work"]
        receipt = r["receipt"]
        require(
            attempts == 1 and proof <= x["production"] and verify <= 2_000_000,
            "overspent attempt",
        )
    total = work + x["used"]
    require(
        total <= x["budget"] and current["lower"] == max(lower, x["floor"]),
        "bad endpoint",
    )
    return {
        **x,
        "attempts": attempts,
        "compact": compacted,
        "verified": verified,
        "native": native,
        "replay": replay,
        "work": work,
        "production_used": proof,
        "verify_used": verify,
        "published": lower,
        "total": total,
        "retained": current["lower"],
        "improved": current["lower"] - x["floor"],
        "owner": owner,
        "proof_path": current["proof"],
        "receipt": receipt,
    }


def run(h, cpus, check):
    root = h / "boost"
    root.mkdir(exist_ok=True)
    jobs = design(h)
    save(root / "plan.tsv", jobs, check)
    seal(
        root / "lock.json",
        [
            h / "audit.json",
            h / "long/audit.json",
            root / "plan.tsv",
            install(h) / "bin/larch3",
            Path(__file__).resolve(),
        ],
        check,
    )
    print(
        "sealed",
        digest(root / "lock.json"),
        sum(x["production"] > 0 for x in jobs),
        flush=True,
    )
    rows = lanes(jobs, cpus, lambda x, cpu: issue(h, x, cpu, check))
    save(root / "trajectories.tsv", rows, check)
    totals = []
    for horizon in ("short", "long"):
        for g in ("base", "multi"):
            subset = [r for r in rows if r["horizon"] == horizon and r["group"] == g]
            for t, _, _ in TREATMENTS:
                paid = [r for r in subset if r["policy"] == t]
                aggregate = {
                    k: sum(r[k] for r in paid)
                    for k in (
                        "price",
                        "floor",
                        "used",
                        "attempts",
                        "compact",
                        "verified",
                        "native",
                        "replay",
                        "work",
                        "production_used",
                        "verify_used",
                        "total",
                        "retained",
                        "improved",
                    )
                }
                totals.append(
                    dict(
                        horizon=horizon,
                        group=g,
                        policy=t,
                        owners=len(paid),
                        wins=sum(r["improved"] > 0 for r in paid),
                        peak=max(r["total"] for r in paid),
                        **aggregate,
                    )
                )
    save(root / "totals.tsv", totals, check)
    seal(
        root / "summary.json",
        [root / x for x in ("lock.json", "trajectories.tsv", "totals.tsv")],
        check,
    )
    print(digest(root / "summary.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
