#pragma once
// Fresh concrete DNA/topology and scalar four-state oracle; no producer kernel
// supplies an expected score, assignment, accepted move or canonical topology.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include "exact_source.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
namespace app384_sparse_integration {
using namespace ogi_phylo;using namespace ogi_phylo::larch3;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20;
constexpr unsigned capacity=32,sites=12,taxa=5,pair_capacity=512;
inline const char* phase="setup";
[[noreturn]] inline void failure(const char* text,int line){::fprintf(stderr,"App384 sparse integration:%d %s phase=%s\n",line,text,phase);::abort();}
#define I384(x) do{if(!(x))::app384_sparse_integration::failure(#x,__LINE__);}while(false)
inline bool admitted(bool ok,const error& e,const char* where){if(!ok)::fprintf(stderr,"App384 sparse public failure %s code=%u offset=%llu message=%s\n",where,unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");return ok;}
constexpr char reference_text[]="ACGTACGTACGT";
constexpr char reference_id[]="App384-sparse-integration-reference";
constexpr const char* names[taxa]{"ordinary-spr-cedar","ordinary-spr-elm","ordinary-spr-ash","ordinary-spr-fir","ordinary-spr-oak"};
inline uint8_t reference(unsigned p){I384(p<sites);return uint8_t(p%4);}
inline uint8_t observation(unsigned leaf,unsigned p,bool neutral=false){
 I384(leaf<taxa&&p<sites);if(neutral)return reference(p);
 constexpr uint8_t columns[sites][taxa]{{0,1,0,1,0},{1,1,2,2,1},{2,2,2,2,2},{0,0,1,1,3},{0,0,0,0,0},{0,1,0,1,0},{0,1,0,1,0},{0,1,0,1,0},{0,1,0,1,0},{3,2,3,2,0},{1,3,1,3,2},{0,2,1,3,0}};
 return columns[p][leaf];
}
struct node {uint64_t parent{none};unsigned children[capacity]{},degree{};int leaf{-1};bool active{};};
struct objective {uint64_t total{},ua{};};
struct key {uint64_t words[4*capacity]{};size_t count{};};
inline bool equal(const key& a,const key& b){return a.count==b.count&&!::memcmp(a.words,b.words,a.count*sizeof(uint64_t));}
struct model {
 node nodes[capacity]{};unsigned slots{},root{};bool neutral{};
 explicit model(bool binary=false,bool all_reference=false):slots{binary?10u:9u},neutral{all_reference}{
  for(unsigned n=0;n<slots;++n)nodes[n].active=true;for(unsigned n=0;n<taxa;++n)nodes[4+n].leaf=int(n);
  attach(0,1);attach(1,2);attach(1,3);attach(2,4);attach(2,5);attach(3,6);
  if(binary){attach(3,9);attach(9,7);attach(9,8);}else{attach(3,7);attach(1,8);}
 }
 void attach(unsigned p,unsigned c){I384(p<slots&&c<slots&&nodes[p].degree<capacity);nodes[p].children[nodes[p].degree++]=c;nodes[c].parent=p;}
 void remove(unsigned p,unsigned c){auto& n=nodes[p];unsigned at{};while(at<n.degree&&n.children[at]!=c)++at;I384(at<n.degree);for(unsigned k=at+1;k<n.degree;++k)n.children[k-1]=n.children[k];--n.degree;}
 bool valid(unsigned src,unsigned dst)const{
  if(src>=slots||dst>=slots||!nodes[src].active||!nodes[dst].active||src==root||dst==root||src==dst||src==nodes[root].children[0])return false;
  const auto p=nodes[src].parent;if(nodes[p].degree==2&&(dst==p||nodes[dst].parent==p))return false;
  for(auto n=uint64_t(dst);n!=root;n=nodes[n].parent)if(n==src)return false;return true;
 }
 void apply(unsigned src,unsigned dst){I384(valid(src,dst)&&slots<capacity);const auto p=unsigned(nodes[src].parent),dp=unsigned(nodes[dst].parent);const auto graft=slots++;nodes[graft]={};nodes[graft].active=true;
  const bool suppress=nodes[p].degree==2;unsigned sibling{},grand{};if(suppress){sibling=nodes[p].children[nodes[p].children[0]==src?1:0];grand=unsigned(nodes[p].parent);}
  remove(p,src);remove(dp,dst);if(suppress){remove(grand,p);nodes[p].active=false;attach(grand,sibling);}attach(dp,graft);attach(graft,dst);attach(graft,src);
 }
 objective score(uint8_t (*assigned)[sites]=nullptr)const{
  unsigned order[capacity]{root},count=1;bool seen[capacity]{};seen[root]=true;
  for(unsigned at=0;at<count;++at){const auto id=order[at];for(unsigned c=0;c<nodes[id].degree;++c){const auto child=nodes[id].children[c];I384(child<slots&&nodes[child].active&&!seen[child]&&count<capacity);seen[child]=true;order[count++]=child;}}
  for(unsigned n=0;n<slots;++n)I384(seen[n]==nodes[n].active);
  objective out{};uint64_t cost[capacity][4]{};uint8_t masks[capacity]{};
  for(unsigned p=0;p<sites;++p){for(unsigned at=count;at-->0;){const auto id=order[at];uint64_t least=none;uint8_t mask{};
    for(unsigned state=0;state<4;++state){uint64_t value{};if(nodes[id].leaf>=0)value=observation(unsigned(nodes[id].leaf),p,neutral)==state?0:1000000;
     else for(unsigned c=0;c<nodes[id].degree;++c){const auto child=nodes[id].children[c];uint64_t best=none;for(unsigned next=0;next<4;++next){const auto candidate=cost[child][next]+uint64_t(state!=next);if(candidate<best)best=candidate;}value+=best;}
     cost[id][state]=value;if(value<least){least=value;mask=uint8_t(1u<<state);}else if(value==least)mask|=uint8_t(1u<<state);
    }masks[id]=mask;
   }
   const auto fixed=reference(p);out.total+=cost[root][fixed];for(unsigned c=0;c<nodes[root].degree;++c)out.ua+=uint64_t(!(masks[nodes[root].children[c]]&(1u<<fixed)));
   if(assigned)for(unsigned at=0;at<count;++at){const auto id=order[at];uint8_t chosen=fixed;if(id!=root){chosen=assigned[nodes[id].parent][p];if(!(masks[id]&(1u<<chosen))){chosen=0;while(!(masks[id]&(1u<<chosen)))++chosen;}}assigned[id][p]=chosen;}
  }return out;
 }
 uint64_t minimum_leaf(unsigned id)const{if(nodes[id].leaf>=0)return uint64_t(nodes[id].leaf);uint64_t best=none;for(unsigned c=0;c<nodes[id].degree;++c){const auto found=minimum_leaf(nodes[id].children[c]);if(found<best)best=found;}return best;}
 key canonical()const{key out{};const auto visit=[&](auto&& self,unsigned id)->void{I384(out.count+2<=4*capacity);const auto& n=nodes[id];if(n.leaf>=0){out.words[out.count++]=0;out.words[out.count++]=uint64_t(n.leaf);return;}out.words[out.count++]=1;out.words[out.count++]=n.degree;unsigned order[capacity]{};for(unsigned c=0;c<n.degree;++c){unsigned at=c;const auto child=n.children[c];while(at&&minimum_leaf(order[at-1])>minimum_leaf(child)){order[at]=order[at-1];--at;}order[at]=child;}for(unsigned c=0;c<n.degree;++c)self(self,order[c]);};visit(visit,root);return out;}
};
struct candidate {unsigned src{},dst{},lca{};objective score{};bool valid{};};
struct scan {objective baseline{},best{};candidate pairs[pair_capacity]{};size_t count{},invalid{},scored{},ties{},worse{},improving{};unsigned src{},dst{};bool winner{};};
inline scan enumerate(const model& tree,uint64_t radius=16){
 scan out{};out.baseline=out.best=tree.score();
 const auto emit=[&](auto&& self,unsigned src,unsigned dst,unsigned lca,uint64_t remaining)->void{I384(out.count<pair_capacity);auto& row=out.pairs[out.count++];row={src,dst,lca,{},tree.valid(src,dst)};if(row.valid){auto changed=tree;changed.apply(src,dst);row.score=changed.score();++out.scored;if(row.score.total<out.baseline.total)++out.improving;else if(row.score.total==out.baseline.total)++out.ties;else++out.worse;
   if(row.score.total<out.best.total||(out.winner&&row.score.total==out.best.total&&(src<out.src||(src==out.src&&dst<out.dst)))){out.winner=true;out.best=row.score;out.src=src;out.dst=dst;}}
  else ++out.invalid;if(remaining)for(unsigned c=0;c<tree.nodes[dst].degree;++c)self(self,src,tree.nodes[dst].children[c],lca,remaining-1);
 };
 const auto real_root=tree.nodes[tree.root].children[0];for(unsigned src=0;src<tree.slots;++src)if(tree.nodes[src].active&&src!=tree.root&&src!=real_root){auto current=unsigned(tree.nodes[src].parent),previous=src;for(uint64_t up=1;up<=radius;++up){for(unsigned c=0;c<tree.nodes[current].degree;++c){const auto sibling=tree.nodes[current].children[c];if(sibling!=previous)emit(emit,src,sibling,current,radius-up);}if(current==real_root)break;previous=current;current=unsigned(tree.nodes[current].parent);}}
 return out;
}
inline model endpoint(model tree,unsigned commits){for(unsigned n=0;n<commits;++n){const auto search=enumerate(tree);if(!search.winner)break;tree.apply(search.src,search.dst);}return tree;}
inline bool text(const graph& g,text_ref ref,const char* expected){if(ref.size!=::strlen(expected))return false;for(uint64_t n=0;n<ref.size;++n)if(g.strings[ref.offset+n]!=uint8_t(expected[n]))return false;return true;}
inline uint8_t base(const graph& g,unsigned id,unsigned p){bool present{};int32_t state{};error e{};I384(g.genome_storage.lookup(g.nodes[id].genome,int32_t(p+1),present,state,e));const auto result=present?state:int32_t(reference(p));I384(result>=0&&result<=3);return uint8_t(result);}
inline model inspect(const graph& g,bool neutral=false,bool assigned=false){
 I384(g.finalized&&g.nodes.size()<=capacity&&g.edges.size()+1==g.nodes.size()&&text(g,g.reference_sequence,reference_text)&&text(g,g.reference_id,reference_id));
 model out{};out.slots=unsigned(g.nodes.size());out.root=unsigned(g.root);out.neutral=neutral;for(auto& n:out.nodes)n={};bool named[taxa]{};uint8_t references[sites]{};for(unsigned p=0;p<sites;++p)references[p]=reference(p);
 for(unsigned id=0;id<out.slots;++id){auto& n=out.nodes[id];n.active=true;const auto& source=g.nodes[id];if(id!=out.root){I384(source.incoming_count==1);n.parent=g.edges[g.incoming[source.incoming_begin]].parent;}
  for(uint64_t c=0;c<source.outgoing_count;++c){I384(n.degree<capacity);n.children[n.degree++]=unsigned(g.edges[g.outgoing[source.outgoing_begin+c]].child);}
  if(source.kind==node_kind::leaf){I384(source.sample_count==1);unsigned leaf=taxa;for(unsigned k=0;k<taxa;++k)if(text(g,g.samples[source.samples_begin],names[k])){I384(leaf==taxa&&!named[k]);leaf=k;named[k]=true;}I384(leaf<taxa);if(source.compat_sample_present)I384(text(g,source.compat_sample,names[leaf]));n.leaf=int(leaf);for(unsigned p=0;p<sites;++p)I384(base(g,id,p)==observation(leaf,p,neutral));uint8_t wanted[sites]{};for(unsigned p=0;p<sites;++p)wanted[p]=observation(leaf,p,neutral);I384(app384_exact::genome(g,id,wanted,references,sites));}
 }
 I384(out.root<out.slots&&out.nodes[out.root].degree==1);for(bool found:named)I384(found);for(unsigned p=0;p<sites;++p)I384(base(g,out.root,p)==reference(p));I384(app384_exact::genome(g,out.root,references,references,sites));
 uint8_t expected[capacity][sites]{};out.score(expected);if(assigned)for(unsigned n=0;n<out.slots;++n){for(unsigned p=0;p<sites;++p)I384(base(g,n,p)==expected[n][p]);I384(app384_exact::genome(g,n,expected[n],references,sites));}return out;
}
inline void construct(graph& g,memory_budget& memory,bool binary,bool neutral=false){
 const model original{binary,neutral};uint64_t strings=sites+sizeof(reference_id)-1;for(const auto name:names)strings+=::strlen(name);uint64_t mutations{};
 for(unsigned child=1;child<original.slots;++child)for(unsigned p=0;p<sites;++p){const auto state=original.nodes[child].leaf<0?reference(p):observation(unsigned(original.nodes[child].leaf),p,neutral);mutations+=state!=reference(p);}
 load_options options{.memory=&memory};error e{};I384(g.initialize({.nodes=original.slots,.edges=original.slots-1,.mutations=mutations,.alleles=mutations,.strings=strings,.samples=taxa},options,e));
 for(unsigned p=0;p<sites;++p)g.strings[p]=uint8_t(reference_text[p]);g.reference_sequence={0,sites};g.reference_id={sites,sizeof(reference_id)-1};uint64_t at=sites;for(unsigned n=0;n<sizeof(reference_id)-1;++n)g.strings[at++]=uint8_t(reference_id[n]);
 for(unsigned leaf=0;leaf<taxa;++leaf){g.samples[leaf]={at,::strlen(names[leaf])};for(const char* c=names[leaf];*c;++c)g.strings[at++]=uint8_t(*c);auto& n=g.nodes[leaf+4];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{};for(unsigned p=0;p<original.slots;++p){g.nodes[p].source_id=int64_t(700+19*p);for(unsigned c=0;c<original.nodes[p].degree;++c){const auto child=original.nodes[p].children[c];auto& link=g.edges[edge];link={.source_id=int64_t(900+23*edge),.parent=p,.child=child,.clade=c,.mutation_begin=mutation,.weight=1.0f};++edge;
   for(unsigned site=0;site<sites;++site){const auto state=original.nodes[child].leaf<0?reference(site):observation(unsigned(original.nodes[child].leaf),site,neutral);if(state==reference(site))continue;g.mutations[mutation]={.position=int32_t(site+1),.parent=int32_t(reference(site)),.reference=int32_t(reference(site)),.has_reference=true,.alleles_begin=mutation,.allele_count=1};g.alleles[mutation++]=state;++link.mutation_count;}
  }}I384(at==strings&&edge==original.slots-1&&mutation==mutations&&finalize_graph(g,options,e));const auto read=inspect(g,neutral);I384(equal(read.canonical(),original.canonical()));
}
inline workspace_options options(){workspace_options out{};out.aggregate_bytes=uint64_t{1}<<30;out.controller_bytes=out.seed_bytes=out.working_bytes=out.score_bytes=out.merge_bytes=out.output_bytes=16*mib;out.max_nodes=4096;out.max_edges=16384;out.max_search_nodes=64;out.max_search_leaves=16;out.tile_sites=3;out.max_active_sites=sites;out.max_node_site_work=65536;out.radius_scoring=working_fitch_scoring::affected_ancestors;return out;}
inline spr_checkpoint_options operation(unsigned commits=1){spr_checkpoint_options out{};out.radius=16;out.pair_cap=pair_capacity;out.packet_pairs=8;out.max_completed_packets=64;out.max_commits=commits;return out;}
inline bool handle_equal(object_handle a,object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
inline void path(char(&out)[1024],const char* directory,const char* leaf){const auto n=::snprintf(out,sizeof out,"%s/%s",directory,leaf);I384(n>0&&size_t(n)<sizeof out&&::access(out,F_OK)!=0);}
inline void write(const char* file,bool binary,bool neutral=false){memory_budget memory{16*mib},writer{mib};{graph g{};construct(g,memory,binary,neutral);error e{};native_save_metrics saved{};I384(save_native(g,file,writer,e,saved)&&saved.bytes_written&&!writer.current());}I384(!memory.current());}
inline const graph& view(workspace& w,object_handle h){error e{};const auto* result=w.graph_view(h,e);I384(result);return *result;}
inline void drain(workspace& w){workspace_snapshot snapshot{};error e{};I384(w.list_objects(snapshot,e)&&!snapshot.graph_count&&!snapshot.fold_count&&!snapshot.private_owned_bytes&&!snapshot.private_reserved_bytes);}
} // namespace app384_sparse_integration
