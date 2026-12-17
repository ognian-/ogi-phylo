"""Check whether swapping two equal-length blocks preserves more than the final price."""

from pathlib import Path

from alternatives_rights import verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, require
from reversals_panel_horizons import stream
from reversals_panel_live import LONG, SHORT
from reversals_panel_start import parser
from stitches_rights import save


def sequence(trail):
    return tuple(
        tuple(
            z
            for row in trail
            if int(row["cursor"]) == k
            for z in row["binding"].split(",")
            if z
        )
        for k in range(2)
    )


def run(h, check):
    paths = [h / "horizons.json"]
    rows = []
    for root, policies in [(h, SHORT), (h / "long", LONG)]:
        verify_pins(root / "audit.json")
        paths.append(root / "audit.json")
        steps, data = stream(root)
        for g, c, p in steps:
            if p != policies[2]:
                continue
            keys = [(g, c, arm) for arm in policies[2:4]]
            a, b = [steps[k] for k in keys]
            x, y = [data[k] for k in keys]
            one, two = sequence(a), sequence(b)
            require(all(one) and all(two), "missing probe")
            rows.append(
                {
                    "horizon": "short" if root == h else "long",
                    "group": g,
                    "case": c,
                    "equal_allocations": int(
                        tuple(map(len, one)) == tuple(map(len, two))
                    ),
                    "same_steps": int(one == two),
                    "same_final_positions": int(
                        all(i[-1] == j[-1] for i, j in zip(one, two, strict=True))
                    ),
                    "same_local": int(
                        all(a[-1][k] == b[-1][k] for k in ("left", "right"))
                    ),
                    "same_score": int(x["price"] == y["price"]),
                    "same_witness": int(a[-1]["witness"] == b[-1]["witness"]),
                    "same_source": int(a[-1]["source"] == b[-1]["source"]),
                    "same_work": int(x["total"] == y["total"]),
                    "same_floor": int(x["floor"] == y["floor"]),
                }
            )
    path = h / "permute.tsv"
    save(path, rows, check)
    seal(h / "permute.json", [*paths, Path(__file__).resolve(), path], check)
    print(len(rows), digest(h / "permute.json"))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), a.check)
