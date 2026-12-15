"""Check native child rotation against the frozen exhaustive neutral-contact oracle."""

import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import wait_oracle as oracle

ROOT = oracle.ARCHIVE.parents[1] / "atg-wait.5ey9ExxY/oracle"
PINS = {
    "plan.json": "d9093060513e41fec814ecf1ab1d11c04aa4e0822f18081ac5a9c9ed4cf6251a",
    "exact.tsv": "9faae41d963b32ef975914ac0d9b8f958a6d272a5b7a3cc30aade385ba21bc15",
    "calls.tsv": "b01319d331c3f4a062d0cd233f6c6ce264e348ad14f9ffd06766d8c4bd3dbb4c",
}
TRIALS = (4, 8, 16, 32, 64)
LARGE = 100_000_000


def references():
    for name, pin in PINS.items():
        oracle.require(oracle.digest(ROOT / name) == pin, name)
    oracle.require(
        oracle.digest(Path(oracle.__file__))
        == oracle.read(ROOT / "plan.json")["driver"],
        "changed oracle",
    )
    with (ROOT / "exact.tsv").open() as f:
        truth = {r["case"]: r for r in csv.DictReader(f, delimiter="\t")}
    with (ROOT / "calls.tsv").open() as f:
        old = {(r["case"], r["tag"]): r for r in csv.DictReader(f, delimiter="\t")}
    return truth, old


def compare(entry, truth, old, out, binary):
    key = entry[0]
    paths, labels, o, ids = oracle.restore(entry)
    facts = oracle.census(key, o)
    oracle.fields(
        truth[key], {k: ("" if v is None else str(v)) for k, v in facts.items()}, key
    )
    plain, _, rotated = oracle.layout(o, ids)
    folder = out / key
    if binary:
        folder.mkdir()
    tests = [("all", 4, oracle.LIMIT)]
    if key.startswith("control-"):
        tests.extend(("control", n, LARGE) for n in TRIALS)
    rows = []
    for group, n, limit in tests:
        for mode, packets in (("ordered", plain), ("rotate", rotated)):
            dest = folder / f"{group}-{mode}-{n}"
            args = [
                "--root-work",
                str(limit),
                "--neutral-mode",
                "slots",
                "--neutral-panel",
                str(oracle.PANEL),
                "--neutral-triples",
                str(n),
                "--seed",
                str(oracle.SEED),
            ]
            if mode == "rotate":
                args.append("--neutral-rotate")
            report = oracle.execute(binary, paths, dest, args)
            oracle.require(
                report["verified"]
                and report["scope"] == "witness_only"
                and report["work"] <= limit,
                dest,
            )
            settings = report["settings"]
            oracle.fields(
                settings,
                {
                    "neutral_mode": "slots",
                    "neutral_panel": oracle.PANEL,
                    "neutral_triples": n,
                    "seed": oracle.SEED,
                    "root_work": limit,
                },
                dest,
            )
            oracle.require(
                settings.get("neutral_rotate", False) == (mode == "rotate"), dest
            )
            _, marks, total, ua = oracle.observe(dest / "witness.pb", o.lookup, labels)
            oracle.fields(report, {"total": total, "ua": ua}, dest)
            details = oracle.check_neutral(
                o, ids, facts, packets, dest, report, "slots", oracle.SEED, n, marks
            )
            q = report["neutral"]
            predicted = int(truth[key][f"{mode}_price{n}"])
            oracle.require(oracle.packet_cost(o, q["trials"]) == predicted, dest)
            original = old.get((key, f"slots-{n}"))
            if mode == "ordered" and original:
                oracle.fields(
                    original,
                    {
                        "total": str(total),
                        "ua": str(ua),
                        "marks": ",".join(map(str, marks)),
                    },
                    dest,
                )
            rows.append(
                {
                    "case": key,
                    "group": group,
                    "mode": mode,
                    "n": n,
                    "limit": limit,
                    "work": report["work"],
                    "triple_work": q["triple_work"],
                    "scanned": q["scanned"],
                    "trials": len(q["trials"]),
                    "feasible": details["trials_feasible"],
                    "improving": details["trials_improving"],
                    "total": total,
                    "ua": ua,
                    "winner": q["winner"],
                    "triple": q["triple"],
                    "marks": ",".join(map(str, marks)),
                    "trial_price": predicted,
                    "saved": o.base - total,
                    "gain2": facts["through2"] - total,
                    "cost_minus_degree3": total - facts["through3"],
                    "gap": total - o.best,
                }
            )
    return rows


def summary(rows):
    base = {(r["case"], r["group"], r["n"]): r for r in rows if r["mode"] == "ordered"}
    for group, n, mode in dict.fromkeys((r["group"], r["n"], r["mode"]) for r in rows):
        selected = [
            r for r in rows if (r["group"], r["n"], r["mode"]) == (group, n, mode)
        ]
        original = [base[r["case"], group, n] for r in selected]
        gains = [
            a["total"] - b["total"] for a, b in zip(original, selected, strict=True)
        ]
        yield {
            "group": group,
            "mode": mode,
            "n": n,
            "pools": len(selected),
            "wins": sum(g > 0 for g in gains),
            "losses": sum(g < 0 for g in gains),
            "triple_winners": sum(r["winner"] == "triple" for r in selected),
            **{
                k: sum(r[k] for r in selected)
                for k in (
                    "work",
                    "triple_work",
                    "trials",
                    "feasible",
                    "improving",
                    "saved",
                    "gain2",
                    "cost_minus_degree3",
                    "gap",
                )
            },
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    opt = parser.add_mutually_exclusive_group(required=True)
    opt.add_argument("--binary", type=Path)
    opt.add_argument("--check", action="store_true")
    parser.add_argument("--workers", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    folder = args.out.resolve()
    binary = args.binary.resolve() if args.binary else None
    if binary:
        folder.mkdir(exist_ok=True)
    truth, old = references()
    manifest = folder / "plan.json"
    pin = oracle.digest(binary) if binary else oracle.read(manifest)["binary"]
    oracle.save(
        manifest,
        {
            "binary": pin,
            "driver": oracle.digest(Path(__file__)),
            "reference": PINS,
            "all_limit": oracle.LIMIT,
            "all_trials": 4,
            "control_limit": LARGE,
            "control_trials": list(TRIALS),
        },
        args.check,
    )
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        batches = executor.map(
            lambda entry: compare(entry, truth, old, folder, binary), oracle.archive()
        )
        rows = [r for batch in batches for r in batch]
    oracle.require(len(rows) == 144, "missing measurement")
    if binary:
        oracle.require(oracle.digest(binary) == pin, "changed binary")
    oracle.table(folder / "calls.tsv", rows, args.check)
    oracle.table(folder / "summary.tsv", list(summary(rows)), args.check)
    print(len(rows), "native invocations checked")


if __name__ == "__main__":
    main()
