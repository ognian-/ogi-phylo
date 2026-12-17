"""Reconcile each scheduler's full meter, endpoint owners, cursor ancestry and matched probes."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from futures_rights import RESERVE, cost
from futures_tail_fit import probe
from reversals_panel_live import LONG, SHORT, schedule
from reversals_panel_start import parser
from stitches_rights import SCAN, collection, owner, save
from stitches_rights_grade import verify_call

DEBITS = ("producer", "proof_work", "verify", "other")


def lineage(plan, row):
    run = Path(row["folder"]) / "run"
    events = ledger(run)
    commits = {e["snapshot"]: e for e in events if e["event"] == "commit"}

    def initial(k):
        return int(plan[{"t": "current", "l": "challenger"}[k]])

    prices = [initial(k) for k in plan["cursor"]]
    prior = min(prices) if prices else int(plan["current"])
    expected = plan["policy"] if prices else ""
    result = []
    searches = [e for e in events if e["event"] == "search"]
    for i, e in enumerate(searches):
        key = e["dir"]
        step = commits[key]
        require(
            step["total"] == e["total"] <= prior and step["jobs"] <= 2 * i + 2,
            "lost grammar witness",
        )
        require(digest(run / key / "witness.pb") == step["witness_sha256"], "witness")
        cur = None
        hashes = []
        if prices:
            cur = int(expected[i])
            require(
                e["cursor"] == cur and e["cursor_before"] == prices[cur],
                "cursor ancestry",
            )
            for job in ledger(run / key):
                if job["event"] != "cursor":
                    continue
                require(
                    job["index"] == cur
                    and job["before"] == prices[cur]
                    and job["after"] <= job["before"],
                    "local lineage",
                )
                prices[cur] = job["after"]
                hashes.append(digest(Path(job["path"])))
            require(prices[cur] == e["cursor_after"], "stale local")
        result.append(
            {
                "group": row["group"],
                "case": row["case"],
                "policy": plan["policy"],
                "round": i + 1,
                "jobs": step["jobs"],
                "cursor": cur,
                "start": prior,
                "price": step["total"],
                "left": prices[0] if prices else "",
                "right": prices[1] if prices else "",
                "binding": ",".join(hashes),
                "used": int(row["spent"]) + RESERVE + step["online_used"],
                "witness": step["witness_sha256"],
                "source": step["source_sha256"],
                "generation": step["generation"],
            }
        )
        prior = step["total"]
    require(prior == int(row["price"]), "stale global")
    return result


def shared(a, b):
    return all(a[k] == b[k] for k in a if k != "policy")


def compare(inputs, results, policies, histories):
    out = []
    for group, case in inputs:
        arms = [results[group, case, p] for p in policies[:4]]
        cuts = [histories[group, case, p] for p in policies[:4]]
        baseline = probe(arms[0]["folder"])
        for r, history in zip(arms, cuts, strict=True):
            require(
                probe(r["folder"]) == baseline
                and r["limit"] == arms[0]["limit"]
                and r["spent"] == arms[0]["spent"],
                "different probes",
            )
            require(
                len(history) >= 2
                and all(shared(history[i], cuts[0][i]) for i in range(2)),
                "paid prefix diverged",
            )
        for side in range(2):
            c, s = cuts[side], cuts[side + 2]
            boundary = 2 + (len(policies[side]) - 2) // 2
            n = min(len(c), len(s), boundary)
            require(
                all(shared(c[i], s[i]) for i in range(n)), "different switch checkpoint"
            )
            index = n - 1
            keep, turn = arms[side], arms[side + 2]
            after = int(keep["price"])
            switched = int(turn["price"])
            out.append(
                {
                    "group": group,
                    "case": case,
                    "first": side,
                    "keep": keep["policy"],
                    "turn": turn["policy"],
                    "jobs": c[index]["jobs"],
                    "eligible": int(n == boundary),
                    "both_launched": int(len(c) > boundary and len(s) > boundary),
                    "gap": baseline[0][0] - baseline[1][0],
                    "left": c[index]["left"],
                    "right": c[index]["right"],
                    "before": c[index]["price"],
                    "commit": after,
                    "return": switched,
                    "saving": after - switched,
                    "lb_delta": int(turn["floor"]) - int(keep["floor"]),
                    "work_delta": int(turn["total"]) - int(keep["total"]),
                }
            )
    return out


def evaluate(plan, r, prefix, cache):
    start, tbr, label, scan, timing = prefix
    selected = [start, tbr]
    dual = bool(plan["cursor"])
    if dual and label["folder"]:
        selected.append(label)
    selected.append(r)
    receipts = []
    for p in selected:
        f = p["folder"]
        if f not in cache:
            cache[f] = verify_call(p, start)
        receipts.append(cache[f])
    cap = plan["cap"]
    native = 0
    generation = int(start["generator"])
    scanner = int(scan["work"])
    menu = cost(timing)
    require(
        scanner == int(tbr["charge"]) <= SCAN
        and int(label["charge"]) == menu
        and digest(Path(scan["path"])) == scan["pin"],
        "external price",
    )
    activation = generation + RESERVE
    for i, x in enumerate(receipts):
        if i == 1:
            require(activation + SCAN <= cap, "scanner grant")
            activation += scanner
        if dual and i == 2:
            activation += menu
        require(activation + x["limit"] <= cap, "public ledger overrun")
        if i == len(receipts) - 1:
            require(
                activation == int(r["spent"]) + RESERVE == plan["spent"] + RESERVE
                and activation + x["limit"] == cap,
                "tail lease",
            )
        activation += x["work"]
        native += x["work"]
    charges = {k: sum(int(v[k]) for v in selected) for k in DEBITS}
    require(
        sum(charges.values()) == native and activation == int(r["total"]) <= cap,
        "meter",
    )
    low = max(receipts, key=lambda x: x["lower"])
    require(
        low["lower"]
        == int(r["floor"])
        <= int(r["price"])
        == min(e["total"] for e in receipts),
        "wrong owners",
    )
    if low["lower"]:
        low = cache[r["issuer"]]
        require(
            int(r["floor"]) == low["lower"] and Path(low["proof"]).is_file(),
            "bound owner",
        )
    require(
        int(r["jobs"]) <= 2 * plan["rounds"] and r["policy"] == plan["policy"], "jobs"
    )
    return {
        "group": r["group"],
        "case": r["case"],
        "policy": r["policy"],
        "score": int(r["price"]),
        "floor": low["lower"],
        "witness": receipts[-1]["witness"],
        "proof": low["proof"],
        "retained": int(low["lower"] > receipts[-1]["lower"]),
        "start_floor": receipts[0]["lower"],
        "tbr_floor": receipts[1]["lower"],
        "terminal_floor": receipts[-1]["lower"],
        "allowance": cap,
        "total": activation,
        "reserve": RESERVE,
        "generator": generation,
        "scanner": scanner,
        "menu": menu if dual else 0,
        **charges,
        "jobs": int(r["jobs"]),
        "requested": plan["rounds"] * 2,
        "full": int(int(r["jobs"]) == plan["rounds"] * 2),
        "stop": r["stop"],
        "paid_cpu": sum(float(e["paid_cpu"]) for e in selected) + float(scan["cpu_s"]),
        "replay_cpu": sum(float(e["replay_cpu"]) for e in selected),
        "peak_kib": max(int(e["peak_kib"]) for e in selected),
    }


def run(h, long, check):
    root = h / "long" if long else h
    policies = LONG if long else SHORT
    files = [
        root / "paid.json",
        root / "launch.json",
        *(
            h / "rights" / (s + ".json")
            for s in ("start", "opening", "menu", "tbr", "label")
        ),
    ]
    for f in files:
        verify_pins(f)
    plans, starts = schedule(h, long)
    data = {(*owner(r), r["policy"]): r for r in read_rows(root / "live.tsv")}
    require(len(data) == len(plans), "eligibility")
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
    pairs = compare(keys, data, policies, history)
    for name, batch in [
        ("accounts", accounts),
        ("marks", [r for trail in history.values() for r in trail]),
        ("switches", pairs),
    ]:
        path = root / (name + ".tsv")
        save(path, batch, check)
        files.append(path)
    seal(
        root / "audit.json",
        [
            *files,
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("stitches_rights_grade.py"),
        ],
        check,
    )
    print(root, len(accounts), len(cache), len(pairs), digest(root / "audit.json"))


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("--long", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.long, a.check)
