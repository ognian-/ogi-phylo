"""Pay all distinct d10 tied witnesses from weighted TBR within the original chart."""

from argparse import ArgumentParser
from pathlib import Path

from frontier_actions import digest, read, table
from preserve_rights_open import invoke
from repairs_signal import encode, forest, report, requests, require
from repairs_signal_native import opening


def run(root, check):
    folder = root / "signal/combine"
    folder.mkdir(exist_ok=True)
    g = forest(root, "d10", True)
    result = []
    menus = []
    seen = {g.witness}
    for arm in ["target", "descent", "control", "shuffle"]:
        log = root / "signal" / arm / "d10/walk.log"
        proposals = requests(root, g, arm)
        _, _, final = report(g, log.read_text(), proposals)
        for i, t in enumerate(final):
            if t in seen:
                continue
            seen.add(t)
            path = folder / f"{arm}-{i}.pb"
            val, ua = encode(g, t, path, check)
            require(val == 629, "different score")
            menus.append(
                {
                    "arm": arm,
                    "idx": i,
                    "target": proposals[i][0],
                    "cost": val,
                    "ua": ua,
                    "new_clades": g.value(t),
                    "sha": digest(path),
                    "donor": str(path),
                }
            )
    print("unique", len(menus), flush=True)
    table(folder / "donors.tsv", menus, check=check or (folder / "donors.tsv").exists())
    orig, snapshot = opening(root, "d10")
    meta = read(orig / "RESULT.json")
    owner = {
        "reference": meta["reference_sha256"],
        "alignment": meta["observations_sha256"],
    }
    pre = root / "release/prune"
    for i in range(0, len(menus), 6):
        group = menus[i : i + 6]
        path = folder / f"pay-{i}"
        cmd = [
            pre / "bin/larch3",
            "joint",
            "--source",
            orig / "source.pb",
            "--shared-grammar",
            "--grammar-snapshot",
            snapshot,
            "--out",
            path / "run",
            "--unguided",
            "--rounds",
            0,
            "--proof-candidates",
            0,
            "--proof-work",
            128000,
            "--proof-total-work",
            128000,
            "--proof-preflight",
            "--verify-work",
            1000000,
            "--seed",
            788039,
        ]
        for m in group:
            cmd.extend(["--donor", m["donor"]])
        audit, steps = invoke(pre, path, cmd, owner, 15, check)
        require(len(steps) == len(group) + 1 and steps[0]["total"] == 629, "branch")
        print(i, [(r["accepted"], r["total"]) for r in steps[1:]], flush=True)
        for j, r in enumerate(steps[1:]):
            require(r["offered_total"] == 629 and r["total"] <= 629, "wrong literal")
            result.append(
                {
                    "group": i,
                    "idx": j,
                    "total": r["total"],
                    "accepted": int(r["accepted"]),
                    "delta_edges": r["edges"] - steps[j]["edges"],
                    "donor": group[j]["donor"],
                    "group_work": audit["work"],
                    "receipt": audit["receipt"],
                }
            )
    if result:
        table(
            folder / "results.tsv",
            result,
            check=check or (folder / "results.tsv").exists(),
        )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.check)
