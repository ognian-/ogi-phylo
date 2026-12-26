"""Remove a complement-of-singleton ban by subtracting a fixed final join."""
from pathlib import Path
import sys
import subprocess as sp
from optimal import check
from a35_d2_incidence import events


def build(base,tool):
    here=Path(__file__).resolve().parent
    original=(here/'a35_d2_joint.cpp').read_text()
    def change(a,b):
        nonlocal original
        check(original.count(a)==1,'native template '+a[:32])
        original=original.replace(a,b)
    change('struct weighted_tail : chain_chart {','''struct weighted_tail : chain_chart {
  // One plus the index of the tip joined to the reference, or zero.
  unsigned pendant{};
  unsigned finish_edge(unsigned w,unsigned anchor) const {
    if (!pendant) return paired_tips::connect(w,anchor).added;
    unsigned cost{};
    for (unsigned j=0;j<4;++j) {
      auto a=paired_tips::color(labels[pendant-1],j);
      auto b=paired_tips::color(anchor,j);
      auto u=a&b;
      if (!u) { u=a|b; cost+=1u<<(4*j); }
      if (!(u&paired_tips::color(w,j))) cost+=1u<<(4*j);
    }
    return cost;
  }''')
    change('const auto code=contraction(full-outer_forest(x.key))>>extra_bits;', '''// The selected tip stays in the global conflict lower bound.
      // No remaining event uses it. Remove it only for the final count.
      const auto removed=pendant?unit(labels[pendant-1]):0;
      const auto code=contraction(full-removed-outer_forest(x.key))>>extra_bits;''')
    change('s+delta+paired_tips::connect(w.mask,anchor).added','s+delta+finish_edge(w.mask,anchor)')
    change('    bits exceptional{};', '''    if (pendant>n || (pendant && (labels[pendant-1]>=4 || n<3)))
      return m.bad("bad pendant tip");
    bits exceptional{};''')
    change('      auto x=events[i];','''      auto x=events[i];
      if (pendant && (x.cut&(bits{1}<<(pendant-1)))) return m.bad("mixed pendant event");''')
    change('  if (!read_chart(chart))','  if (!read_small(chart.pendant) || !read_chart(chart))')
    change('#include "../../src/topology_family_interface_chain.hpp"',
           '#include "'+str(here.parent.parent/'src/topology_family_interface_chain.hpp')+'"')
    path=tool.parent/'pendant.cpp'
    path.write_text(original)
    script=(here/'a35_d2_build.sh').read_text()
    old='"$here/a35_d2_${3:-four}.cpp"'
    check(script.count(old)==1,'compiler recipe')
    script=script.replace(old,'-I"$here" "$3"')
    sp.run(['bash','-c',script,str(here/'a35_d2_build.sh'),base,tool,path],check=True)


def divide(text):
    v=list(map(int,text.split()))
    n=v[3]
    banned=[k for k,q in events(v).items()if k.bit_count()==n-1 and q==(0,255)]
    check(len(banned)<=1,'multiple pendant bans')
    fixed=((1<<n)-1)^banned[0] if banned else 0
    check(not fixed or (fixed.bit_count()==1 and v[10+fixed.bit_length()]<4),'nonpure exterior cherry')
    for tip in ([0,fixed]if fixed else [0]):
        use={k:q for k,q in events(v).items()if k not in banned and not k&tip}
        fields=v[:12+n]
        fields[4]=len(use)
        for k,q in use.items():
            fields.extend((k>>64,k&((1<<64)-1),*q))
        check(events(fields)==use,'lost events')
        fields.insert(3,tip.bit_length())
        yield 'fixed'if tip else 'whole',' '.join(map(str,fields))+'\n'


if __name__=='__main__':
    build(*map(Path,sys.argv[1:]))
