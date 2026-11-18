#pragma once
// New App386 Original data and behavioral oracle. Only closed App385 generic
// graph transport/dense four-state mathematics are reused; no producer source.
#include "../app385_enrichment/fixture.hpp"
#include <ogi_phylo/rs_local_rich_sweep.hpp>
#include <ogi/owned_object_array.hpp>
namespace app386 {
using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace old=app385;namespace math=app385_oracle;
using tree=math::tree;using observations=math::observations;using objective=math::score;using row=math::row;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
inline const char* phase="App386 setup";
[[noreturn]] inline void fail(const char* x,int n){::fprintf(stderr,"App386 Original:%d %s phase=%s\n",n,x,phase);::abort();}
#define A386(x) do{if(!(x))::app386::fail(#x,__LINE__);}while(false)
inline bool admitted(bool ok,const error& e,const char* where){if(!ok)::fprintf(stderr,"App386 public refusal %s error=%u offset=%llu message=%s\n",where,unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");return ok;}
// Test-only runtime value sequence. The public cppmagic <vector> is a
// consteval surface, so the oracle uses libogi's runtime object owner instead.
// Its stateless libc callback facade outlives every allocation. Deep copies
// keep catalog/word value semantics; growth moves only into disjoint storage.
// The bound is the oracle's existing maximum coherent-word count, not a new
// production allowance or source-side container abstraction.
template<class T> class sequence {
 ogi::owned_object_array<T> owned_{};
 static void* allocate(void*,ogi::size_t bytes) noexcept{return ::malloc(bytes);}
 static void release(void*,void* bytes) noexcept{::free(bytes);}
 void reserve(size_t count) noexcept{
  A386(count<=4096);if(count<=owned_.capacity())return;
  size_t capacity=owned_.capacity()?owned_.capacity():1;
  while(capacity<count)capacity*=2;
  ogi::owned_object_array<T> replacement{};
  A386(replacement.try_allocate(capacity,{nullptr,allocate,release}));
  for(size_t n=0;n<owned_.size();++n)A386(replacement.try_emplace_back(static_cast<T&&>(owned_[n])));
  owned_=static_cast<ogi::owned_object_array<T>&&>(replacement);
 }
 public:
 sequence() noexcept=default;
 explicit sequence(size_t count) noexcept{reserve(count);for(size_t n=0;n<count;++n)A386(owned_.try_emplace_back());}
 sequence(const sequence& source) noexcept{reserve(source.size());for(const auto& item:source)A386(owned_.try_emplace_back(item));}
 sequence& operator=(const sequence& source) noexcept{if(this!=&source){sequence copy{source};*this=static_cast<sequence&&>(copy);}return *this;}
 sequence(sequence&&) noexcept=default;
 sequence& operator=(sequence&&) noexcept=default;
 size_t size()const noexcept{return owned_.size();}
 T* data()noexcept{return owned_.data();}
 const T* data()const noexcept{return owned_.data();}
 T* begin()noexcept{return data();}
 const T* begin()const noexcept{return data();}
 T* end()noexcept{return size()?data()+size():data();}
 const T* end()const noexcept{return size()?data()+size():data();}
 T& operator[](size_t at)noexcept{A386(at<size());return owned_[at];}
 const T& operator[](size_t at)const noexcept{A386(at<size());return owned_[at];}
 // Value capture precedes growth, so even a source element cannot dangle
 // while reserve transfers the existing prefix to its replacement owner.
 void push_back(T value) noexcept{reserve(size()+1);A386(owned_.try_emplace_back(static_cast<T&&>(value)));}
};
using old::add;using old::mul;using old::join;using old::members;using old::find;using old::cut;using old::snapshot;using old::canonical;using old::equal;using old::key;using old::sites;using old::pattern;using old::path;
inline rs_context_limits calls(uint64_t cap=work,uint64_t tile=2){return old::calls(cap,tile);}
inline rs_locus_trajectory_limits policy(){return old::policy();}
inline rs_local_domain_allowances allowances(){return old::moderate_allowances();}
inline workspace_options options(){return old::options();}
inline rs_chart_persistence_limits persistence(){return old::persistence();}
using roles=old::roles;
struct literal {
 tree whole{};observations input{};int part_roots[3]{},protected_roots[3]{},blocks[3]{},optional_root{-1},primary_root{-1};
 bool neutral{},disappearing{},ambiguous{};
 explicit literal(bool flat=false,bool disappearing_optional=false,bool ambiguity=false,unsigned changed=0):neutral{flat},disappearing{disappearing_optional},ambiguous{ambiguity}{
  input.leaves=whole.leaves=whole.count=14;input.patterns=6;const uint64_t weights[]{3,5,7,1,2,4};const uint8_t refs[]{0,0,0,0,3,1};
  for(unsigned p=0;p<6;++p){input.weights[p]=weights[p];input.reference[p]=refs[p];}
  for(unsigned leaf=0;leaf<14;++leaf){whole.nodes[leaf].leaf=int(leaf);for(unsigned p=0;p<6;++p)input.masks[leaf][p]=flat?uint8_t(1u<<refs[p]):uint8_t(p==4?4:1);}
  for(unsigned p=0;p<3;++p){const int a=int(1+4*p);const int x=join(whole,a,a+1);protected_roots[p]=x;const bool alternative=(changed&(1u<<p))!=0;const auto inner=join(whole,x,alternative?a+3:a+2);blocks[p]=join(whole,inner,alternative?a+2:a+3);if(!p){optional_root=disappearing_optional?inner:x;primary_root=blocks[0];}}
  const auto parent=join(whole,blocks[0],blocks[1]);const auto grouped=join(whole,parent,blocks[2]);whole.root=join(whole,grouped,join(whole,0,13));part_roots[0]=parent;part_roots[1]=blocks[0];part_roots[2]=blocks[2];
  if(!flat){for(unsigned p=0;p<3;++p){const auto a=1+4*p;input.masks[a][p]=input.masks[a+1][p]=input.masks[a+3][p]=2;}input.masks[1][3]=input.masks[2][3]=input.masks[3][3]=2;}
  if(ambiguity)input.masks[3][0]=3;
  A386(whole.count==27&&math::whole(whole,input).total!=none);
 }
};
inline void graph_for(graph& g,memory_budget& memory,const literal& source){old::graph_for(g,memory,source.whole,source.input);}
inline void build(rs_fold& fold,memory_budget& memory,const literal& source){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,source);error e{};rs_fold_metrics m{};A386(admitted(fold.initialize(g,{.memory=&memory},rs_normalization::input_order_left_comb,{work},m,e),e,"fresh Original fold")&&m.prepared);}A386(!raw.current());}
struct donor_owner {memory_budget memory{64*mib};rs_fold value{};};
struct fixture {
 literal source;memory_budget backing{64*mib};rs_fold carrier{};donor_owner donors[3]{};
 explicit fixture(bool neutral=false,bool disappearing=false,bool ambiguous=false):source{neutral,disappearing,ambiguous}{build(carrier,backing,source);for(unsigned p=0;p<3;++p){const literal candidate{neutral,disappearing,ambiguous,1u<<p};build(donors[p].value,donors[p].memory,candidate);}}
};
inline void plan(const rs_fold& carrier,const literal& source,rs_conditional_port_spec(&spec)[4],uint64_t(&protected_cuts)[3]){for(unsigned p=0;p<3;++p){spec[p]={cut(carrier,members(source.whole,source.part_roots[p])),rs_conditional_port_role::mandatory};protected_cuts[p]=cut(carrier,members(source.whole,source.protected_roots[p]));}spec[3]={cut(carrier,members(source.whole,source.optional_root)),rs_conditional_port_role::optional};}
inline bool initialize(rs_local_domain& owner,const fixture& source,roles& memory,rs_local_domain_metrics& out,error& e,bool rich=false){rs_conditional_port_spec spec[4]{};uint64_t protected_cuts[3]{};plan(source.carrier,source.source,spec,protected_cuts);const auto primary=cut(source.carrier,members(source.source.whole,source.source.primary_root));
 if(!rich)return owner.initialize_experiment(source.carrier,spec,4,{2,100},primary,protected_cuts,3,386,policy(),allowances(),memory.budgets(),memory.output(),out,e);
 memory_budget catalog_memory{64*mib},scratch{64*mib};rs_conditional_chart_builder language{};const rs_fold* donors[]{&source.donors[0].value,&source.donors[1].value,&source.donors[2].value};rs_conditional_chart_update_metrics prepared{};rs_part_family_limits limits{};limits.kernel=calls();if(!language.initialize(source.carrier,donors,3,spec,4,{2,100},catalog_memory,scratch,limits,prepared,e))return false;
 // Public legacy/custom admission requires WHOLE+owned-local and its own
 // bounded scalar profile. Do not copy incompatible modern preset fields.
 // This acquisition band changes no supplied PLAN or donor alternative.
 rs_locus_trajectory_limits custom{};
 custom.experiment=rs_locus_experiment_kind::legacy;
 custom.domain=rs_locus_search_domain::whole_locus;
 custom.endpoint_storage=rs_locus_endpoint_storage::owned_local;
 custom.max_loci=1;custom.whole={3,100,2};
 custom.search.starts=10;custom.search.max_sweeps=3;custom.search.perturbations=0;
 custom.search.max_keys=128;custom.search.max_donors=16;
 custom.search.local.kernel=calls();custom.search.local.max_nodes=100000;
 custom.search.local.max_moves=39601;custom.search.local.max_trials=1000000;
 custom.search.local.workers=1;custom.search.local.cut_batch=1;
 custom.search.local.factor_invariant_patterns=true;
 return owner.initialize(language,source.carrier,primary,protected_cuts,3,386,custom,allowances(),memory.budgets(),memory.output(),out,e);
}
inline rs_local_domain_metrics inspect(const rs_local_domain& x){rs_local_domain_metrics m{};error e{};A386(x.inspect(m,e));return m;}
inline rs_local_query_basis basis(const rs_local_domain& x){rs_local_query_basis b{};error e{};A386(x.query_basis(b,e));return b;}
inline void verify_observations(const rs_fold& f,const literal& source){error e{};A386(f.observations().leaf_count()==source.input.leaves&&f.observations().site_count()==sites(source.input));const auto id=f.observations().reference_identity();A386(id.size==sizeof(old::reference_identity)-1&&!::memcmp(id.data,old::reference_identity,id.size));for(unsigned leaf=0;leaf<source.input.leaves;++leaf){char name[48]{};old::name(leaf,name);const auto actual=f.name(leaf);A386(actual.size==::strlen(name)&&!::memcmp(actual.data,name,actual.size));for(uint64_t s=0;s<sites(source.input);++s){uint8_t mask{};A386(f.mask(leaf,s+1,mask,e)&&mask==source.input.masks[leaf][pattern(source.input,s)]);}}old::verify_classes(f.observations(),source.input);}
inline objective verify(const rs_fold& f,const literal& source,bool protections=true){verify_observations(f,source);const auto actual=snapshot(f);for(const auto root:source.part_roots)find(actual,members(source.whole,root));if(protections)for(const auto root:source.protected_roots){const auto at=find(actual,members(source.whole,root));A386(equal(canonical(actual,at),canonical(source.whole,root)));}const auto outside=(uint64_t{1}<<0)|(uint64_t{1}<<13);const auto a=find(actual,outside),b=find(source.whole,outside);A386(equal(canonical(actual,a),canonical(source.whole,b)));return math::whole(actual,source.input);}
inline void write_native(const char* filename,const literal& source){memory_budget memory{64*mib};{graph g{};graph_for(g,memory,source);native_save_metrics m{};error e{};A386(save_native(g,filename,memory,e,m));}A386(!memory.current());}
inline rs_local_enrichment_limits enrichment(uint64_t cap=1000,uint64_t neutral=8,uint64_t improving=8){auto out=old::limits(cap,neutral,improving);return out;}
inline void checkpoint(rs_local_domain& owner,const char* filename,roles& memory){memory_budget writer{8*mib},reload_graph{64*mib},reload_fold{64*mib},io{64*mib};rs_local_domain_persistence_metrics m{};error e{};A386(owner.checkpoint(filename,{&writer,&reload_graph,&reload_fold,&memory.scratch},io,persistence(),m,e)&&m.completed&&m.published);A386(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!io.current()&&!memory.scratch.current());}
inline void bootstrap(const char* filename,const fixture& source,bool rich=false){roles memory{};{rs_local_domain owner{};rs_local_domain_metrics m{};error e{};A386(admitted(initialize(owner,source,memory,m,e,rich),e,"Original bootstrap"));checkpoint(owner,filename,memory);owner.reset();}A386(memory.empty());}
// Deep public semantic catalogs. Numerical producer rows, hashes, source IDs
// and private storage layouts are never oracle inputs.
struct annotation {rs_conditional_annotation_kind kind{};uint64_t value{},left{},right{};};
struct context {sequence<annotation> nodes{};uint64_t mask{};};
struct partition {uint64_t mask[2]{};sequence<context> side[2]{};};
struct port {uint64_t mask{},parent{none};rs_conditional_port_role role{};sequence<partition> partitions{};};
struct catalog {sequence<port> ports{};uint64_t words{};bool words_available{};};
inline size_t port_for(const catalog& c,uint64_t mask){for(size_t p=0;p<c.ports.size();++p)if(c.ports[p].mask==mask)return p;A386(false);return 0;}
inline uint64_t annotated_members(const context& c,size_t id){A386(id<c.nodes.size());const auto& n=c.nodes[id];if(n.kind==rs_conditional_annotation_kind::logical_leaf){A386(n.value<32);return uint64_t{1}<<n.value;}if(n.kind==rs_conditional_annotation_kind::selected_reference)return n.value;A386(n.kind==rs_conditional_annotation_kind::binary&&n.left<id&&n.right<id);const auto a=annotated_members(c,size_t(n.left)),b=annotated_members(c,size_t(n.right));A386(!(a&b));return a|b;}
inline context read_context(const rs_conditional_chart_builder& owner,const catalog& catalog,uint64_t p,uint64_t part,unsigned side,uint64_t option){error e{};rs_conditional_context_metrics m{};A386(owner.inspect_context(p,part,side,option,m,e)&&m.nodes&&m.nodes<64);sequence<rs_conditional_annotation> raw(static_cast<size_t>(m.nodes));sequence<unsigned> parents(static_cast<size_t>(m.nodes)),seen(static_cast<size_t>(m.nodes));for(uint64_t n=0;n<m.nodes;++n){A386(owner.inspect_context_node(p,part,side,option,n,raw[size_t(n)],e));const auto& a=raw[size_t(n)];if(a.kind==rs_conditional_annotation_kind::binary){A386(a.left<m.nodes&&a.right<m.nodes&&a.left!=a.right);++parents[size_t(a.left)];++parents[size_t(a.right)];}else A386(a.kind==rs_conditional_annotation_kind::logical_leaf||a.kind==rs_conditional_annotation_kind::selected_reference);}
 size_t root=size_t(m.nodes);for(size_t n=0;n<parents.size();++n){A386(parents[n]<=1);if(!parents[n]){A386(root==size_t(m.nodes));root=n;}}A386(root<raw.size());context out{};uint64_t references{};const auto copy=[&](auto&& self,size_t at)->uint64_t{A386(at<raw.size()&&!seen[at]++);const auto& a=raw[at];annotation b{a.kind,0,0,0};if(a.kind==rs_conditional_annotation_kind::binary){b.left=self(self,size_t(a.left));b.right=self(self,size_t(a.right));}else if(a.kind==rs_conditional_annotation_kind::selected_reference){A386(a.value<catalog.ports.size());b.value=catalog.ports[size_t(a.value)].mask;++references;}else b.value=a.value;out.nodes.push_back(b);return out.nodes.size()-1;};copy(copy,root);for(const auto value:seen)A386(value==1);A386(references==m.child_references);out.mask=annotated_members(out,out.nodes.size()-1);return out;
}
// An annotation reference belongs to the public immediate PLAN parent. A
// context may omit an optional child; it cannot silently bypass a mandatory
// child by spelling that child's leaves into its parent context instead.
inline void validate_catalog_references(const catalog& c){for(size_t p=0;p<c.ports.size();++p)for(const auto& part:c.ports[p].partitions)for(unsigned side=0;side<2;++side)for(const auto& value:part.side[side])for(const auto& n:value.nodes)if(n.kind==rs_conditional_annotation_kind::selected_reference){const auto child=port_for(c,n.value);A386(child!=p&&c.ports[child].parent==c.ports[p].mask);}}
// Original controller packet: enlarge only this test-transport ceiling for
// the independently authored18-key roster. Mathematical enumeration is unchanged.
inline catalog capture(const rs_conditional_chart_builder& owner){catalog out{};error e{};rs_conditional_chart_metrics m{};A386(owner.inspect(m,e)&&m.owner.ready&&m.owner.ports<=32);out.ports=sequence<port>(size_t(m.owner.ports));out.words=m.active_words;out.words_available=m.active_words_available;
 for(uint64_t p=0;p<m.owner.ports;++p){rs_conditional_port_metrics pm{};A386(owner.inspect_port(p,pm,e));auto& dst=out.ports[size_t(p)];dst.role=pm.role;for(uint64_t n=0;n<pm.leaves;++n){uint64_t rank{};A386(owner.inspect_member(p,n,rank,e)&&rank<32&&!(dst.mask&(uint64_t{1}<<rank)));dst.mask|=uint64_t{1}<<rank;}dst.partitions=sequence<partition>(size_t(pm.partitions));}
 for(uint64_t p=0;p<m.owner.ports;++p){rs_conditional_port_metrics pm{};A386(owner.inspect_port(p,pm,e));auto& dst=out.ports[size_t(p)];A386(pm.parent==none||pm.parent<m.owner.ports);dst.parent=pm.parent==none?none:out.ports[size_t(pm.parent)].mask;A386(dst.parent==none||(dst.parent!=dst.mask&&(dst.parent&dst.mask)==dst.mask));for(uint64_t n=0;n<pm.partitions;++n){rs_conditional_partition_metrics part{};A386(owner.inspect_partition(p,n,part,e));auto& item=dst.partitions[size_t(n)];for(unsigned side=0;side<2;++side){for(uint64_t k=0;k<part.slot_leaves[side];++k){uint64_t rank{};A386(owner.inspect_partition_member(p,n,side,k,rank,e)&&rank<32&&!(item.mask[side]&(uint64_t{1}<<rank)));item.mask[side]|=uint64_t{1}<<rank;}A386(part.slot_contexts[side]&&part.slot_contexts[side]<128);for(uint64_t k=0;k<part.slot_contexts[side];++k){auto value=read_context(owner,out,p,n,side,k);A386(value.mask==item.mask[side]);item.side[side].push_back(static_cast<context&&>(value));}}A386(!(item.mask[0]&item.mask[1])&&(item.mask[0]|item.mask[1])==dst.mask);}}
 validate_catalog_references(out);return out;
}
inline catalog capture(const rs_local_domain& owner){error e{};const auto* language=owner.language_view(e);A386(language);return capture(*language);}
inline catalog capture(workspace& w,rs_local_domain_handle owner){catalog out{};error e{};A386(w.inspect_rs_local_domain_language_view(owner,&out,[](void* state,const rs_conditional_chart_builder& x)noexcept{*static_cast<catalog*>(state)=capture(x);},e));return out;}
inline bool same_context(const context& a,const context& b){if(a.mask!=b.mask||a.nodes.size()!=b.nodes.size())return false;for(size_t n=0;n<a.nodes.size();++n){const auto& x=a.nodes[n];const auto& y=b.nodes[n];if(x.kind!=y.kind||x.value!=y.value||x.left!=y.left||x.right!=y.right)return false;}return true;}
// Independent ordered display-language sets. Expand selected references and
// enumerate each correlated L/R product before taking the union. Equal split
// masks, row factorization and derivation multiplicity are not tree identity.
inline void unique_key(sequence<key>& to,const key& value){for(const auto& old:to)if(equal(old,value))return;to.push_back(value);}
inline key binary_key(const key& left,const key& right){key out{};A386(2+left.count+right.count<=126);out.words[out.count++]=1;out.words[out.count++]=0;for(size_t n=0;n<left.count;++n)out.words[out.count++]=left.words[n];for(size_t n=0;n<right.count;++n)out.words[out.count++]=right.words[n];return out;}
inline sequence<key> displayed_port_keys(const catalog&,size_t,unsigned=0);
inline sequence<key> displayed_context_keys(const catalog& c,const context& value,size_t at,unsigned depth){A386(depth<64&&at<value.nodes.size());const auto& n=value.nodes[at];sequence<key> out{};if(n.kind==rs_conditional_annotation_kind::logical_leaf){key leaf{};leaf.words[leaf.count++]=0;leaf.words[leaf.count++]=n.value;out.push_back(leaf);}else if(n.kind==rs_conditional_annotation_kind::selected_reference){out=displayed_port_keys(c,port_for(c,n.value),depth+1);}else{A386(n.kind==rs_conditional_annotation_kind::binary&&n.left<at&&n.right<at);const auto left=displayed_context_keys(c,value,size_t(n.left),depth+1),right=displayed_context_keys(c,value,size_t(n.right),depth+1);for(const auto& a:left)for(const auto& b:right)unique_key(out,binary_key(a,b));}return out;}
inline sequence<key> displayed_port_keys(const catalog& c,size_t p,unsigned depth){A386(depth<64&&p<c.ports.size());sequence<key> out{};for(const auto& part:c.ports[p].partitions)for(const auto& a:part.side[0])for(const auto& b:part.side[1]){A386(a.nodes.size()&&b.nodes.size());const auto left=displayed_context_keys(c,a,a.nodes.size()-1,depth+1),right=displayed_context_keys(c,b,b.nodes.size()-1,depth+1);for(const auto& x:left)for(const auto& y:right)unique_key(out,binary_key(x,y));}return out;}
inline void validate_context_sets(const catalog& c){validate_catalog_references(c);for(const auto& p:c.ports)for(const auto& part:p.partitions)for(unsigned side=0;side<2;++side)for(size_t n=0;n<part.side[side].size();++n)for(size_t k=0;k<n;++k)A386(!same_context(part.side[side][n],part.side[side][k]));}
inline void subset(const catalog& before,const catalog& after){validate_catalog_references(before);validate_catalog_references(after);for(size_t p=0;p<before.ports.size();++p){const auto q=port_for(after,before.ports[p].mask);A386(before.ports[p].role==after.ports[q].role&&before.ports[p].parent==after.ports[q].parent);const auto old=displayed_port_keys(before,p),now=displayed_port_keys(after,q);for(const auto& wanted:old){bool found{};for(const auto& actual:now)found=found||equal(wanted,actual);A386(found);}}}
inline void same(const catalog& a,const catalog& b){subset(a,b);subset(b,a);}
struct word {sequence<rs_conditional_chart_choice> rows{};};
// Public complete-choice transport is active-ordinal order. The independent
// semantic enumerator/emitter retains its own reference traversal order.
inline sequence<rs_conditional_chart_choice> public_rows(const word& word){auto rows=word.rows;for(size_t n=1;n<rows.size();++n){const auto value=rows[n];size_t at=n;while(at&&value.port<rows[at-1].port){rows[at]=rows[at-1];--at;}rows[at]=value;}for(size_t n=1;n<rows.size();++n)A386(rows[n-1].port<rows[n].port);return rows;}
inline sequence<rs_conditional_chart_choice> selectors(const catalog& c,size_t p,uint64_t cap=none){sequence<rs_conditional_chart_choice> out{};for(size_t part=0;part<c.ports[p].partitions.size();++part){const auto& q=c.ports[p].partitions[part];for(size_t left=0;left<q.side[0].size();++left)for(size_t right=0;right<q.side[1].size();++right){if(out.size()==cap)return out;out.push_back({p,part,left,right});}}return out;}
inline const rs_conditional_chart_choice& choice(const word& w,size_t p){for(const auto& x:w.rows)if(x.port==p)return x;A386(false);return w.rows[0];}
inline void references(const context& c,sequence<uint64_t>& out){for(const auto& n:c.nodes)if(n.kind==rs_conditional_annotation_kind::selected_reference)out.push_back(n.value);}
// Validate the complete semantic word, not just its displayed topology.
// Mandatory definitions are active exactly once. Optional definitions may be
// absent; if present they are selected exactly once through their active
// direct parent, with no latent or duplicate row.
inline void validate_word(const catalog& c,const word& w){sequence<unsigned> active(c.ports.size()),incoming(c.ports.size());for(size_t p=0;p<c.ports.size();++p)if(c.ports[p].parent==none)incoming[p]=1;for(const auto& selected:w.rows){A386(selected.port<c.ports.size()&&++active[size_t(selected.port)]==1);const auto p=size_t(selected.port);A386(selected.partition<c.ports[p].partitions.size());const auto& part=c.ports[p].partitions[size_t(selected.partition)];A386(selected.left<part.side[0].size()&&selected.right<part.side[1].size());for(unsigned side=0;side<2;++side){const auto& value=part.side[side][size_t(side?selected.right:selected.left)];for(const auto& n:value.nodes)if(n.kind==rs_conditional_annotation_kind::selected_reference){const auto child=port_for(c,n.value);A386(c.ports[child].parent==c.ports[p].mask&&++incoming[child]==1);}}}for(size_t p=0;p<c.ports.size();++p){A386(active[p]==incoming[p]);if(c.ports[p].role==rs_conditional_port_role::mandatory)A386(active[p]==1);else A386(c.ports[p].role==rs_conditional_port_role::optional&&active[p]<=1);}}
inline sequence<word> port_words(const catalog& c,size_t p,uint64_t cap,unsigned depth=0){A386(depth<16);sequence<word> out{};for(const auto& selected:selectors(c,p,cap)){word first{};first.rows.push_back(selected);sequence<word> partial{};partial.push_back(first);const auto& part=c.ports[p].partitions[size_t(selected.partition)];sequence<uint64_t> children{};references(part.side[0][size_t(selected.left)],children);references(part.side[1][size_t(selected.right)],children);for(const auto child:children){const auto tails=port_words(c,port_for(c,child),cap,depth+1);sequence<word> next{};for(const auto& a:partial)for(const auto& b:tails){word w=a;for(const auto& item:b.rows)w.rows.push_back(item);next.push_back(static_cast<word&&>(w));A386(next.size()<=4096);}partial=static_cast<sequence<word>&&>(next);}for(const auto& item:partial)out.push_back(item);A386(out.size()<=4096);}return out;}
inline sequence<word> words(const catalog& c,uint64_t cap=none){sequence<word> out(1);for(size_t p=0;p<c.ports.size();++p)if(c.ports[p].parent==none){const auto tails=port_words(c,p,cap);sequence<word> next{};for(const auto& a:out)for(const auto& b:tails){word w=a;for(const auto& item:b.rows)w.rows.push_back(item);next.push_back(static_cast<word&&>(w));A386(next.size()<=4096);}out=static_cast<sequence<word>&&>(next);}for(const auto& w:out)validate_word(c,w);if(cap==none&&c.words_available)A386(c.words==out.size());return out;}
inline int emit_port(tree&,const catalog&,size_t,const word&,unsigned);
inline int emit_context(tree& out,const catalog& c,const context& value,size_t id,const word& w,unsigned depth){A386(depth<64&&id<value.nodes.size());const auto& n=value.nodes[id];if(n.kind==rs_conditional_annotation_kind::logical_leaf)return int(n.value);if(n.kind==rs_conditional_annotation_kind::selected_reference)return emit_port(out,c,port_for(c,n.value),w,depth+1);return join(out,emit_context(out,c,value,size_t(n.left),w,depth+1),emit_context(out,c,value,size_t(n.right),w,depth+1));}
inline int emit_port(tree& out,const catalog& c,size_t p,const word& w,unsigned depth){A386(depth<64);const auto& selected=choice(w,p);A386(selected.partition<c.ports[p].partitions.size());const auto& part=c.ports[p].partitions[size_t(selected.partition)];A386(selected.left<part.side[0].size()&&selected.right<part.side[1].size());const auto& a=part.side[0][size_t(selected.left)];const auto& b=part.side[1][size_t(selected.right)];return join(out,emit_context(out,c,a,a.nodes.size()-1,w,depth+1),emit_context(out,c,b,b.nodes.size()-1,w,depth+1));}
inline tree emit(const catalog& c,const tree& carrier,const word& w){tree out{};out.count=out.leaves=carrier.leaves;for(unsigned leaf=0;leaf<out.leaves;++leaf)out.nodes[leaf].leaf=int(leaf);const auto copy=[&](auto&& self,int at)->int{const auto set=members(carrier,at);for(size_t p=0;p<c.ports.size();++p)if(c.ports[p].parent==none&&c.ports[p].mask==set)return emit_port(out,c,p,w,0);const auto& n=carrier.nodes[at];if(n.leaf>=0)return n.leaf;return join(out,self(self,n.left),self(self,n.right));};out.root=copy(copy,carrier.root);A386(out.count==2*out.leaves-1);return out;}
inline uint64_t local_ordinal(const catalog& c,const rs_conditional_chart_choice& x){uint64_t ordinal{};const auto& p=c.ports[size_t(x.port)];for(size_t n=0;n<p.partitions.size();++n){const auto& part=p.partitions[n];if(n==x.partition)return ordinal+x.left*part.side[1].size()+x.right;ordinal+=part.side[0].size()*part.side[1].size();}A386(false);return none;}
inline word substitute(const catalog& c,const word& current,const rs_conditional_chart_choice& replacement){word out{};const auto visit=[&](auto&& self,size_t p,unsigned depth)->void{A386(depth<16);rs_conditional_chart_choice selected{};bool found{};if(p==replacement.port){selected=replacement;found=true;}else for(const auto& old:current.rows)if(old.port==p){selected=old;found=true;break;}if(!found){const auto initial=selectors(c,p,1);A386(initial.size()==1);selected=initial[0];}out.rows.push_back(selected);const auto& part=c.ports[p].partitions[size_t(selected.partition)];sequence<uint64_t> children{};references(part.side[0][size_t(selected.left)],children);references(part.side[1][size_t(selected.right)],children);for(const auto child:children)self(self,port_for(c,child),depth+1);};for(size_t p=0;p<c.ports.size();++p)if(c.ports[p].parent==none)visit(visit,p,0);validate_word(c,out);return out;}
inline bool one_away(const catalog& c,const tree& carrier,const observations& input,const word& selected,uint64_t pool,uint64_t total){for(const auto& row:selected.rows)for(const auto& alternative:selectors(c,size_t(row.port),pool)){const auto neighbor=substitute(c,selected,alternative);if(math::whole(emit(c,carrier,neighbor),input).total<total)return false;}return true;}
struct language_values {sequence<key> keys{};sequence<objective> scores{};uint64_t relaxed{},minimum{none},words{};row root_rows[8]{};};
inline language_values verify_language(const rs_conditional_chart_builder& owner,const catalog& c,const tree& carrier,const literal& source,uint64_t pool=none){language_values out{};for(auto& r:out.root_rows)for(auto& cost:r.cost)cost=none;const auto all=words(c,pool);out.words=all.size();for(const auto& w:all){const auto expected=emit(c,carrier,w);const auto k=canonical(expected,expected.root);bool duplicate{};for(const auto& prior:out.keys)duplicate=duplicate||equal(k,prior);if(duplicate)continue;const auto truth=math::whole(expected,source.input);A386(truth.total!=none);out.keys.push_back(k);out.scores.push_back(truth);if(truth.total<out.minimum)out.minimum=truth.total;for(unsigned p=0;p<source.input.patterns;++p){const auto value=math::inside(expected,source.input,p,expected.root);for(unsigned s=0;s<4;++s)if(value.cost[s]<out.root_rows[p].cost[s])out.root_rows[p].cost[s]=value.cost[s];}memory_budget destination{64*mib},scratch{64*mib};{rs_fold displayed{};error e{};rs_conditional_chart_query_metrics m{};const auto rows=public_rows(w);A386(owner.display(rows.data(),rows.size(),displayed,{.memory=&destination},scratch,calls(),m,e)&&m.completed&&m.verified);const auto actual=verify(displayed,source);const auto actual_tree=snapshot(displayed);A386(equal(canonical(actual_tree,actual_tree.root),k)&&actual.total==truth.total&&actual.ua==truth.ua&&m.total==truth.total&&m.ua==truth.ua);}A386(!destination.current()&&!scratch.current());}
 for(unsigned p=0;p<source.input.patterns;++p){uint64_t cost=none;for(unsigned s=0;s<4;++s){const auto candidate=out.root_rows[p].cost[s]+uint64_t(s!=source.input.reference[p]);if(candidate<cost)cost=candidate;}A386(cost!=none);out.relaxed=add(out.relaxed,mul(cost,source.input.weights[p]));}for(const auto& score:out.scores)A386(out.relaxed<=score.total);return out;}
inline tree spr(const tree& source,int cut_node,int target){tree out=source;int parent[math::max_nodes]{};for(auto& p:parent)p=-1;for(unsigned n=0;n<source.count;++n)if(source.nodes[n].leaf<0){parent[source.nodes[n].left]=int(n);parent[source.nodes[n].right]=int(n);}const int bridge=parent[cut_node];A386(bridge>=0&&target!=bridge&&(members(source,cut_node)&members(source,target))==0);const auto& b=source.nodes[bridge];const int sibling=b.left==cut_node?b.right:b.left,grand=parent[bridge];const auto replace=[&](int p,int old_node,int next){if(p<0){A386(out.root==old_node);out.root=next;}else if(out.nodes[p].left==old_node)out.nodes[p].left=next;else{A386(out.nodes[p].right==old_node);out.nodes[p].right=next;}};replace(grand,bridge,sibling);int target_parent=parent[target];if(target==sibling)target_parent=grand;replace(target_parent,target,bridge);out.nodes[bridge]={cut_node,target,-1};return out;}
}
