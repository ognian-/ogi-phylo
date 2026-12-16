"""Reconstruct two donor arrival paths on Startmat with a stable contact dictionary."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

from d1_contacts import ARCHIVE, DIGESTS, SOURCES, SUITE, Menu, Union, digest
from flow_natural import Names, dump
from qualify_joint import require

# Ten distinct checked literals from the earlier host experiment. Two paths
# of five donors, weak interventions first and a record repair last.
PATHS = {
    "A": (
        "baseline",
        "chains-repairs",
        "low-combined-all",
        "combined-all",
        "record-low",
    ),
    "B": (
        "low-ordinary",
        "wide-repairs",
        "low-combined-paid",
        "wide-combined",
        "record-combined",
    ),
}
PINS = {
    "baseline": "7c7f835515da5b53d33225d0925ca74e1ad13e5b829f2e116fa0fc4e12056bd5",
    "chains-repairs": "3a72802bc4f6b531501870cd98d9ba683d869a6108db6176de609df10bcb362a",
    "low-combined-all": "6318cf847c8392fe473de2af059a499dbc1e5d227ccb490c3228843d70766a6d",
    "combined-all": "5c1c1747a1edb89ff078e5ba01c5514234df2c9c8f9f88664a3f978c632d318b",
    "record-low": "8fbc4a375bd24b9181cf4428939c248bf89112a5aa4000553f0f9d3231bd2895",
    "low-ordinary": "e94ebd1c0819a20bcb1fb8349f866eac5b255e7addea0982bdd7c3ec11c5fed8",
    "wide-repairs": "6f5393909f89094af2e681f3de8ef44a2dde1d4c96926f62d062c8ee71aab70b",
    "low-combined-paid": "610337567d2128570c0cced713eadd6db2fcdfaa5c09fba1a3a4729f92a592c0",
    "wide-combined": "f424e0990552aeb294f355c6277735047fd4f0c58bd04d60507e8a8b2c0f7f6b",
    "record-combined": "bb7654bee040459a36701a4507b55c4b204669495980024506f1e03d68b16e7b",
}


def paths(lane, n):
    sources = [SOURCES[1]]
    require(digest(sources[0]) == DIGESTS[1], "founder mismatch")
    for title in PATHS[lane][:n]:
        path = SUITE / "host" / title / "verify" / "witness.pb"
        require(digest(path) == PINS[title], "witness mismatch")
        sources.append(path)
    return sources


def pins(lane, n):
    return {str(p.relative_to(ARCHIVE)): digest(p) for p in paths(lane, n)}


def build(task):
    lane, out = task
    out.mkdir()
    names = Names()
    u = Union()
    for i, path in enumerate(paths(lane, len(PATHS[lane]))):
        u.add(path)
        # Reuse only the decoded donor union. Re-price every chart from scratch.
        with patch("flow_natural.menu_for", lambda _: Menu(u)):
            snap = names.snapshot(paths(lane, i), f"{lane}{i}")
        require(snap["inputs"] == pins(lane, i), "source mismatch")
        dest = out / f"{lane}{i}.json"
        dump(dest, snap)
        if i == 0:
            old = ARCHIVE / "atg-flow.32u9r9gL/natural/H.json"
            require(
                {**json.loads(old.read_text()), "name": f"{lane}0"}
                == json.loads(dest.read_text()),
                "starting chart mismatch",
            )
        print(dest, digest(dest), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--lane", choices=sorted(PATHS))
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    require(len(set(PINS.values())) == sum(map(len, PATHS.values())), "donor overlap")
    lanes = [args.lane] if args.lane else list(PATHS)
    with ProcessPoolExecutor(len(lanes)) as workers:
        list(workers.map(build, [(lane, args.out / lane) for lane in lanes]))


if __name__ == "__main__":
    main()
