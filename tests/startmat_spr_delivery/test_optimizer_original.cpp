#include "fixture.hpp"
#include <ogi_phylo/radius_spr_optimizer.hpp>
#include <sys/stat.h>
namespace t=app388;using namespace ogi_phylo;
namespace {
// Literal ordinary concrete observations. Two duplicated a/c columns and one
// d/f column need distinct SPR edits: 6 -> at best4 -> attainable3. Each column
// has an absolute one-change floor, so TOTAL3 is an independent global floor.
t::model progress_case(){
 t::model m{6,3};m.finish(m.pair(m.pair(m.pair(1,2),3),m.pair(m.pair(4,5),6)));
 for(unsigned p=0;p<3;++p){m.reference[p]=m.boundary[p]=0;for(unsigned l=0;l<6;++l)m.state[l][p]=0;}
 m.state[0][0]=m.state[2][0]=m.state[0][1]=m.state[2][1]=1;m.state[3][2]=m.state[5][2]=1;
 const auto value=t::score(m);A388(value.total==6&&!value.ua);return m;
}
bool lateral(const t::model& m,unsigned source,unsigned destination,uint64_t radius=100){
 const bool possible=source<m.count&&destination<m.count&&source!=m.ua&&destination!=m.ua&&
  source!=unsigned(m.node[m.ua].child[0])&&m.node[source].active&&m.node[destination].active&&
  !t::descendant(m,int(source),int(destination))&&!t::descendant(m,int(destination),int(source));
 if(!possible)return false;const auto common=t::lca(m,source,destination);uint64_t distance{};for(int n=int(source);uint64_t(n)!=common;n=m.node[unsigned(n)].parent)++distance;for(int n=int(destination);uint64_t(n)!=common;n=m.node[unsigned(n)].parent)++distance;return distance<=radius+1;
}
struct exhaustive {uint64_t score{},ua{},source{t::none},destination{t::none},valid{},invalid{};};
exhaustive full_oracle(const t::model& m,uint64_t radius=100){
 const auto baseline=t::score(m);exhaustive out{baseline.total,baseline.ua};
 for(unsigned s=0;s<m.count;++s)for(unsigned d=0;d<m.count;++d)if(lateral(m,s,d,radius)){
  t::model candidate{};if(!t::regraft(m,s,d,candidate)){++out.invalid;continue;}++out.valid;const auto value=t::score(candidate);
  if(value.total<out.score||(value.total==out.score&&out.source!=t::none&&(s<out.source||(s==out.source&&d<out.destination)))){out.score=value.total;out.ua=value.ua;out.source=s;out.destination=d;}
 }
 return out;
}
void follow(const t::model& current,const spr_result& move,t::model& next){
 A388(move.src<current.count&&move.dst<current.count&&lateral(current,unsigned(move.src),unsigned(move.dst)));
 A388(move.old_parent==uint64_t(current.node[move.src].parent)&&move.old_destination_parent==uint64_t(current.node[move.dst].parent));
 A388(move.suppressed==(unsigned(current.node[move.src].parent)!=current.ua&&current.node[unsigned(current.node[move.src].parent)].degree==2));
 A388(t::regraft(current,move.src,move.dst,next));const auto local=current.count;A388(move.new_parent>=local&&move.new_parent<t::max_nodes);
 if(move.new_parent!=local){const auto value=next.node[local];next.node[local]={};next.node[move.new_parent]=value;next.count=unsigned(move.new_parent+1);
  for(unsigned n=0;n<next.count;++n)if(next.node[n].active){if(next.node[n].parent==int(local))next.node[n].parent=int(move.new_parent);for(unsigned c=0;c<next.node[n].degree;++c)if(next.node[n].child[c]==int(local))next.node[n].child[c]=int(move.new_parent);}
 }
}
bool name_equal(const graph& g,text_ref text,unsigned rank){char expected[48]{};t::leaf_name(rank,expected);const auto count=::strlen(expected);if(text.size!=count||text.offset>g.plan.strings||text.size>g.plan.strings-text.offset)return false;for(unsigned n=0;n<count;++n)if(g.strings[text.offset+n]!=uint8_t(expected[n]))return false;return true;}
unsigned logical_rank(const graph& g,const node& leaf,const t::model& data){
 A388(leaf.kind==node_kind::leaf);text_ref name{};if(leaf.sample_count){A388(leaf.samples_begin<g.plan.samples&&leaf.sample_count<=g.plan.samples-leaf.samples_begin);name=g.samples[leaf.samples_begin];}else {A388(leaf.compat_sample_present);name=leaf.compat_sample;}
 unsigned rank{};while(rank<data.leaves&&!name_equal(g,name,rank))++rank;A388(rank<data.leaves);return rank;
}
t::model logical_model(const graph& g,const t::model& data){
 A388(g.plan.nodes<=t::max_nodes&&g.root<g.plan.nodes);t::model out=data;out.ua=unsigned(g.root);out.count=unsigned(g.plan.nodes);for(auto& n:out.node)n={};
 for(unsigned n=0;n<out.count;++n){auto& v=out.node[n];v.active=true;if(g.nodes[n].kind==node_kind::leaf)v.leaf=int(logical_rank(g,g.nodes[n],data));A388(g.nodes[n].outgoing_count<=t::max_degree);v.degree=unsigned(g.nodes[n].outgoing_count);for(unsigned c=0;c<v.degree;++c){const auto& edge=g.edges[g.outgoing[g.nodes[n].outgoing_begin+c]];A388(edge.parent==n&&edge.child<out.count);v.child[c]=int(edge.child);out.node[unsigned(edge.child)].parent=int(n);}}
 return out;
}
void aliases(const graph& g,const t::model& data){bool seen[t::max_leaves]{};uint64_t names{};
 for(uint64_t n=0;n<g.plan.nodes;++n){const auto& leaf=g.nodes[n];if(leaf.kind!=node_kind::leaf)continue;const auto count=leaf.sample_count?leaf.sample_count:uint64_t(leaf.compat_sample_present);A388(count&&names<=data.leaves&&count<=data.leaves-names);if(leaf.sample_count)A388(leaf.samples_begin<=g.plan.samples&&count<=g.plan.samples-leaf.samples_begin);
  for(uint64_t a=0;a<count;++a){const auto name=leaf.sample_count?g.samples[leaf.samples_begin+a]:leaf.compat_sample;unsigned rank{};while(rank<data.leaves&&!name_equal(g,name,rank))++rank;A388(rank<data.leaves&&!seen[rank]);for(unsigned p=0;p<data.sites;++p)A388(t::base_at(g,leaf.genome,p,data.reference[p])==data.leaf(rank,p));seen[rank]=true;++names;}
 }A388(names==data.leaves);for(unsigned n=0;n<data.leaves;++n)A388(seen[n]);
}
void logical_observations(const graph& g,const t::model& data){
 A388(g.finalized&&g.root<g.plan.nodes&&g.reference_sequence.size==data.sites&&g.reference_sequence.offset<=g.plan.strings&&g.reference_sequence.size<=g.plan.strings-g.reference_sequence.offset);
 A388(g.reference_id.size==sizeof(t::identity)-1&&g.reference_id.offset<=g.plan.strings&&g.reference_id.size<=g.plan.strings-g.reference_id.offset);
 for(unsigned n=0;n<sizeof(t::identity)-1;++n)A388(g.strings[g.reference_id.offset+n]==uint8_t(t::identity[n]));
 for(unsigned site=0;site<data.sites;++site){A388(g.strings[g.reference_sequence.offset+site]==uint8_t("ACGT"[data.reference[site]]));A388(t::base_at(g,g.nodes[g.root].genome,site,data.reference[site])==data.boundary[site]);}
 aliases(g,data);unsigned leaves{};for(uint64_t n=0;n<g.plan.nodes;++n)leaves+=g.nodes[n].kind==node_kind::leaf;A388(leaves==data.leaves);
}
void assigned(const graph& g,const t::model& data){
 logical_observations(g,data);const auto model=logical_model(g,data);A388(data.sites<=16);uint8_t expected[t::max_nodes][16]{};
 for(unsigned p=0;p<data.sites;++p){expected[model.ua][p]=data.boundary[p];uint64_t costs[t::max_nodes][4]{};bool ready[t::max_nodes]{};t::row(model,model.node[model.ua].child[0],p,costs,ready);
  const auto visit=[&](auto&& self,int at,uint8_t parent)->void{const auto& node=model.node[unsigned(at)];uint64_t minimum=t::infinity;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]<minimum)minimum=costs[unsigned(at)][s];uint8_t chosen=4;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]==minimum){if(chosen==4)chosen=uint8_t(s);if(s==parent)chosen=parent;}A388(chosen<4);expected[unsigned(at)][p]=chosen;for(unsigned c=0;c<node.degree;++c)self(self,node.child[c],chosen);};
  visit(visit,model.node[model.ua].child[0],data.boundary[p]);
 }
 for(unsigned n=0;n<model.count;++n){const auto genome=g.nodes[n].genome;auto cursor=g.genome_storage.begin(genome);genome_entry entry{};uint64_t count{};
  for(unsigned p=0;p<data.sites;++p)if(expected[n][p]!=data.reference[p]){A388(g.genome_storage.next(cursor,entry)&&entry.position==int32_t(p+1)&&entry.base==expected[n][p]);++count;}
  A388(!g.genome_storage.next(cursor,entry)&&genome.count==count);
 }
 for(uint64_t n=0;n<g.plan.edges;++n){const auto& edge=g.edges[n];uint8_t composed[16]{};for(unsigned p=0;p<data.sites;++p)composed[p]=expected[edge.parent][p];
  for(uint64_t r=0;r<edge.mutation_count;++r){const auto& event=g.mutations[edge.mutation_begin+r];A388(event.position>0&&uint64_t(event.position)<=data.sites&&event.allele_count);const auto p=unsigned(event.position-1);A388(event.parent==expected[edge.parent][p]);if(event.has_reference)A388(event.reference==data.reference[p]);for(uint64_t a=0;a<event.allele_count;++a)A388(g.alleles[event.alleles_begin+a]==expected[edge.child][p]);composed[p]=uint8_t(g.alleles[event.alleles_begin]);}
  for(unsigned p=0;p<data.sites;++p)A388(composed[p]==expected[edge.child][p]);
 }
}
exhaustive source_oracle(const t::model& model,uint64_t source,uint64_t radius){
 const auto baseline=t::score(model);exhaustive out{baseline.total,baseline.ua};
 for(unsigned destination=0;destination<model.count;++destination)if(lateral(model,unsigned(source),destination,radius)){
  t::model candidate{};if(!t::regraft(model,source,destination,candidate)){++out.invalid;continue;}++out.valid;const auto value=t::score(candidate);
  if(value.total<out.score||(value.total==out.score&&out.source!=t::none&&destination<out.destination))out={value.total,value.ua,source,destination,out.valid,out.invalid};
 }return out;
}
struct acceptance_audit {
 t::model current{};uint64_t count{},elapsed{},radius{};bool exact_source_winner{};
 radius_spr_optimizer_accepted_event events[128]{};
 static void accepted(void* pointer,const radius_spr_optimizer_accepted_event& event)noexcept{
  auto& audit=*static_cast<acceptance_audit*>(pointer);A388(audit.count<128&&event.ordinal==audit.count+1&&event.elapsed_ns>=audit.elapsed);
  const auto before=t::score(audit.current);A388(event.before_score==before.total&&event.before_ua_score==before.ua);
  A388(lateral(audit.current,unsigned(event.move.src),unsigned(event.move.dst),audit.radius));
  if(audit.exact_source_winner){const auto winner=source_oracle(audit.current,event.move.src,audit.radius);A388(winner.source!=t::none&&event.move.dst==winner.destination&&event.score==winner.score);}
  t::model next{};follow(audit.current,event.move,next);const auto after=t::score(next);
  A388(after.total<before.total&&after.total==event.score&&after.ua==event.ua_score);
  audit.current=next;audit.elapsed=event.elapsed_ns;audit.events[audit.count++]=event;
 }
};
struct configuration {
 radius_spr_optimizer_options operation{};uint64_t score_bytes{64*t::mib};
 uint64_t aggregate_bytes{uint64_t{1}<<30};unsigned lanes{1};ogi::stop_token cancellation{};bool pre_cancel{};
 configuration(){operation.radius=100;operation.max_passes=256;operation.max_commits=128;operation.source_batch=1;operation.max_source_visits=100000;operation.max_pairs=1000000;operation.max_scan_ns=0;operation.max_publication_work=1000000000;}
};
struct result {
 bool success{};error problem{};sampling_job_status status{sampling_job_status::pending};radius_spr_optimizer_report report{};
 acceptance_audit accepted{};t::model actual{};t::objective truth{};uint64_t score_peak{},output_current{},radius{};
};
t::model initial_work_model(const working_tree& main,const graph& source,const t::model& literal){
 A388(main.source()==&source&&source.plan.nodes==literal.count&&main.node_slots()<=t::max_nodes&&main.root()<main.node_slots());
 t::model out=literal;out.ua=unsigned(main.root());out.count=unsigned(main.node_slots());for(auto& n:out.node)n={};
 uint64_t source_to_work[t::max_nodes]{};for(auto& n:source_to_work)n=t::none;unsigned active{};
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;++active;A388(actual.source_node<source.plan.nodes&&source_to_work[actual.source_node]==t::none);source_to_work[actual.source_node]=n;auto& target=out.node[n];target.active=true;target.leaf=literal.node[actual.source_node].leaf;A388(actual.kind==source.nodes[actual.source_node].kind);if(target.leaf>=0){A388(logical_rank(source,source.nodes[actual.source_node],literal)==unsigned(target.leaf));for(unsigned p=0;p<literal.sites;++p)A388(t::base_at(source,source.nodes[actual.source_node].genome,p,literal.reference[p])==literal.leaf(unsigned(target.leaf),p));}}
 A388(active==literal.count&&main.live_node_count()==literal.count&&source_to_work[literal.ua]==main.root());for(unsigned n=0;n<literal.count;++n)A388(source_to_work[n]!=t::none);
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;const auto source_node=unsigned(actual.source_node);auto& target=out.node[n];A388(actual.child_count==literal.node[source_node].degree&&actual.child_count<=t::max_degree);target.degree=unsigned(actual.child_count);bool seen[t::max_degree]{};auto edge=actual.first_child;
  for(unsigned c=0;c<target.degree;++c){A388(edge<main.edge_slots());const auto& link=main.edge_at(edge);A388(link.active&&link.parent==n&&link.child<main.node_slots()&&main.node_at(link.child).active);const auto child_source=main.node_at(link.child).source_node;unsigned slot{};while(slot<literal.node[source_node].degree&&uint64_t(literal.node[source_node].child[slot])!=child_source)++slot;A388(slot<literal.node[source_node].degree&&!seen[slot]&&source_to_work[child_source]==link.child);seen[slot]=true;target.child[c]=int(link.child);out.node[link.child].parent=int(n);edge=link.next;}
  A388(edge==spr_no_id);
 }
 t::same_topology(literal,out);const auto original=t::score(literal),actual=t::score(out);A388(original.total==actual.total&&original.ua==actual.ua);return out;
}
result run(const graph& input,const t::model& data,const configuration& options,graph& output,memory_budget& output_memory){
 A388(t::score(data).total<128);result out{};out.radius=options.operation.radius;out.accepted.radius=out.radius;out.accepted.exact_source_winner=options.operation.source_batch==1;
 memory_budget controller{32*t::mib},working{64*t::mib},score0{options.score_bytes},score1{options.score_bytes},independent{64*t::mib};
 {ogi::stop_source stop{};sampling_executor executor{};sampling_batch_options batch{.memory=&controller,.workers=options.lanes,.aggregate_owned_bytes=options.aggregate_bytes,.cancellation=options.pre_cancel?stop.get_token():options.cancellation};error e{};
  A388(executor.initialize(64,batch,e));working_tree main{};A388(main.initialize(input,t::work_options(working,input),e,{options.operation.max_commits+1}));
  out.accepted.current=initial_work_model(main,input,data);
  radius_spr_optimizer_lane lanes[2]{{&score0},{&score1}};A388(options.lanes>=1&&options.lanes<=2);
  radius_spr_optimizer_job job{};job.working=&main;job.algorithm=t::algorithm(0,2);job.algorithm.numeric_source_removal=true;job.operation=options.operation;
  job.lanes=lanes;job.lane_count=options.lanes;job.output=&output;job.output_options={.memory=&output_memory,.root_boundary=main.boundary()};
  job.accepted=acceptance_audit::accepted;job.accepted_context=&out.accepted;
  if(options.pre_cancel)stop.request_stop();out.success=executor.run_radius_spr_optimizer(job,e);out.problem=e;out.status=job.status;out.report=job.report;
  A388(!main.trial_pending()&&out.accepted.count==out.report.accepted_moves);out.actual=t::from_work(main,data);t::same_topology(out.actual,out.accepted.current);out.truth=t::score(out.actual);
  if(out.report.score_known)A388(out.report.score==out.truth.total&&out.report.ua_score==out.truth.ua);
  if(out.accepted.count){A388(out.report.score_known);const auto& last=out.accepted.events[out.accepted.count-1];A388(out.report.last_move.src==last.move.src&&out.report.last_move.dst==last.move.dst&&out.report.last_move.new_parent==last.move.new_parent);}
  working_fitch_metrics fresh{};A388(score_working_tree(main,independent,t::algorithm(3),fresh,e)&&fresh.score==out.truth.total&&fresh.ua_score==out.truth.ua);
  A388(!score0.current()&&!score1.current()&&!independent.current());out.score_peak=score0.peak()>score1.peak()?score0.peak():score1.peak();out.output_current=output_memory.current();executor.stop();
 }A388(!controller.current()&&!working.current()&&!score0.current()&&!score1.current()&&!independent.current());
 if(out.report.published){A388(output.finalized&&output.memory==&output_memory&&out.output_current);assigned(output,data);const auto whole=t::score(logical_model(output,data));A388(whole.total==out.truth.total&&whole.ua==out.truth.ua);t::same_topology(out.actual,logical_model(output,data));}
 return out;
}
void normal(const result& value){A388(value.success&&value.status==sampling_job_status::succeeded&&value.report.score_known&&value.report.published);}
void plateau(const result& value){normal(value);A388(value.report.completed&&value.report.converged&&value.report.stop==radius_spr_optimizer_stop::full_plateau&&value.report.full_passes);if(value.accepted.count)A388(value.report.full_passes>=2);const auto oracle=full_oracle(value.actual,value.radius);A388(oracle.score==value.truth.total&&oracle.source==t::none);}
void same_events(const result& a,const result& b){
 A388(a.accepted.count==b.accepted.count&&a.truth.total==b.truth.total&&a.truth.ua==b.truth.ua);t::same_topology(a.actual,b.actual);
 for(unsigned n=0;n<a.accepted.count;++n){const auto& x=a.accepted.events[n];const auto& y=b.accepted.events[n];A388(x.ordinal==y.ordinal&&x.move.src==y.move.src&&x.move.dst==y.move.dst&&x.move.new_parent==y.move.new_parent&&x.before_score==y.before_score&&x.before_ua_score==y.before_ua_score&&x.score==y.score&&x.ua_score==y.ua_score);}
}
struct terminal_record {uint64_t leaf{};int32_t position{},parent{},reference{};bool has_reference{};uint64_t alleles{};int32_t allele[4]{};};
struct terminal_payload {terminal_record rows[128]{};unsigned count{};};
terminal_payload terminal_observations(const graph& g,const t::model& data){
 terminal_payload out{};
 for(uint64_t n=0;n<g.plan.nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto rank=logical_rank(g,g.nodes[n],data);
  for(uint64_t a=0;a<g.nodes[n].incoming_count;++a){const auto& edge=g.edges[g.incoming[g.nodes[n].incoming_begin+a]];
   for(uint64_t m=0;m<edge.mutation_count;++m){const auto& event=g.mutations[edge.mutation_begin+m];A388(out.count<128&&event.allele_count<=4&&!event.chromosome.size);auto& row=out.rows[out.count++];row.leaf=rank;row.position=event.position;row.parent=event.parent;row.reference=event.reference;row.has_reference=event.has_reference;row.alleles=event.allele_count;for(uint64_t k=0;k<event.allele_count;++k)row.allele[k]=g.alleles[event.alleles_begin+k];}
  }
 }return out;
}
bool same_record(const terminal_record& a,const terminal_record& b){if(a.leaf!=b.leaf||a.position!=b.position||a.reference!=b.reference||a.has_reference!=b.has_reference||a.alleles!=b.alleles)return false;for(uint64_t k=0;k<a.alleles;++k)if(a.allele[k]!=b.allele[k])return false;return true;}
void included(const terminal_payload& original,const graph& whole,const t::model& data){
 const auto actual=terminal_observations(whole,data);
 for(unsigned leaf=0;leaf<data.leaves;++leaf){unsigned expected[128]{},observed[128]{},ec{},oc{};for(unsigned n=0;n<original.count;++n)if(original.rows[n].leaf==leaf)expected[ec++]=n;for(unsigned n=0;n<actual.count;++n)if(actual.rows[n].leaf==leaf)observed[oc++]=n;A388(oc>=ec);for(unsigned n=0;n<ec;++n)A388(same_record(original.rows[expected[n]],actual.rows[observed[oc-ec+n]]));}
}
bool same_wire_record(const terminal_record& before,const terminal_record& after,const t::model& data){
 if(same_record(before,after))return true;
 if(before.position<=0||uint64_t(before.position)>data.sites)return false;
 if(before.has_reference&&!after.has_reference&&after.reference==0&&before.reference==data.reference[unsigned(before.position-1)]){auto projected=before;projected.has_reference=false;projected.reference=0;return same_record(projected,after);}
 return false;
}
void wire_included(const terminal_payload& original,const graph& whole,const t::model& data){
 const auto actual=terminal_observations(whole,data);
 for(unsigned leaf=0;leaf<data.leaves;++leaf){unsigned expected[128]{},observed[128]{},ec{},oc{};for(unsigned n=0;n<original.count;++n)if(original.rows[n].leaf==leaf)expected[ec++]=n;for(unsigned n=0;n<actual.count;++n)if(actual.rows[n].leaf==leaf)observed[oc++]=n;A388(oc>=ec);for(unsigned n=0;n<ec;++n)A388(same_wire_record(original.rows[expected[n]],actual.rows[observed[oc-ec+n]],data));}
}
void load_owned(const char* path,memory_budget& owner,graph& output){
 static uint8_t bytes[uint64_t{1}<<20];FILE* f=::fopen(path,"rb");A388(f);const auto size=::fread(bytes,1,sizeof bytes,f);A388(size<sizeof bytes&&::feof(f)&&!::ferror(f)&&!::fclose(f));error e{};const load_options options{.memory=&owner};A388(load_native({bytes,size,0},options,output,e)&&finalize_graph(output,options,e));
}
struct clade_row {uint64_t mask{};unsigned degree{};};
unsigned identity(const t::model& model,clade_row (&rows)[t::max_nodes]){unsigned count{};for(unsigned n=0;n<model.count;++n)if(n!=model.ua&&model.node[n].active)rows[count++]={t::members(model,int(n)),model.node[n].degree};for(unsigned n=0;n<count;++n){unsigned best=n;for(unsigned q=n+1;q<count;++q)if(rows[q].mask<rows[best].mask||(rows[q].mask==rows[best].mask&&rows[q].degree<rows[best].degree))best=q;const auto old=rows[n];rows[n]=rows[best];rows[best]=old;}return count;}
void raw_input(graph& g,memory_budget& budget,const t::model& m,bool ambiguous){
 uint64_t strings=m.sites+sizeof(t::identity)-1,changes{};for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);strings+=::strlen(name);for(unsigned p=0;p<m.sites;++p)changes+=m.leaf(l,p)!=m.reference[p];}
 error e{};load_options options{.memory=&budget};A388(g.initialize({.nodes=m.count,.edges=m.count-1,.mutations=changes+2,.alleles=changes+2+uint64_t(ambiguous),.strings=strings,.samples=m.leaves},options,e));g.root=0;
 for(unsigned n=0;n<m.count;++n){g.nodes[n].source_id=388000+int64_t(n);g.nodes[n].kind=!n?node_kind::ua:m.node[n].leaf>=0?node_kind::leaf:node_kind::inner;}
 uint64_t text{};for(unsigned p=0;p<m.sites;++p)g.strings[text++]=uint8_t("ACGT"[m.reference[p]]);g.reference_sequence={0,m.sites};g.reference_id={text,sizeof(t::identity)-1};for(unsigned c=0;c<sizeof(t::identity)-1;++c)g.strings[text++]=uint8_t(t::identity[c]);
 for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);const auto size=::strlen(name);g.samples[l]={text,size};for(unsigned c=0;c<size;++c)g.strings[text++]=uint8_t(name[c]);auto& leaf=g.nodes[l+1];leaf.samples_begin=l;leaf.sample_count=1;leaf.compat_sample_present=true;leaf.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};
 for(unsigned n=0;n<m.count;++n)for(unsigned c=0;c<m.node[n].degree;++c){const auto child=unsigned(m.node[n].child[c]);auto& link=g.edges[edge];link={.source_id=3880000+int64_t(edge),.parent=n,.child=child,.clade=c,.mutation_begin=mutation,.weight=float(1+edge%7)/8};++edge;
  const auto append=[&](unsigned p,uint8_t parent,uint8_t state,bool extra){g.mutations[mutation++]={.position=int32_t(p+1),.parent=parent,.reference=m.reference[p],.has_reference=true,.alleles_begin=allele,.allele_count=1+uint64_t(extra)};g.alleles[allele++]=state;if(extra)g.alleles[allele++]=m.reference[p];++link.mutation_count;};
  if(m.node[child].leaf>=0){const auto l=unsigned(m.node[child].leaf);for(unsigned p=0;p<m.sites;++p)if(m.leaf(l,p)!=m.reference[p])append(p,m.reference[p],m.leaf(l,p),false);
   if(!l){append(0,m.reference[0],m.leaf(l,0),ambiguous);append(2,m.reference[2],m.reference[2],false);}
  }
 }
 A388(edge==m.count-1&&mutation==changes+2&&allele==changes+2+uint64_t(ambiguous)&&text==strings&&finalize_graph(g,options,e));
}
void exact_and_pruning(){
 uint64_t pruned_sources{},pruned_pairs{};
 for(unsigned kind=0;kind<4;++kind){const auto data=t::small(kind);memory_budget source{64*t::mib};
  if(kind==2){t::trace masks{};t::score(data,&masks);const auto root=unsigned(data.node[data.ua].child[0]);for(unsigned mask=1;mask<16;++mask)A388(masks.mask[root][mask-1]==mask);}
  {graph input{};t::build_graph(input,source,data);result first{};
   for(unsigned dense=0;dense<2;++dense){memory_budget owner{64*t::mib};{graph whole{};configuration cfg{};cfg.operation.event_baseline=!dense;const auto actual=run(input,data,cfg,whole,owner);plateau(actual);if(!dense)first=actual;else same_events(first,actual);pruned_sources+=actual.report.sources_pruned;pruned_pairs+=actual.report.pairs_pruned;}
    A388(!owner.current());
   }logical_observations(input,data);
  }A388(!source.current());
 }
 // Nonzero constant objective: every observed terminal is C, fixed UA is A.
 // Each column always costs exactly one, under every eligible topology.
 auto constant=t::small(2);for(unsigned p=0;p<constant.sites;++p){constant.reference[p]=constant.boundary[p]=0;for(unsigned l=0;l<constant.leaves;++l)constant.state[l][p]=1;}
 A388(t::score(constant).total==constant.sites&&t::score(constant).ua==constant.sites);
 memory_budget source{64*t::mib},owner{64*t::mib};{graph input{},whole{};t::build_graph(input,source,constant);configuration cfg{};const auto value=run(input,constant,cfg,whole,owner);plateau(value);A388(!value.accepted.count&&value.truth.total==constant.sites&&value.truth.ua==constant.sites&&value.report.sources_pruned);}
 A388(!source.current()&&!owner.current());A388(pruned_sources||pruned_pairs);
 auto anchored=t::small(0);anchored.boundary[0]=3;anchored.boundary[3]=1;
 {graph input{};memory_budget temporary{32*t::mib};
  {t::model definition{1,anchored.sites};definition.finish(1);for(unsigned p=0;p<anchored.sites;++p){definition.reference[p]=definition.boundary[p]=anchored.reference[p];definition.state[0][p]=anchored.boundary[p];}graph boundary{};t::build_graph(boundary,temporary,definition);t::build_graph(input,source,anchored,{&boundary.genome_storage,boundary.nodes[1].genome});}
  A388(!temporary.current());result exact{};
  for(unsigned dense=0;dense<2;++dense){{graph whole{};configuration cfg{};cfg.operation.event_baseline=!dense;const auto value=run(input,anchored,cfg,whole,owner);plateau(value);if(!dense)exact=value;else same_events(exact,value);}A388(!owner.current());}
 }A388(!source.current());
 ::printf("Delivery Original exhaustive/pruning source_prunes=%llu destination_prunes=%llu: no forest is a whole score\n",(unsigned long long)pruned_sources,(unsigned long long)pruned_pairs);
}
void repeated_accepts_and_reload(const char* directory){
 const auto data=progress_case();const auto best=full_oracle(data);A388(best.score==4&&best.source!=t::none);
 memory_budget source{64*t::mib},owner{64*t::mib},writer{64*t::mib};result expected{};terminal_payload original{};char path[1024]{};t::path(path,directory,"productive-owned.pb");
 {graph whole{};
  {graph input{};raw_input(input,source,data,false);original=terminal_observations(input,data);A388(original.count==8);
   configuration cfg{};cfg.operation.radius=2;cfg.operation.source_batch=64;cfg.lanes=2;expected=run(input,data,cfg,whole,owner);plateau(expected);
   A388(expected.accepted.count>=2&&expected.accepted.events[0].score==4&&expected.truth.total==3&&!expected.truth.ua&&expected.report.promotions>=expected.accepted.count&&expected.report.candidates_revalidated>=expected.accepted.count);
   A388(expected.report.candidates_rejected||expected.report.candidates_invalid||expected.report.candidates_recycled);
   included(original,whole,data);A388(whole.plan.mutations>expected.truth.total);
  }A388(!source.current());assigned(whole,data);included(original,whole,data);
  error e{};native_save_metrics saved{};A388(save_native(whole,path,writer,e,saved)&&!writer.current());
  char receipt[1024]{};t::path(receipt,directory,"productive-owned.identity");FILE* f=::fopen(receipt,"wx");A388(f);clade_row rows[t::max_nodes]{};const auto count=identity(expected.actual,rows);A388(::fprintf(f,"DeliveryOwned1 %llu %llu %u\n",(unsigned long long)expected.truth.total,(unsigned long long)expected.truth.ua,count)>0);for(unsigned n=0;n<count;++n)A388(::fprintf(f,"%llu %u\n",(unsigned long long)rows[n].mask,rows[n].degree)>0);A388(!::fclose(f));
 }A388(!owner.current());
 {graph loaded{};load_owned(path,owner,loaded);assigned(loaded,data);wire_included(original,loaded,data);const auto actual=logical_model(loaded,data);t::same_topology(expected.actual,actual);const auto value=t::score(actual);A388(value.total==expected.truth.total&&value.ua==expected.truth.ua);}
 A388(!owner.current()&&!writer.current());
 // Same productive policy with the dense/tiled preparation control.
 {graph input{},whole{};raw_input(input,source,data,false);configuration cfg{};cfg.operation.radius=2;cfg.operation.source_batch=64;cfg.operation.event_baseline=false;cfg.lanes=2;const auto control=run(input,data,cfg,whole,owner);plateau(control);same_events(expected,control);included(original,whole,data);}
 A388(!source.current()&&!owner.current());
 ::printf("Delivery Original repeated accepted=%llu TOTAL6->%llu UA%llu full_passes=%llu filtered_passes=%llu revalidated=%llu rejected=%llu recycled=%llu normal-owned-reload=1\n",(unsigned long long)expected.accepted.count,(unsigned long long)expected.truth.total,(unsigned long long)expected.truth.ua,(unsigned long long)expected.report.full_passes,(unsigned long long)expected.report.filtered_passes,(unsigned long long)expected.report.candidates_revalidated,(unsigned long long)expected.report.candidates_rejected,(unsigned long long)expected.report.candidates_recycled);
}
void limits_and_refusals(){
 const auto data=progress_case();memory_budget source{64*t::mib};
 {graph input{};t::build_graph(input,source,data);
  for(unsigned kind=0;kind<4;++kind){memory_budget owner{64*t::mib};{graph whole{};configuration cfg{};
    if(!kind)cfg.operation.max_commits=1;else if(kind==1)cfg.operation.max_passes=1;else if(kind==2)cfg.operation.max_source_visits=1;else cfg.operation.max_pairs=1;
    const auto value=run(input,data,cfg,whole,owner);normal(value);A388(!value.report.completed&&!value.report.converged);
    const auto expected=!kind?radius_spr_optimizer_stop::commit_limit:kind==1?radius_spr_optimizer_stop::pass_limit:kind==2?radius_spr_optimizer_stop::source_limit:radius_spr_optimizer_stop::pair_limit;A388(value.report.stop==expected);
    if(!kind)A388(value.accepted.count==1&&value.truth.total<t::score(data).total&&value.truth.total==value.accepted.events[0].score);
   }A388(!owner.current());
  }
  for(unsigned kind=0;kind<4;++kind){memory_budget owner{kind==1?uint64_t{1}:64*t::mib};{graph whole{};configuration cfg{};
    if(!kind)cfg.score_bytes=1;else if(kind==2)cfg.pre_cancel=true;else if(kind==3)cfg.operation.max_publication_work=1;
    const auto value=run(input,data,cfg,whole,owner);A388(!value.success&&!value.report.published);if(kind!=2)A388(value.problem.code==errc::resource_limit);else A388(!value.accepted.count&&(value.report.cancelled||value.problem.code==errc::unsupported));
    ::printf("Delivery refusal kind=%u attempted=%u private_accepts=%llu stop=%u error=%u owned_published=%u\n",kind,unsigned(value.report.attempted),(unsigned long long)value.accepted.count,unsigned(value.report.stop),unsigned(value.problem.code),unsigned(value.report.published));
   }A388(!owner.current());
  }
  for(unsigned kind=0;kind<2;++kind){memory_budget owner{64*t::mib};{graph whole{};configuration cfg{};if(!kind)cfg.operation.max_commits=0;else cfg.operation.source_batch=0;const auto value=run(input,data,cfg,whole,owner);A388(!value.success&&!value.report.published&&!value.accepted.count&&value.problem.code!=errc::none);t::same_topology(data,value.actual);}A388(!owner.current());}
  uint64_t visited{};
  {memory_budget owner{64*t::mib};{graph whole{};configuration cfg{};cfg.operation.source_batch=4;cfg.lanes=2;const auto value=run(input,data,cfg,whole,owner);plateau(value);visited=value.report.sources_visited;A388(visited>4);}A388(!owner.current());}
  {memory_budget owner{64*t::mib};{graph whole{};configuration cfg{};cfg.operation.source_batch=4;cfg.lanes=2;cfg.operation.max_source_visits=visited-1;const auto value=run(input,data,cfg,whole,owner);normal(value);A388(value.report.stop==radius_spr_optimizer_stop::source_limit&&!value.report.completed&&!value.report.converged&&value.report.sources_visited<=cfg.operation.max_source_visits&&value.accepted.count>=2);}A388(!owner.current());}
  logical_observations(input,data);
 }A388(!source.current());
 // Raw ambiguity must not silently become an ordinary concrete observation.
 {memory_budget owner{64*t::mib};{graph input{},whole{};raw_input(input,source,data,true);auto entry=data;for(unsigned l=0;l<data.leaves;++l)for(unsigned p=0;p<data.sites;++p)entry.state[l][p]=t::base_at(input,input.nodes[l+1].genome,p,data.reference[p]);configuration cfg{};const auto value=run(input,entry,cfg,whole,owner);A388(!value.success&&!value.report.published&&!value.accepted.count&&value.problem.code!=errc::none);t::same_topology(entry,value.actual);}A388(!owner.current());}
 A388(!source.current());
}
void fresh_process(const char* directory){
 const auto data=progress_case();char path[1024]{},receipt[1024]{};t::path(path,directory,"productive-owned.pb");t::path(receipt,directory,"productive-owned.identity");
 FILE* f=::fopen(receipt,"r");A388(f);char tag[32]{};unsigned long long score{},ua{};unsigned count{};clade_row expected[t::max_nodes]{};
 A388(::fscanf(f,"%31s %llu %llu %u",tag,&score,&ua,&count)==4&&!::strcmp(tag,"DeliveryOwned1")&&count&&count<t::max_nodes&&score==3&&ua==0);
 for(unsigned n=0;n<count;++n){unsigned long long mask{};A388(::fscanf(f,"%llu %u",&mask,&expected[n].degree)==2&&mask&&mask<(uint64_t{1}<<data.leaves)&&expected[n].degree<=t::max_degree);expected[n].mask=mask;}char extra{};A388(::fscanf(f," %c",&extra)==EOF&&!::ferror(f)&&!::fclose(f));
 memory_budget original_owner{64*t::mib},owner{64*t::mib};terminal_payload original{};
 {graph input{};raw_input(input,original_owner,data,false);original=terminal_observations(input,data);}A388(!original_owner.current());
 {graph loaded{};load_owned(path,owner,loaded);assigned(loaded,data);wire_included(original,loaded,data);const auto model=logical_model(loaded,data);const auto truth=t::score(model);A388(truth.total==score&&truth.ua==ua);clade_row actual[t::max_nodes]{};A388(identity(model,actual)==count);for(unsigned n=0;n<count;++n)A388(actual[n].mask==expected[n].mask&&actual[n].degree==expected[n].degree);}
 A388(!owner.current());::puts("Delivery Original new-process owned reload: original reference, full logical names/genomes/payloads and exact rooted identity PASS");
}
void graft_tail_control(const char* directory){
 const auto data=progress_case();memory_budget source{64*t::mib},owner{64*t::mib},writer{64*t::mib};terminal_payload original{};result value{};char path[1024]{},record[1024]{};
 t::path(path,directory,"graft-tail-owned.pb");t::path(record,directory,"graft-tail-owned.identity");
 {graph whole{};
  {graph input{};raw_input(input,source,data,false);original=terminal_observations(input,data);configuration cfg{};cfg.operation.radius=2;cfg.operation.source_batch=64;cfg.lanes=2;cfg.operation.new_graft_tail=true;
   value=run(input,data,cfg,whole,owner);plateau(value);const auto& r=value.report;
   A388(value.accepted.count==2&&value.accepted.events[0].score==4&&value.truth.total==3&&!value.truth.ua);
   A388(r.graft_tail_snapshots&&r.graft_tail_sources&&r.graft_tail_sources_visited&&r.graft_tail_completed);
   A388(r.graft_tail_sources_visited<=r.sources_visited&&r.graft_tail_pairs<=r.pairs_considered&&r.graft_tail_accepted_moves<=r.accepted_moves&&r.graft_tail_completed<=r.graft_tail_snapshots);
   A388(r.sources_visited<=cfg.operation.max_source_visits&&r.pairs_considered<=cfg.operation.max_pairs&&r.accepted_moves<=cfg.operation.max_commits);
   unsigned born{};for(unsigned n=0;n<value.accepted.count;++n){const auto id=value.accepted.events[n].move.new_parent;A388(id<value.accepted.current.count);if(value.accepted.current.node[id].active&&id!=value.accepted.current.ua&&id!=uint64_t(value.accepted.current.node[value.accepted.current.ua].child[0]))++born;}
   A388(born&&r.graft_tail_accepted_moves==0);included(original,whole,data);
  }A388(!source.current());assigned(whole,data);included(original,whole,data);error e{};native_save_metrics saved{};A388(save_native(whole,path,writer,e,saved)&&!writer.current());
  clade_row rows[t::max_nodes]{};const auto count=identity(value.actual,rows);FILE* file=::fopen(record,"wx");A388(file&&::fprintf(file,"GraftTailOwned1 3 0 %u\n",count)>0);for(unsigned n=0;n<count;++n)A388(::fprintf(file,"%llu %u\n",(unsigned long long)rows[n].mask,rows[n].degree)>0);A388(!::fclose(file));
 }A388(!owner.current()&&!writer.current());
 {graph loaded{};load_owned(path,owner,loaded);assigned(loaded,data);wire_included(original,loaded,data);const auto actual=logical_model(loaded,data);t::same_topology(value.actual,actual);const auto score=t::score(actual);A388(score.total==3&&!score.ua);}
 A388(!owner.current());::printf("Delivery Original graft-tail snapshots=%llu sources=%llu visited=%llu completed=%llu pairs=%llu accepted=%llu inclusive_sources=%llu inclusive_pairs=%llu TOTAL=3 UA=0\n",(unsigned long long)value.report.graft_tail_snapshots,(unsigned long long)value.report.graft_tail_sources,(unsigned long long)value.report.graft_tail_sources_visited,(unsigned long long)value.report.graft_tail_completed,(unsigned long long)value.report.graft_tail_pairs,(unsigned long long)value.report.graft_tail_accepted_moves,(unsigned long long)value.report.sources_visited,(unsigned long long)value.report.pairs_considered);
}
void graft_tail_fresh(const char* directory){
 const auto data=progress_case();memory_budget original_memory{64*t::mib},owner{64*t::mib};terminal_payload original{};{graph raw{};raw_input(raw,original_memory,data,false);original=terminal_observations(raw,data);}A388(!original_memory.current());
 char path[1024]{},record[1024]{};t::path(path,directory,"graft-tail-owned.pb");t::path(record,directory,"graft-tail-owned.identity");FILE* file=::fopen(record,"r");A388(file);char tag[32]{};unsigned long long total{},ua{};unsigned count{};clade_row expected[t::max_nodes]{};
 A388(::fscanf(file,"%31s %llu %llu %u",tag,&total,&ua,&count)==4&&!::strcmp(tag,"GraftTailOwned1")&&total==3&&!ua&&count&&count<t::max_nodes);for(unsigned n=0;n<count;++n){unsigned long long mask{};A388(::fscanf(file,"%llu %u",&mask,&expected[n].degree)==2&&mask&&mask<(uint64_t{1}<<data.leaves)&&expected[n].degree<=t::max_degree);expected[n].mask=mask;}char extra{};A388(::fscanf(file," %c",&extra)==EOF&&!::ferror(file)&&!::fclose(file));
 {graph whole{};load_owned(path,owner,whole);assigned(whole,data);wire_included(original,whole,data);const auto model=logical_model(whole,data);const auto value=t::score(model);A388(value.total==total&&value.ua==ua);clade_row actual[t::max_nodes]{};A388(identity(model,actual)==count);for(unsigned n=0;n<count;++n)A388(actual[n].mask==expected[n].mask&&actual[n].degree==expected[n].degree);}
 A388(!owner.current());::puts("Delivery Original graft-tail owned new-process reload: complete names/ref/raw-mask payload, four-state and rooted identity PASS");
}
} // namespace
int main(int argc,char** argv){A388(argc==2||argc==3);if(argc==3){A388(!::strcmp(argv[2],"fresh"));t::phase="Delivery Original normal new-process reload";fresh_process(argv[1]);t::phase="Delivery Original graft-tail new-process reload";graft_tail_fresh(argv[1]);return 0;}t::phase="Delivery Original exact source winners, full tiny oracle, sound pruning controls";exact_and_pruning();t::phase="Delivery Original multiple real accepts/current promotions/owned source retirement and reload";repeated_accepts_and_reload(argv[1]);t::phase="Delivery Original finite caps/refusal/cancel/raw concrete-profile preservation";limits_and_refusals();t::phase="Delivery Original opt-in frozen new-graft tail";graft_tail_control(argv[1]);::puts("Productive ordinary-SPR Original PASS: independent exact scoring, sustained accepts, explicit incomplete outcomes and owned whole");}
