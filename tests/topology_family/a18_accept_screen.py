"""Exploratory fallback at the lift's explicit work limits."""
from fractions import Fraction
from pathlib import Path
import sys

from a18_accept_lock import PANELS, read, write


def main():
    d = Path(sys.argv[1])
    summary = []
    for tag in PANELS:
        lift, features, measured, frozen = (read(d / f"{tag}.{suffix}.tsv")
                                            for suffix in ("lift", "features", "solo", "ranks"))
        actual = [int(r["actual"]) for r in measured]
        hybrid, missing, capped = [], 0, 0
        for obs, feature, gain in zip(lift, features, actual, strict=True):
            if obs["capped"] == "1":
                capped += 1
                hybrid.append(Fraction(int(feature["inside"]) * int(feature["marked"]), int(feature["p_inside"])))
            else:
                hybrid.append(int(obs["d2"]))
                missing += hybrid[-1] != gain
        joint = [int(r["joint"]) for r in frozen]
        fallback = sorted(range(len(lift)), key=hybrid.__getitem__, reverse=True)
        ideal = sorted(actual, reverse=True)
        for k in (16,64,256,1024):
            summary.append((tag, len(lift), capped, missing, sum(v == y for v,y in zip(actual,hybrid,strict=True)),
                            k, sum(actual[i] for i in joint[:k]), sum(actual[i] for i in fallback[:k]),
                            sum(ideal[:k]), sum(actual)))
    write(d / "d10-accept-screen.tsv",
          "panel offers capped uncapped_errors fallback_exact k joint fallback oracle standalone_total", summary)


if __name__ == "__main__":
    main()
