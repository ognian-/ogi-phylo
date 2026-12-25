"""Build the two incumbent solvers and the paid permutation of three arms."""
import os
from pathlib import Path
import subprocess
import sys
import resource
from hashlib import sha256
from time import monotonic_ns
from optimal import check
from u35_core import build as core
from u35_filter import build as filtered
from u31_oracle import controls

HERE = Path(__file__).resolve().parent


def build(dest,data,stats):
    dest.mkdir()
    def compile(source,out,*flags):
        subprocess.run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++20',
                        *flags,source,'-o',out],check=True)
    (dest/'centroid.cpp').write_text((HERE/'u31_centroid.cpp').read_text().replace('n > 11','n > 12'))
    compile(dest/'centroid.cpp',dest/'centroid')
    controls(dest/'centroid',data/'larch3-A32-B32.KvjqtxmH/unified/literal')
    compile(HERE/'u34_native.cpp',dest/'project','-DU34_PROJECT')
    core(dest)
    strict = ['-Wall','-Wextra','-Werror','-I',HERE]
    compile(HERE/'u35_native.cpp',dest/'solver','-I',dest,*strict)
    filtered(dest)
    order = dest/'order'
    order.mkdir()
    template = (dest/'filter/u35_core.hpp').read_text()
    old = '    void solve() {\n        int n = std::popcount(full);'
    check(template.count(old)==1,'changed order kernel')
    source = template.replace(old,'#include "u36_order.hpp"\n    void solve() {\n        reordered();\n        if (false) {\n        int n = std::popcount(full);')
    needle = '        if (!root.count) return;'
    check(source.count(needle)==1,'changed centroid')
    # Drop the original traversal and retain the ancestor-side witness check.
    source = source[:source.index('        if (false) {')]+source[source.index(needle):]
    (order/'u35_core.hpp').write_text(source)
    compile(HERE/'u35_native.cpp',order/'solver','-I',order,*strict)
    if stats:
        before = resource.getrusage(resource.RUSAGE_CHILDREN)
        start = monotonic_ns()
        q = subprocess.run([dest/'project','--catalogue',dest/'prices.bin'],
                           capture_output=True,text=True,check=True)
        end = monotonic_ns()
        after = resource.getrusage(resource.RUSAGE_CHILDREN)
        digest = sha256((dest/'prices.bin').read_bytes()).hexdigest()
        pin = (data/'larch3-A35-B35.uaa3dHT0/unified/prices.sha256').read_text().split()[0]
        check(digest==pin,'changed table')
        cpu = after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime
        (stats/'catalogue.tsv').write_text('sha256\tpatterns\tjoins\twrites\tcpu_ns\twall_ns\n'+
            '\t'.join(map(str,[digest,*map(int,q.stderr.split()[:3]),int(cpu*1e9),end-start]))+'\n')


if __name__=='__main__':
    build(*map(Path,sys.argv[1:]))
