"""Mutation tests for the queue, the independent price ledger and split ownership."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from a27_assemble import blocks,exposures
from a27_budget import replay,PREV
from a25_balance import unique,require
from a26_balance import check_leaves


def tests(campaign,data):
    source = data/PREV
    old = {k:int(r['effective']) for k,r in unique(source/'origins-19.tsv').items()}
    p = campaign/'proof'
    original = campaign/'moment'
    with TemporaryDirectory() as tmp:
        path = Path(tmp)
        for folder in (path/'proof',path/'moment',path/'moment'/'residual'):
            folder.mkdir()
            for f in (campaign/folder.relative_to(path)).glob('*.tsv'):
                (folder/f.name).symlink_to(f)
        proof,moment = path/'proof',path/'moment'
        def reject(file,column,value,call,reason):
            target = file.resolve(strict=True)
            data = target.read_text().splitlines()
            row = data[1].split('\t')
            index = data[0].split('\t').index(column)
            row[index] = value(row[index])
            data[1] = '\t'.join(row)
            file.unlink()
            file.write_text('\n'.join(data)+'\n')
            try:
                call()
            except ValueError as exc:
                require(str(exc)==reason,'unexpected rejection '+str(exc))
                print('rejected',file.name,reason)
            else:
                raise AssertionError('accepted '+file.name)
            finally:
                file.unlink()
                file.symlink_to(target)
        inc = lambda x:str(int(x)+1)
        reject(proof/'order.tsv','id',inc,lambda:replay(proof,data),'incorrect priority')
        reject(proof/'acquired.tsv','before',inc,lambda:replay(proof,data),'stale price')
        reject(moment/'events.tsv','upper',inc,lambda:exposures(moment,old),'wrong exposure price')
        reject(moment/'d10-targets.tsv','rank',inc,lambda:exposures(moment,old),'unmatched address')
        reject(moment/'d10-tails.tsv','scale',inc,lambda:exposures(moment,old),'incorrect tail trial')
        initial = exposures(original,old)[-1]
        reject(moment/'d10-block-events.tsv','best',inc,
               lambda:blocks(moment,old,initial),'incorrect block limit')
        coupled = blocks(original,old,initial)
        reject(moment/'soft-prices.tsv','rank',inc,
               lambda:blocks(moment,old,coupled,soft=True),'wrong block trial')
        counts = {k:int(r['arithmetic']) for k,r in unique(p/'limits.tsv').items()}
        def signed():
            check_leaves(source/'leaves-19.tsv',proof,counts,20,'+',p/'d10-physical.tsv')
        reject(proof/'origins-20.tsv','origin',lambda x:x+'?',signed,'wrong leaf scope')
        reject(proof/'filters.tsv','coefficient',lambda x:str(-int(x)),signed,'incorrect signed count')


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('campaign',type=Path)
    p.add_argument('data',type=Path)
    a=p.parse_args()
    tests(a.campaign.resolve(),a.data.resolve())
