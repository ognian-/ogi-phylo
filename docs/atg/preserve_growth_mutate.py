"""Chase exact integer replacements with coordinate edits of priced supports."""

from active_parity_project import trials
from preserve_growth import add, base_cli, finalize, load, panel
from preserve_growth_frontier import select


def run(a):
    s = load(a)
    pts = panel(s, a.points)
    s.pt = pts[0]
    known = set(s.keys.values())
    for k in range(a.rounds):
        paid = [s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys]
        center = pts[(k // 2) % len(pts)] if k % 2 == 0 else s.x
        additions = {}
        for j in range(0, len(paid), 18):
            keys = [
                r
                for r in dict.fromkeys(trials(s.codes, paid[j : j + 18], center, True))
                if r not in known
            ]
            if not keys:
                continue
            additions.update(select(s, keys, pts, a.probe))
            known.update(keys)
        v = add(s, a.name + str(k), additions, pts)
        if not v or v > 624.00001:
            break
    finalize(s, a)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--rounds", type=int, default=3)
    cli.add_argument("--probe", type=int, default=60)
    run(cli.parse_args())
