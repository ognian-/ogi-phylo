"""Frozen U32 sources. No solved window, grant outcome or oracle enters selection."""
from argparse import ArgumentParser
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random

from campaign import table
from optimal import check
from u29_region import PUB, encode
from u30_run import rows
from u30_window import Source
from u31_windows import HEAD, Local, real, record, shuffle

LOCK = "2c04dd65ad8e6e8ac5f61169dd8060ac32a1eb4037c562e9a1f01854f8280193"
A31 = "larch3-A31-B31.hrSfmI5A"
A30 = "larch3-A30-B30.H0IyfLus"
STATE = "state grammar paid_mask inherited_mask payment version trigger payments"
CONDITION = "region source rank input "+STATE
PANELS = ("real", "donor", "random", "regression")


def starts(base, name, n, panel, excluded=()):
    r = min(base.candidates(n), key=lambda w: (w.span in excluded, w.lower, w.span))
    r.name, r.panel, r.fresh = name, panel, int(r.span not in excluded)
    r.compact()
    check(r.full(r.start) == r.score, "bad original tree")
    yield r
    z = copy(r)
    z.name, z.panel = name+"-shuffled", panel+"-shuffled"
    z.start = shuffle(n, f"U32/{name}/{n}")
    z.score = z.price(z.start)
    check(z.full(z.start) == z.score, "bad shuffled start")
    yield z


def windows(root):
    past = rows(PUB/"A29-B29/u29-windows.tsv")+rows(root/A30/"unified/walk/inputs.tsv")
    for old in real(root):
        if old.panel != "natural":
            continue
        case, origin = old.name.split("-")
        used = {sum(int(m,16) for m in r["blocks"].split(",")) for r in past
                if (r["case"],r["start"]) == (case,origin)}
        used.add(old.span)
        check(len(used) == 5, "old window history")
        yield from starts(old.base, old.name, 11, "real", used)


def donors(root, receipts):
    old = root/A31
    offers = rows(PUB/"A31-B31/t31-forecast-offers.tsv")
    states = {z["state"]: z for z in rows(old/"exchange/states.tsv")}
    for g in range(10):
        offer, = [z for z in offers if z["group"] == str(g) and z["lane"] == z["replicate"] == "0"
                  and z["origin"] == "low"]
        key = f"T31/{g}/0/0/refill/"+offer["name"]
        state, grant = states[key+"/install"], states[key+"/grant1"]
        folder = old/"live"/f"donors-{g}-0"
        source = offer["source"]
        row, = [z for z in rows(folder/"donors.tsv") if z["source"] == source]
        base = Source(folder/"donor"/source/"start.pb", int(offer["price"]))
        check(grant["parent"] == state["state"] and grant["source"] == source and
              grant["rank"] == offer["rank"] and grant["native_input"] == row["start_pb"] == base.pin
              and state["paid_mask"] == offer["mask"] and state["count"] == offer["count"]
              and state["price"] == row["price"] == offer["price"], "unfunded donor")
        name = f"donor-{g}"
        receipts.append((name, source, offer["rank"], base.pin, *(state[k] for k in STATE.split())))
        yield from starts(base, name, 10, "donor")


def synthetic(name, panel, ancestor, tips, tree):
    def code(x):
        return "".join("1248"["ACGT".index(a)] for a in x)
    key = sha256(" ".join((ancestor,*tips,tree)).encode()).hexdigest()
    r = Local(dict(region=name, panel=panel, n=len(tips), width=len(ancestor), offset=0,
                   start=tree, above=code(ancestor), tips=",".join(map(code,tips))))
    return record(r,key)


def fresh():
    for n in (8,9,10):
        for width, k in ((8,2),(12,3),(16,4),(20,4)):
            for j in range(3):
                name = f"random-{n}-{width}-{j}"
                rng = Random("U32/"+name)
                a, *tips = ["".join(rng.choice("ACGT"[:k]) for _ in range(width)) for _ in range(n+1)]
                yield synthetic(name, "random", a, tips, encode(shuffle(n,"U32/"+name+"/start")))


def regression(root):
    for group in ("real","synth"):
        for z in rows(root/A31/"unified"/group/"inputs.tsv"):
            yield tuple(z[k] for k in HEAD.split())
    z = rows(PUB/"A31-B31/u31-shrink.tsv")[-1]
    yield synthetic("reversal","sentinel",z["ua"],z["words"].split(","),z["start"])


def boundary(w):
    return record(w,w.base.pin,format(w.span,"x"),",".join(format(b[0],"x") for b in w.blocks))


def prepare(root,dest):
    check(sha256((dest/"registered.txt").read_bytes()).hexdigest() == LOCK, "protocol drift")
    receipts = []
    for group, records in zip(PANELS,(map(boundary,windows(root)),map(boundary,donors(root,receipts)),
                                     fresh(),regression(root)),strict=True):
        folder = dest/group
        folder.mkdir()
        table(folder/"inputs.tsv",HEAD,records)
        print(group, len(rows(folder/"inputs.tsv")), flush=True)
    table(dest/"u32-conditions.tsv",CONDITION,receipts)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    args = p.parse_args()
    prepare(args.root,args.dest)
