#pragma once
// C332 independent external originals. Inputs: completed public declarations,
// literal fixture geometry, and four-state unit-edge mathematics only.
#include "rs_chart_optimize_fixture.hpp"
#include <ogi_phylo/rs_chart_session.hpp>
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/new.hpp>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace u332 {
using namespace ogi_phylo;
namespace b=rs_scaffold_test;
namespace f=rs_chart_test;
namespace p=rs_chart_prefix_test;
namespace g=rs_chart_optimize_test;
constexpr uint64_t mib=uint64_t{1}<<20,cap=96*mib,work=uint64_t{1}<<34,all=~uint64_t{0};
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* text,int line) {
  fprintf(stderr,"C332 U original:%d %s phase=%s\n",line,text,phase);abort();
}
#define U332_CHECK(x) do { if(!(x)) ::u332::fail(#x,__LINE__); } while(false)
inline load_options output(memory_budget& m,storage_backend backend=storage_backend::chain) {
  return {.memory=&m,.storage=backend,.force_hash_collisions=true};
}
inline void retire(rs_fold& v) {v.~rs_fold();::new(static_cast<void*>(&v))rs_fold{};U332_CHECK(!v.usable());}
struct pool {
  memory_budget memory{32*mib};sampling_executor executor{};sampling_executor_plan plan{};
  explicit pool(unsigned workers) {
    if(workers==1)return;
    sampling_batch_options options{};options.memory=&memory;options.workers=workers;
    options.aggregate_owned_bytes=512*mib;error e{};
    U332_CHECK(sampling_executor::requirements(workers,options,plan,e));
    U332_CHECK(executor.initialize(workers,options,e)&&memory.current()==plan.owned_bytes);
  }
  ~pool() {
    executor.~sampling_executor();U332_CHECK(!memory.current());
    ::new(static_cast<void*>(&executor))sampling_executor{};
  }
};
inline void chart_execution(const rs_chart_execution_metrics& x,unsigned workers,bool success=true) {
  U332_CHECK(x.attempted&&x.workers_requested==workers&&x.lanes_peak<=workers);
  U332_CHECK(x.succeeded+x.failed==x.submitted);
  if(success)U332_CHECK(x.completed);
  if(x.submitted)U332_CHECK(x.joined&&x.drained&&x.joins&&x.drains==x.joins);
  if(x.parallel_tiles)U332_CHECK(workers>1&&x.workers_used>1&&x.submitted&&x.scratch_peak_bytes);
}
struct data {
  unsigned leaves{},sites{};uint8_t reference[32]{},masks[32][32]{};
  const char* identity{};
};
struct score {uint64_t total{},ua{},site[32]{};};
// Ordinary four-state Sankoff: no response/chart/SPR producer supplies a row.
inline score mathematics(const b::tree& t,const data& d) {
  U332_CHECK(t.leaves==d.leaves&&d.sites<=32&&t.count<64);
  score result{};constexpr uint64_t infinity=uint64_t{1}<<40;
  for(unsigned s=0;s<d.sites;++s) {
    uint64_t cost[64][4]{};
    for(unsigned i=0;i<t.count;++i)for(unsigned state=0;state<4;++state) {
      const auto& node=t.nodes[i];
      if(node.leaf>=0){cost[i][state]=(d.masks[unsigned(node.leaf)][s]&(1u<<state))?0:infinity;continue;}
      U332_CHECK(node.left>=0&&node.right>=0&&unsigned(node.left)<i&&unsigned(node.right)<i);
      uint64_t left=infinity,right=infinity;
      for(unsigned child=0;child<4;++child) {
        const auto a=cost[unsigned(node.left)][child]+uint64_t(child!=state);
        const auto z=cost[unsigned(node.right)][child]+uint64_t(child!=state);
        if(a<left)left=a;if(z<right)right=z;
      }
      cost[i][state]=left+right;
    }
    uint64_t raw=infinity,closed=infinity;
    for(unsigned state=0;state<4;++state) {
      const auto v=cost[unsigned(t.root)][state];if(v<raw)raw=v;
      const auto q=v+uint64_t(state!=d.reference[s]);if(q<closed)closed=q;
    }
    result.site[s]=closed;result.total+=closed;
    result.ua+=cost[unsigned(t.root)][d.reference[s]]!=raw;
  }
  return result;
}
inline unsigned population(uint8_t v){unsigned n{};for(unsigned k=0;k<4;++k)n+=bool(v&(1u<<k));return n;}
inline void initialize(rs_fold& value,memory_budget& memory,const b::tree& t,const data& d,
                       storage_backend backend=storage_backend::chain) {
  memory_budget raw_memory{cap};graph raw{};error e{};uint64_t strings=d.sites+strlen(d.identity),alleles{};
  char names[32][32]{};
  for(unsigned l=0;l<d.leaves;++l) {
    U332_CHECK(snprintf(names[l],sizeof names[l],"c332-owned-lane-%02u",l)>0);
    strings+=strlen(names[l]);for(unsigned s=0;s<d.sites;++s)alleles+=population(d.masks[l][s]);
  }
  U332_CHECK(raw.initialize({.nodes=t.count+1,.edges=t.count,.mutations=d.leaves*d.sites,
    .alleles=alleles,.strings=strings,.samples=d.leaves},output(raw_memory),e));
  for(unsigned s=0;s<d.sites;++s)raw.strings[s]=uint8_t("ACGT"[d.reference[s]]);
  raw.reference_sequence={0,d.sites};uint64_t text=d.sites;raw.reference_id={text,strlen(d.identity)};
  for(size_t j=0;j<strlen(d.identity);++j)raw.strings[text++]=uint8_t(d.identity[j]);
  for(unsigned l=0;l<d.leaves;++l) {
    raw.samples[l]={text,strlen(names[l])};for(size_t j=0;j<strlen(names[l]);++j)raw.strings[text++]=uint8_t(names[l][j]);
    auto& n=raw.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=raw.samples[l];
  }
  uint64_t edges{},mutations{},values{};
  auto edge=[&](unsigned parent,int child,unsigned side) {
    auto& o=raw.edges[edges];o={.source_id=int64_t(33201+29*edges),.parent=parent,.child=uint64_t(child)+1,
      .clade=side,.mutation_begin=mutations,.weight=5};++edges;
    const int leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(unsigned s=0;s<d.sites;++s) {
      const uint8_t mask=d.masks[unsigned(leaf)][s];
      raw.mutations[mutations++]={.position=int32_t(s+1),.parent=int32_t(d.reference[s]),
        .reference=int32_t(d.reference[s]),.has_reference=true,.alleles_begin=values,.allele_count=population(mask)};
      for(unsigned k=0;k<4;++k)if(mask&(1u<<k))raw.alleles[values++]=int32_t(k);++o.mutation_count;
    }
  };
  edge(0,t.root,0);for(unsigned n=t.leaves;n<t.count;++n){edge(n+1,t.nodes[n].left,0);edge(n+1,t.nodes[n].right,1);}
  U332_CHECK(text==strings&&edges==t.count&&mutations==d.leaves*d.sites&&values==alleles);
  rs_fold_metrics fm{};U332_CHECK(finalize_graph(raw,output(raw_memory),e));
  U332_CHECK(value.initialize(raw,output(memory,backend),rs_normalization::input_order_left_comb,{},fm,e));
}
inline unsigned classes(const data& d) {
  unsigned representatives[32]{},count{};
  for(unsigned s=0;s<d.sites;++s) {
    unsigned c{};for(;c<count;++c){bool same=d.reference[s]==d.reference[representatives[c]];
      for(unsigned l=0;l<d.leaves;++l)same=same&&d.masks[l][s]==d.masks[l][representatives[c]];if(same)break;}
    if(c==count)representatives[count++]=s;
  }return count;
}
inline void verify(const rs_fold& value,const b::tree& t,const data& d) {
  const auto expected=mathematics(t,d);error e{};memory_budget query{cap};rs_score_metrics actual{};
  U332_CHECK(value.usable()&&value.node_count()==t.count&&value.observations().leaf_count()==d.leaves);
  U332_CHECK(value.observations().site_count()==d.sites&&value.observations().class_count()==classes(d));
  b::topology(value,value.root(),t,t.root);
  for(unsigned l=0;l<d.leaves;++l)for(unsigned s=0;s<d.sites;++s){uint8_t mask{};U332_CHECK(value.mask(l,s+1,mask,e)&&mask==d.masks[l][s]);}
  U332_CHECK(value.score({},actual,e,&query)&&actual.completed&&actual.score==expected.total&&actual.ua_score==expected.ua);
  U332_CHECK(!query.current()&&!query.scratch_current());
}
inline void checkpoint(const rs_fold& value,const score& expected) {
  char path[]="/tmp/c332-owned-result-XXXXXX";int fd=mkstemp(path);U332_CHECK(fd>=0&&!close(fd)&&!unlink(path));
  memory_budget writer{cap},raw{cap},fold{cap},query{cap};rs_checkpoint_metrics m{};error e{};
  U332_CHECK(value.checkpoint_native(path,{&writer,&raw,&fold,&query},{},m,e)&&m.completed&&m.verified&&m.published);
  U332_CHECK(m.source_score.score==expected.total&&m.source_score.ua_score==expected.ua&&m.reload_score.score==expected.total&&m.reload_score.ua_score==expected.ua);
  U332_CHECK(!writer.current()&&!raw.current()&&!fold.current()&&!query.current()&&!unlink(path));
}
inline rs_chart_session_limits limits(unsigned tile=4) {
  rs_chart_session_limits l{};l.family.kernel.work.max_work=work;l.family.kernel.tile_classes=tile;
  l.max_prefixes=100000;l.max_extra_witnesses=512;return l;
}
} // namespace u332
