#!/usr/bin/env python3
"""Independent three-clade full product, staged censors and owned continuation."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import rs_part_bank_triple_oracle as literal
import test_larch3_rs_part_bank_pair_cli as prior

old=literal.old
CLI_CALLS=0
CENSOR_STAGES=[]
CALL_MATRIX={"D8_D12_modes_storage_producer_ownedreload_bankrestore":24,
             "TOTAL_UA_ties_original_order_and_identityC_projection":18,
             "malformed_and_overlap_selectors":8,
             "saved_caps_current_budgets_and_recovery":13}
EXPECTED_CLI_CALLS=sum(CALL_MATRIX.values())

class TripleBankCli(unittest.TestCase):
    rows=staticmethod(prior.RsPartBankPairCli.rows)
    row=prior.RsPartBankPairCli.row
    success=prior.RsPartBankPairCli.success
    retired=prior.RsPartBankPairCli.retired
    inputs=staticmethod(prior.RsPartBankPairCli.inputs)
    def invoke(self,script="",flags=()):
        global CLI_CALLS
        CLI_CALLS+=1
        return subprocess.run([str(OPTIONS.larch3),*old.LIMITS,"--max-search-leaves","14",
            "--max-node-site-work",str(old.WORK),"--tile-sites","4",*flags],input=script,text=True,
            capture_output=True,timeout=45)
    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="disjoint-three-clade-bank-cli",cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,observed_censor_stages=CENSOR_STAGES),sort_keys=True))
        if CLI_CALLS!=EXPECTED_CLI_CALLS:raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed {EXPECTED_CLI_CALLS}")
    def begin(self,paths,mode,actions):
        script=old.load(paths[0],"carrier")+f'rs_part_bank_begin(bank,carrier,{literal.SELECTORS[0]}'+(",partitioned" if mode=="partitioned" else "")+");rs_drop(carrier);"
        for index,secondary in actions:
            script+=old.load(paths[index],"donor")
            script+=(f'rs_part_bank_add_pair(bank,donor,4,"{old.named(sorted(literal.ANCHORS[secondary])[0]).decode()}");' if secondary else 'rs_part_bank_add(bank,donor);')
            script+='rs_drop(donor);'
        return script+'rs_part_bank_stats(bank);'
    @staticmethod
    def command(name="winner",b=None,c=None):
        return f'rs_part_bank_joint({name},bank,{b or literal.SELECTORS[1]},{c or literal.SELECTORS[2]});'
    def wire(self,path,observations,expected):
        reference,identity,masks,topology=old.wire_checkpoint(path)
        self.assertEqual((reference,identity),(observations[0].encode(),b"synthetic-rs-stage1"))
        self.assertEqual(masks,{old.named(chr(97+i)):row for i,row in enumerate(observations[1])})
        self.assertEqual(topology,old.named(expected["tree"]))
        self.assertEqual(list(path.parent.glob(path.name+".tmp.*")),[])
    def score(self,actual,name,expected):
        row=self.row(actual,"rs_score "+name+" ")
        self.assertEqual(tuple(row[k] for k in ("total","ua","completed")),tuple(map(str,(*expected["value"],1))))
    def owned_reload(self,path,observations,expected,storage):
        self.wire(path,observations,expected)
        actual=self.invoke(old.load(path,"fresh")+'rs_score(fresh);rs_drop(fresh);objects;',("--storage",storage))
        self.retired(actual);self.score(actual,"fresh",expected)
    def finish(self,path,name="winner"):
        return f'rs_part_bank_retire(bank);rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});objects;'
    def scenario(self,root,trees,actions,observations,mode,storage,values,projection=False):
        paths=self.inputs(root,observations,trees);pool=(trees[0],)
        for index,secondary in actions:pool=literal.stage(pool,trees[index],secondary,mode)
        declared=literal.domain(pool,mode);expected=literal.prediction(declared,observations)
        self.assertEqual(expected["values"],values)
        saved=root/'bank.pb';owned=root/'owned.pb';again=root/'restored.pb'
        script=self.begin(paths,mode,actions)+f'rs_part_bank_checkpoint(bank,"{saved}");'
        if projection:script+=f'rs_part_bank_joint(pair,bank,{literal.SELECTORS[1]});'
        script+=self.command()
        if projection:script+='rs_score(pair);rs_drop(pair);'
        actual=self.invoke(script+self.finish(owned),("--storage",storage));self.retired(actual)
        literal.fields(self,self.row(actual,'rs_part_bank_joint winner '),declared,observations,mode)
        self.score(actual,'winner',expected);self.owned_reload(owned,observations,expected,storage)
        if projection:
            pair=self.row(actual,'rs_part_bank_joint pair ')
            self.assertEqual(tuple(pair[k] for k in ('total','ua','selected_derivation')),tuple(map(str,(*expected['value'],expected['selected']))))
        restored=self.invoke(f'rs_part_bank_restore(bank,"{saved}");'+self.command()+self.finish(again),("--storage",storage));self.retired(restored)
        literal.fields(self,self.row(restored,'rs_part_bank_joint winner '),declared,observations,mode)
        self.score(restored,'winner',expected);self.wire(again,observations,expected)
        self.assertEqual(owned.read_bytes(),again.read_bytes())
        return declared,expected
    def test_literal_products(self):
        for mode in ('strict','partitioned'):
            for storage in ('chain','cdra'):
                for twelve in (False,True):
                    factory=lambda a=0,b=0,c=0,donor=False:literal.display(a,b,c,donor=donor,partitioned=mode=='partitioned')
                    trees=(factory(),factory(0,0,1,True),factory(1,1,0,True),factory(0,2,0,True))
                    actions=[(1,0),(1,2)]
                    if twelve and storage=='cdra':actions.append((3,1))
                    actions.append((2,0))
                    if twelve and storage=='chain':actions.append((3,1))
                    actions.append((1,2))
                    values=((21,3),(20,2))*3+((21,3),(20,2),(18,3),(17,2),(18,3),(17,2)) if twelve else ((21,3),(20,2))*3+((18,3),(17,2))
                    with tempfile.TemporaryDirectory(prefix='ogi-triple-product-') as tmp:
                        declared,expected=self.scenario(Path(tmp),trees,actions,literal.observations(),mode,storage,values)
                        self.assertEqual(declared['derivations'],12 if twelve else 8)
                        self.assertEqual(expected['selected'],9 if twelve else 7)
    def test_order_tie_and_identity_axis(self):
        for mode in ('strict','partitioned'):
            factory=lambda a=0,b=0,c=0,donor=False:literal.display(a,b,c,donor=donor,partitioned=mode=='partitioned')
            trees=(factory(),factory(0,0,1,True),factory(1,1,0,True))
            with tempfile.TemporaryDirectory(prefix='ogi-triple-UA-') as tmp:
                _,expected=self.scenario(Path(tmp),trees,((1,2),(2,0)),literal.observations(True),mode,'chain',((2,1),)*4+((2,0),)*4)
                self.assertEqual((expected['selected'],expected['value']),(0,(2,1)))
        for storage in ('chain','cdra'):
            trees=(literal.display(1,1,1),literal.display(1,1,0,donor=True),literal.display(0,0,1,donor=True))
            with tempfile.TemporaryDirectory(prefix='ogi-triple-current-') as tmp:
                values=((17,2),(18,3),(20,2),(21,3),(20,2),(21,3),(20,2),(21,3))
                _,expected=self.scenario(Path(tmp),trees,((1,2),(2,0)),literal.observations(),'strict',storage,values)
                self.assertEqual(expected['selected'],0)
        for mode,storage in (('strict','chain'),('partitioned','cdra')):
            factory=lambda a=0,b=0,c=0,donor=False:literal.display(a,b,c,donor=donor,partitioned=mode=='partitioned')
            with tempfile.TemporaryDirectory(prefix='ogi-triple-identity-C-') as tmp:
                self.scenario(Path(tmp),(factory(),factory(1,1,0,True)),((1,0),),literal.observations(),mode,storage,
                    ((21,3),(21,3),(21,3),(18,3)),projection=True)
    def denied(self,actual,forbidden,label):
        self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr);self.assertTrue(actual.stderr)
        self.assertEqual(self.rows(actual,'rs_part_bank_joint winner '),[])
        self.assertFalse(forbidden.exists());self.assertEqual(list(forbidden.parent.glob(forbidden.name+'.tmp.*')),[])
        for word in ('ownership imbalance','AddressSanitizer','runtime error:'):self.assertNotIn(word,actual.stderr)
        CENSOR_STAGES.append(dict(case=label,restore_completed=bool(self.rows(actual,'rs_part_bank_restore bank ')),triple_result_published=False))
    def test_malformed_and_overlapping_selectors(self):
        with tempfile.TemporaryDirectory(prefix='ogi-triple-invalid-') as tmp:
            root=Path(tmp);paths=self.inputs(root,literal.observations(),(literal.display(),));forbidden=root/'forbidden.pb'
            commands=(self.command(b=literal.SELECTORS[0]),self.command(c=literal.SELECTORS[1]),
                self.command(c='clade("e-full-original-profile-name",3)'),self.command(c='clade("absent_complete",4)'),
                self.command(c='clade("a-full-original-profile-name",14)'),
                f'rs_part_bank_joint(winner,bank,{literal.SELECTORS[1]},4);',
                f'rs_part_bank_joint(winner,bank,{literal.SELECTORS[1]},{literal.SELECTORS[2]},4);',
                f'rs_part_bank_bnb_cached(winner,bank,{literal.SELECTORS[1]},{literal.SELECTORS[2]});')
            for index,command in enumerate(commands):
                actual=self.invoke(self.begin(paths,'strict',())+command+f'rs_checkpoint(winner,"{forbidden}");')
                self.denied(actual,forbidden,'invalid_'+str(index))
    def test_saved_limits_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix='ogi-triple-limits-') as tmp:
            root=Path(tmp);observations=literal.observations();trees=(literal.display(),literal.display(0,0,1,donor=True),literal.display(1,1,0,donor=True))
            paths=self.inputs(root,observations,trees);saved=root/'bank.pb'
            actual=self.invoke(self.begin(paths,'strict',((1,2),(2,0)))+f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;');self.retired(actual)
            original=saved.read_bytes();declared=literal.domain(trees,'strict');expected=literal.prediction(declared,observations)
            def attempt(bank,path,flags=()):
                return self.invoke(f'rs_part_bank_restore(bank,"{bank}");'+self.command()+self.finish(path),flags)
            baseline=root/'baseline.pb';actual=attempt(saved,baseline);self.retired(actual);literal.fields(self,self.row(actual,'rs_part_bank_joint winner '),declared,observations,'strict');self.owned_reload(baseline,observations,expected,'chain')
            for cap in (7,8):
                data=bytearray(original);struct.pack_into('<Q',data,8+6*8,cap);limited=root/f'cap{cap}.bank';limited.write_bytes(data);path=root/f'cap{cap}.pb';actual=attempt(limited,path)
                if cap==7:self.denied(actual,path,'saved_product7')
                else:
                    self.retired(actual);literal.fields(self,self.row(actual,'rs_part_bank_joint winner '),declared,observations,'strict');self.owned_reload(path,observations,expected,'chain')
            for flag in ('--score-bytes','--output-bytes','--controller-bytes','--aggregate-bytes'):
                path=root/(flag[2:]+'.pb');self.denied(attempt(saved,path,(flag,'1')),path,flag)
            data=bytearray(original);struct.pack_into('<Q',data,8+7*8,1);limited=root/'work.bank';limited.write_bytes(data);path=root/'work.pb';self.denied(attempt(limited,path),path,'saved_work1')
            recovered=root/'recovered.pb';actual=attempt(saved,recovered);self.retired(actual);literal.fields(self,self.row(actual,'rs_part_bank_joint winner '),declared,observations,'strict');self.owned_reload(recovered,observations,expected,'chain')
            self.assertEqual(saved.read_bytes(),original)

def main():
    global OPTIONS
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,arguments=parser.parse_known_args()
    if not OPTIONS.larch3.is_file():parser.error('--larch3 must identify an executable')
    result=unittest.main(argv=[sys.argv[0],*arguments],exit=False).result
    return 0 if result.wasSuccessful() else 1
if __name__=='__main__':sys.exit(main())
