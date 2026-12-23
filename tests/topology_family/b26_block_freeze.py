"""Wave-one blocker listings, frozen before T26 continuations."""
from argparse import ArgumentParser
from pathlib import Path

from a15_founder import check, table
from a15_founder_native import digest
from b26_block import Avoid, census
from t20_menu import encode
from t25_response_acquire import Physical, writepins


HERE = Path(__file__).parent
LOCK = "b3d2e16f988645c1461629d2ea67b195abe443876c02cc8b0fb3ad86b8910945"
FILES = ("protocol.txt", "receivers.tsv", "predictions.tsv")
VIEW = ("group packet price count factors blockers screen_pairs "
        "stress1 count1 stress2 count2 rights")
PRE = "group packet width ban gap n gap1 n1 gap2 n2"


def opening(e, folder, g):
    from t26_live import load, packets
    _, menu, _, _, _, bought = load(e, folder, g)
    choices = list(packets(e, folder, g))[:8]
    if not choices:
        check(not bought, "missing selected packet")
        return menu, [frozenset()]
    check(choices and choices[0] == bought and bought <= menu and
          len(set(choices)) == len(choices), "T26 opening changed")
    base = menu-bought
    check(all(len(p) == 4 and not base & p for p in choices), "packet not entirely new")
    return base, choices


def freeze(root, folder, out):
    out.mkdir(exist_ok=True, parents=True)
    spec = HERE/"b26_block_protocol.txt"
    check(digest(spec) == LOCK, "changed protocol")
    heads, predictions = [], []
    e = Physical(root, "d10")
    for g in range(10):
        base, choices = opening(e, folder, g)
        for j, p in enumerate(choices):
            menu = base | p
            others = [q for q in choices if q != p]
            price, count, factors, bans = census(e, menu)
            screens = [Avoid(e, menu.union(*others[:h])) for h in range(3)]
            check(screens[0].base == (price, count), "opening census disagreement")
            for ban in bans:
                labels = [v for screen in screens for v in screen.quote(ban)]
                check(labels[0] != 0, "winner survived a blocker")
                predictions.append([g, j, len(ban), encode(ban), *labels])
            heads.append([g, j, price, count, len(factors), len(bans),
                          sum(t.pairs for t in screens), *screens[1].base, *screens[2].base,
                          encode(p) or "-"])
        print("frozen", g, len(choices), "receivers", len(predictions), "cumulative bans",
              flush=True)
    (out/"protocol.txt").write_bytes(spec.read_bytes())
    table(out/"receivers.tsv", VIEW, heads)
    table(out/"predictions.tsv", PRE, predictions)
    lock = out/"freeze.sha256"
    lock.write_text(writepins(out, FILES))
    print("B26 wave-one lock", digest(lock))


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("temporal", type=Path)
    parser.add_argument("out", type=Path)
    a = parser.parse_args()
    freeze(a.data, a.temporal, a.out)
