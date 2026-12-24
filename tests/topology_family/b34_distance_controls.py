"""Small independent checks from multistate, binary and ambiguous port sets."""
from itertools import combinations
from pathlib import Path
from subprocess import run
from sys import argv
from tempfile import TemporaryDirectory

from b20_distance_report import check, emit, records
from b34_distance_profiles import evaluate


def rows():
    triples=[''.join('1' if j in pair or not j else '2' for j in range(6))
             for pair in combinations(range(1,6),2)]
    cases=[['124'],['1122','1212'],['11222','12122'],
           ['228888','441111','888288','414144','282222'],
           ['441111','228222','441144','82a228','282888','288888'],triples]
    result=[]
    for j,words in enumerate(cases):
        n = len(words[0])
        columns = sorted(int(v[::-1],16) for v in words)
        q=evaluate(n,columns)
        floor=629-q['best']
        check(floor+len(words)<629, 'vacuous port control')
        result.append(dict(profile=j,d=1,h=1,outer=n//2,inner=n-n//2,base=floor,
                           patterns=','.join(f'{v:x}' for v in columns),cases=1,prices=1,best=629,
                           **{k:q[k] for k in ('extra','subsets','splits','probes','conflicts','greedy','calls','packed')}))
    return result


def verify(out):
    cases=rows()
    check(records(out/'control-input.tsv')==[{k:str(v) for k,v in c.items()} for c in cases],
          'wrong synthetic source')
    answers=records(out/'control-output.tsv')
    for r,v in zip(cases,answers,strict=True):
        n=r['outer']+r['inner']
        q=evaluate(n,tuple(int(k,16) for k in r['patterns'].split(',')))
        bound=r['base']+len(r['patterns'].split(','))+r['extra']+r['packed']
        joint=r['base']+q['partial'] if bound<629 else 0
        check((r['profile'],n,bound,joint,629 if 0<joint<629 else 0)==tuple(
            int(v[k]) for k in ('profile','ports','strict','joint','exact')), 'incorrect synthetic answer')
    check(answers[4]['joint']=='629' and answers[-1]['exact']=='629'
          and (out/'damaged-price.log').read_text()=='B34 port bound: wrong mixed decision\n',
          'missing late stage or rejection')
    return answers


if __name__=='__main__':
    out=Path(argv[1])
    tests=rows()
    source=out/'control-input.tsv'
    emit(source,tests)
    with (out/'control-output.tsv').open('w') as stream:
        run([out/'ports',source],check=True,stdout=stream)
    with TemporaryDirectory() as tmp:
        path=Path(tmp)/'altered.tsv'
        tests[-1]['best']=628
        emit(path,tests)
        with (out/'damaged-price.log').open('w') as err:
            check(run([out/'ports',path],stdout=-1,stderr=err).returncode==1,'accepted a wrong baseline price')
    verify(out)
