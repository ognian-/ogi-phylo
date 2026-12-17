"""Measure horizon-dependent order reversals and late chart settlement."""

from pathlib import Path

import reversals_panel_horizons as past
import reversals_panel_switch as switches
from alternatives_rights import verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, require
from horizons_panel_start import LONG, SHORT, parser
from stitches_rights import save


def agreement(a, b, n):
    if min(len(a), len(b)) < n:
        return 0
    return int(
        past.compare(a[:n], b[:n])
        and all(x["used"] == y["used"] for x, y in zip(a[:n], b[:n], strict=True))
    )


def rows(x, y):
    (short, ps), (long, pl) = x, y
    results = []
    for group, c in sorted({(g, c) for g, c, _ in ps}):
        for family, a, b in (
            ("commit", (0, 1), (0, 1)),
            ("switch", (2, 3), (2, 3)),
            ("stay-or-switch0", (0, 2), (0, 2)),
            ("stay-or-switch1", (1, 3), (1, 3)),
        ):
            small = [(group, c, SHORT[i]) for i in a]
            big = [(group, c, LONG[i]) for i in b]
            early = [int(ps[k]["price"]) for k in small]
            late = [int(pl[k]["price"]) for k in big]
            first = small[0]
            common = agreement(short[first], long[big[0]], 2)
            shared = 4 if family == "commit" else 3
            # At the two horizons the return plans diverge after the third slice.
            exact = int(
                all(
                    agreement(short[i], long[j], shared)
                    for i, j in zip(small, big, strict=True)
                )
            )
            results.append(
                {
                    "group": group,
                    "case": c,
                    "family": family,
                    "probes": common,
                    "shared": shared,
                    "exact": exact,
                    "left": short[first][1]["left"],
                    "right": short[first][1]["right"],
                    "early0": early[0],
                    "early1": early[1],
                    "late0": late[0],
                    "late1": late[1],
                    **past.reversal(early, late),
                }
            )
    return results


def run(h, check):
    paths = [Path(p).resolve() for p in (__file__, past.__file__, switches.__file__)]
    for long in (False, True):
        root = h / "long" if long else h
        verify_pins(root / "summary.json")
        switches.run(h, long, check)
        paths.extend([root / "summary.json", root / "decomposition.json"])
    data = rows(past.stream(h), past.stream(h / "long"))
    require(len(data) == 320, "missing paired owner")
    path = h / "transfer.tsv"
    save(path, data, check)
    seal(h / "transfer.json", [*paths, path], check)
    print(digest(h / "transfer.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), a.check)
