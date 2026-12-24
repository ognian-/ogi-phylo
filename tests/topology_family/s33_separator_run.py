"""Generate and validate the native S33 optional-separator observations."""
from argparse import ArgumentParser
import csv
from hashlib import sha256
from pathlib import Path
from random import Random
import subprocess
import sys
from time import perf_counter_ns

from optimal import check
from s31_census import save
from s32_separator_cases import Case
from s33_separator_oracle import anatomy, structural, signed, preprocess, price
from s33_separator_panel import cases, encode

if hasattr(sys,"set_int_max_str_digits"):
    sys.set_int_max_str_digits(100000)

PREVIOUS = Path(__file__).resolve().parents[2]/"publication"/"A32-B32"


def table(path):
    with path.open() as f:
        return list(csv.DictReader(f,delimiter="\t"))


def execute(tool,path,*options,expect=None):
    cmd = [tool,path,*options]
    proc = subprocess.run(cmd,capture_output=True,timeout=600)
    if expect is not None:
        check(proc.returncode==2 and proc.stdout==b"" and
              proc.stderr==f"rejected: {expect}\n".encode(),f"did not reject {cmd} {proc.stderr}")
        return expect
    check(proc.returncode==0 and not proc.stderr,f"failed {path} {proc.stderr!r}")
    return proc.stdout


def probe_ranks(name,mode,n,total):
    if mode!="free":
        return [total//2]
    if total<=100:
        return list(range(total))
    rng = Random("S33/"+name)
    k = 20 if n<=50 else 5 if n<=256 else 0
    return sorted({0,total-1,total//2,*[rng.randrange(total) for _ in range(k)]})


def parse(raw,shape,total,support,probes,dna,mode):
    edge,marks,below,sizes,score = shape
    lines = raw.decode("ascii").splitlines()
    header,*summary = lines[0].split("\t")
    check(header=="summary" and len(summary)==11,"summary width")
    floor,count,m,degree,largest,cells,terms,adds,p,j,b = map(int,summary)
    check(floor==score and count==total and m==len(edge) and
          (degree,largest)==structural(edge,marks,below)[:2] and
          p+j+b==total and min(p,j,b,cells,terms,adds)>=0,"native summary")
    check(len(lines)==m+len(probes),"row total")
    for line,mask in zip(lines[1:m],sorted(marks,reverse=True),strict=True):
        expected = support[mask]
        check(line==f"support\t{mask:x}\t{marks[mask]}\t{expected}\t{total-expected}","support")
    seen=set()
    for line,q in zip(lines[m:],probes,strict=True):
        tag,r,name = line.split("\t")
        check(tag=="tree" and int(r)==q and name not in seen,"missing rank or duplicate")
        seen.add(name)
        clades=tuple(int(x,16) for x in name.split(","))
        check(tuple(sorted(clades))==clades and price(dna,clades)==score,"physical price")
        display=set(clades)&set(marks)
        check(all((mask in display)==(mode=="separated" or w>1) for mask,w in marks.items()
                   if mode!="free" or w>1),"violated condition")
    return cells,terms,adds,p,j,b


def previous():
    def records(key):
        return table(PREVIOUS/f"s32-separator-{key}.tsv")
    main={i["case"]:i for i in records("limits")}
    for row in records("compile"):
        main[row["case"]].update(row)
    marks={key:{} for key in main}
    for i in records("support"):
        marks[i["case"]][int(i["mask"],16)]=int(i["present"])
    return main,marks


def evaluate(z,out,tool,clock,main,prior):
    raw=encode(z)
    path=out/"inputs"/(z.name+".txt")
    n=len(z.rows)-1
    if tool:
        path.write_text(raw)
    check(path.read_text()==raw,"input changed")
    shape=anatomy(z.rows,z.signal)
    edge,marks,below,sizes,score=shape
    degree,largest,connected=structural(edge,marks,below)
    dna=preprocess(z.rows)
    cases={}
    mode_probes=0
    for mode in ("free","hidden","separated"):
        t0=perf_counter_ns()
        present=set(marks) if mode=="separated" else set()
        absent={m for m,x in marks.items() if x==1} if mode=="hidden" else set()
        total,support=signed(shape,present,absent)
        verify=perf_counter_ns()-t0
        check(total>0,"empty family")
        if mode=="free":
            check(all(0<s<=total and (s==total)==(marks[m]>1)
                      for m,s in support.items()),"marker classification")
        else:
            check(all(s==(0 if m in absent else total) for m,s in support.items()),"conditioning")
        probe=probe_ranks(z.name,mode,n,total)
        mode_probes+=len(probe)
        options=[] if mode=="free" else ["--"+mode]
        queries=[v for q in probe for v in ("--tree",str(q))]
        record=out/"records"/f"{z.name}-{mode}.tsv"
        if tool:
            t0=perf_counter_ns()
            answer=execute(tool,path,*options,*queries)
            elapsed=perf_counter_ns()-t0
            record.write_bytes(answer)
        answer=record.read_bytes()
        t0=perf_counter_ns()
        stats=parse(answer,shape,total,support,probe,dna,mode)
        if tool:
            clock.append((z.name,mode,len(probe),elapsed,verify,perf_counter_ns()-t0))
        cases[mode]=total,stats
        if mode=="free":
            if z.name in prior:
                check(support==prior[z.name],"S32 supports")
            support_digest=sha256(b"".join(answer.splitlines(True)[1:len(edge)])).hexdigest()
    free,(cells,terms,adds,p,j,b)=cases["free"]
    hidden=cases["hidden"][0]
    shown=cases["separated"][0]
    check(0<min(hidden,shown)<=max(hidden,shown)<=free,"extreme counts")
    if z.name in main:
        old=main[z.name]
        check([score,free,shown,hidden,connected]==[int(old[k]) for k in
              ("score","trees","separated","all_weak_absent","segments")],"S32 count")
    row=(z.name,n,len(z.rows[0]),z.signal,score,len(edge),sum(x==1 for x in marks.values()),degree,
         largest,connected,cells,terms,adds,len(str(free)),mode_probes,
         sha256(raw.encode()).hexdigest(),support_digest)
    count=(z.name,free,shown,hidden,p,j,b)
    return row,count


def run(out,tool):
    main,prior=previous()
    if tool:
        for folder in ("inputs","records"):
            (out/folder).mkdir(exist_ok=True)
    else:
        lookup={r["case"]:r for r in table(out/"s33-separator-growth.tsv")}
        counts={r["case"]:r for r in table(out/"s33-separator-counts.tsv")}
    study,totals,clock=[],[],[]
    def small():
        for name,row in lookup.items():
            if int(row["tips"])>128 or name.startswith("vary-"):
                continue
            signal,*rows=(out/"inputs"/(name+".txt")).read_text().splitlines()
            yield Case(name,tuple(rows),int(signal))
    for z in (cases() if tool else small()):
        row,total=evaluate(z,out,tool,clock,main,prior)
        study.append(row)
        totals.append(total)
        if tool:
            print(z.name,"tips",row[1],"digits",row[13],"ranges",row[11],flush=True)
        else:
            check(list(map(str,row))==list(lookup[z.name].values()) and
                  list(map(str,total))==list(counts[z.name].values()),"receipt mismatch")
    if not tool:
        print(f"S33 arithmetic and named replay checked on {len(study)} small panels")
        return
    check(dict((u[0],u[1:4]) for u in totals)["changed"]==
          dict((u[0],u[1:4]) for u in totals)["vary-8"],"relabel")
    save(out/"s33-separator-growth.tsv","case tips sites signal score bags weak degree largest "
         "connected cells ranges additions digits probe_ranks input_sha256 supports_sha256",study)
    save(out/"s33-separator-counts.tsv","case trees separated all_weak_absent "
         "entry0_top entry0_remote entry_both",totals)
    save(out/"panel-clock.tsv","case mode rank_pairs solver_ns signed_ns score_and_support_ns",clock)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("--tool",type=Path)
    args=cli.parse_args()
    run(args.out,args.tool)
