"""The registered two-draw comparison on fresh receiver streams."""
from pathlib import Path
import csv
import sys
from c37_sources import A36,PUB,HERE
from b36_enrich import draw,hashed
from b36_enrich_chart import produce
from b36_enrich_report import run as report
from b37_reply import reprice as replies
from c36_restore import restore
from optimal import check

BONUSES=(72,144,288,576)


def acquire(number,mode,folder,data,previous,bonuses,tool=None):
    prior=data/previous/'enrichment'
    last=number-1
    def records(name):
        with (PUB/f'A{last}-B{last}/b{last}-enrich-{name}.tsv').open()as f:
            return list(csv.DictReader(f,delimiter='\t'))
    if mode=='draw':
        pins={r['file']:r['sha256']for r in records('pins')}
        for name in ('full/restricted.tsv','full/batches.tsv','dormant.tsv'):
            check(hashed(prior/name)==pins[name],'changed predecessor')
        base,=records('result')
        obs=data/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt'
        check(len(bonuses)==4 and max(bonuses)<10000 and max(bonuses)*64*20*(1<<40)<1<<64,
              'invalid credit encoding')
        draw(folder,prior,obs,number,int(base['paid']),int(base['total']),bonuses,
             HERE/f'b{number}_enrich_protocol.txt')
    elif mode=='chart':
        produce(tool,folder,data,prior,number,bonuses)
    elif mode in ('report','check'):
        report(folder,data,mode=='check',prior,number,bonuses)
    elif mode=='restore':
        restore(folder,prior,number,bonuses)
    elif mode.startswith('reply-'):
        replies(mode[6:],folder,folder.parent/'enrichment',prior,number,bonuses)
    else:
        raise ValueError(mode)


if __name__=='__main__':
    mode=sys.argv[1]
    folder,data,*rest=map(Path,sys.argv[2:])
    acquire(37,mode,folder,data,A36,BONUSES,*rest)
