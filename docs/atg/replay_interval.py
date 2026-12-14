"""Combine a new Startmat literal with a native proof on the pinned Source."""

import argparse
import json
import shutil
from hashlib import sha256
from pathlib import Path

from qualify_shells import PANEL, inputs
from shell_replay import certify, check_shell, require, shell_plan, verify


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("witness", type=Path)
    parser.add_argument(
        "output", type=Path, help="new directory for inputs and evidence"
    )
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument(
        "--automatic", action="store_true", help="discover the projection"
    )
    parser.add_argument("--work", type=int)
    parser.add_argument("--millis", type=int, default=600_000)
    parser.add_argument(
        "--replay-with", type=Path, help="additional independent executable"
    )
    parser.add_argument("--expect-upper", type=int)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    literal = args.witness.resolve(strict=True)
    source, _, _, entry = inputs(args.panel, "startmat-witness")
    recipe = json.loads(Path(__file__).with_name("projection.json").read_text())
    sites = recipe["complement"]
    groups = list(map(tuple, recipe["groups"]))
    plan = None if args.automatic else shell_plan(sites, groups)
    units = (
        args.work if args.work is not None else (120 if args.automatic else 5) * 10**9
    )
    limits = units, 4 << 30, args.millis
    out = args.output.resolve()
    out.mkdir()
    shutil.copyfile(source, out / "source.pb")
    shutil.copyfile(literal, out / "witness.pb")
    pins = {
        "producer": binary,
        "source": out / "source.pb",
        "witness": out / "witness.pb",
    }
    if args.replay_with:
        pins["independent"] = args.replay_with.resolve(strict=True)
    digests = {key: sha256(path.read_bytes()).hexdigest() for key, path in pins.items()}
    (out / "sha256.json").write_text(json.dumps(digests, indent=2) + "\n")

    h, rows = certify(binary, out, witness=True, limits=limits, plan=plan)
    for key in ("reference_sha256", "observations_sha256"):
        require(h[key] == entry["identity"][key], key)
    require(h["witness_pin_available"] and h["upper_available"], "missing literal")
    require(bool(h["plan_available"]) == (plan is not None), "unexpected proof mode")
    if plan:
        check_shell(h, rows, sites, groups, 31825, 11228, 9731)
    if args.expect_upper is not None:
        require(h["upper_bound"] == args.expect_upper, "unexpected upper endpoint")
    if args.replay_with:
        v, _ = verify(
            pins["independent"], out, witness=True, limits=limits, name="independent"
        )
        for key in ("lower_bound", "upper_bound", "actual_ua", "globally_optimal"):
            require(h[key] == v[key], key)
    print(
        f"{h['lower_bound']} <= OPT <= {h['upper_bound']}, actual UA {h['actual_ua']}, "
        f"gap {h['upper_bound'] - h['lower_bound']}, stop {h['stop']}"
    )


if __name__ == "__main__":
    main()
