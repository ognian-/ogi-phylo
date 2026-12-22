"""Intervene every four streamed edits, using a fixed budget of split records.

Each active population has three slots. A strictly improved recombination
travels as one of them until displaced. Only the serialized absent choices
and current population can cross a purchase boundary. Other trees arrive
by a fixed external proposal stream. No feedback into donor generation.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from math import log2
from pathlib import Path
from random import Random

from a15_founder import check, parse, proper, table, tags
from a15_founder_grammar import literal
from a15_founder_native import read, digest
from t17_memory import archived_tree
from t17_retention import solve
from t18_founder_addresses import trajectories
from t18_policy import packets, encode, decode, price, usage, viable, propagate
from t18_walk import Alignment
from t19_native import batch
from t19_streams import PANELS, PILOTS

MODES = ("none","uniform","support","direct","history","diffuse","shuffle",
         "context","reserve","reserve_direct","reserve_history","reserve_context")
K = 16
LIMIT = 16
WINDOW = 4
HORIZON = 12


def literal_tree(node):
    return frozenset(literal(node).items())


def frames(e, out, panel, group):
    """External streams. Frame zero starts after a short observation period."""
    tracks = defaultdict(dict)
    if panel in PILOTS:
        start = int(panel[4:])
        seq = sorted(trajectories(out).items())[6*group:6*group+6]
        for d,(name,path) in enumerate(seq):
            check(name.startswith(str(36101+6*group+d)), "split lineage")
            for t in range(-4, 13 if d < 3 else 1):
                tracks[t][d] = path[min(start+t,len(path)-1)]
    else:
        for r in read(out/f"{panel}-proposals.tsv"):
            if int(r["group"]) == group and int(r["step"]) >= 0:
                tracks[int(r["step"])-4][int(r["donor"])] = r
    for t in range(-4,13):
        layer = []
        for d in range(6 if t<=0 else 3):
            r = tracks[t][d]
            node = e.read(parse(r["clades"]))
            check(e.score(node)==int(r["score"]) and node.key.hex()==r["key"], "mismatched stream")
            layer.append(node)
        yield t, layer


def merged(layer):
    return frozenset.union(*(literal_tree(tree) for tree in layer))


def contexts(chart, counts):
    """Shortest rejection prefix against a different same-span state.

    A letter fixes the exact sibling state. Fitch combination is
    deterministic, so matching letters move to a unique parent pair.
    """
    nexts = {k: {} for k in chart.rules}
    by_span = defaultdict(list)
    for k, alternatives in chart.rules.items():
        by_span[k[0]].append(k)
        for a,b in alternatives:
            for u,v in ((a,b),(b,a)):
                dest = nexts[u].setdefault(v,k)
                check(dest==k, "nondeterministic letter")
    @lru_cache(None)
    def distance(a,b):
        counts["pair_states"] += 1
        if chart.classes[a]==chart.classes[b]:
            return None
        x,y = nexts[a],nexts[b]
        counts["sibling_reads"] += len(x)+len(y)
        if x.keys()!=y.keys():
            return 1
        downstream = [distance(x[s],y[s]) for s in sorted(x)]
        return 1+min(d for d in downstream if d is not None)
    answer = {}
    for m, states in by_span.items():
        for a,b in combinations(sorted(states),2):
            d = distance(a,b)
            if d is not None:
                answer[m] = min(d, answer.get(m,d))
    return answer


class Projection:
    """Independent single-site parsimony floor conditional on a named split.

    Remove its vertex. Each of the three incident branches costs at
    least distinct observed states minus one, plus one if the chosen
    vertex state is absent there. Include the reference in the third.
    """
    def __init__(self,e):
        self.e = e
        self.sites = (e.fitch.ones.bit_length()+3)//4
        self.masks = e.fitch.leaves.copy()
        self.base = self.subtree(e.full | (1 << e.n)).bit_count()-self.sites
        self.work = 0

    def subtree(self,m):
        if m not in self.masks:
            if m == 1 << self.e.n:
                return self.masks[0]
            low = m & -m
            self.masks[m] = self.subtree(low) | self.subtree(m-low)
        return self.masks[m]

    @lru_cache(None)
    def split(self,rule):
        m,(a,b) = rule
        self.work += 1
        A,B = self.subtree(a),self.subtree(b)
        C = self.subtree((self.e.full ^ m) | (1 << self.e.n))
        common,pairs = A&B&C,(A&B)|(A&C)|(B&C)
        empty = self.e.fitch.empty
        central = common | (15*empty(common) & pairs) | (15*empty(pairs) & (A|B|C))
        extra = empty(common).bit_count()+empty(pairs).bit_count()
        floor = A.bit_count()+B.bit_count()+C.bit_count()-3*self.sites+extra
        check(floor>=self.base, "invalid split projection")
        # Count sites admitting one, two or more cheapest central states.
        x = self.e.fitch.ones
        v = [(central>>i)&x for i in range(4)]
        two = (v[0]&v[1]) | (v[2]&v[3]) | ((v[0]|v[1])&(v[2]|v[3]))
        return floor, self.sites-two.bit_count(), format(central,"x")


def terms(e,tape,old,tag,project):
    """A proposal bank with its own horizon and acquisition receipt."""
    current = [merged(layer[:3]) for layer in tape]
    active = current[-1]
    bank = frozenset.union(*(merged(layer) for layer in tape),old)-active
    present = {m for m,_ in active} | e.tips.keys()
    base = [solve(e,m) for m in current]
    charts = [solve(e,viable(e,merged(layer)|old)) for layer in tape]
    work = Counter(inside=sum(t.joins for t in charts+base))
    prior = [usage(t)[0] for t in charts]
    contexts_by_span = contexts(charts[-1],work)
    proposal = {}
    for layer,chart in zip(tape,charts,strict=True):
        chosen = archived_tree(e,chart,active,True)[1]
        for tree in [literal_tree(node) for node in layer]+[chosen]:
            for pkt,m in packets(tree,active,present):
                if len(pkt)<=K:
                    check(pkt<=bank,"unseen packet")
                    proposal[tuple(sorted(pkt))]=m
    candidates = sorted(proposal)
    Random(tag+":options").shuffle(candidates)
    candidates = candidates[:LIMIT]
    work["prospects"] = len(proposal)
    work["rules"] = len(bank)
    available = sorted(bank)
    Random(tag+":slots").shuffle(available)
    ranked, stats = {}, {}
    for split in sorted(bank):
        values = [p[split] for p in prior]
        occ = sum(x/chart.count for x,chart in zip(values,charts,strict=True))/len(charts)
        floor,forced,allowed = project.split(split)
        stats[split] = [*(int(split in a) for a in current), *values, occ, contexts_by_span.get(split[0],0),
                        floor,forced,sha256(allowed.encode()).hexdigest()]
        if values[-1]:
            check(floor<=charts[-1].price,"projected floor exceeds witness")
        ranked[split]=occ
    support = sorted(available,key=lambda r:-round(ranked[r],11))
    direct, history, signal, boundaries, offers = [], [], [], [], []
    for key in candidates:
        pkt = frozenset(key)
        boundary = {proposal[key]} | {c for _,ab in key for c in ab if c in present and c not in e.tips}
        gains = []
        for menu,c in zip(current,base,strict=True):
            p,y,j = price(e,menu|pkt)
            check(p<c.price or p==c.price and y>=c.count,"admission loss")
            work["prices"] += j
            gains.append((1024*(c.price-p)+log2(y)-log2(c.count))/len(pkt))
        # Residualize the history signal around the direct price. Penalize
        # excess above the independent site bound, without filtering.
        excess = sum(stats[r][-3]-project.base for r in key)/len(key)
        changes = sum(int((r in base[-1].splits)!=(r in base[0].splits)) for r in key)
        persistence = sum(sum(int(v>0) for v in stats[r][3:6]) for r in key)/(3*len(pkt))
        history.append(sum(gains)/len(gains))
        direct.append(gains[-1])
        signal.append((history[-1]-direct[-1]) + persistence - 0.125*excess + changes/len(pkt))
        boundaries.append(boundary)
        offers.append(pkt)
    mixed = list(history)
    Random(tag+":shuffled").shuffle(mixed)
    def diffuse(vals):
        work["incidences"] += 6*sum(len(b) for b in boundaries)
        return propagate(boundaries,vals)
    filtered = diffuse(signal)
    priorities = {"direct":direct, "history":history, "diffuse":diffuse(history),
                  "shuffle":diffuse(mixed), "context":[u+v for u,v in zip(direct,filtered,strict=True)]}
    orders = {k:sorted(range(len(v)),key=lambda i:-round(v[i],11)) for k,v in priorities.items()}
    return (active,bank,base[-1],charts[-1],stats,available,support,offers,orders,work)


def select(mode, info, minimum):
    active,bank,_,_,_,fallback,counts,offers,orders,_ = info
    if mode=="none":
        return frozenset()
    seed = set(minimum) if mode.startswith("reserve") else set()
    for i in orders.get(mode.removeprefix("reserve_"),()):
        if len(seed|offers[i])<=K:
            seed.update(offers[i])
    for split in counts if mode=="support" else fallback:
        if len(seed)==K:
            break
        seed.add(split)
    check(seed<=bank and len(seed)==min(K,len(bank)), "invalid memory fill")
    return frozenset(seed)


def carry(e,cache,stream):
    if not cache or e.score(cache)>=max(e.score(t) for t in stream):
        return stream
    if cache.key in {t.key for t in stream}:
        return stream
    layer = stream.copy()
    i=max(range(3),key=lambda j:e.score(layer[j]))
    layer[i]=cache
    return layer


def digest_rules(e,menu):
    return sha256(encode(e,menu)).hexdigest()


def native_batch(tool,out,tag,e,jobs):
    """Intern equivalent native calls. Charge full work per independent arm."""
    registry = {}
    for task in jobs.values():
        registry.setdefault(task,len(registry))
    records = batch(tool,out/"ledger",tag,[(e,*m) for m in registry])
    return {k:records[registry[v]] for k,v in jobs.items()}


def trace_activations(e, trace, panel, group, step, mode, old, carryover, layers, project, verify):
    """Observe legality and usage while a purchased payload is still immutable."""
    selected = decode(e,old)
    tests, joins = 0,0
    previous = frozenset()
    live = frozenset()
    final = None
    for i,layer in enumerate(layers):
        active = merged(carry(e,carryover,layer[:3]))
        now = viable(e,active|selected)
        chart = solve(e,now)
        visits = usage(chart)[0]
        joins += chart.joins
        # First newly inserted production in a canonical minimal prefix.
        # Start from surviving rights and the payload. Intermediate forests
        # may be unproductive. The final menu always contains active trees.
        opening = sorted(selected & (now-live))
        added = sorted(active-previous)
        def enabled(menu,r):
            ok = set(e.tips)
            above = []
            for split in sorted(menu):
                m,(a,b) = split
                if a in ok and b in ok:
                    ok.add(m)
                    above.append(split)
            reach = {e.full}
            for split in reversed(above):
                if split[0] in reach:
                    reach.update(split[1])
                    if split==r:
                        return True
            return False
        for split in sorted(selected):
            trigger = "-"
            if i and split in opening:
                start = (active&previous)|selected
                l,h = 0,len(added)
                while l+1<h:
                    mid = (l+h)//2
                    tests += 1
                    if enabled(start|frozenset(added[:mid]),split):
                        h = mid
                    else:
                        l = mid
                check(h>0, "missing enabling production")
                trigger = encode(e,{added[h-1]}).hex()
            floor = project.split(split)[0]
            trace.append([panel,group,step,mode,i,encode(e,{split}).hex(),int(split in active),
                          int(split in now),int(i>0 and split in opening),trigger,visits[split],
                          chart.count,chart.price,chart.price-floor])
        previous,live = active,now
        final = chart
    return tests,joins,final


def simulate(tool,root,out,publish,panel):
    e = Alignment(root,panel)
    project = Projection(e)
    directory = out/panel
    directory.mkdir(exist_ok=True)
    metadata, log, estimates, trace, endpoints, snapshots = [], [], [], [], [], []
    counters = Counter()
    for group in range(6):
        tapes = dict(frames(e,out,panel,group))
        cache = {m:None for m in MODES}
        payload = {m:b"" for m in MODES}
        verify = defaultdict(set)
        for step in (0,4,8,12):
            tag = f"{panel}-{group}-{step}"
            jobs, versions, incoming = {}, {}, {}
            know = {}
            prices = {}
            for mode in MODES:
                history = [tapes[i] if not step else carry(e,cache[mode],tapes[i][:3])
                           for i in (step-4,step-2,step)]
                active = merged(history[-1][:3])
                incoming[mode]=active
                if step<HORIZON:
                    key = (tuple(tuple(n.key for n in layer) for layer in history),payload[mode])
                    if key not in know:
                        label = f"{tag}-{len(know)}"
                        old = decode(e,payload[mode])
                        info = terms(e,history,old,tag,project)
                        know[key]=(label,info)
                        _,_,_,entire,stats,_,_,_,_,work = info
                        for r,values in stats.items():
                            estimates.append([label,encode(e,{r}).hex(),int(r in old),*values,
                                              entire.price,entire.count])
                        counters.update(work)
                    label,info = know[key]
                    versions[mode]=(label,info)
                    jobs[mode]=(active,info[1],K)
            reservations = native_batch(tool,out,tag+"-reserve",e,jobs) if jobs else {}
            selected, packets_by_mode = {},{}
            for mode in MODES:
                if mode in reservations:
                    rec,tree,saved = reservations[mode]
                    check(tree is not None, "reservation cap")
                    verify[int(rec["price"])].add(frozenset(m for m,_ in tree if m!=e.full))
                    label,info = versions[mode]
                    selected[mode] = select(mode,info,saved)
                    payload[mode] = encode(e,selected[mode])
                else:
                    selected[mode] = decode(e,payload[mode])
                packets_by_mode[mode] = (incoming[mode]|selected[mode],frozenset(),0)
            winners = native_batch(tool,out,tag+"-replay",e,packets_by_mode)
            for mode in MODES:
                active = incoming[mode]
                source = carry(e,cache[mode],tapes[step][:3])
                literal_price = min(map(e.score,source))
                rec,tree,missing = winners[mode]
                check(tree is not None and not missing,"replay cap")
                best = int(rec["price"])
                node = e.read(frozenset(m for m,_ in tree if m!=e.full))
                check(literal_tree(node)==tree and best==e.score(node),"foreign derivation")
                verify[best].add(proper(node))
                held = selected[mode]
                priced = solve(e,viable(e,active|held))
                check(priced.price==best,"native replay price")
                used = len(tree-active)
                admission = best<literal_price
                if admission:
                    cache[mode]=node
                else:
                    cache[mode]=min(source,key=lambda x:(e.score(x),x.key))
                base = solve(e,active)
                trial = [0,0,0,0,0,0,0]
                oracle = "-"
                mandatory = "-"
                version = "-"
                tests = follow = 0
                next_price = next_volume = "-"
                if step<HORIZON:
                    version,info = versions[mode]
                    oracle_row,_,saved = reservations[mode]
                    oracle,mandatory = int(oracle_row["price"]),len(saved)
                    check(oracle<=best<=base.price<=literal_price and
                          (not mode.startswith("reserve") or best==oracle),"invalid policy score")
                    meter = info[-1]
                    trial = [meter[x] for x in ("inside","prices","prospects","incidences")]
                    trial += [int(oracle_row[x]) for x in ("products","joins","work")]
                    # Audit future retention on the realized path. No
                    # values from this block enter the controller.
                    tests,follow,future = trace_activations(
                        e,trace,panel,group,step,mode,payload[mode],cache[mode],
                        [tapes[i] for i in range(step,step+5)],project,verify)
                    next_price,next_volume = future.price,future.count
                else:
                    endpoints.append([group,mode,best,priced.count,node.key.hex(),tags(proper(node))])
                # Price of one complete observation schedule, including
                # diagnostics used for the side-by-side policy rankings.
                cap = trial[0]+trial[1]+trial[5]+int(rec["joins"])+priced.joins+base.joins
                check(cap<=250000,"per-stage quote budget")
                log.append([panel,group,step,mode,version,literal_price,base.price,base.count,
                            oracle,mandatory,len(held),len(payload[mode]),used,best,priced.count,
                            int(admission),literal_price-best,base.price-best,next_price,next_volume,
                            *trial,rec["joins"],rec["work"],base.joins+priced.joins,cap,tests,follow])
                snapshots.append([group,step,mode,version,digest_rules(e,active),payload[mode].hex() or "-",
                                  node.key.hex(),tags(proper(node))])
        e.verify(verify)
        print(panel,group,len(log),len(trace),flush=True)
    table(directory/"rights.tsv","version id previous a0 a2 a4 v0 v2 v4 share separation floor fixed "
          "central pooled winners",estimates)
    table(directory/"retention.tsv","panel group step mode horizon id active legal enabled trigger "
          "usage count score slack",trace)
    table(directory/"snapshots.tsv","group step mode version active payload witness clades",snapshots)
    table(directory/"endpoints.tsv","group mode score count key clades",endpoints)
    table(directory/"steps.tsv",
          "panel group step mode version input base original oracle minimum kept bytes used price count "
          "accepted gain reserve_gain next next_count inside offers prospects incidences products native "
          "work replay replay_work checks total searches follow",log)
    counters["projection_splits"] = project.work
    counters.update(e.work)
    table(directory/"work.tsv","metric amount",sorted(counters.items()))
    project.split.cache_clear()


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    for x in ("tool","source","out","publish"):
        cli.add_argument(x,type=Path)
    cli.add_argument("panels",nargs="*",default=PILOTS+PANELS)
    opt = cli.parse_args()
    for panel in opt.panels:
        simulate(opt.tool,opt.source,opt.out,opt.publish,panel)
