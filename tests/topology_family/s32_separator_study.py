"""Audit the S32 optional-separator charts and collect deterministic comparisons."""
from argparse import ArgumentParser
from collections import Counter
import csv
from functools import cache
import gc
from hashlib import sha256
from pathlib import Path
from random import Random
from resource import getrusage, RUSAGE_SELF
from tempfile import TemporaryDirectory
from time import perf_counter_ns as now

from optimal import brute, check
from s31_census import save
from s31_census_core import price, trees
from s31_census_path import Family, fast_count, relations, sizes, step, topology
from s31_census_verify import decode_set
from s31_census_walk import exhaustive
from s32_separator_cases import data, panels
from s32_separator_exact import key, name_digest, native, packed, read
from s32_separator_mass import anatomy, sum_mass
from s32_separator_min import scan
from s32_separator_native import run as native_table, TABLE as NATIVE
from s32_separators import Compiler, Unsupported
from u29_region import encode, nodes


COLUMNS = {
    "verify": ("case tips score trees clades rules probe_ranks prices named exhaustive "
               "path_names native_names named_sha256 support_sha256"),
    "support": "case mask copies present absent",
    "joint": "case displayed absent trees",
    "limits": ("case bags weak separated one_edge_components unrestricted all_weak_absent "
               "pivot_raw adjacent_pivots adjacent_changes arithmetic_terms"),
    "queries": "case rank price tree",
    "invalid": "case reason",
    "paths": "case q copies score trees separator_support exact_names rank_checks",
}
CLOCK = ("case read_ns arithmetic_ns outside_ns rank_ns score_ns literal_ns "
         "specialized_ns native_ns peak_rss_kib")
MAX_NAMES = 4_000_000


def rows(path):
    with path.open() as f:
        return list(csv.DictReader(f,delimiter="\t"))


def markers_text(items):
    return ",".join(f"{z:x}" for z in sorted(items)) or "-"


def support_file(path, clades, rules, checking):
    digest = sha256()
    if not checking:
        out = path.open("wb")
    def emit(text):
        b = text.encode()
        digest.update(b)
        if not checking:
            out.write(b)
    emit("mask\tleft\tright\ttrees\n")
    for m,c in sorted(clades.items()):
        emit(f"{m:x}\t-\t-\t{c}\n")
    for (m,a,b),c in sorted(rules.items()):
        emit(f"{m:x}\t{a:x}\t{b:x}\t{c}\n")
    if checking:
        check(sha256(path.read_bytes()).digest()==digest.digest(),"support file")
    else:
        out.close()
    return digest.hexdigest()


def histogram(g,markers):
    """Polynomial with one indeterminate per displayed separator."""
    incoming = Counter(i for v in g.used for i in g.arcs[v])
    bank = {}
    for z in g.used:
        own = ((g.mask[z],) if g.mask[z] in markers else ())
        if g.kinds[z]==0:
            record = Counter({own:1})
        elif g.kinds[z]==2:
            record = Counter()
            for u in g.arcs[z]:
                record.update(bank[u])
        else:
            a,b = g.arcs[z]
            record = Counter()
            for left,n in bank[a].items():
                for right,m in bank[b].items():
                    record[tuple(sorted((*left,*right,*own)))] += n*m
        bank[z] = record
        for child in g.arcs[z]:
            incoming[child] -= 1
            if not incoming[child]:
                del bank[child]
    return bank[g.root]


def path_support(model):
    """Forward/backward moments from the independent S31 segment transfer."""
    m = model.m
    forward = [[0]*4 for _ in range(m+1)]
    forward[0][1] = 1
    for b in range(m):
        for length in range(1,(1 if model.copies>1 else m-b)+1):
            for relation,weight in relations(length).items():
                for state in (1,2,3):
                    t = step(state,relation)
                    forward[b+length][t] += weight*forward[b][state]
    return {(1<<(2*m+1))-(1<<(2*b)):
            sum(x*y for x,y in zip(forward[b],model.sizes[m-b],strict=True)) for b in range(1,m)}


def path_names(f,n):
    """Enumerate all S31 grammar names as packed preorders.

    The pending suffix occupies the last, highest tip of a local template.
    Replace it by the higher-bit suffix masks. The tail's internal codes
    follow the entire prefix and preserve the original child order.
    """
    @cache
    def suffix(m,state):
        start = 2*(f.m-m)
        names = []
        for s,r,next_state,ways,subtotal in f.menu(m,state):
            stop = start+2*s
            port = 1<<(2*s)
            fill = (1<<n)-(1<<stop)
            below = suffix(m-s,next_state) if s<m else [0]
            check(len(below)==ways,"tail mass")
            for t in f.segment(s)[r]:
                stem = 0
                k = 0
                for v in nodes(t):
                    if len(v)==1:
                        continue
                    mask = v[0] << start
                    stem |= ((mask|fill) if v[0]&port else mask) << k
                    k += n
                check(k==n*2*s,"compressed segment")
                names.extend(stem | (x<<k) for x in below)
        return names
    names = suffix(f.m,1)
    suffix.cache_clear()
    return names


def invalid():
    basics = data((0,1))
    attempts = [
        ("cross", ("AAA","CAA","ACA","AAC","CCC"), {}),
        ("mono", ("AA","CA","CA","AC","CC"), {}),
        ("states", ("A","G","C","A"), {}),
        ("alphabet", ("A","C","N","T"), {}),
        ("pivot", data((0,0,0,0)), {}),
        ("ports", basics, {"max_ports":1}),
        ("nodes", basics, {"budget":1}),
        ("trials", basics, {"max_trials":1}),
    ]
    for tag,panel,kw in attempts:
        try:
            Compiler(panel,**kw)
        except Unsupported as exc:
            yield tag,str(exc)
        else:
            raise AssertionError("invalid input accepted")


def audit_case(case, record, root, table, comparisons, checking, quick=False):
    label = case.name
    n = len(case.rows)-1
    times = [label]
    stamp = now()
    def lap():
        nonlocal stamp
        current = now()
        times.append(current-stamp)
        stamp = current
    g = read(root/"grammar"/(label+".tsv"))
    check(len(g.mask)==int(record["reachable"]) and g.count==int(record["trees"]),"grammar receipt")
    lap()
    marks,weight,_,_,_,_ = anatomy(case.rows,case.signal)
    weak = {k for k,w in zip(marks,weight,strict=True) if w==1}
    track = len(marks)<=7
    score,mass,s,hist,dup = sum_mass(case.rows,case.signal,track=track)
    check(int(record["score"])==score and g.count==mass,"arithmetic disagreement")
    fixed,isolated = (sum_mass(case.rows,case.signal,limit=limit)[1] for limit in (1,2))
    none = sum_mass(case.rows,case.signal,forbid=weak)[1]
    check(0<fixed<=isolated<=mass and none>0,"incorrect restriction")
    if len(marks)<=5 and not quick:
        for i,w in enumerate((fixed,isolated),1):
            test = Compiler(case.rows,case.signal,max_segment=i)
            check(test.graph.count==w,"restricted mass")
            del test
    table["limits"].append((label,len(marks),len(weak),fixed,isolated,mass,none,
                            dup["pivot_raw"],dup["pivot_duplicate"],dup["moving_duplicate"],dup["terms"]))
    lap()
    clades,rules = g.supports()
    marker_support = {}
    for mask,copies in sorted(zip(marks[1:],weight[1:],strict=True)):
        displayed = clades[mask]
        check(displayed==s[mask] and 0<displayed<=mass and
              (displayed==mass)==(copies>1),"wrong marker support")
        marker_support[mask] = displayed
        table["support"].append((label,f"{mask:x}",copies,displayed,mass-displayed))
    check(g.conditional(absent=weak)==none,"all-missing discrepancy")
    if track:
        check(histogram(g,set(marks[1:]))==hist and len(hist)==1<<len(weak),"joint support")
        for displayed,amount in sorted(hist.items()):
            absent = set(marks[1:])-set(displayed)
            if n<=9:
                check(g.conditional(displayed,absent)==amount,"joint filter")
            table["joint"].append((label,markers_text(displayed),markers_text(absent),amount))
    digest = support_file(root/"support"/(label+".tsv"),clades,rules,checking)
    lap()
    rng = Random("S32/check/"+label)
    selected = (list(range(mass)) if mass<=5000 else
                sorted({0,1,mass//2,mass-1,*(rng.randrange(mass) for _ in range(24))}))
    probes = []
    for i in selected:
        t = g.unrank(i)
        check(g.rank(t)==i,"rank roundtrip")
        probes.append((i,t))
    for k in (-1,mass):
        try:
            g.unrank(k)
        except IndexError:
            pass
        else:
            raise AssertionError("rank outside interval")
    lap()
    for i,t in probes:
        x = price(case.rows,t)
        check(x==score,"wrong physical score")
        if i in (0,mass//2,mass-1):
            table["queries"].append((label,i,x,encode(t)))
    lap()

    literal_count = path_count = native_count = 0
    compare = mass<=MAX_NAMES and (n<=9 or case.q or comparisons[label])
    compare = compare and (not quick or mass<=100000)
    names = None
    if compare:
        names = packed(g)
        check(all(names[i]==key(t,n) for i,t in probes),"wrong rank order")
        names.sort()
        named = name_digest(names,n)
    else:
        named = "-"
    if n<=9 and (not quick or n<=7):
        literal_count = trees(n)
        if n<=7:
            raw = {}
            minimum,answers = brute(case.rows[0],case.rows[1:],raw)
            reference = sorted(key(decode_set(n,t),n) for t in answers)
            check(len(raw)==literal_count,"Sankoff enumeration gap")
        else:
            counts,answers = exhaustive(case.rows)
            minimum = min(counts)
            reference = sorted(key(t,n) for t in answers)
            check(counts.total()==literal_count,"Fitch enumeration gap")
        check(reference==names and minimum==score,"literal disagreement")
    lap()
    if case.q:
        ref = Family(case.q,case.strength)
        check(ref.count==mass==fast_count(case.q,case.strength) and path_support(ref)==marker_support,
              "S31 disagreement")
        for i,t in probes:
            check(ref.unrank(ref.rank(t))==t,"S31 omitted name")
            other = ref.unrank(i)
            check(g.unrank(g.rank(other))==other,"missing S31 name")
        try:
            g.rank(topology("L"*(case.q+1)))
        except ValueError:
            pass
        else:
            raise AssertionError("admitted known loser")
        if names is not None:
            reference = path_names(ref,n)
            check(all(key(ref.unrank(i),n)==reference[i] for i,t in probes),"S31 rank order")
            reference.sort()
            check(names==reference,"S31 expansion")
            path_count = len(names)
            del reference
        table["paths"].append((label,case.q,case.strength,score,mass,len(marker_support),
                               path_count,len(probes)))
    lap()
    if not quick or mass<=100000:
        for method,best,total in comparisons[label]:
            print("native",label,method,total,flush=True)
            reference,cs,rs = native(root/"native"/(label+"-"+method)/"grammar.tsv",n)
            check((best,total)==(score,mass) and names==reference and
                  clades==cs and rules==rs, "native mismatch "+label)
            native_count += len(reference)
            del reference,cs,rs
    lap()
    table["verify"].append((label,n,score,mass,len(clades),len(rules),len(selected),
                            len(probes),len(names) if names is not None else 0,literal_count,
                            path_count,native_count,named,digest))
    times.append(getrusage(RUSAGE_SELF).ru_maxrss)
    return times


def run(root,dest,checking,quick):
    if not checking:
        (root/"support").mkdir()
    scan(dest)
    data_records = {z["case"]:z for z in rows(root/"s32-separator-inputs.tsv")}
    compiled = {z["case"]:z for z in rows(root/"s32-separator-compile.tsv")}
    ledger = native_table(None,root,False)
    save(dest/"s32-separator-native.tsv",NATIVE,ledger)
    comparisons = {z.name:[] for z in panels()}
    for label,method,n,success,best,total,*_ in ledger:
        if success:
            comparisons[label].append((method,int(best),int(total)))
    table = {k:[] for k in COLUMNS}
    table["invalid"] = list(invalid())
    clocks = []
    for case in panels():
        record = compiled.pop(case.name)
        data = data_records.pop(case.name)
        check((data["ua"],*data["tips"].split(","))==case.rows and
              int(data["signal"])==case.signal and int(record["tips"])==len(case.rows)-1,
              "input drift")
        clocks.append(audit_case(case,record,root,table,comparisons,checking,quick))
        print("verified",*table["verify"][-1][:-2],flush=True)
        gc.collect()
    check(not compiled and not data_records,"missing case")
    for name,data in table.items():
        path = dest/("s32-separator-"+name+".tsv")
        save(path,COLUMNS[name],data)
        if quick and name in ("verify","paths"):
            allowed = {"exact_names","named","exhaustive","path_names","native_names","named_sha256"}
            for full,new in zip(rows(root/path.name),rows(path),strict=True):
                check(all(new[k]==v or k in allowed and new[k] in ("0","-") for k,v in full.items()),
                      "quick replay disagreement")
        elif checking:
            check(path.read_bytes()==(root/path.name).read_bytes(),"changed "+name)
    if checking:
        for file in ("native","min","census"):
            name = "s32-separator-"+file+".tsv"
            check((dest/name).read_bytes()==(root/name).read_bytes(),"changed "+name)
    else:
        save(root/"study-clock.tsv",CLOCK,clocks)


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    verify = cli.add_mutually_exclusive_group()
    verify.add_argument("--check",action="store_true")
    verify.add_argument("--audit",action="store_true")
    args = cli.parse_args()
    with TemporaryDirectory() as work:
        check_ = args.check or args.audit
        run(args.out,Path(work) if check_ else args.out,check_,args.check)
