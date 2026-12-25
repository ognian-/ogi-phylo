"""Adapt the pinned U34 chart without changing any prefix or join order."""
from pathlib import Path
import sys

def build(dest):
    text = Path(__file__).with_name("u34_native.cpp").read_text()
    kernel = text[text.index("struct Clock {"):text.index("template<int W> void process")]
    edits = {
        'if (!root.count) throw std::runtime_error("infeasible cap");':
            'if (!root.count) return;',
        'if (v.price+cost+mismatch(v.p,allowed)<=entry)':
            'if (conflicts.admissible(full^m,v.p,entry-v.price-cost-mismatch(v.p,allowed)))'
    }
    for old,new in edits.items():
        if kernel.count(old)!=1:
            raise ValueError("unexpected chart revision")
        kernel = kernel.replace(old,new)
    (dest/"u35_core.hpp").write_text(kernel)


if __name__=="__main__":
    build(Path(sys.argv[1]))
