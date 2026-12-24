"""Post-selection experiment. Add certified pair/triple excess to outside floors."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_region import PUB
from u30_run import rows
from u30_suffix import trace, expand
from u31_check import digest, ints
from u31_shrink import local
from u32_blocks import Screened
from u32_center import orient
from u32_support import support, signature

HEAD = ("region n width policy ceiling optimum cap prefix count inside front probes joins fits "+
        "partitions pairs triples pair_hits triple_hits masks witness names support")


def conditional(characters):
    # Rows are the five retained terminals in canonical order.
    labels = {}
    return "".join("ACGT"[labels.setdefault(v,len(labels))] for v in characters)


class Packing(Screened):
    def __init__(self,r,price,patterns,triples):
        super().__init__(r,price,4096*r.quota)
        self.work = Counter()
        self.stamp = sha256()
        self.cache = {}
        self.words = {b:tuple(int(c,16) for c in format(w,f"0{r.width}x")) for b,w in self.r.tips.items()}
        check(not r.offset and all(v.bit_count()==1 for x in self.words.values() for v in x),
              "unambiguous exterior required")
        self.circuits = []
        # Repeated occurrences of the same state pair form one edge.
        for a,b in combinations(range(r.width),2):
            occur = defaultdict(int)
            for bit,row in self.words.items():
                occur[row[a],row[b]<<4] |= bit
            self.circuits.append((1<<a|1<<b,tuple((x,y,m) for (x,y),m in occur.items())))
        self.triples = []
        if triples:
            thirds = defaultdict(set)
            for x,y,z in patterns:
                thirds[x,y].add(z)
            for take in combinations(self.words,5):
                by = defaultdict(int)
                for j in range(r.width):
                    by[conditional(self.words[b][j] for b in take)] |= 1<<j
                self.work["partitions"] += r.width
                for x,y in combinations(sorted(by),2):
                    for z in sorted(thirds[x,y]&by.keys()):
                        self.triples.append((sum(take),by[x],by[y],by[z]))

    def extra(self,rest):
        if rest in self.cache:
            return self.cache[rest]
        meter = self.work
        hits = 0
        used = 0
        marks = []
        for mask,edges in self.circuits:
            if used&mask:
                continue
            meter["pairs"] += 1
            components = []
            for x,y,m in edges:
                if not m&rest:
                    continue
                merged = x|y
                for k in reversed(range(len(components))):
                    z = components[k]
                    if z&x and z&y:
                        break
                    if z&merged:
                        merged |= components.pop(k)
                else:
                    components.append(merged)
                    continue
                # A cycle makes joint convexity impossible.
                meter["pair_hits"] += 1
                hits += 1
                marks.append((rest,mask))
                used |= mask
                break
        for five,x,y,z in self.triples:
            if rest&five!=five:
                continue
            meter["triples"] += 1
            if (a:=x&~used) and (b:=y&~used) and (c:=z&~used):
                mask = (a&-a)|(b&-b)|(c&-c)
                check(mask.bit_count()==3,"aliased triple")
                meter["triple_hits"] += 1
                hits += 1
                marks.append((five,mask))
                used |= mask
        self.stamp.update(repr((rest,marks)).encode())
        self.cache[rest] = hits
        return hits

    def outside(self,m):
        x,p = super().outside(m)
        return x,p+self.extra(self.r.all^m)


def targets(src):
    for raw in rows(src/"regression/inputs.tsv"):
        z = rows(src/(raw["region"]+"-shrink.tsv"))
        for k,name in ((0,"full"),(-1,"minimal")):
            item = z[k]
            def indices(axis):
                return tuple(int(i)-1 for i in item[axis].split(","))
            r = local(raw,indices("tips"),indices("sites"))
            yield raw["region"]+"-"+name,r,item


def report(src,dest):
    patterns = {tuple(sorted(z[v] for v in "xyz")) for z in rows(PUB/"A32-B32/s32-triples.tsv")}
    check(len(patterns)==200,"wrong obstruction registry")
    lines,times = [],[]
    for name,r,z in targets(src):
        fee,cap,best,count = ints(z,"prefix price optimum count")
        ref = None
        for method in ("plain","pairs","triples"):
            cpu,wall = process_time_ns(),perf_counter_ns()
            if method=="plain":
                engine = Screened(r,cap,4096*r.quota)
            else:
                engine = Packing(r,cap,patterns,method=="triples")
            root, = engine.solve_center()
            graph,heads = trace([root])
            stamp = signature(*support(graph,heads,engine.ua))
            times.append((name,method,process_time_ns()-cpu,perf_counter_ns()-wall))
            ms = engine.meter
            bill = fee+ms.total()
            tags = getattr(engine,"work",Counter())
            witnesses = engine.stamp.hexdigest() if method!="plain" else "-"
            out = {orient(t,engine.ua) for t in expand(graph,heads,engine.r.all)}
            check(root.cost==best and root.count==len(out)==count and all(r.price(t)==best for t in out)
                  and (out==ref if ref is not None else bill==int(z["reopened"])),"unsafe pruning")
            ref = out
            inside = sum(ms[k] for k in ("products","outside","checks","unions"))
            lines.append((name,r.size,r.width,method,216*r.quota,best,cap,fee,count,inside,
                          ms["floor"]+ms["front"],ms["probes"]+ms["exact"],bill,int(bill<=216*r.quota),
                          *(tags[k] for k in "partitions pairs triples pair_hits triple_hits".split()),
                          len(getattr(engine,"cache",{})),witnesses,digest(out),stamp))
            print(name,method,bill,tags["triple_hits"],flush=True)
    table(dest/"u33-packing.tsv",HEAD,lines)
    table(dest/"u33-packing-time.tsv","region policy cpu_ns wall_ns",times)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    a = p.parse_args()
    report(a.folder,a.dest)
