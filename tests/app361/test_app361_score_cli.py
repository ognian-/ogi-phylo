#!/usr/bin/env python3
"""Root-only authored WORK originals; tiny full four-state reference oracle."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

MIB = 1 << 20
CEILING = 1000000
MAX64 = (1 << 64) - 1
LIMITS = ('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
          '--controller-bytes',str(32*MIB),'--seed-bytes',str(16*MIB),
          '--working-bytes',str(16*MIB),'--score-bytes',str(16*MIB),
          '--merge-bytes',str(32*MIB),'--output-bytes',str(16*MIB),
          '--max-node-site-work',str(CEILING),'--tile-sites','4')

def vint(n):
    out=bytearray()
    while n>=128:out.append((n&127)|128);n>>=7
    out.append(n);return bytes(out)
def integer(f,n):return vint(f<<3)+vint(n)
def message(f,b):return vint((f<<3)|2)+vint(len(b))+b

def fixture():
    # Complete four-state masks 1..15, differing references and repeated weighted
    # columns; topology ((a,b),(c,d)). Numerical expectations come from this table.
    reference=tuple((s//2)%4 for s in range(30))
    masks=tuple(tuple(1+((leaf*7+s//2)%15) for s in range(30)) for leaf in range(4))
    parents=(0,1,2,2,1,5,5)
    leaves={3:0,4:1,6:2,7:3}
    out=message(3,b'App361-independent-authored-work')+message(4,bytes(b'ACGT'[s] for s in reference))
    slots={}
    for child,parent in enumerate(parents,1):
        side=slots.get(parent,0);slots[parent]=side+1
        row=integer(1,child-1)+integer(2,parent)+integer(3,side)+integer(4,child)
        if child in leaves:
            for s,mask in enumerate(masks[leaves[child]]):
                mutation=integer(1,s+1)+integer(2,reference[s])
                mutation+=b''.join(integer(3,state) for state in range(4) if mask&(1<<state))
                row+=message(5,mutation)
        out+=message(1,row)
    for node,leaf in leaves.items():out+=message(2,integer(1,node)+message(2,f'App361-long-complete-leaf-{leaf}'.encode()))
    return out,reference,masks

def oracle(reference,masks):
    total=ua=0;patterns={}
    def costs(tree,site):
        if isinstance(tree,int):return tuple(0 if masks[tree][site]&(1<<x) else 10**9 for x in range(4))
        a,b=(costs(c,site) for c in tree)
        return tuple(min(a[x]+(x!=p) for x in range(4))+min(b[x]+(x!=p) for x in range(4)) for p in range(4))
    for site,ref in enumerate(reference):
        c=costs(((0,1),(2,3)),site);inside=min(c)
        total+=min(c[x]+(x!=ref) for x in range(4));ua+=int(c[ref]!=inside)
        patterns[(ref,tuple(row[site] for row in masks))]=True
    return total,ua,len(patterns)

def rows(output,prefix):
    return [dict(token.split('=',1) for token in line.split() if '=' in token)
            for line in output.splitlines() if line.startswith(prefix+' ')]

class WorkCli(unittest.TestCase):
    def invoke(self,source,storage='chain',workers=1,flags=()):
        result=subprocess.run([str(OPTIONS.larch3),*LIMITS,'--storage',storage,'--workers',str(workers),*flags],
                              input=source,text=True,capture_output=True,timeout=60)
        self.calls+=1
        (self.root/f'child-{self.calls:03d}.json').write_text(json.dumps(dict(source=source,argv=result.args,
            returncode=result.returncode,stdout=result.stdout,stderr=result.stderr),indent=2)+'\n')
        return result
    def setUp(self):
        self.root=Path(tempfile.mkdtemp(prefix='App361-WORK-',dir=OPTIONS.artifacts));self.calls=0
        print('App361 WORK retained_artifacts='+str(self.root),flush=True)
        payload,self.reference,self.masks=fixture();self.expected=oracle(self.reference,self.masks)
        self.payload=self.root/'source.pb';self.payload.write_bytes(payload)
        self.load=f'load(raw,{json.dumps(str(self.payload))});'
    def score(self,row,explicit=True):
        self.assertEqual(tuple(int(row[k]) for k in ('total','ua','classes')),self.expected)
        self.assertEqual(row['status'],'complete');self.assertEqual(row['score_current_bytes'],'0')
        self.assertEqual(('requested_work' in row,'effective_work' in row),(explicit,explicit))
    def test_graph_fold_expression_clipping_default_and_raw_retirement(self):
        for storage in ('chain','cdra'):
            for workers in (1,4):
                source=('const seed=499999;const allowance=(seed+1)*2;'+self.load+
                        'rs_score(raw,allowance);rs_score(raw,18446744073709551615);rs_score(raw);'
                        'rs_fold_input(fold,raw);drop(raw);objects;rs_score(fold,allowance);'
                        'rs_score(fold,allowance+7);rs_score(fold);rs_drop(fold);objects;')
                actual=self.invoke(source,storage,workers)
                self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stdout)
                result=rows(actual.stdout,'rs_score');self.assertEqual(len(result),6)
                for i,row in enumerate(result):self.score(row,i not in (2,5))
                self.assertEqual([int(result[i]['requested_work']) for i in (0,1,3,4)],
                                 [CEILING,MAX64,CEILING,CEILING+7])
                self.assertEqual([int(result[i]['effective_work']) for i in (0,1,3,4)],[CEILING]*4)
                inventory=rows(actual.stdout,'objects');self.assertEqual([(r['graphs'],r['folds']) for r in inventory],[('0','1'),('0','0')])
                self.assertEqual(inventory[-1]['private_owned_bytes'],'0');self.assertEqual(inventory[-1]['private_reserved_bytes'],'0')
    def test_zero_is_actual_resource_stop_on_graph_and_fold(self):
        for typed in (False,True):
            source=self.load+('rs_fold_input(fold,raw);drop(raw);' if typed else '')
            source+=f'rs_score({"fold" if typed else "raw"},0);load(forbidden,"{self.payload}");'
            actual=self.invoke(source)
            self.assertEqual(actual.returncode,1,actual.stdout)
            self.assertEqual(rows(actual.stdout,'rs_score'),[])
            self.assertIn('RS fold score work limit reached' if typed else 'RS work limit reached',actual.stderr)
            self.assertIn('(code 4,',actual.stderr)
            self.assertNotIn('loaded forbidden ',actual.stdout)
            self.assertIn(f'committed_commands={3 if typed else 1};',actual.stderr)
            self.assertNotIn('ownership imbalance',actual.stderr)
    def test_static_unsigned_integer_shape_and_dependency_failures(self):
        invalid=('rs_score(raw,-1);','rs_score(raw,0-1);','rs_score(raw,1.5);',
                 'rs_score(raw,18446744073709551616);','rs_score(raw,18446744073709551615+1);',
                 'rs_score(raw,18446744073709551615*2);','rs_score(raw,"work");',
                 'rs_score(raw,unknown);','rs_score(raw,);','rs_score(raw,1,2);',
                 'rs_score(1,2);','rs_score((raw),2);','rs_score(raw,forward);const forward=3;')
        for bad in invalid:
            actual=self.invoke('help;'+self.load+bad+'objects;')
            self.assertEqual(actual.returncode,1,bad+actual.stdout+actual.stderr)
            self.assertEqual(actual.stdout,'',bad);self.assertIn('committed_commands=0;',actual.stderr)
        valid=self.root/'check.l3';valid.write_text('const old=5;rs_score(absent,old*2);rs_score(absent,0);rs_score(absent);')
        actual=self.invoke('',flags=('--check','--script',str(valid),'--script-mode','submission'))
        self.assertEqual((actual.returncode,actual.stdout,actual.stderr),(0,'',''))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--larch3',type=Path,required=True)
    p.add_argument('--artifacts',type=Path)
    OPTIONS,rest=p.parse_known_args();unittest.main(argv=[__file__,*rest])
