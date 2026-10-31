#!/usr/bin/env python3
"""Fresh conditional-C whole witnesses and exact fixed-three-clade coverage."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import rs_part_bank_triple_bnb_oracle as bounded
import test_larch3_rs_part_bank_triple_cli as previous

literal,old=bounded.literal,bounded.literal.old
CLI_CALLS=0
CENSOR_STAGES=[]
CALL_MATRIX={'D8_D12_modes_storage_two_owned_reload_controls':24,
             'firstTOTAL_UA_reverseC_identityC_C_only_gains':24,
             'onebyte_working_originalAB_C_only_positive':2,
             'malformed_selectors_and_cached_fences':6,
             'saved_caps_current_budgets_recovery':14}
EXPECTED_CLI_CALLS=sum(CALL_MATRIX.values())

class TripleBnbCli(unittest.TestCase):
    rows=staticmethod(previous.TripleBankCli.rows)
    row=previous.TripleBankCli.row
    success=previous.TripleBankCli.success
    retired=previous.TripleBankCli.retired
    inputs=staticmethod(previous.TripleBankCli.inputs)
    begin=previous.TripleBankCli.begin
    wire=previous.TripleBankCli.wire
    score=previous.TripleBankCli.score
    owned_reload=previous.TripleBankCli.owned_reload
    def invoke(self,script='',flags=()):
        global CLI_CALLS
        CLI_CALLS+=1
        return subprocess.run([str(OPTIONS.larch3),*old.LIMITS,'--max-search-leaves','14',
            '--max-node-site-work',str(old.WORK),'--tile-sites','4',*flags],input=script,text=True,
            capture_output=True,timeout=45)
    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case='conditional-C-bank-cli',cli_invocations=CLI_CALLS,expected_cli_invocations=EXPECTED_CLI_CALLS,
            call_matrix=CALL_MATRIX,observed_censor_stages=CENSOR_STAGES),sort_keys=True))
        if CLI_CALLS!=EXPECTED_CLI_CALLS:raise AssertionError(f'actual CLI calls {CLI_CALLS} != reviewed {EXPECTED_CLI_CALLS}')
    @staticmethod
    def command(name='winner',b=None,c=None,kind='rs_part_bank_bnb'):
        return f'{kind}({name},bank,{b or literal.SELECTORS[1]},{c or literal.SELECTORS[2]});'
    def finish(self,path):
        return f'rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{path}");rs_drop(winner);objects;'
    def scenario(self,root,trees,actions,observations,mode,storage,values):
        paths=self.inputs(root,observations,trees);pool=(trees[0],)
        for index,secondary in actions:pool=literal.stage(pool,trees[index],secondary,mode)
        declared=literal.domain(pool,mode);expected=bounded.prediction(declared,observations);self.assertEqual(expected['values'],values)
        outputs={name:root/(name+'.pb') for name in ('off','winner')}
        script=self.begin(paths,mode,actions)+self.command('off',kind='rs_part_bank_joint')+self.command()
        script+='rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
        for name,path in outputs.items():script+=f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        actual=self.invoke(script+'objects;',('--storage',storage));self.retired(actual)
        off=self.row(actual,'rs_part_bank_joint off ');row=self.row(actual,'rs_part_bank_bnb winner ')
        literal.fields(self,off,declared,observations,mode);bounded.fields(self,row,declared,observations,mode)
        self.assertTrue(all(not key.startswith('conditioned_') for key in off))
        for name,path in outputs.items():self.score(actual,name,expected);self.owned_reload(path,observations,expected,storage)
        self.assertEqual(outputs['off'].read_bytes(),outputs['winner'].read_bytes())
        return declared,expected,row
    def test_original_domains_and_fresh_AB_outside(self):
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
                    with tempfile.TemporaryDirectory(prefix='ogi-C-currentD-') as tmp:
                        _,expected,row=self.scenario(Path(tmp),trees,actions,literal.observations(),mode,storage,values)
                        self.assertEqual((row['total'],row['ua']),('17','2'))
                        self.assertEqual(row['conditioned_covered_derivations'],'0')
                        self.assertEqual(row['conditioned_c_incumbents_verified'],'6' if twelve else '4')
                        self.assertEqual(row['incumbents_verified'],'2')
                        # AB0's20 is not a bound on AB3's genuine17. A stale
                        # outside row could prune17 against freshC0seed18.
                        self.assertEqual((expected['locals'][0]['total'],expected['locals'][-1]['total']),(20,17))
    def test_first_TOTAL_ties_reverseC_and_singleton_axes(self):
        for mode in ('strict','partitioned'):
            factory=lambda a=0,b=0,c=0,donor=False:literal.display(a,b,c,donor=donor,partitioned=mode=='partitioned')
            trees=(factory(),factory(0,0,1,True),factory(1,1,0,True))
            with tempfile.TemporaryDirectory(prefix='ogi-C-tie-') as tmp:
                _,expected,row=self.scenario(Path(tmp),trees,((1,2),(2,0)),literal.observations(True),mode,'chain',((2,1),)*4+((2,0),)*4)
                self.assertEqual((expected['selected'],expected['value']),(0,(2,1)))
                self.assertEqual((row['candidates_scored'],row['conditioned_covered_derivations']),('4','4'))
        for storage in ('chain','cdra'):
            trees=(literal.display(1,1,1),literal.display(1,1,0,donor=True),literal.display(0,0,1,donor=True))
            with tempfile.TemporaryDirectory(prefix='ogi-C-currentbest-') as tmp:
                _,expected,row=self.scenario(Path(tmp),trees,((1,2),(2,0)),literal.observations(),'strict',storage,
                    ((17,2),(18,3),(20,2),(21,3),(20,2),(21,3),(20,2),(21,3)))
                self.assertEqual(expected['selected'],0)
                self.assertEqual((row['candidates_scored'],row['conditioned_covered_derivations']),('4','4'))
        for mode,storage in (('strict','chain'),('partitioned','cdra')):
            factory=lambda a=0,b=0,c=0,donor=False:literal.display(a,b,c,donor=donor,partitioned=mode=='partitioned')
            with tempfile.TemporaryDirectory(prefix='ogi-C-identity-') as tmp:
                self.scenario(Path(tmp),(factory(),factory(1,1,0,True)),((1,0),),literal.observations(),mode,storage,
                    ((21,3),(21,3),(21,3),(18,3)))
            with tempfile.TemporaryDirectory(prefix='ogi-C-only-') as tmp:
                _,_,row=self.scenario(Path(tmp),(factory(),factory(0,0,1,True)),((1,2),),literal.observations(),mode,storage,
                    ((21,3),(20,2)))
                self.assertEqual((row['working_peak_bytes'],row['conditioned_ab_materializations']),('0','0'))
    def test_onebyte_working_originalAB(self):
        for mode in ('strict','partitioned'):
            with tempfile.TemporaryDirectory(prefix='ogi-C-working-one-') as tmp:
                root=Path(tmp);trees=(literal.display(),literal.display(0,0,1,donor=True,partitioned=mode=='partitioned'))
                observations=literal.observations();paths=self.inputs(root,observations,trees)
                actual=self.invoke(self.begin(paths,mode,((1,2),))+self.command()+'rs_part_bank_retire(bank);rs_score(winner);rs_drop(winner);objects;',('--working-bytes','1'))
                self.retired(actual);declared=literal.domain(trees,mode);expected=bounded.fields(self,self.row(actual,'rs_part_bank_bnb winner '),declared,observations,mode)
                self.score(actual,'winner',expected)
                # Deliberately no checkpoint: checkpoint reload has its own
                # working requirement. This cap targets only the query.
    def denied(self,actual,path,label):
        self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr);self.assertTrue(actual.stderr)
        self.assertEqual(self.rows(actual,'rs_part_bank_bnb winner '),[]);self.assertFalse(path.exists())
        self.assertEqual(list(path.parent.glob(path.name+'.tmp.*')),[])
        for word in ('ownership imbalance','AddressSanitizer','runtime error:'):self.assertNotIn(word,actual.stderr)
        CENSOR_STAGES.append(dict(case=label,restore_completed=bool(self.rows(actual,'rs_part_bank_restore bank ')),triple_bnb_published=False))
    def test_selectors_and_cached_fences(self):
        with tempfile.TemporaryDirectory(prefix='ogi-C-invalid-') as tmp:
            root=Path(tmp);paths=self.inputs(root,literal.observations(),(literal.display(),));path=root/'forbidden.pb'
            commands=(self.command(b=literal.SELECTORS[0]),self.command(c=literal.SELECTORS[1]),
                self.command(c='clade("e-full-original-profile-name",3)'),self.command(c='clade("absent_complete",4)'),
                self.command(c='4'),self.command(kind='rs_part_bank_bnb_cached'))
            for i,command in enumerate(commands):
                self.denied(self.invoke(self.begin(paths,'strict',())+command+f'rs_checkpoint(winner,"{path}");'),path,'invalid_'+str(i))
    def test_saved_caps_and_fresh_recovery(self):
        with tempfile.TemporaryDirectory(prefix='ogi-C-limits-') as tmp:
            root=Path(tmp);observations=literal.observations();trees=(literal.display(),literal.display(0,0,1,donor=True),literal.display(1,1,0,donor=True))
            paths=self.inputs(root,observations,trees);saved=root/'bank.pb'
            actual=self.invoke(self.begin(paths,'strict',((1,2),(2,0)))+f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;');self.retired(actual)
            original=saved.read_bytes();declared=literal.domain(trees,'strict');expected=bounded.prediction(declared,observations)
            def attempt(bank,path,flags=()):return self.invoke(f'rs_part_bank_restore(bank,"{bank}");'+self.command()+self.finish(path),flags)
            baseline=root/'baseline.pb';actual=attempt(saved,baseline);self.retired(actual);bounded.fields(self,self.row(actual,'rs_part_bank_bnb winner '),declared,observations,'strict');self.owned_reload(baseline,observations,expected,'chain')
            for maximum in (7,8):
                data=bytearray(original);struct.pack_into('<Q',data,8+6*8,maximum);limited=root/f'cap{maximum}.bank';limited.write_bytes(data);path=root/f'cap{maximum}.pb';actual=attempt(limited,path)
                if maximum==7:self.denied(actual,path,'saved_product7')
                else:
                    self.retired(actual);bounded.fields(self,self.row(actual,'rs_part_bank_bnb winner '),declared,observations,'strict');self.owned_reload(path,observations,expected,'chain')
            for flag in ('--working-bytes','--score-bytes','--output-bytes','--controller-bytes','--aggregate-bytes'):
                path=root/(flag[2:]+'.pb');self.denied(attempt(saved,path,(flag,'1')),path,flag+'_actual_restore_or_query_stage')
            data=bytearray(original);struct.pack_into('<Q',data,8+7*8,1);limited=root/'work.bank';limited.write_bytes(data);path=root/'work.pb';self.denied(attempt(limited,path),path,'saved_work1')
            recovered=root/'recovered.pb';actual=attempt(saved,recovered);self.retired(actual);bounded.fields(self,self.row(actual,'rs_part_bank_bnb winner '),declared,observations,'strict');self.owned_reload(recovered,observations,expected,'chain')
            self.assertEqual(saved.read_bytes(),original)

def main():
    global OPTIONS
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,arguments=parser.parse_known_args()
    if not OPTIONS.larch3.is_file():parser.error('--larch3 must identify an executable')
    result=unittest.main(argv=[sys.argv[0],*arguments],exit=False).result
    return 0 if result.wasSuccessful() else 1
if __name__=='__main__':sys.exit(main())
