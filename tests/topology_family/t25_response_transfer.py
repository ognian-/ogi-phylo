"""Apply the unchanged perturbation forecast to actual cold founder histories.

Only ten d10 input blocks change. All other held blocks keep their covariates
to preserve the shape and shuffled-null indexing of the frozen fitter. Never
copy any held outcomes from the perturbation study.
"""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from random import Random
from shutil import copyfile
from tempfile import TemporaryDirectory
import sys

from a15_founder import check, parse, proper, table, tags
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import merged,literal_tree
from t19_native import batch
from t23_acquire import TOOL
from t24_acquire import BINARY
from t24_predict import distribution
from t25_response_acquire import (ANS,HERE,MENU,SETUP,Physical,acquire_one,cases,
                                  checkpins,load,writepins)
from t25_response_features import menu_features
from t25_response_fit import freeze
from t25_response_report import report

POP=tuple(('d10',16+g) for g in range(10))
LINEAGES='bdb1c7260648b3b2ec3b0b0a19c7b23ec6039dc7e3319e391ef69dea73bce81c'


def donors(e,out,g):
    rows=[r for r in read(out/'lineages.tsv') if int(r['group'])==g]
    trees=[e.read(parse(r['clades'])) for r in rows]
    check([(int(r['seed']),int(r['step'])) for r in rows]==
          [(41101+4*g+j,s) for j in range(4) for s in range(3)],'wrong group')
    check(all(u.key.hex()==r['key'] and e.score(u)==int(r['score'])
              for u,r in zip(trees,rows,strict=True)),'history drift')
    return trees


def sample(e,out,g):
    """Rank zero and five distinct uniform alternatives, before any response."""
    t=donors(e,out,g)
    active=merged(t)
    prior=[distribution(e,merged([v for j,v in enumerate(t) if j%3<=s]))[2](0)
           for s in range(2)]
    v,n,pick,work=distribution(e,active)
    check((v,n)==price(e,active)[:2] and n>=6,'incomplete donor population')
    rng=Random(f'T25-response-transfer/{g}')
    ranks=[0,*rng.sample(range(1,n),5)]
    peers=[pick(k) for k in ranks]
    q,c,h=price(e,merged(peers))
    check(q==v and all(e.score(u)==q and literal_tree(u)<=active for u in peers),'lost tie')
    return prior,peers,[g,v,n,work,len(active),h,c,','.join(map(str,ranks))]


def prepare(root,parent,path):
    path.mkdir()
    checkpins(parent,parent/'forecast.sha256')
    checkpins(HERE,parent/'code.sha256')
    copyfile(parent.parent/'temporal'/'lineages.tsv',path/'lineages.tsv')
    check(digest(path/'lineages.tsv')==LINEAGES,'wrong lineage archive')
    for f in ('features.tsv','discovery.tsv','train.sha256'): copyfile(parent/f,path/f)
    files=['lineages.tsv','populations.tsv','transfer.sha256']
    for part in ('train','held'):
        for p,i in cases(part):
            sub=f'{part}/{p}-{i}'
            (path/sub).mkdir(parents=True)
            for name in ('menu.tsv','setup.tsv'):
                copyfile(parent/sub/name,path/sub/name)
                files.append(f'{sub}/{name}')
            if part=='train':
                copyfile(parent/sub/'outcomes.tsv',path/sub/'outcomes.tsv')
    e=Physical(root,'d10')
    rows=read(path/'features.tsv')
    fees=read(path/'discovery.tsv')
    seen={r['key'] for p,i in cases('train') if p=='d10'
          for r in read(path/'train'/f'{p}-{i}'/'menu.tsv')}
    archive=[]
    for g,(p,i) in enumerate(POP):
        folder=path/'held'/f'{p}-{i}'
        trail,peers,record=sample(e,path,g)
        archive.append(record)
        check(len({u.key for u in peers})==6 and all(u.key.hex() not in seen for u in peers),
              'duplicate source')
        seen.update(u.key.hex() for u in peers)
        menu=[[p,i,j,e.score(u),u.key.hex(),tags(proper(u))]
              for j,u in enumerate([*trail,*peers],-2)]
        table(folder/'menu.tsv',MENU,menu)
        table(folder/'setup.tsv',SETUP,[[p,i,0,e.n,len(e.columns),len(e.active),
              0,0,0,0,record[5],len(merged(peers)),record[6]]])
        load(e,folder)
        data,bill=menu_features(e,trail[-1],peers)
        def selected(seq):
            return [r for r in seq if r['panel']==p and int(r['seed'])==i and r['part']=='held']
        for target,(raw,row) in zip(selected(rows),data,strict=True):
            target.update(zip(('best','strict','neutral'),raw,strict=True))
            target.update(row)
        target,=selected(fees)
        target.update(zip(list(target)[3:],bill,strict=True))
    for name,pool in (('features',rows),('discovery',fees)):
        table(path/(name+'.tsv'),' '.join(pool[0]),[list(r.values()) for r in pool])
    table(path/'populations.tsv','group score count draw_work rules pairs retained ranks',archive)
    (path/'transfer.sha256').write_text(writepins(HERE,['t25_response_transfer.py']))
    (path/'prefix.sha256').write_text(writepins(path,files))
    (path/'features.sha256').write_text(writepins(path,['features.tsv','discovery.tsv']))
    freeze(root,path)
    check(digest(path/'fit.tsv')==digest(parent/'fit.tsv'),'fitter changed')


def expand(root,path):
    """Reprice the very same physical donors against all twelve source trees."""
    e=Physical(root,'d10')
    for g,(p,i) in enumerate(POP):
        folder=path/'held'/f'{p}-{i}'
        rows=read(folder/'outcomes.tsv')
        full=merged(donors(e,path,g))
        tasks=[]
        for r in rows:
            if r['step']=='1': active=full
            donor=e.read(parse(r['clades']))
            check(donor.key.hex()==r['donor'],'wrong physical witness')
            active=active|literal_tree(donor)
            q,c,h=price(e,active)
            check(q<=int(r['recipient']) and (q,c)==distribution(e,active)[:2],
                  'incorrect expansion')
            r.update(recipient=q,volume=c,pairs=h)
            tasks.append((e,active,frozenset(),0))
        with TemporaryDirectory() as name:
            for r,(v,_,_) in zip(rows,batch(root/BINARY,Path(name),'verify',tasks),strict=True):
                check(r['recipient']==int(v['price']),'expanded native price')
                r['chart_work']=int(v['work'])
        table(folder/'expanded.tsv',ANS,[[r[k] for k in ANS.split()] for r in rows])


def acquire(root,path,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,'tool or worker count')
    checkpins(HERE,path/'transfer.sha256')
    checkpins(HERE,path/'code.sha256')
    for section in ('prefix','features','train','forecast'): checkpins(path,path/(section+'.sha256'))
    tasks=[(root,path/'held'/f'{p}-{i}',p,i) for p,i in POP]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for t in pool.map(acquire_one,tasks): print('transfer',t,flush=True)
    expand(root,path)
    files=[f'held/{p}-{i}/{name}.tsv' for p,i in POP for name in ('outcomes','expanded')]
    (path/'held.sha256').write_text(writepins(path,files))


def reports(path,save):
    report(path,save,POP)
    (save/'expanded').mkdir(exist_ok=True)
    report(path,save/'expanded',POP,'expanded.tsv')


if __name__=='__main__':
    phase=sys.argv[1]
    root,parent=(Path(s).resolve() for s in sys.argv[2:4])
    path=parent/'transfer'
    if phase=='prepare': prepare(root,parent,path)
    elif phase=='held': acquire(root,path,int(sys.argv[4]))
    else:
        check(phase=='report','unknown phase')
        reports(path,path)
