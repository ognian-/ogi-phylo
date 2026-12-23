"""Match a different-middle opportunity to a stricter standalone fallback."""
from pathlib import Path
import sys
from b25_enrich_report import table, tsv


def match(x, check=False):
    candidates = {}
    seen = set()
    for r in table(x / "roles/prices.tsv"):
        i = int(r["case"])
        if int(r["remote_change"]):
            assert int(r["remote_change"]) == 1
            seen.add(i)
        if r["lead"] == "0":
            candidates[i] = [int(r["middle"], 16), int(r["tied_value"])]
        candidates[i].extend((int(r["lower"]), int(r["upper"])))
    output = []
    for r in table(x / "roles/orders.tsv"):
        if r["kind"] != "remote":
            continue
        i = int(r["case"])
        seen.remove(i)
        m, gain, l, u, x1, y1 = candidates[i]
        eligible = int(r["leader"])
        other = int(r["other_l"]), int(r["other_u"])
        second = int(r["second"])
        assert (l, u) == (int(r["lower"]), int(r["upper"])) or eligible == 1
        for a, first in enumerate(((l, u), (x1, y1))):
            assert set(first).isdisjoint(other) == (a == eligible)
        # Incompatible clades cannot occur in a named tree together.
        # Either right in a packet necessitates its own middle.
        alternatives = [(v, j) for j, (n, v, *_) in candidates.items() if m & n and m & ~n and n & ~m]
        higher = [(v, j) for v, j in alternatives if v > second]
        fallback, j = min(higher)
        f, g = candidates[j][2:4]
        assert {f, g}.isdisjoint((l, u, x1, y1))
        assert gain == int(r["first"])
        exact = int(r["joint"])
        output.append([i, eligible, l, u, x1, y1, *other, f, g, j, gain, second, exact, fallback,
                       len(alternatives), len(higher), sum(gain + v < exact for v, _ in higher)])
    assert not seen
    tsv(x, "remote.tsv", "case legal_lead l0 u0 l1 u1 second_l second_u fallback_l fallback_u "
        "fallback_id first_gain second_gain joint_gain fallback_gain incompatible better_alone reversed", output, check)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    match(Path(sys.argv[1]))
