"""Rebatch native charts and reissue each physical T26 donation."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder import Experiment,check,parse,table
from a15_founder_native import digest,read
from t21_acquire import donor as proposal
from t22_replay import receipts
from t25_replay import donor
from t26_acquire import GROUPS,BINARY,TOOL


def replay(args):
    tool,folder,g=args
    batches=jobs=calls=0
    base=folder/f"prefix-{g}"
    with TemporaryDirectory()as d:
        tmp=Path(d)
        for r in read(base/"native.tsv"):
            i=int(r["step"])
            if not i:
                continue
            src=base/"parents"/r["seed"]/("direct"if i==1 else "1")/"witness.pb"
            expected=dict(start_pb=digest(src),after=r["score"],tbr=r["tbr"],
                          profile=r["work"],witness_pb=r["sha256"])
            donor(tool,src,tmp/str(calls),expected)
            calls+=1
        for phase in ("prefix","open","main","branches"):
            path=folder/f"{phase}-{g}"
            if phase!="prefix":
                output=tmp/phase
                output.mkdir()
                n,j=receipts(tool,path,output)
                batches+=n
                jobs+=j
            for r in read(path/"donors.tsv"):
                src=path/"donor"/r["source"]/"start.pb"
                donor(tool,src,tmp/str(calls),r)
                calls+=1
    print("verified",g,batches,jobs,calls,flush=True)
    return batches,jobs,calls


def normalize(args):
    """No-action export control. Keep these diagnostic calls out of policy bills."""
    root,folder,g=args
    e=Experiment(root)
    src=read(folder/f"prefix-{g}/native.tsv")
    base={(r["seed"],int(r["step"])):r for r in src}
    rows=[]
    with TemporaryDirectory()as d:
        tmp=Path(d)
        for r in src:
            i=int(r["step"])
            if i>=2:
                continue
            v=e.read(parse(r["clades"]))
            expected=base[r["seed"],i+1]
            f=tmp/f"{r['seed']}-{i}.pb"
            e.export(v,f)
            u,p,t=proposal(e,root/BINARY,f,tmp/f"{r['seed']}-{i}")
            rows.append([r["seed"],i,expected["score"],e.score(u),int(u.key.hex()==expected["key"]),
                         p-int(expected["work"]),t-int(expected["tbr"]),u.key.hex()])
    return rows


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path,help="results root when --normalize is supplied")
    cli.add_argument("folder",type=Path)
    cli.add_argument("--normalize",action="store_true")
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    folder=a.folder.resolve()
    check(1<=a.workers<=2,"worker limit")
    with ProcessPoolExecutor(max_workers=a.workers)as pool:
        args=((a.tool.resolve(),folder,g)for g in range(GROUPS))
        if a.normalize:
            check(digest(a.tool/BINARY)==TOOL,"wrong binary")
            rows=[r for group in pool.map(normalize,args)for r in group]
            table(folder/"normalized.tsv","seed origin native literal same profile_delta tbr_delta key",rows)
            print("same physical successors",sum(r[4]for r in rows),len(rows))
        else:
            stats=list(pool.map(replay,args))
            print("verified batches, charts and donations",*(sum(s) for s in zip(*stats,strict=True)))
