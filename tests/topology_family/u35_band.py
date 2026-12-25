"""Emit every literal name at or below a fixed cap in the U31 centroid oracle."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess
from optimal import check
from u30_run import rows
from u35_inputs import A34

CASE = "new-12-20-1"


def original(root):
    return next(z for z in rows(root/A34/"unified/random/inputs.tsv") if z["region"]==CASE)


def build(dest):
    text = Path(__file__).with_name("u31_centroid.cpp").read_text()
    changes = {
        "n > 11":"n > 12",
        "struct Message {":"""struct Message {
    unsigned short path[5]{};
    unsigned size = 0;""",
        "if (z.price+distinct-hit <= best) out.push_back(z);":"""if (z.price+distinct-hit <= best) {
                    if (x.size+y.size+1>5) throw std::runtime_error("branch exceeds six tips");
                    z.size=0;
                    z.path[z.size++]=mask;
                    for (auto *m:{&x,&y}) for (unsigned j=0;j<m->size;++j) z.path[z.size++]=m->path[j];
                    out.push_back(z);
                }""",
        """if (score < best) { best = score; winners = 0; }
            winners += score == best;""":r"""if (score<=best) {
                ++winners;
                std::cout << score;
                for (auto *m:{&x,&y,&z}) for (unsigned j=0;j<m->size;++j)
                    std::cout << ' ' << m->path[j];
                std::cout << '\n';
            }""",
        "std::cout << name":"std::cerr << name"
    }
    for old,new in changes.items():
        check(text.count(old)==1,"oracle changed")
        text=text.replace(old,new)
    (dest/"band.cpp").write_text(text)


def run(data,dest):
    row=original(data)
    msg=f"{CASE} 12 20 118 "+row["above"]+" "+row["tips"].replace(","," ")+"\n"
    with (dest/"band.txt").open("w") as out,(dest/"band.bill").open("w") as bill:
        subprocess.run([dest/"band"],input=msg,text=True,stdout=out,stderr=bill,check=True)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("data",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    build(a.dest)
    subprocess.run(["g++","-std=c++20","-O3","-march=native",a.dest/"band.cpp","-o",a.dest/"band"],check=True)
    run(a.data,a.dest)
