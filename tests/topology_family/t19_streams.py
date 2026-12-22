"""Matched donor streams. Every policy receives the same external proposals."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from random import Random

from a15_founder import check, nni, proper, table
from a15_founder_native import digest
from t18_walk import Alignment, HEADER, line

PANELS = ("d2","d5","d6","d10")
PILOTS = ("step8","step20")


def generate(root, out, publish):
    manifest = out / "streams.txt"
    manifest.write_bytes(Path(__file__).with_name("t19_streams.txt").read_bytes())
    check(digest(manifest) == "96cbc0602bec6cc721f247637b71bf95c541e8014ce12da78131e55928d3b787",
          "unregistered acquisition")
    meters = []
    for panel in PANELS:
        e = Alignment(root,panel)
        verify = defaultdict(set)
        trace = []
        before = e.work.copy()
        for i in range(36):
            group,donor = divmod(i,6)
            key = f"T19-{panel}-{36401+i}"
            node = e.resolve(key)
            rng = Random(key+":neighbors")
            seen = {node.key}
            for step in range(-6,17):
                probes = 0
                action = (0,0)
                if step != -6:
                    options = list(nni(node))
                    rng.shuffle(options)
                    price = e.score(node)
                    winner = node
                    for a,_,_ in options:
                        trial = e.move(node,a)
                        probes += 1
                        score = e.score(trial)
                        if step <= 0:
                            if score > price:
                                action,winner = a,trial
                                break
                        else:
                            if trial.key not in seen and (score < price or (score == price and winner == node)):
                                action,winner,price = a,trial,score
                            if probes == 24:
                                break
                    check(step>0 or winner != node, "no uphill neighbor")
                    node = winner
                    seen.add(node.key)
                price = e.score(node)
                verify[price].add(proper(node))
                trace.append(line(panel,group,donor,step,price,probes,action,node))
                if donor >= 3 and step == 4:
                    break
        e.verify(verify)
        table(out / f"{panel}-proposals.tsv", HEADER, trace)
        bill = e.work-before
        meters.append([panel,e.n,e.floor,len(trace),bill["probe"],bill["join"],bill["reference"],
                       bill["verified"],digest(e.path),digest(out/f"{panel}-proposals.tsv")])
        print("matched streams",panel,len(trace),flush=True)
    table(publish/"t19-streams.tsv", "panel n base records probes joins refs verified source proposals", meters)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    opt = cli.parse_args()
    generate(opt.source,opt.out,opt.publish)
