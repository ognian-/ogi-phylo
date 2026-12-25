"""Fresh licensed images for simultaneous and isolated substitutions on U."""
import os
from csv import DictReader
from pathlib import Path
from subprocess import run
from argparse import ArgumentParser

from b36_enrich import HERE,PREV,hashed
from b36_enrich_chart import total
from optimal import check

PICKS=(29613,17364,16983,40654)
ANCHORS=(1880,10814,41272)
OBS='larch3-A19-B19.eMcgLgLA/enrichment/obs.txt'


def rows(file):
    with file.open()as f:return list(DictReader(f,delimiter='\t'))


def card(file):
    # The final state is the full named clade.
    return run(['tail','-1',file],text=True,check=True,capture_output=True).stdout.split('\t')[2].strip()


def build(folder,source,name,level=3):
    run([os.environ.get('CXX','g++'),'-std=c++20',f'-O{level}','-march=native','-Wall','-Wextra',
         '-Werror','-I',HERE,source,'-lgmpxx','-lgmp','-o',folder/name],check=True)


def call(file,args,log=None):
    print(file,flush=True)
    with file.open('wb')as out:
        if log:
            with log.open('wb')as err:run(args,stdout=out,stderr=err,check=True)
        else:run(args,stdout=out,check=True)


def prepare(folder,data,grammar,base,picks,anchors):
    folder.mkdir(exist_ok=True,parents=True)
    for code,name in [('b29_distance_menu','menu'),('b29_distance_chain','chain'),
                      ('b27_distance_gate','gate'),('b27_distance_frontier','frontier'),
                      ('b28_distance_donors','donors'),('b34_distance_ports','ports')]:
        build(folder,HERE/(code+'.cpp'),name)
    args=[base,card(base),grammar,card(grammar)]
    call(folder/'U-candidates.tsv',[folder/'menu',*args])
    candidates={int(r['state']):r for r in rows(folder/'U-candidates.tsv')}
    def targets(ids):
        return [v for i in ids for v in (str(i),candidates[i]['image'])]
    selected=picks+anchors
    tag=','.join('{'+str(i)+','+candidates[i]['image']+'}'for i in selected)
    print(tag,flush=True)
    template=(HERE/'b35_distance_batch.cpp').read_text()
    i=template.index('const vector<Arc> targets=')
    j=template.index(';',i)
    src=folder/'batch.cpp'
    src.write_text(template[:i]+'const vector<Arc> targets={'+tag+'}'+template[j:])
    build(folder,src,'combine',2)
    duo,batch,isolated=[folder/k for k in ('duo','batch','isolated')]
    for path in (duo,batch,isolated):path.mkdir()
    for flag in ('execute','plan'):
        call(duo/('active.tsv'if flag=='execute'else'plan.tsv'),
             [folder/'chain',*args,duo,flag,*targets(picks[:2]+anchors)])
    call(batch/'active.tsv',[folder/'combine',*args,batch])
    for i in picks[:2]:
        for tag in ('old','new','all'):
            name=f'{i}-{tag}.tsv'
            run(['cmp',duo/name,batch/name],check=True)
    for i in picks:
        call(isolated/f'{i}.tsv',[folder/'chain',*args,isolated,'probe',*targets((i,))])
    print('licensed all stages',flush=True)


def inputs(path,i):
    row,=(r for r in rows(path/'active.tsv')if int(r['state'])==i)
    first,second=(path/f'{i}-{k}.tsv'for k in ('old','new'))
    check((card(first),card(second))==(row['active_old'],row['active_new']),'slice mismatch')
    return [row['mask'],first,card(first),second,card(second)]


def initial(folder,data,path,i):
    sub=path/str(i)
    sub.mkdir()
    args=inputs(path,i)
    call(sub/'gate.tsv',[folder/'gate',data/OBS,str(i),*args],sub/'gate.log')
    call(sub/'donors.tsv',[folder/'donors',data/OBS,*args],sub/'donors.log')
    return sub,args


def frontiers(folder,data,branch,anchors):
    path=folder/branch
    for i in anchors:
        sub,args=initial(folder,data,path,i)
        call(sub/'frontier.tsv',[folder/'frontier',data/OBS,*args[:3],sub],sub/'frontier.log')


def mixed(folder,data,branch,states,anchor):
    path=folder/branch
    for i in states:
        if anchor:
            sub=path/str(i)
            args=inputs(path,i)
        else:
            sub,args=initial(folder,data,path,i)
        label='optional'if anchor else'literal'
        call(sub/(label+'.tsv'),[folder/'price',data/OBS,*args,sub,'anchor'if anchor else'literal'],
             sub/(label+'.log'))
        call(sub/'ports.tsv',[folder/'ports',sub/'conflicts.tsv'])


def verify_inputs(data):
    src=data/PREV
    pub=HERE.parents[1]/'publication/A35-B35'
    base=src/'distance/batch/37653-all.tsv'
    grammar=src/'enrichment/full/restricted.tsv'
    pins={str(src/f):h for h,f in (s.split()for s in (pub/'d10-distance-pins.sha256').read_text().splitlines())}
    reg={q['file']:q['sha256']for q in rows(pub/'b35-enrich-pins.tsv')}
    check(hashed(base)==pins[str(base)] and hashed(grammar)==reg['full/restricted.tsv']and
          total(src/'enrichment')==card(grammar),'wrong B35 donors')
    return grammar,base


if __name__=='__main__':
    a=ArgumentParser()
    a.add_argument('folder',type=Path)
    a.add_argument('data',type=Path)
    a.add_argument('mode',choices=('prepare','frontiers','literal','anchors'))
    a.add_argument('branch',nargs='?',default='duo')
    a.add_argument('states',type=int,nargs='*')
    args=a.parse_args()
    state=args.states
    h,data,branch=args.folder,args.data,args.branch
    if args.mode=='prepare':
        prepare(h,data,*verify_inputs(data),PICKS,ANCHORS)
    elif args.mode=='frontiers':
        frontiers(h,data,branch,state or ANCHORS)
    else:
        literal=args.mode=='literal'
        mixed(h,data,branch,state or (PICKS[:2]if branch=='duo'else PICKS[2:])if literal else state or ANCHORS,
              not literal)
