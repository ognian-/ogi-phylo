#include "fragment_spr_fixture.hpp"
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fs=fragment_spr_test;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"clade merge assertion failed at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
load_options load(memory_budget& m,const larch3::workspace_options& o){return {.memory=&m,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool read(const char* path,graph& g,memory_budget& m,const larch3::workspace_options& o,error& err){input_source input{};return input.open(path,{},m,err)&&load_native(input.view(),load(m,o),g,err)&&finalize_graph(g,load(m,o),err);}
bool parent(larch3::workspace& w,const char* path,larch3::object_handle& source,larch3::object_handle& tree,error& err,const char* a="source",const char* b="parent"){return w.load(a,path,source,err)&&w.sample(b,source,1979,12,tree,err);}
bool extract(larch3::workspace& w,const char* name,larch3::object_handle tree,uint64_t node,larch3::object_handle& out,error& err){larch3::resident_extraction_report r{};return w.extract_clade(name,tree,node,out,r,err);}
bool kind(const larch3::workspace& w,larch3::object_handle h,larch3::object_kind k){larch3::workspace_snapshot s{};error err{};if(!w.list_objects(s,err))return false;for(uint64_t i=0;i<s.graph_count;++i)if(equal(s.graphs[i].handle,h))return s.graphs[i].kind==k;return false;}

// Bounded literal scientific representation: ALL three reference positions,
// ordered links and named leaves. No production atlas/rank/merge identity is
// used to select the outside subtree or canonicalize the expected DAG.
struct tiny {
  uint64_t nodes{},edges{};node_kind kinds[64]{};int32_t bases[64][3]{};int names[64]{};
  struct link {uint64_t parent{},child{},clade{};float weight{};} links[128]{};
  char reference[3]{'A','A','A'};
};
bool concrete(const graph& g,tiny& t){if(g.nodes.size()>64||g.edges.size()>128||g.reference_sequence.size!=3)return false;t={};t.nodes=g.nodes.size();t.edges=g.edges.size();
  for(unsigned p=0;p<3;++p)t.reference[p]=char(g.strings[g.reference_sequence.offset+p]);
  for(uint64_t n=0;n<t.nodes;++n){t.kinds[n]=g.nodes[n].kind;t.names[n]=-1;for(int32_t p=0;p<3;++p)t.bases[n][p]=larch3_test::base(g,n,p+1);
    if(t.kinds[n]==node_kind::leaf){const auto& x=g.nodes[n];const auto name=x.compat_sample_present?x.compat_sample:g.samples[x.samples_begin];if(name.size!=2||g.strings[name.offset]!='L'||g.strings[name.offset+1]<'0'||g.strings[name.offset+1]>'4')return false;t.names[n]=int(g.strings[name.offset+1]-'0');}}
  for(uint64_t e=0;e<t.edges;++e){const auto& x=g.edges[e];t.links[e]={x.parent,x.child,x.clade,x.weight};}return true;
}
bool emit(const tiny& t,graph& g,const load_options& o,error& err){uint64_t mutations{},leaves{};for(uint64_t n=0;n<t.nodes;++n)leaves+=t.kinds[n]==node_kind::leaf;
  for(uint64_t e=0;e<t.edges;++e)for(unsigned p=0;p<3;++p)mutations+=t.bases[t.links[e].parent][p]!=t.bases[t.links[e].child][p];
  if(!g.initialize({.nodes=t.nodes,.edges=t.edges,.mutations=mutations,.alleles=mutations,.strings=3+leaves*2,.samples=leaves},o,err))return false;
  for(unsigned p=0;p<3;++p)g.strings[p]=uint8_t(t.reference[p]);g.reference_sequence={0,3};uint64_t leaf{},at{};
  for(uint64_t n=0;n<t.nodes;++n){g.nodes[n].source_id=int64_t(n);if(t.kinds[n]!=node_kind::leaf)continue;g.strings[3+leaf*2]='L';g.strings[4+leaf*2]=uint8_t('0'+t.names[n]);g.samples[leaf]={3+leaf*2,2};g.nodes[n].samples_begin=leaf++;g.nodes[n].sample_count=1;}
  for(uint64_t e=0;e<t.edges;++e){const auto& x=t.links[e];auto& out=g.edges[e];out={.source_id=int64_t(e),.parent=x.parent,.child=x.child,.clade=x.clade,.mutation_begin=at,.weight=x.weight};
    for(unsigned p=0;p<3;++p)if(t.bases[x.parent][p]!=t.bases[x.child][p]){g.mutations[at]={.position=int32_t(p+1),.parent=t.bases[x.parent][p],.reference=fitch_test::reference(uint8_t(t.reference[p])),.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=t.bases[x.child][p];++out.mutation_count;}}
  return finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
bool substituted(const graph& source,uint64_t anchor,const graph& replacement,tiny& out){tiny a{},b{};if(!concrete(source,a)||!concrete(replacement,b)||anchor>=a.nodes||!anchor)return false;
  uint64_t parents[64]{},map[64]{},local[64]{};for(uint64_t e=0;e<a.edges;++e)parents[a.links[e].child]=a.links[e].parent;
  bool inside[64]{};for(uint64_t n=0;n<a.nodes;++n){auto p=n;while(p&&p!=anchor)p=parents[p];inside[n]=p==anchor;}out={};for(unsigned p=0;p<3;++p)out.reference[p]=a.reference[p];
  const auto copy=[&](const tiny& input,uint64_t n,uint64_t target){out.kinds[target]=input.kinds[n];out.names[target]=input.names[n];for(unsigned p=0;p<3;++p)out.bases[target][p]=input.bases[n][p];};
  for(uint64_t n=0;n<a.nodes;++n)if(!inside[n]){map[n]=out.nodes;copy(a,n,out.nodes++);}for(uint64_t n=1;n<b.nodes;++n){local[n]=out.nodes;copy(b,n,out.nodes++);}uint64_t attachment{};
  for(uint64_t e=0;e<a.edges;++e){const auto& x=a.links[e];if(x.child==anchor)attachment=x.clade;if(!inside[x.child])out.links[out.edges++]={map[x.parent],map[x.child],x.clade,x.weight};}
  for(uint64_t e=0;e<b.edges;++e){const auto& x=b.links[e];out.links[out.edges++]={x.parent?local[x.parent]:map[parents[anchor]],local[x.child],x.parent?x.clade:attachment,x.weight};}return true;
}
bool mask_less(uint64_t a,uint64_t b){for(;;){if(!a||!b)return !a&&b;unsigned x{},y{};while(!(a&(uint64_t{1}<<x)))++x;while(!(b&(uint64_t{1}<<y)))++y;if(x!=y)return x<y;a&=a-1;b&=b-1;}}
struct role {node_kind kind{};int name{-1};int32_t bases[3]{};uint64_t leaves{},parts[8]{},count{};};
bool equal_role(const role& a,const role& b){if(a.kind!=b.kind||a.name!=b.name||a.leaves!=b.leaves||a.count!=b.count)return false;for(unsigned p=0;p<3;++p)if(a.bases[p]!=b.bases[p])return false;for(uint64_t p=0;p<a.count;++p)if(a.parts[p]!=b.parts[p])return false;return true;}
bool roles(const tiny& t,role (&out)[64]){bool ready[64]{};for(uint64_t pass=0;pass<t.nodes;++pass){bool progress{};for(uint64_t n=0;n<t.nodes;++n)if(!ready[n]){bool complete=true;for(uint64_t e=0;e<t.edges;++e)if(t.links[e].parent==n&&!ready[t.links[e].child])complete=false;if(!complete)continue;auto& r=out[n];r.kind=t.kinds[n];r.name=t.names[n];for(unsigned p=0;p<3;++p)r.bases[p]=t.bases[n][p];
      if(r.kind==node_kind::leaf){if(r.name<0||r.name>4)return false;r.leaves=uint64_t{1}<<r.name;r.parts[r.count++]=r.leaves;}else{uint64_t groups[8]{};bool used[8]{};for(uint64_t e=0;e<t.edges;++e)if(t.links[e].parent==n){const auto& x=t.links[e];if(x.clade>=8)return false;groups[x.clade]|=out[x.child].leaves;used[x.clade]=true;}for(unsigned c=0;c<8;++c)if(used[c]){r.parts[r.count++]=groups[c];r.leaves|=groups[c];}for(uint64_t i=1;i<r.count;++i){const auto value=r.parts[i];auto at=i;while(at&&mask_less(value,r.parts[at-1])){r.parts[at]=r.parts[at-1];--at;}r.parts[at]=value;}}
      ready[n]=true;progress=true;}if(!progress)break;}for(uint64_t n=0;n<t.nodes;++n)if(!ready[n])return false;return true;}
struct union_oracle {role nodes[128]{};uint64_t count{},edges{},source_nodes{},source_edges{};struct arc{uint64_t parent{},child{};float weight{};} arcs[256]{};
  bool add(const tiny& t){role local[64]{};uint64_t map[64]{};if(!roles(t,local))return false;source_nodes+=t.nodes;source_edges+=t.edges;
    for(uint64_t n=0;n<t.nodes;++n){uint64_t r{};while(r<count&&!equal_role(nodes[r],local[n]))++r;if(r==count){if(count==128)return false;nodes[count++]=local[n];}map[n]=r;}
    for(uint64_t e=0;e<t.edges;++e){const auto& x=t.links[e];uint64_t r{};while(r<edges&&(arcs[r].parent!=map[x.parent]||arcs[r].child!=map[x.child]))++r;if(r==edges){if(edges==256)return false;arcs[edges++]={map[x.parent],map[x.child],x.weight};}else if(x.weight<arcs[r].weight)arcs[r].weight=x.weight;}return true;}
  bool matches(const graph& actual)const {tiny t{};role actual_roles[64]{};uint64_t map[64]{},seen[128]{};if(!concrete(actual,t)||t.nodes!=count||t.edges!=edges||!roles(t,actual_roles)||actual.reference_id.size||actual.newick.size||actual.annotations.size()||actual.samples.size()!=5)return false;
    for(uint64_t n=0;n<t.nodes;++n){uint64_t r{};while(r<count&&!equal_role(nodes[r],actual_roles[n]))++r;if(r==count||seen[r]++)return false;map[n]=r;const auto& x=actual.nodes[n];if(x.source_id!=int64_t(n)||x.label.size||x.annotation_count||x.sample_count!=(x.kind==node_kind::leaf?1:0))return false;}
    bool found[256]{};uint64_t mutations{};for(uint64_t e=0;e<t.edges;++e){const auto& x=actual.edges[e];uint64_t r{};while(r<edges&&(arcs[r].parent!=map[x.parent]||arcs[r].child!=map[x.child]))++r;if(r==edges||found[r]||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(arcs[r].weight)||x.source_id!=int64_t(e))return false;found[r]=true;const auto& from=nodes[map[x.parent]];const auto& to=nodes[map[x.child]];uint64_t clade{};while(clade<from.count&&from.parts[clade]!=to.leaves)++clade;if(clade==from.count||x.clade!=clade)return false;uint64_t at{};
      for(unsigned p=0;p<3;++p)if(from.bases[p]!=to.bases[p]){if(at>=x.mutation_count)return false;const auto& m=actual.mutations[x.mutation_begin+at++];if(m.position!=int32_t(p+1)||m.parent!=from.bases[p]||m.has_reference||m.allele_count!=1||actual.alleles[m.alleles_begin]!=to.bases[p]||m.chromosome.size)return false;++mutations;}if(at!=x.mutation_count)return false;}
    return mutations==actual.mutations.size()&&mutations==actual.alleles.size()&&nodes[map[actual.root]].kind==node_kind::ua&&nodes[map[actual.root]].leaves==31;
  }
};
bool ordinary(const graph& a,const graph& b,graph& out,memory_budget& output,const larch3::workspace_options& o,error& err){memory_budget memory{32*mib};merge_dag merger{};return merger.initialize(load(memory,o),err)&&merger.add(a,err)&&merger.add(b,err)&&merger.snapshot(out,load(output,o),err)&&validate_semantics(out,load(output,o),err);}
void reported(const larch3::workspace& w,larch3::object_handle out,const larch3::resident_clade_merge_report& r,uint32_t workers){error err{};const auto* g=w.graph_view(out,err);REQUIRE(g);CHECK(r.published&&r.validated&&r.added&&r.atlas_prepared&&r.merger_initialized&&r.source_bound&&r.anchor_prepared&&r.snapshot_attempted&&r.snapshot_complete&&!r.cancelled&&r.workers_requested==workers&&r.workers_used==1);
  CHECK(r.merge.graphs_added==2&&r.merge.add_calls==1&&r.merge.add_successes==1&&r.merge.anchored_calls==1&&r.merge.anchored_successes==1&&!r.merge.anchored_failures&&!r.controller.current_bytes&&!r.merger.current_bytes&&r.output.current_bytes==g->memory->current()&&r.output_nodes==g->nodes.size()&&r.output_edges==g->edges.size()&&r.output_mutations==g->mutations.size()&&r.output_alleles==g->alleles.size()&&r.validation.nodes_checked==g->nodes.size()&&kind(w,out,larch3::object_kind::merged_result));}

void science(const char* path,const char* saved,storage_backend backing,uint32_t workers){auto o=larch3_test::options(backing,workers);o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;
  memory_budget main{64*mib},source_memory{32*mib},sample_memory{32*mib},expected_memory{32*mib};graph raw{},control{},retained_expected{};error err{};REQUIRE(read(path,raw,source_memory,o,err));tree_sampler sampler{};sampling_metrics sampling{};REQUIRE(sampler.initialize(raw,load(source_memory,o),err)&&sampler.sample(1979,12,control,load(sample_memory,o),sampling,err));
  {larch3::workspace w{main,o};larch3::object_handle source{},tree{},fragment{},assigned[4]{},spr[4]{},whole{},leaf{},parent_fitch[4]{};REQUIRE(parent(w,path,source,tree,err)&&extract(w,"fragment",tree,2,fragment,err));
    const auto* frozen_parent=w.graph_view(tree,err);const auto* raw_fragment=w.graph_view(fragment,err);REQUIRE(frozen_parent&&raw_fragment);CHECK(larch3_test::same_graph(*frozen_parent,control));fs::model model{};uint64_t score{},ua{};int32_t states[fs::capacity][fs::site_capacity]{};REQUIRE(model.initialize(*raw_fragment)&&model.score(score,ua,states));CHECK(model.slots==8&&score==2&&!ua&&model.endpoint_score()==7&&raw_fragment->nodes[0].genome.count==1);
    larch3::resident_fitch_report f{};larch3::resident_fitch_request q{fragment,"assigned"};REQUIRE(w.fitch_trees(&q,1,assigned,f,err));CHECK(larch3_test::exact_assignment(*raw_fragment,*w.graph_view(assigned[0],err)));
    larch3::resident_spr_report s{};fs::model replay_model{};REQUIRE(w.spr_trees("improved",&fragment,1,2718,12,4,spr,s,err));REQUIRE(fs::replay(*raw_fragment,2718,12,4,o.attempts,s.jobs[0],replay_model)&&fs::exact_output(*raw_fragment,replay_model,*w.graph_view(spr[0],err),1,0));CHECK(s.jobs[0].initial.score==2&&s.jobs[0].final_score==1&&s.jobs[0].accepted==1);
    REQUIRE(extract(w,"whole",tree,1,whole,err)&&extract(w,"leaf",tree,6,leaf,err));q={tree,"parent_fitch"};REQUIRE(w.fitch_trees(&q,1,parent_fitch,f,err));
    const larch3::object_handle candidates[]{fragment,assigned[0],spr[0],whole,leaf,fragment};const uint64_t anchors[]{2,2,2,1,6,2};larch3::object_handle retained{};larch3::resident_clade_merge_report r{};
    for(unsigned c=0;c<6;++c){const auto parent_handle=c==5?parent_fitch[0]:tree;const auto* p=w.graph_view(parent_handle,err);const auto* replacement=w.graph_view(candidates[c],err);REQUIRE(p&&replacement);const auto history=observe(*replacement->memory);const auto genome_history=replacement->genome_storage.metrics();fitch_test::frozen unchanged_fragment{*replacement};tiny a{},variant{};REQUIRE(concrete(*p,a)&&substituted(*p,anchors[c],*replacement,variant));union_oracle oracle{};REQUIRE(oracle.add(a)&&oracle.add(variant));
      memory_budget variant_memory{16*mib},out_memory{32*mib};graph complete{},expected{};REQUIRE(emit(variant,complete,load(variant_memory,o),err)&&ordinary(*p,complete,expected,out_memory,o,err));CHECK(oracle.matches(expected));if(c==0||c==3||c==4)CHECK(oracle.count==10&&oracle.edges==9);if(c==2)CHECK(oracle.count>10&&oracle.edges>9);
      const auto reservation=w.reserved_bytes();larch3::object_handle out=sentinel;REQUIRE(w.merge_clade("joined",parent_handle,anchors[c],candidates[c],out,r,err));reported(w,out,r,workers);CHECK(r.reserved_bytes==reservation+o.controller_bytes+o.merge_bytes+o.output_bytes&&w.reserved_bytes()==reservation+o.output_bytes&&oracle.matches(*w.graph_view(out,err))&&larch3_test::same_graph(*w.graph_view(out,err),expected));
      CHECK(r.merge.source_nodes==oracle.source_nodes&&r.merge.source_edges==oracle.source_edges&&r.merge.duplicate_nodes==oracle.source_nodes-oracle.count-1&&r.merge.duplicate_edges==oracle.source_edges-oracle.edges&&r.merge.anchored_logical_nodes==variant.nodes&&r.merge.anchored_logical_edges==variant.edges);
      CHECK(same(history,observe(*replacement->memory))&&unchanged_fragment.unchanged(*replacement)&&replacement->genome_storage.metrics().updates==genome_history.updates&&replacement->genome_storage.metrics().intern_hits==genome_history.intern_hits&&larch3_test::same_graph(*frozen_parent,control));
      if(c==2)REQUIRE(ordinary(*p,complete,retained_expected,expected_memory,o,err));REQUIRE(w.drop_graph(out,err));
    }
    // By-value parent and replacement inputs support natural result-variable
    // reuse; no report/result storage overlap is manufactured.
    auto alias=tree;REQUIRE(w.merge_clade("alias",alias,2,spr[0],alias,r,err));CHECK(!equal(alias,tree)&&w.graph_view(tree,err)&&larch3_test::same_graph(*w.graph_view(alias,err),retained_expected));REQUIRE(w.drop_graph(alias,err));
    REQUIRE(w.merge_clade("survivor",r.parent,2,r.fragment,retained,r,err));CHECK(larch3_test::same_graph(*w.graph_view(retained,err),retained_expected));
    const larch3::object_handle inputs[]{source,tree,fragment,assigned[0],spr[0],whole,leaf,parent_fitch[0]};for(auto h:inputs)REQUIRE(w.drop_graph(h,err));CHECK(larch3_test::same_graph(*w.graph_view(retained,err),retained_expected));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&retained,1,validation,err));for(uint64_t id=0;id<16;++id){larch3::object_handle sample{};REQUIRE(w.sample("sample",retained,1979,id,sample,err));CHECK(larch3_test::independent_sample(retained_expected,*w.graph_view(sample,err),1979,id));REQUIRE(w.drop_graph(sample,err));}
    larch3::resident_merge_report merged{};larch3::object_handle copy{};REQUIRE(w.merge_graphs("copy",&retained,1,copy,merged,err));CHECK(larch3_test::same_graph(*w.graph_view(copy,err),retained_expected));
    if(backing==storage_backend::chain&&workers==1){memory_budget writer{128*1024},reloaded_memory{32*mib};native_save_metrics saved_metrics{};graph reloaded{};REQUIRE(w.save_graph(retained,saved,writer,err,saved_metrics)&&read(saved,reloaded,reloaded_memory,o,err));CHECK(larch3_test::same_graph(reloaded,retained_expected)&&!writer.current());CHECK(!unlink(saved));}
    CHECK(w.load_count()==1&&!w.inspection_count());w.clear();CHECK(!main.current());}
}

bool generate(const char* path,unsigned change){memory_budget m{32*mib};graph initial{},out{};error err{};larch3::workspace_options o{};o.max_nodes=1024;o.max_edges=4096;load_options options{.memory=&m};if(!fs::fixture(initial,options,err))return false;tiny t{};if(!concrete(initial,t))return false;
  if(change==1)for(uint64_t n=1;n<t.nodes;++n)t.bases[n][1]=2;
  if(change==2){t.reference[2]='C';for(uint64_t n=0;n<t.nodes;++n)t.bases[n][2]=1;}
  if(change==3)t.names[5]=4; // Duplicate/missing explicit name: native atlas must reject.
  if(change==4)t.bases[5][0]=3;
  return emit(t,out,options,err)&&save_native(out,path,m,err);
}
errc cheap(larch3::workspace& w,memory_budget& main,const char* name,larch3::object_handle p,uint64_t n,larch3::object_handle f){const auto before=observe(main);const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(),count=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();larch3::object_handle out=sentinel;larch3::resident_clade_merge_report r{};r.added=true;r.published=true;r.workers_used=99;error err{};
  CHECK(!w.merge_clade(name,p,n,f,out,r,err)&&equal(out,sentinel)&&!r.published&&!r.added&&!r.atlas_prepared&&!r.workers_used&&!r.controller.current_bytes&&!r.merger.current_bytes&&!r.output.current_bytes&&same(before,observe(main))&&owned==w.owned_bytes()&&reserved==w.reserved_bytes()&&count==w.object_count()&&loads==w.load_count()&&inspections==w.inspection_count());return err.code;}
void compatibility(const char* const* paths,storage_backend backing,uint32_t workers){auto o=larch3_test::options(backing,workers);memory_budget main{64*mib},other_main{64*mib};error err{};
  {larch3::workspace w{main,o},other{other_main,o};larch3::object_handle source{},tree{},fragment{},left{},right{},foreign{},foreign_tree{};REQUIRE(parent(w,paths[0],source,tree,err)&&extract(w,"fragment",tree,2,fragment,err)&&extract(w,"left",tree,4,left,err)&&extract(w,"right",tree,5,right,err)&&parent(other,paths[0],foreign,foreign_tree,err));
    const auto stale=left;REQUIRE(w.drop_graph(left,err));const larch3::object_handle invalids[]{larch3::object_handle{},stale,foreign_tree,{99,1,&w},{tree.slot,tree.generation+1,&w}};for(auto invalid:invalids)cheap(w,main,"out",invalid,2,fragment);
    const char* names[]{nullptr,"","bad-name","source"};for(auto name:names)cheap(w,main,name,tree,2,fragment);char too_long[65]{};memset(too_long,'x',64);cheap(w,main,too_long,tree,2,fragment);cheap(w,main,"out",tree,0,fragment);cheap(w,main,"out",tree,10,fragment);cheap(w,main,"out",source,2,fragment);cheap(w,main,"out",fragment,1,fragment);cheap(w,main,"out",tree,2,tree);cheap(w,main,"out",tree,2,stale);
    // Same-boundary right sibling has the WRONG leaf universe for left anchor.
    for(unsigned c=0;c<4;++c){larch3::object_handle bad_source{},bad_parent{},bad_fragment{};if(c)REQUIRE(parent(w,paths[c],bad_source,bad_parent,err,"bad_source","bad_parent")&&extract(w,"bad_fragment",bad_parent,2,bad_fragment,err));else bad_fragment=right;
      const auto* value=w.graph_view(bad_fragment,err);REQUIRE(value);const auto history=observe(*value->memory);const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();larch3::object_handle out=sentinel;larch3::resident_clade_merge_report r{};
      CHECK(!w.merge_clade("rejected",tree,c?2:4,bad_fragment,out,r,err)&&equal(out,sentinel)&&r.atlas_prepared&&r.merger_initialized&&r.source_bound&&r.anchor_prepared&&!r.added&&r.merge.anchored_calls==1&&r.merge.anchored_failures==1&&r.merge.graphs_added==1&&!r.snapshot_attempted&&!r.published&&!r.controller.current_bytes&&!r.merger.current_bytes&&!r.output.current_bytes&&same(history,observe(*value->memory))&&owned==w.owned_bytes()&&reserved==w.reserved_bytes());
      larch3::object_handle missing{};CHECK(!w.lookup("rejected",missing,err));if(c)REQUIRE(w.drop_graph(bad_fragment,err)&&w.drop_graph(bad_parent,err)&&w.drop_graph(bad_source,err));}
    // Failed poisoned owners never escape; exact same destination retries.
    larch3::object_handle out{};larch3::resident_clade_merge_report r{};REQUIRE(w.merge_clade("rejected",tree,2,fragment,out,r,err)&&w.drop_graph(out,err));
    // Fill the fixed graph table: capacity rejection remains before an atlas.
    while(w.object_count()<16){char name[32]{};snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)w.object_count());larch3::object_handle loaded{};REQUIRE(w.load(name,paths[0],loaded,err));}cheap(w,main,"full",tree,2,fragment);w.clear();other.clear();}CHECK(!main.current()&&!other_main.current());
}

void bounds_and_stop(const char* path,storage_backend backing,uint32_t workers){error err{};
  for(unsigned mode=0;mode<6;++mode){auto o=larch3_test::options(backing,workers);o.aggregate_bytes=none;if(mode==0)o.merge_bytes=1;if(mode==5)o.max_search_nodes=8;
    if(mode==1||mode==2)o.aggregate_bytes=64*mib+o.controller_bytes+o.merge_bytes+2*o.output_bytes-(mode==2);
    if(mode==3||mode==4)o.merge_bytes=none-64*mib-o.controller_bytes-2*o.output_bytes+(mode==4);
    memory_budget main{64*mib};{larch3::workspace w{main,o};larch3::object_handle source{},tree{},fragment{},out=sentinel;REQUIRE(parent(w,path,source,tree,err)&&extract(w,"fragment",tree,2,fragment,err));const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();const auto main_before=observe(main),fragment_before=observe(*w.graph_view(fragment,err)->memory);larch3::resident_clade_merge_report r{};
      if(mode==0){CHECK(!w.merge_clade("limited",tree,2,fragment,out,r,err)&&equal(out,sentinel)&&r.atlas_prepared&&!r.source_bound&&!r.published&&!r.controller.current_bytes&&!r.merger.current_bytes&&!r.output.current_bytes&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&same(fragment_before,observe(*w.graph_view(fragment,err)->memory)));}
      else if(mode==2||mode==4){CHECK(!w.merge_clade("limited",tree,2,fragment,out,r,err)&&equal(out,sentinel)&&!r.atlas_prepared&&!r.published&&err.code==(mode==4?errc::overflow:errc::resource_limit)&&same(main_before,observe(main)));}
      else{REQUIRE(w.merge_clade("limited",tree,2,fragment,out,r,err));reported(w,out,r,workers);if(mode!=5)CHECK(r.reserved_bytes==o.aggregate_bytes);else CHECK(r.output_nodes==10&&r.output_nodes>o.max_search_nodes);if(mode==1){const auto old=out;CHECK(cheap(w,main,"held",tree,2,fragment)==errc::resource_limit);REQUIRE(w.drop_graph(out,err)&&w.merge_clade("limited",tree,2,fragment,out,r,err));CHECK(out.slot==old.slot&&out.generation>old.generation&&!w.graph_view(old,err));}}
      w.clear();}CHECK(!main.current());}
  auto o=larch3_test::options(backing,workers);ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{64*mib};{larch3::workspace w{main,o};larch3::object_handle source{},tree{},fragment{},out=sentinel;REQUIRE(parent(w,path,source,tree,err)&&extract(w,"fragment",tree,2,fragment,err)&&stop.request_stop());const auto before=observe(main),private_before=observe(*w.graph_view(fragment,err)->memory);const auto reservation=w.reserved_bytes();larch3::resident_clade_merge_report r{};
    CHECK(!w.merge_clade("stopped",tree,2,fragment,out,r,err)&&equal(out,sentinel)&&r.cancelled&&!r.atlas_prepared&&!r.merger_initialized&&!r.workers_used&&!r.published&&same(before,observe(main))&&same(private_before,observe(*w.graph_view(fragment,err)->memory))&&reservation==w.reserved_bytes());w.clear();CHECK(stop.stop_requested());}CHECK(!main.current());
}

// The output LIMIT must first admit real fragment creation. Calibrate the
// actual singleton extraction+verify peak, then use that same immutable LIMIT
// for the genuinely larger whole-source snapshot/validation attempt.
void output_quota(const char* path,storage_backend backing,uint32_t workers){auto o=larch3_test::options(backing,workers);error err{};memory_budget raw_memory{32*mib},sample_memory{32*mib},atlas_memory{64*mib},fragment_memory{32*mib};graph raw{},sample{},fragment{};REQUIRE(read(path,raw,raw_memory,o,err));tree_sampler sampler{};sampling_metrics sm{};REQUIRE(sampler.initialize(raw,load(raw_memory,o),err)&&sampler.sample(1979,12,sample,load(sample_memory,o),sm,err));
  {anchored_source atlas{};anchor_handle h{};anchored_extraction_metrics em{};REQUIRE(atlas.initialize(sample,1,load(atlas_memory,o),err)&&atlas.prepare_anchor(6,h,err)&&atlas.extract(h,fragment,load(fragment_memory,o),em,err)&&atlas.verify(h,fragment,load(fragment_memory,o),err));}
  const auto cap=fragment_memory.peak();o.output_bytes=cap;memory_budget main{64*mib};{larch3::workspace w{main,o};larch3::object_handle source{},tree{},leaf{},out=sentinel;REQUIRE(parent(w,path,source,tree,err)&&extract(w,"leaf",tree,6,leaf,err));const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();larch3::resident_clade_merge_report r{};
    CHECK(!w.merge_clade("late",tree,6,leaf,out,r,err)&&equal(out,sentinel)&&r.added&&r.snapshot_attempted&&!r.published&&err.code==errc::resource_limit&&!r.controller.current_bytes&&!r.merger.current_bytes&&!r.output.current_bytes&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);larch3::object_handle absent{};CHECK(!w.lookup("late",absent,err));w.clear();}CHECK(!main.current());
}

void retained(const char* path,storage_backend backing,uint32_t workers){for(unsigned phase=0;phase<5;++phase){auto o=larch3_test::options(backing,workers);if(phase==3)o.max_node_site_work=1;error err{};memory_budget main{64*mib},rm{32*mib},sm{32*mib},control{64*mib};graph raw{},sample{};REQUIRE(read(path,raw,rm,o,err));tree_sampler sampler{};sampling_metrics sampled{};REQUIRE(sampler.initialize(raw,load(rm,o),err)&&sampler.sample(1979,12,sample,load(sm,o),sampled,err));
    {larch3::workspace w{main,o};larch3::object_handle source{},tree{},fragment{};REQUIRE(parent(w,path,source,tree,err)&&extract(w,"fragment",tree,2,fragment,err));constexpr uint64_t roots[]{2,2,2,2};larch3::run_handle run{};REQUIRE(w.begin_run("run",tree,roots,4,2,1,2718,run,err));anchored_retained_session direct{};auto plan=larch3_test::session_options(control,o,tree.generation);plan.roots=roots;plan.operation.trials=1;REQUIRE(direct.initialize(sample,plan,err));
      if(phase){if(phase==3){CHECK(!w.advance(run,err)&&!direct.run_wave(err));}else REQUIRE(w.advance(run,err)&&direct.run_wave(err));}if(phase==2||phase==4)REQUIRE(w.advance(run,err)&&direct.run_wave(err));larch3::object_handle finished{};if(phase==4)REQUIRE(w.finish("finished",run,finished,err));
      const auto* view=w.search_view(run,err);REQUIRE(view);CHECK(larch3_test::same_session(*view,direct));charge histories[14]{};histories[0]=observe(*view->atlas()->memory());histories[1]=observe(view->metrics().merge_budget);const graph* projections[4]{},*outputs[4]{};
      for(unsigned i=0;i<4;++i){projections[i]=view->projection(i);outputs[i]=view->output(i);for(unsigned p=0;p<3;++p)histories[2+i*3+p]=observe(view->graph_budget(i,p));}const auto private_history=observe(*w.graph_view(fragment,err)->memory);const auto loads=w.load_count(),inspections=w.inspection_count();larch3::resident_clade_merge_report r{};larch3::object_handle out{};
      REQUIRE(w.merge_clade("joined",tree,2,fragment,out,r,err));reported(w,out,r,workers);CHECK(w.search_view(run,err)==view&&larch3_test::same_session(*view,direct)&&same(private_history,observe(*w.graph_view(fragment,err)->memory))&&w.load_count()==loads&&w.inspection_count()==inspections&&same(histories[0],observe(*view->atlas()->memory()))&&same(histories[1],observe(view->metrics().merge_budget)));
      for(unsigned i=0;i<4;++i){CHECK(view->projection(i)==projections[i]&&view->output(i)==outputs[i]);if(projections[i])CHECK(larch3_test::same_graph(*projections[i],*direct.projection(i)));if(outputs[i])CHECK(larch3_test::same_graph(*outputs[i],*direct.output(i)));for(unsigned p=0;p<3;++p)CHECK(same(histories[2+i*3+p],observe(view->graph_budget(i,p))));}REQUIRE(w.retire_run(run,err));w.clear();}CHECK(!main.current()&&!control.current());}}

void commands(const char* path,storage_backend backing,uint32_t workers){auto o=larch3_test::options(backing,workers);memory_budget main{64*mib},arena{16*mib};error err{};{larch3::workspace w{main,o};larch3::object_handle source{},tree{},fragment{},wrong{};REQUIRE(parent(w,path,source,tree,err)&&extract(w,"fragment",tree,2,fragment,err)&&extract(w,"wrong",tree,5,wrong,err));larch3::command_frontend frontend{arena};larch3::dispatch_result d{};
    REQUIRE(frontend.begin(text("const node=(1+1); merge_clade(joined,parent,node,fragment);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,d,err));CHECK(d.committed_commands==1);larch3::object_handle joined{};REQUIRE(w.lookup("joined",joined,err));const auto old=joined,old_fragment=fragment,old_parent=tree;
    REQUIRE(w.drop_graph(joined,err)&&w.drop_graph(fragment,err)&&w.drop_graph(tree,err)&&w.sample("parent",source,1979,12,tree,err)&&extract(w,"fragment",tree,2,fragment,err));CHECK(!w.graph_view(old_parent,err)&&!w.graph_view(old_fragment,err));larch3::resident_clade_merge_report report{};REQUIRE(w.merge_clade("joined",tree,2,fragment,joined,report,err));CHECK(joined.slot==old.slot&&joined.generation>old.generation);const auto replay=observe(main);REQUIRE(frontend.dispatch(w,nullptr,d,err));CHECK(d.committed_commands==1&&same(replay,observe(main)));
    REQUIRE(frontend.begin(text("merge_clade(failed,parent,4,wrong); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,d,err)&&!d.committed_commands&&w.graph_view(tree,err));const auto failed=observe(main);CHECK(!frontend.dispatch(w,nullptr,d,err)&&same(failed,observe(main)));REQUIRE(frontend.begin(text("merge_clade(failed,parent,2,fragment);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,d,err));
    REQUIRE(frontend.begin(text("merge_clade(written,parent,2,fragment); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);FILE* full=fopen("/dev/full","w");REQUIRE(full);CHECK(!setvbuf(full,nullptr,_IONBF,0));CHECK(!frontend.dispatch(w,full,d,err)&&d.committed_commands==1&&err.code==errc::io&&w.graph_view(tree,err));fclose(full);REQUIRE(w.lookup("written",joined,err)&&w.drop_graph(joined,err));const auto written=observe(main);CHECK(!frontend.dispatch(w,nullptr,d,err)&&d.committed_commands==1&&same(written,observe(main))&&!w.lookup("written",joined,err));w.clear();}CHECK(!main.current()&&!arena.current());}
} // namespace

int main(){char directory[]="/tmp/ogi-clade-merge-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char files[4][512]{},saved[512]{};const char* paths[4]{};for(unsigned i=0;i<4;++i){snprintf(files[i],sizeof(files[i]),"%s/input_%u.pb",directory,i);paths[i]=files[i];if(!generate(paths[i],i==3?4:i)){fprintf(stderr,"clade merge fixture creation failed\n");return 1;}}snprintf(saved,sizeof(saved),"%s/saved.pb",directory);
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};for(auto backing:backings)for(auto count:workers){science(paths[0],saved,backing,count);compatibility(paths,backing,count);bounds_and_stop(paths[0],backing,count);output_quota(paths[0],backing,count);retained(paths[0],backing,count);commands(paths[0],backing,count);}for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("checked clade whole-DAG publication independent science/lifetime/failure tests passed");return failures?1:0;}
