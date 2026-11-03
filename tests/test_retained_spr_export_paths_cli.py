#!/usr/bin/env python3
"""Independent rosters for two real retained-SPR exporters and the wide-ID case."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools')]
import benchmark_retained_spr as ordinary
import benchmark_anchored_retained_spr as anchored
from benchmark_sampling_spr import tiny_fixture
from benchmark_spr import identity
from test_anchored_campaign import write_fixture
from test_sampling_export_campaign import record

SENTINEL=b'held export sentinel\x00\xff\n'
IDS=(12,13,14,15)
children=[]
def require(value,message):
    if not value:raise AssertionError(message)
def names(prefix,ids,is_anchor):
    suffixes=('working.pb','fitch.pb','anchor.map','boundary.tsv','initial.pb') if is_anchor else ('working.pb','fitch.pb','initial.pb')
    return {f'{prefix.name}.{i}.{s}' for i in ids for s in suffixes}|{prefix.name+'.merged.pb',prefix.name+'.trials.tsv'}
def observed(prefix):return {p.name for p in prefix.parent.iterdir() if p.name.startswith(prefix.name+'.')}
def run(command,folder,kind,case):
    process=subprocess.Popen(list(map(str,command)),stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    entry=dict(tool=kind,case=case,pid=process.pid,returncode=None);children.append(entry);timed_out=False
    try:out,err=process.communicate(timeout=180)
    except subprocess.TimeoutExpired:timed_out=True;process.kill();out,err=process.communicate()
    (folder/'child.stdout').write_text(out);(folder/'child.stderr').write_text(err)
    entry.update(returncode=process.returncode,timed_out=timed_out);require(not timed_out,'native child timeout')
    return subprocess.CompletedProcess(command,process.returncode,out,err)
def recipe(campaign,is_anchor):
    result=campaign.fixed_recipe()
    result.update(genomes='shared',source_bytes=32<<20,working_bytes=32<<20,score_bytes=64<<20,
        controller_bytes=(16 if is_anchor else 8)<<20,merge_bytes=64<<20,output_bytes=64<<20,aggregate_bytes=768<<20)
    if is_anchor:result.update(seed_bytes=16<<20,tile_sites=2)
    return result
def check_tool(executable,directory,is_anchor):
    kind='anchored' if is_anchor else 'ordinary';campaign=anchored if is_anchor else ordinary
    source=directory/(kind+'-source.pb')
    if is_anchor:write_fixture(source)
    else:source.write_bytes(tiny_fixture(False))
    before=source.read_bytes();plan=recipe(campaign,is_anchor);roots=[1,2,1,2]
    config=dict(storage='chain',workers=1)
    if is_anchor:config.update(initialization='borrowed',leaf_access='stream')
    else:config['mode']='direct'
    binding=dict(source=identity(source),nodes=10 if is_anchor else 8,edges=9 if is_anchor else 12,leaves=5 if is_anchor else 3)
    if is_anchor:binding['roots']=roots
    clades=campaign.source_clades(source,roots) if is_anchor else None;successful={}
    cases=('success','early-working-collision','late-trials-collision') if is_anchor else ('success','early-working-collision','late-trials-collision','wide-ID')
    for case in cases:
        folder=directory/(kind+'-'+case);folder.mkdir();prefix=folder/'proof 100% \u00e9';current=dict(plan)
        if case=='wide-ID':current.update(count=1,start=(1<<64)-1)
        ids=((1<<64)-1,) if case=='wide-ID' else IDS
        protected=Path(str(prefix)+('.12.working.pb' if case=='early-working-collision' else '.trials.tsv'))
        if 'collision' in case:protected.write_bytes(SENTINEL)
        command=campaign.command_for(executable,source,config,current,roots,prefix) if is_anchor else campaign.command_for(executable,source,config,current,prefix)
        child=run(command,folder,kind,case);require(source.read_bytes()==before,'source mutation')
        if case in ('success','wide-ID'):
            require(child.returncode==0,child.stderr);expected=names(prefix,ids,is_anchor)
            require(len(expected)==(5 if case=='wide-ID' else 22 if is_anchor else 14),'literal roster count')
            require(observed(prefix)==expected and all((folder/name).stat().st_size for name in expected),'exact nonempty filename roster')
            packet=record(child,command);campaign.check_observation(packet,config,current,binding)
            args=(prefix,config,current,packet['metrics'],binding)
            artifacts,checks=campaign.audit_artifacts(*args,clades,tiny=True) if is_anchor else campaign.audit_artifacts(*args,tiny=True)
            require({Path(a['path']).name for a in artifacts}==expected and len(checks)==len(ids),'independent artifact/science roster')
            require(sum(item['trials'] for item in checks)==8*len(ids),'independent trial replay count')
            if is_anchor:require([item['boundary_entries'] for item in checks]==[0,3,0,3] and all(item['assignment']['status'].startswith('independent_') for item in checks),'independent fixed-boundary assignment')
            if case=='success':successful={name:(folder/name).read_bytes() for name in expected if name!=prefix.name+'.trials.tsv'}
            children[-1].update(files=len(expected),scientific_checks=len(checks),replayed_trials=8*len(ids))
        else:
            message='cannot exclusively create native output' if case=='early-working-collision' else 'cannot exclusively create anchored retained transcript' if is_anchor else 'cannot exclusively create retained SPR transcript'
            program='ogi_phylo_anchored_retained_spr' if is_anchor else 'ogi_phylo_retained_spr'
            require(child.returncode==1 and child.stderr==f'{program}: {message} (code 1, offset 0)\n',f'held IO error differs: {child.returncode} {child.stderr!r}')
            require(protected.read_bytes()==SENTINEL,'sentinel overwritten')
            expected={protected.name} if case=='early-working-collision' else set(successful)|{protected.name}
            require(observed(prefix)==expected,'completed publication prefix differs')
            if case=='late-trials-collision':require(len(successful)==(21 if is_anchor else 13) and all((folder/name).read_bytes()==payload for name,payload in successful.items()),'completed payloads/merged changed')
            children[-1].update(completed_files=0 if case=='early-working-collision' else len(successful),sentinel_preserved=True,stderr=child.stderr)
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--retained',type=Path,required=True);parser.add_argument('--anchored',type=Path,required=True)
    options=parser.parse_args();directory=Path(tempfile.mkdtemp(prefix='ogi-retained-spr-path-original-'));complete=False
    try:
        check_tool(options.retained,directory,False);check_tool(options.anchored,directory,True)
        require(len(children)==7,'actual native child count');complete=True
        print(json.dumps(dict(case='retained-spr-export-paths',actual_native_children=len(children),children=children,
            scope='Held tiny science with exact14/22 default and5 wide-ID files; early0 and late13/21 completed prefixes include merged before trials. No rollback or performance claim.')))
    finally:
        if complete:shutil.rmtree(directory)
        else:print(json.dumps(dict(preserved_failure_directory=str(directory),actual_native_children=len(children),children=children)),file=sys.stderr)
if __name__=='__main__':main()
