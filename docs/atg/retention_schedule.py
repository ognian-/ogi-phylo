"""Post-hoc staggered controls with frozen models and independent native replay."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from retention_trials import digest, read, save, trial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--workers", type=int, default=3)
    args = parser.parse_args()
    base = args.folder.resolve()
    out = base / "contrast"
    plan = read(base / "PLAN.json")
    frozen = read(base / "frozen.json")
    if (
        frozen["plan"] != digest(base / "PLAN.json")
        or plan["binary"] != digest(Path(plan["exe"]))
        or plan["replay"] != digest(Path(plan["helper"]))
        or plan["driver"] != digest(Path(__file__).with_name("retention_trials.py"))
    ):
        raise ValueError("unexpected study or binary")
    out.mkdir(exist_ok=True)
    spec = {
        "stage": "post-hoc",
        "frozen": digest(base / "frozen.json"),
        "driver": digest(Path(__file__)),
        "model": "direct",
        "batch": 1,
    }
    manifest = out / "PLAN.json"
    if manifest.exists():
        if read(manifest) != spec:
            raise ValueError("contrast changed")
    else:
        save(manifest, spec)

    def branch(case):
        inputs = Path(plan["inputs"]) / case
        if plan["pins"][case] != [digest(inputs / f"{i}.pb") for i in range(3)]:
            raise ValueError(f"changed inputs {case}")
        trial(
            out,
            plan,
            case,
            "spread_direct",
            order="predictive",
            token=frozen["tokens"]["direct"],
            batch=1,
        )
        return case

    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        for i, case in enumerate(pool.map(branch, plan["held"]), 1):
            print(i, case, flush=True)


if __name__ == "__main__":
    main()
