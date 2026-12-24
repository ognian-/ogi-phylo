"""Common I/O and alignment-level checks for the S34 separator studies."""
import csv
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
from time import perf_counter_ns

from optimal import check
from s31_census import save
from s33_separator_oracle import preprocess,price
from s33_separator_panel import encode
from s34_separator_oracle import Signed

if hasattr(sys,"set_int_max_str_digits"):
    sys.set_int_max_str_digits(100000)

PRIOR=Path(__file__).resolve().parents[2]/"publication"/"A33-B33"
PINS={line.split()[1]:line.split()[0] for line in
      (PRIOR/"s33-separator-receipts.sha256").read_text().splitlines()}


def table(path):
    with path.open() as f:
        return list(csv.DictReader(f,delimiter="\t"))


def source(root):
    return root/"larch3-A33-B33.E0k2xWC6"/"separators"


def checked(path,key):
    check(sha256(path.read_bytes()).hexdigest()==PINS[key],"prior pin "+key)
    return path


def parse_tree(text):
    return tuple(int(k,16) for k in text.split(","))


def tree_key(name):
    return ",".join(f"{m:x}" for m in name)


def marked(a,b):
    return {m for m in (a,b,a|b) if m.bit_count()>1}


def options(a=0,b=0,show=(),hide=()):
    flags=[]
    if b:
        flags.extend(["--rule",f"{a:x},{b:x}"])
    elif a:
        flags.extend(["--clade",f"{a:x}"])
    for op,items in (("--present",show),("--absent",hide)):
        for mask in sorted(items):
            flags.extend([op,f"{mask:x}"])
    return flags


class Panel(Signed):
    def __init__(self,out,root,name,generated=None):
        self.name=name
        self.path=out/"inputs"/(name+".txt")
        self.path.parent.mkdir(exist_ok=True)
        if generated is None:
            key="inputs/"+self.path.name
            raw=checked(source(root)/key,key).read_text()
        else:
            raw=encode(generated)
        self.path.write_text(raw)
        col,*rows=raw.splitlines()
        self.signal=int(col)
        super().__init__(rows,int(col))
        self.encoded=preprocess(rows)
        self.weak={e for e,w in self.marks.items() if w==1}
        self.sigma=sum(1<<j for j,row in enumerate(rows[1:]) if row[self.signal]!=rows[0][self.signal])

    def verify(self,tree,a=0,b=0,show=(),hide=()):
        check(tuple(sorted(tree))==tree and price(self.encoded,tree)==self.score,"physical price")
        clades=set(tree)
        check(marked(a,b)<=clades and set(show)<=clades and not set(hide)&clades and
              set(self.marks)-self.weak<=clades,"physical conditions")


@dataclass
class Receipt:
    total:int
    attempts:int
    ranges:int
    loose:int
    largest:int
    cells:int
    adds:int
    supports:dict
    trees:dict
    digest:str


class Lab:
    def __init__(self,tool,out,root,kind):
        self.tool=tool
        self.out=out
        self.root=root
        self.kind=kind
        self.clock=[]

    def execute(self,z,label,args,expect=None):
        start=perf_counter_ns()
        p=subprocess.run([self.tool,z.path,*args],capture_output=True,timeout=900)
        self.clock.append((z.name,label,perf_counter_ns()-start))
        if expect:
            check(p.returncode==2 and not p.stdout and p.stderr==f"rejected: {expect}\n".encode(),
                  f"failed rejection {z.name} {label} {p.returncode} {p.stderr[:120]}")
        else:
            check(p.returncode==0 and not p.stderr,f"failed {z.name} {label} {p.returncode} {p.stderr[:120]}")
        return p.stdout

    def run(self,z,label,a=0,b=0,*,show=(),hide=(),options_=(),archive=False,sample=True):
        args=[*options(a,b,show,hide),*options_]
        if sample:
            args.append("--sample")
        if "--hidden" in args:
            hide=z.weak
        if "--separated" in args:
            show=set(z.marks)
        raw=self.execute(z,label,args)
        result=check_run(raw,z,a,b,show,hide,sample)
        if archive:
            folder=self.out/self.kind
            folder.mkdir(exist_ok=True)
            (folder/f"{z.name}-{label}.tsv").write_bytes(raw)
        return result

    def publish(self,tag,columns,rows):
        save(self.out/f"s34-separator-{tag}.tsv",columns,rows)

    def done(self):
        save(self.out/f"{self.kind}-clock.tsv","case call wall_ns",self.clock)


def check_run(raw,z,a,b,show,hide,sample):
    records=raw.decode("ascii").splitlines()
    tag,*values=records[0].split("\t")
    score,n,bags,attempts,ranges,loose,largest,prefix,adds=map(int,values)
    check(tag=="summary" and bags==len(z.edge) and score==z.score and n>=0,"native summary")
    supports={}
    for mask,line in zip(sorted(z.marks,reverse=True),records[1:bags],strict=True):
        kind,m,w,x,y=line.split("\t")
        x=int(x)
        check(kind=="support" and int(m,16)==mask and int(w)==z.marks[mask] and
              0<=x<=n and x+int(y)==n,"bad support")
        if mask not in z.weak or mask in show or mask in marked(a,b):
            check(x==n,"required support")
        if mask in hide:
            check(x==0,"forbidden support")
        supports[mask]=x
    trees={}
    for line in records[bags:]:
        kind,r,text=line.split("\t")
        check(kind=="tree" and 0<=int(r)<n,"wrong rank")
        tree=parse_tree(text)
        z.verify(tree,a,b,show,hide)
        check(int(r) not in trees or trees[int(r)]==tree,"inconsistent duplicate probe")
        trees[int(r)]=tree
    check(len(set(trees.values()))==len(trees),"name collision")
    if n and sample:
        check({0,n//2,n-1}<=set(trees),"endpoint probes")
    return Receipt(n,attempts,ranges,loose,largest,prefix,adds,supports,trees,sha256(raw).hexdigest())
