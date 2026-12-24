"""Additional T27 native checks for T26 replay and neutral admissions."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder_native import read
from t22_replay import receipts
from t25_replay import donor
from t26_acquire import GROUPS


def check(tool,folder):
    with TemporaryDirectory()as d:
        tmp=Path(d)
        prior=folder/"regression"
        n,j=receipts(tool,prior,tmp)
        ledgers=read(prior/"donors.tsv")
        for i,r in enumerate(ledgers):
            src=prior/"donor"/r["source"]/"start.pb"
            donor(tool,src,tmp/str(i),r)
        print("regression batches, charts and donations",n,j,len(ledgers))
        tests=[]
        for g in range(GROUPS):
            out=tmp/f"neutral-{g}"
            out.mkdir()
            tests.append(receipts(tool,folder/out.name,out))
        print("neutral batches and charts",*(sum(x)for x in zip(*tests,strict=True)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path)
    cli.add_argument("folder",type=Path)
    a=cli.parse_args()
    check(a.tool.resolve(),a.folder.resolve())
