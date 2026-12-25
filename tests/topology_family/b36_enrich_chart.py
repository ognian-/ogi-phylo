"""Independent donor audit, native restricted grammar, synchronized intersection and forward counts."""
from pathlib import Path
from subprocess import run
from argparse import ArgumentParser

from b36_enrich import HERE,PREV,BONUSES,compile_one
from optimal import check


def total(folder):
    columns=(folder/'full/batches.tsv').read_text().splitlines()[-1].split('\t')
    check(columns[6]=='629','not a constructive payment at 629')
    return columns[7]


def produce(tool,folder,data,prior,number,bonuses):
    def execute(args,file):
        print(file,flush=True)
        with (folder/file).open('wb')as out:
            run(args,stdout=out,check=True)
    obs=data/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt'
    tree=data/'larch3-A15-B15.PsYgo0iE/founder/starts/12-menu-anchor-0-42-8.pb'
    run(['sha256sum','-c','--quiet','holdout.sha256'],cwd=folder,check=True)
    old=prior/'full/restricted.tsv'
    base=total(prior)
    active,dormant,paid=map(int,(folder/'inventory.tsv').read_text().splitlines()[-1].split())
    check(paid==active+dormant,'missing paid permissions')
    for name in ('pack','validate','market'):
        compile_one(folder,name,number,paid,bonuses,active)
    menu=folder/'packed.tsv'
    path=str(folder)+'/'
    execute([folder/'pack',old,base,folder/'dormant.tsv',folder/'claims.tsv',menu],'packing.tsv')
    execute([folder/'validate',obs,old,base,path],'audit.tsv')
    job=folder/'full.list'
    job.write_text(str(menu)+'\n')
    flags=['--source',tree,'--memory-mib','10000','--work','500000000000','--seconds','9600',
           '--compact','--menus',job]
    execute([tool,'symbolic-topologies',*flags,'--out',folder/'full'],'full.produce.json')
    execute([tool,'verify-symbolic',*flags,'--result',folder/'full'],'full.verify.json')
    compute(folder,old,base)


def compute(folder,old,base):
    current=total(folder)
    chart=folder/'full/restricted.tsv'
    print('intersection',current,flush=True)
    with (folder/'product.tsv').open('wb')as out:
        run([folder/'market',old,base,chart,current],stdout=out,check=True)
    print('portfolios',flush=True)
    run([folder/'market',base,chart,current,str(folder)+'/'],check=True)


if __name__=='__main__':
    a=ArgumentParser()
    a.add_argument('tool',type=Path)
    a.add_argument('folder',type=Path)
    a.add_argument('data',type=Path)
    args=a.parse_args()
    produce(args.tool,args.folder,args.data,args.data/PREV/'enrichment',36,BONUSES)
