"""Portable summary check and optional complete numerical replay."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import digest,read
from t25_response_acquire import checkpins
from t27_response_frame import HERE,history,load
from t27_response_labels import PANELS,paths,verify,collect,audit_prices
from t27_response_report import FILES,report
from t27_response_influence import derive,summarize

OUTPUTS=FILES+['t27-response-influence.tsv','t27-response-contacts.tsv']
CODE=['t27_response'+name for name in
      ('.sh','_check.py','_report.py','_labels.py','_influence.py')]


def external(archive):
    path=archive.parent/'packets/menus.tsv'
    if not path.exists():return
    rows={(int(r['group']),int(r['packet']),int(r['step'])):(int(r['price']),int(r['count']))
          for r in read(path) if r['step'] in ('0','1','2')}
    n=0
    for g,series in zip(load(archive/'prefix.json'),load(archive/'labels.json'),strict=True):
        for j,item in enumerate(g['items']):
            values=[item['direct']]+[r['actual']['values'][j] for r in series]
            for h,v in enumerate(values):
                check(rows[g['g'],j,h]==tuple(v[:2]),'B27 menu mismatch')
                n+=1
    print('T27 matched B27 prices/counts',n,flush=True)


def manifest(archive,tables):
    files=['sensitivity.json']
    for path in ('','extra/'):
        files.extend(path+k for k in ('forecast.sha256','labels.sha256'))
    return ''.join(f'{digest(path/k)}  {kind}/{k}\n' for kind,path,keys in
                   [('archive',archive,files),('code',HERE,CODE),('tables',tables,OUTPUTS)]
                   for k in keys)


def validate(root,archive):
    for panel in PANELS:
        verify(root,archive,panel)
        src,folder=paths(archive,panel)
        checkpins(src,src/'labels.sha256')
        checkpins(folder,src/'physical.sha256')
    external(archive)


def scalar(root,archive):
    for panel in PANELS:
        folder,_=paths(archive,panel)
        n=audit_prices(root,load(folder/'prefix.json'),load(folder/'labels.json'))
        print('T27 scalar checks',panel,n,flush=True)


def replay(root,archive,temp):
    from t27_response_fit import freeze
    history(root,temp)
    for panel,seed in PANELS.items():
        src,folder=paths(archive,panel)
        dst=temp if panel=='primary' else temp/'extra'
        freeze(root,folder,temp,dst,seed)
        check(digest(src/'forecast.sha256')==digest(dst/'forecast.sha256'),'forecast drift')
        collect(root,archive,panel,dst)
        check(digest(src/'labels.sha256')==digest(dst/'labels.sha256'),'label drift')
    scalar(root,archive)
    derive(root,archive,temp)
    check(digest(archive/'sensitivity.json')==digest(temp/'sensitivity.json'),'derivative drift')


def main(phase,root,archive,tables):
    validate(root,archive)
    seal=archive/'results.sha256'
    if phase=='run':
        scalar(root,archive)
        derive(root,archive,archive)
        report(archive,tables)
        summarize(archive,tables)
        seal.write_text(manifest(archive,tables))
    else:
        check(phase in ('check','audit'),'unknown stage')
        check(seal.read_text()==manifest(archive,tables),'receipt drift')
        with TemporaryDirectory(dir=archive) as tmp:
            path=Path(tmp)
            report(archive,path)
            summarize(archive,path)
            for name in OUTPUTS:check(digest(path/name)==digest(tables/name),('drift',name))
            if phase=='audit':replay(root,archive,path)
    print('T27 response checks passed',flush=True)


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
