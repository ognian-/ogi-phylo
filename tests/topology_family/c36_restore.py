"""Regenerate the two omitted projections and verify both against their native receipts."""
import csv
from pathlib import Path
import tempfile
import os
import subprocess as sp
import sys
from optimal import check
from b36_enrich import HERE, BONUSES, compile_one, hashed
from b36_enrich_chart import total


def restore(folder, prior, number, bonuses):
    for name in ('packed.tsv', 'endpoints.tsv'):
        check(not (folder/name).exists(), 'use an unpacked scratch directory')
    with (folder/'pins.tsv').open() as f:
        hashes = {r['file']: r['sha256'] for r in csv.DictReader(f, delimiter='\t')}
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        paid = int((folder/'inventory.tsv').read_text().splitlines()[-1].split()[-1])
        compile_one(work,'pack',number,paid,bonuses,None)
        base = total(prior)
        job = [work/'pack',prior/'full/restricted.tsv',base,folder/'dormant.tsv',folder/'claims.tsv',
               folder/'packed.tsv']
        check(sp.check_output(job)==(folder/'packing.tsv').read_bytes(), 'different menu packing')
        sp.run([os.environ.get('CXX','g++'),'-O2','-march=native','-std=c++20',
                HERE/'b28_enrich_endpoints.cpp','-lgmpxx','-lgmp','-o',work/'prices'],check=True)
        sub = work/'endpoint'
        sub.mkdir()
        for name in ('claims.tsv','packets.tsv'):
            (sub/name).symlink_to((folder/name).resolve())
        job = [work/'prices',base,folder/'full/restricted.tsv',total(folder),str(sub)+'/']
        check(sp.check_output(job)==(folder/'incidence.tsv').read_bytes(), 'different outside counts')
        check((sub/'scope.tsv').read_bytes()==(folder/'scope.tsv').read_bytes(), 'different scope')
        check(hashed(work/'interactions.tsv')==hashes['interactions.tsv']==hashed(folder/'interactions.tsv'),
              'different joint counts')
        for name in ('packed.tsv','endpoints.tsv'):
            f = (folder if name=='packed.tsv' else work)/name
            check(hashed(f)==hashes[name], 'different '+name)
        from shutil import move
        move(work/'endpoints.tsv',folder/'endpoints.tsv')


if __name__=='__main__':
    restore(*map(Path,sys.argv[1:3]),36,BONUSES)
