"""Reproduce the receipt tables and verify all frozen timing boundaries."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from a15_founder import check
from a15_founder_native import digest,read
from t25_response_acquire import writepins,checkpins
from t26_response_core import HERE,historical,live,save
from t26_response_labels import load,lock,collect,integer,directory,PANELS,independent
from t26_response_report import TABLES,report
from t26_response_omission import omission
from t26_response_controls import controls

FILES=['t26-response-'+k+'.tsv' for k in TABLES]
EXTRA=['t26-response-'+k+'.tsv' for k in ('distance','omission','counterexample','controls','retention')]
VERIFY=['t26_response_controls.py','t26_response_omission.py','t26_response_check.py',
        't26_response_labels.py','t26_response_report.py','t26_response.sh']


def native(archive):
    """Optional independent B26 native replay when packet labels are present."""
    path=archive.parent/'packets/labels.tsv'
    if not path.exists():return
    groups=load(archive/'prefix.json')
    labels=load(archive/'labels.json')
    expected={}
    for group,future in zip(groups,labels,strict=True):
        g=group['g']
        for j,item in enumerate(group['items']):
            for k,p in enumerate(item['pairs']):
                key=g,j,p['pair']
                expected[key,0]=p['gap'],p['volume']
                for h,record in enumerate(future,1):
                    expected[key,h]=tuple(record['items'][j]['pairs'][k])
    count=len(expected)
    with path.open() as stream:
        for r in csv.DictReader(stream,delimiter='\t'):
            if r['panel']=='T25' or r['step']=='stop' or r['width']!='2':continue
            k=(int(r['group']),int(r['packet']),r['ban']),int(r['step'])
            if k in expected:
                check(expected.pop(k)==(integer(r['gap']),int(r['n'])),'B26 disagreement')
    check(not expected,'B26 omission')
    print('independently checked',count,'B26 gap/count pairs',flush=True)


def receipts(archive):
    for p in PANELS:
        folder=directory(archive,p)
        lock(folder)
        checkpins(folder,folder/'labels.sha256')
        if p!='d10':check(digest(folder/'train.json')==digest(archive/'train.json'),'retrained')
    checkpins(archive.parent/'temporal',archive/'inputs.sha256')
    receipt=archive.parent/'temporal/prospective.sha256'
    if receipt.exists():
        checkpins(archive.parent,receipt)
        check(f"{digest(archive/'forecast.sha256')}  response/forecast.sha256" in
              receipt.read_text().splitlines(),'unbound temporal receipt')
    f=archive/'followup'
    checkpins(f,f/'forecast.sha256')
    checkpins(HERE,f/'code.sha256')
    checkpins(archive,f/'training.sha256')
    native(archive)


def manifest(archive,publish):
    files=['protocol.txt','forecast.sha256','labels.sha256']
    for panel in PANELS[1:]:
        files.extend([panel+'/forecast.sha256',panel+'/labels.sha256'])
    files+=['followup/forecast.sha256','followup/labels.tsv',
            'followup/d7/donors.tsv','followup/d10/donors.tsv']
    return ''.join(f'{digest(folder/k)}  {kind}/{k}\n'
                   for kind,folder,names in (('source',HERE,VERIFY),('archive',archive,files),
                                             ('tables',publish,FILES+EXTRA))
                   for k in names)


def audit(root,archive,tmp):
    """Regenerate prefixes, forecasts, observed labels and all scalar gaps.

    Fresh physical reruns use the run command in a separate campaign.
    """
    from t26_response_fit import lock as freeze
    from t26_response_replica import build
    from t26_response_transfer import assemble,evaluate
    historical(root,tmp)
    save(tmp/'prefix.json',live(root,archive.parent/'temporal'))
    (tmp/'inputs.sha256').write_text(writepins(archive.parent/'temporal',['opening.sha256']))
    freeze(tmp,tmp)
    for panel in PANELS:
        src=directory(archive,panel)
        dst=directory(tmp,panel)
        if panel!='d10':
            build(root,dst,panel)
            freeze(dst,tmp)
        check(digest(src/'forecast.sha256')==digest(dst/'forecast.sha256'),
              ('forecast drift',panel))
        collect(root,archive,panel,dst)
        check(digest(src/'labels.sha256')==digest(dst/'labels.sha256'),('labels drift',panel))
        independent(root,archive,panel)
    assemble(root,archive,tmp/'followup')
    check(digest(archive/'followup/forecast.sha256')==digest(tmp/'followup/forecast.sha256'),
          'recovery training drift')
    evaluate(root,archive,tmp/'followup')
    check(digest(archive/'followup/labels.tsv')==digest(tmp/'followup/labels.tsv'),
          'recovery labels drift')


def main(phase,root,archive,publish):
    receipts(archive)
    with TemporaryDirectory(dir=archive) as name:
        tmp=Path(name)
        if phase=='run':
            report(archive,publish)
            omission(root,archive,publish)
            controls(root,archive,publish)
            (archive/'response.sha256').write_text(manifest(archive,publish))
        else:
            check(phase in ('check','audit'),'unknown phase')
            report(archive,tmp)
            for name in FILES:
                check(digest(tmp/name)==digest(publish/name),('table drift',name))
            check((archive/'response.sha256').read_text()==manifest(archive,publish),
                  'receipt drift')
            if phase=='audit':
                omission(root,archive,tmp)
                controls(root,archive,tmp)
                for name in EXTRA:
                    check(digest(tmp/name)==digest(publish/name),('table drift',name))
                audit(root,archive,tmp)
    print('T26 response checks passed',flush=True)


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
