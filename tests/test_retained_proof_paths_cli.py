#!/usr/bin/env python3
"""Two real tool consumers, manual publication rosters, and held scientific oracles."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools')]
import benchmark_anchored_retained_session as session
import benchmark_anchored_retained_groups as groups
from benchmark_spr import identity
from test_anchored_campaign import write_fixture
from test_sampling_export_campaign import record

# The grouped IDs belong only to their four local waves, never all sixteen.
SESSION={12:(0,1,2,3),13:(0,1,2,3),14:(0,1,2,3),15:(0,1,2,3)}
GROUPS={12:(0,1,2,3),13:(0,1,2,3),14:(0,1,2,3),15:(0,1,2,3),
        16:(4,5,6,7),17:(4,5,6,7),18:(4,5,6,7),19:(4,5,6,7),
        20:(8,9,10,11),21:(8,9,10,11),22:(8,9,10,11),23:(8,9,10,11),
        24:(12,13,14,15),25:(12,13,14,15),26:(12,13,14,15),27:(12,13,14,15)}
INITIAL=('anchor.map','boundary.tsv','initial.pb')
SENTINEL=b'held sentinel\x00\xff\n'
children=[]
def require(value,message):
    if not value: raise AssertionError(message)
def names(prefix,roster,initial_only=False):
    result={f'{prefix.name}.{i}.{s}' for i in roster for s in INITIAL}
    if not initial_only:
        result|={f'{prefix.name}.wave-{w}.{i}.{s}' for i,waves in roster.items() for w in waves for s in ('working.pb','fitch.pb')}
        result|={f'{prefix.name}.{s}' for s in ('trials.tsv','waves.tsv','merged.pb')}
    return result
def observed(prefix):return {p.name for p in prefix.parent.iterdir() if p.name.startswith(prefix.name+'.')}
def run(command,folder,kind,case):
    process=subprocess.Popen(list(map(str,command)),stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    entry=dict(tool=kind,case=case,pid=process.pid,returncode=None);children.append(entry)
    timed_out=False
    try:out,err=process.communicate(timeout=180)
    except subprocess.TimeoutExpired:
        timed_out=True;process.kill();out,err=process.communicate()
    (folder/'child.stdout').write_text(out);(folder/'child.stderr').write_text(err)
    entry.update(returncode=process.returncode,timed_out=timed_out)
    require(not timed_out,f'{kind}/{case}: native child timeout')
    return subprocess.CompletedProcess(command,process.returncode,out,err)
def recipe(campaign):
    result=campaign.fixed_recipe()
    result.update(genomes='shared',tile_sites=2,source_bytes=32<<20,controller_bytes=32<<20,seed_bytes=16<<20,
        working_bytes=32<<20,score_bytes=64<<20,merge_bytes=64<<20,output_bytes=64<<20,aggregate_bytes=768<<20)
    return result
def check_tool(kind,campaign,executable,directory,source,before):
    roster=SESSION if kind=='session' else GROUPS;roots=[1,2,1,2] if kind=='session' else [1,2]*8
    config=dict(storage='chain',workers=1,leaf_access='stream')
    if kind=='session':config['execution']='persistent'
    else:config['publication_stride']=1
    plan=recipe(campaign);binding=dict(source=identity(source),nodes=10,edges=9,leaves=5,roots=roots)
    clades=campaign.source_clades(source,roots);successful={}
    for case in ('success','early-map-collision','late-trials-collision'):
        folder=directory/f'{kind}-{case}';folder.mkdir();prefix=folder/'proof 100% \u00e9'
        protected=Path(str(prefix)+('.12.anchor.map' if case=='early-map-collision' else '.trials.tsv'))
        if case!='success':protected.write_bytes(SENTINEL)
        command=campaign.command_for(executable,source,config,plan,roots,prefix)
        child=run(command,folder,kind,case)
        require(source.read_bytes()==before,f'{kind}/{case}: source mutation')
        if case=='success':
            require(child.returncode==0,child.stderr)
            expected=names(prefix,roster);require(len(expected)==(47 if kind=='session' else 179),'manual roster size')
            require(observed(prefix)==expected,f'{kind}: exact filename roster')
            require(all((folder/name).stat().st_size>0 for name in expected),'nonempty proof artifacts')
            packet=record(child,command);campaign.check_observation(packet,config,plan,binding)
            artifacts,checks=campaign.audit_artifacts(prefix,config,plan,packet['metrics'],binding,clades,tiny=True)
            require({Path(a['path']).name for a in artifacts}==expected,'held audit/manual roster disagreement')
            require(len(checks)==(16 if kind=='session' else 64),'actual scientific proof count')
            require(sum(item['trials'] for item in checks)==(128 if kind=='session' else 512),'actual trial proof count')
            require(all(item['assignment']['status'].startswith('independent_') for item in checks),'independent assignments')
            initial=names(prefix,roster,True)
            require(len(initial)==(12 if kind=='session' else 48),'manual initial roster size')
            successful={name:(folder/name).read_bytes() for name in initial}
            require(all(successful.values()),'nonempty initial proof files')
        else:
            message='cannot exclusively create retained anchor map' if case=='early-map-collision' else 'cannot exclusively create session trials'
            expected=f'ogi_phylo_anchored_retained_{kind}: {message} (code 1, offset 0)\n'
            require(child.returncode==1 and child.stderr==expected,f'{kind}/{case}: held IO error: {child.returncode} {child.stderr!r}')
            require(protected.read_bytes()==SENTINEL,'existing sentinel overwritten')
            expected_names={protected.name} if case=='early-map-collision' else names(prefix,roster,True)|{protected.name}
            require(observed(prefix)==expected_names,f'{kind}/{case}: completed publication prefix')
            if case=='late-trials-collision':
                require(all((folder/name).read_bytes()==payload for name,payload in successful.items()),'earlier completed scientific artifacts changed')
            children[-1].update(sentinel_preserved=True,completed_initial_files=0 if case=='early-map-collision' else len(successful),stderr=child.stderr)
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--session',type=Path,required=True);parser.add_argument('--groups',type=Path,required=True)
    options=parser.parse_args();directory=Path(tempfile.mkdtemp(prefix='ogi-retained-path-original-'));complete=False
    try:
        source=directory/'source.pb';write_fixture(source);before=source.read_bytes()
        session.configure_oracles(HERE.parent)
        check_tool('session',session,options.session,directory,source,before)
        check_tool('groups',groups,options.groups,directory,source,before)
        require(len(children)==6,'actual native child count');complete=True
        print(json.dumps(dict(case='retained-proof-paths',actual_native_children=len(children),children=children,
            successful_artifact_counts=[47,179],early_completed_initial_counts=[0,0],late_completed_initial_counts=[12,48],
            scope='Held tiny science; literal filename rosters, exact IO failures and completed-prefix retention. No performance claim.')))
    finally:
        if complete:shutil.rmtree(directory)
        else:print(json.dumps(dict(preserved_failure_directory=str(directory),actual_native_children=len(children),children=children)),file=sys.stderr)
if __name__=='__main__':main()
