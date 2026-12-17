"""Apply the frozen opening predictors to a third, independent cohort."""

from hashlib import sha256
from pathlib import Path
from time import process_time

import futures_rights as rights
from construct_panel_donors import seal
from frontier_actions import read, require
from futures_hold_start import SEED
from futures_race_lock import load
from futures_race_model import predict
from futures_race_profile import packet
from futures_rights_choices import run
from stitches_rights import save

FIELDS = ("direct_survive", "temporal_gain", "quarter_gain", "shuffle_gain", "uniform")


def freeze(study, check):
    root = study / "hold"
    target = root / "race"
    files = [
        Path(__file__).resolve(),
        root / "rights/plan.json",
        study / "race/frozen.npz",
        study / "tail/models.tsv",
        root / "rights/menu.json",
        root / "rights/tbr.json",
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "futures_hold_start",
                "futures_race_profile",
                "futures_race_model",
                "futures_tail_paths",
                "futures_tail_fit",
                "futures_tail_grade",
            )
        ],
    ]
    tic = process_time()
    inputs = [r for r in packet(root / "rights", SEED, files) if r["stage"] == "menu"]
    estimates = list(predict(load(study / "race")["menu"], inputs))
    require(len(estimates) == 80, "coverage")
    for r in estimates:
        r["uniform"] = int.from_bytes(
            sha256(f"{SEED}/{r['group']}/{r['case']}".encode()).digest()[:8], "big"
        )
    for g in ("base", "multi"):
        cases = [r for r in estimates if r["group"] == g]
        for field in FIELDS:
            for i, r in enumerate(
                sorted(cases, key=lambda row, f=field: (-row[f], row["case"]))
            ):
                r["buy_" + field] = int(i < len(cases) // 4)
    path = target / "decisions.tsv"
    save(path, estimates, check)
    print("seconds", process_time() - tic)
    require(read(target / "plan.json")["seed"] == SEED, "wrong plan")
    seal(target / "lock.json", [*files, path], check or (target / "lock.json").exists())


if __name__ == "__main__":
    cli = rights.configuration()
    opts = cli.parse_args()
    base = Path(opts.archive).resolve()
    cpus = list(map(int, opts.cpus.split(",")))
    rights.PRIOR = str(base.parent / rights.PRIOR)
    run(base / "hold", "tbr", cpus, opts.check)
    freeze(base, opts.check)
    run(base / "hold", "label", cpus, opts.check)
