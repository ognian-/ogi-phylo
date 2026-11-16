#include "productive_fixture.hpp"
#include <ogi_phylo/radius_spr_optimizer.hpp>
namespace t=app388;namespace d=delivery_fixture;using namespace ogi_phylo;
namespace {
struct coherent_assignment {
 uint8_t state[t::max_nodes][16]{};
 void derive(const t::model& m){
  A388(m.sites<=16&&m.node[m.ua].degree==1);
  for(unsigned p=0;p<m.sites;++p){state[m.ua][p]=m.boundary[p];uint64_t costs[t::max_nodes][4]{};bool ready[t::max_nodes]{};t::row(m,m.node[m.ua].child[0],p,costs,ready);
   const auto visit=[&](auto&& self,int at,uint8_t parent)->void{const auto n=unsigned(at);uint64_t minimum=t::infinity;for(unsigned s=0;s<4;++s)if(costs[n][s]<minimum)minimum=costs[n][s];uint8_t chosen=4;
    for(unsigned s=0;s<4;++s)if(costs[n][s]==minimum){if(chosen==4)chosen=uint8_t(s);if(s==parent)chosen=parent;}A388(chosen<4);state[n][p]=chosen;
    if(m.node[n].leaf>=0)A388(chosen==m.leaf(unsigned(m.node[n].leaf),p));for(unsigned c=0;c<m.node[n].degree;++c)self(self,m.node[n].child[c],chosen);
   };visit(visit,m.node[m.ua].child[0],m.boundary[p]);
  }verify(m);
 }
 void verify(const t::model& m)const{
  t::objective actual{};for(unsigned p=0;p<m.sites;++p){A388(state[m.ua][p]==m.boundary[p]);for(unsigned n=0;n<m.count;++n)if(m.node[n].active&&n!=m.ua){A388(m.node[n].parent>=0);actual.total+=state[n][p]!=state[unsigned(m.node[n].parent)][p];if(m.node[n].leaf>=0)A388(state[n][p]==m.leaf(unsigned(m.node[n].leaf),p));}actual.ua+=state[unsigned(m.node[m.ua].child[0])][p]!=m.boundary[p];}
  const auto optimum=t::score(m);A388(actual.total==optimum.total&&actual.ua==optimum.ua);
 }
};
bool lateral(const t::model& m,unsigned source,unsigned destination,uint64_t radius){
 if(source>=m.count||destination>=m.count||source==m.ua||destination==m.ua||source==unsigned(m.node[m.ua].child[0])||!m.node[source].active||!m.node[destination].active||t::descendant(m,int(source),int(destination))||t::descendant(m,int(destination),int(source)))return false;
 const auto common=t::lca(m,source,destination);uint64_t distance{};for(int n=int(source);uint64_t(n)!=common;n=m.node[unsigned(n)].parent)++distance;for(int n=int(destination);uint64_t(n)!=common;n=m.node[unsigned(n)].parent)++distance;return distance<=radius+1;
}
t::objective full_oracle(const t::model& m,uint64_t radius){auto best=t::score(m);for(unsigned source=0;source<m.count;++source)for(unsigned destination=0;destination<m.count;++destination)if(lateral(m,source,destination,radius)){t::model next{};if(t::regraft(m,source,destination,next)){const auto value=t::score(next);if(value.total<best.total)best=value;}}return best;}
void splice(t::model& m,unsigned child){
 A388(child<m.count&&m.node[child].active&&child!=m.ua&&child!=unsigned(m.node[m.ua].child[0])&&m.node[child].leaf<0&&m.node[child].degree>=2&&m.node[child].parent>=0);
 const auto parent=unsigned(m.node[child].parent);auto& target=m.node[parent];const auto retired=m.node[child];A388(target.active&&target.degree&&target.degree-1+retired.degree<=t::max_degree);
 unsigned position{};while(position<target.degree&&target.child[position]!=int(child))++position;A388(position<target.degree);for(unsigned c=position+1;c<target.degree;++c)target.child[c-1]=target.child[c];--target.degree;
 for(unsigned c=0;c<retired.degree;++c){const auto grandchild=unsigned(retired.child[c]);A388(m.node[grandchild].active&&m.node[grandchild].parent==int(child));target.child[target.degree++]=int(grandchild);m.node[grandchild].parent=int(parent);}m.node[child]={};
}
struct audit {
 t::model current{};coherent_assignment witness{};bool witness_ready{},progress_after_initial{},later_after_accept{};uint64_t witness_boundary{},last_boundary{},radius{},accepted_count{},normal_count{},initial_count{},reparented{},elapsed{};
 radius_spr_optimizer_accepted_event accepted_events[32]{};radius_spr_optimizer_normalization_event normal_events[128]{};
 static void normalized(void* context,const radius_spr_optimizer_normalization_event& event)noexcept{
  auto& a=*static_cast<audit*>(context);A388(a.normal_count<128&&event.ordinal==a.normal_count+1&&event.boundary>=a.last_boundary);
  const auto before=t::score(a.current);A388(event.before_score==before.total&&event.before_ua_score==before.ua&&event.score==before.total&&event.ua_score==before.ua);
  if(!a.witness_ready||event.boundary!=a.witness_boundary){a.witness.derive(a.current);a.witness_ready=true;a.witness_boundary=event.boundary;}
  const auto child=event.retired_child;A388(child<a.current.count&&a.current.node[child].active&&a.current.node[child].parent>=0);const auto parent=unsigned(a.current.node[child].parent);
  for(unsigned p=0;p<a.current.sites;++p)A388(a.witness.state[child][p]==a.witness.state[parent][p]);
  a.reparented=t::add(a.reparented,a.current.node[child].degree);splice(a.current,unsigned(child));a.witness.verify(a.current);const auto after=t::score(a.current);A388(after.total==before.total&&after.ua==before.ua);
  if(!event.boundary){A388(!a.accepted_count);++a.initial_count;}else if(a.accepted_count)a.later_after_accept=true;
  a.last_boundary=event.boundary;a.normal_events[a.normal_count++]=event;
 }
 static void accepted(void* context,const radius_spr_optimizer_accepted_event& event)noexcept{
  auto& a=*static_cast<audit*>(context);A388(a.accepted_count<32&&event.ordinal==a.accepted_count+1&&event.elapsed_ns>=a.elapsed);const auto before=t::score(a.current);A388(event.before_score==before.total&&event.before_ua_score==before.ua);
  A388(event.move.src<a.current.count&&event.move.dst<a.current.count&&lateral(a.current,unsigned(event.move.src),unsigned(event.move.dst),a.radius));A388(event.move.old_parent==uint64_t(a.current.node[event.move.src].parent)&&event.move.old_destination_parent==uint64_t(a.current.node[event.move.dst].parent));
  A388(event.move.suppressed==(unsigned(a.current.node[event.move.src].parent)!=a.current.ua&&a.current.node[unsigned(a.current.node[event.move.src].parent)].degree==2));
  t::model next{};A388(t::regraft(a.current,event.move.src,event.move.dst,next));const auto local=a.current.count;A388(event.move.new_parent>=local&&event.move.new_parent<t::max_nodes);
  if(event.move.new_parent!=local){const auto value=next.node[local];next.node[local]={};next.node[event.move.new_parent]=value;next.count=unsigned(event.move.new_parent+1);for(unsigned n=0;n<next.count;++n)if(next.node[n].active){if(next.node[n].parent==int(local))next.node[n].parent=int(event.move.new_parent);for(unsigned c=0;c<next.node[n].degree;++c)if(next.node[n].child[c]==int(local))next.node[n].child[c]=int(event.move.new_parent);}}
  const auto after=t::score(next);A388(after.total<before.total&&after.total==event.score&&after.ua==event.ua_score);if(a.initial_count)a.progress_after_initial=true;
  a.current=next;a.witness_ready=false;a.elapsed=event.elapsed_ns;a.accepted_events[a.accepted_count++]=event;
 }
};
struct config {
 radius_spr_optimizer_options operation{};uint64_t max_nodes{};
 config(){operation.radius=2;operation.max_passes=64;operation.max_commits=32;operation.source_batch=64;operation.max_source_visits=10000;operation.max_pairs=100000;operation.max_publication_work=1000000000;operation.max_scan_ns=0;operation.normalize_zero_edges=true;}
};
struct result {bool success{};error problem{};sampling_job_status status{sampling_job_status::pending};radius_spr_optimizer_report report{};audit events{};t::model actual{};t::objective truth{};uint64_t initial_slots{},final_slots{};};
// Byte-held public MAIN-source bijection from the qualified ancestor Original.
t::model initial_work_model(const working_tree& main,const graph& source,const t::model& literal){
 A388(main.source()==&source&&source.plan.nodes==literal.count&&main.node_slots()<=t::max_nodes&&main.root()<main.node_slots());
 t::model out=literal;out.ua=unsigned(main.root());out.count=unsigned(main.node_slots());for(auto& n:out.node)n={};
 uint64_t source_to_work[t::max_nodes]{};for(auto& n:source_to_work)n=t::none;unsigned active{};
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;++active;A388(actual.source_node<source.plan.nodes&&source_to_work[actual.source_node]==t::none);source_to_work[actual.source_node]=n;auto& target=out.node[n];target.active=true;target.leaf=literal.node[actual.source_node].leaf;A388(actual.kind==source.nodes[actual.source_node].kind);if(target.leaf>=0){A388(d::logical_rank(source,source.nodes[actual.source_node],literal)==unsigned(target.leaf));for(unsigned p=0;p<literal.sites;++p)A388(t::base_at(source,source.nodes[actual.source_node].genome,p,literal.reference[p])==literal.leaf(unsigned(target.leaf),p));}}
 A388(active==literal.count&&main.live_node_count()==literal.count&&source_to_work[literal.ua]==main.root());for(unsigned n=0;n<literal.count;++n)A388(source_to_work[n]!=t::none);
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;const auto source_node=unsigned(actual.source_node);auto& target=out.node[n];A388(actual.child_count==literal.node[source_node].degree&&actual.child_count<=t::max_degree);target.degree=unsigned(actual.child_count);bool seen[t::max_degree]{};auto edge=actual.first_child;
  for(unsigned c=0;c<target.degree;++c){A388(edge<main.edge_slots());const auto& link=main.edge_at(edge);A388(link.active&&link.parent==n&&link.child<main.node_slots()&&main.node_at(link.child).active);const auto child_source=main.node_at(link.child).source_node;unsigned slot{};while(slot<literal.node[source_node].degree&&uint64_t(literal.node[source_node].child[slot])!=child_source)++slot;A388(slot<literal.node[source_node].degree&&!seen[slot]&&source_to_work[child_source]==link.child);seen[slot]=true;target.child[c]=int(link.child);out.node[link.child].parent=int(n);edge=link.next;}
  A388(edge==spr_no_id);
 }
 t::same_topology(literal,out);const auto original=t::score(literal),actual=t::score(out);A388(original.total==actual.total&&original.ua==actual.ua);return out;
}
result run(const graph& source,const t::model& literal,const config& options,graph& output,memory_budget& owner){
 result out{};out.events.radius=options.operation.radius;memory_budget controller{32*t::mib},working{64*t::mib},lane_score{64*t::mib},independent{64*t::mib};
 {sampling_executor executor{};sampling_batch_options batch{.memory=&controller,.workers=1,.aggregate_owned_bytes=uint64_t{1}<<30};error e{};A388(executor.initialize(64,batch,e));working_tree main{};auto loading=t::work_options(working,source);if(options.max_nodes)loading.max_nodes=options.max_nodes;
  A388(main.initialize(source,loading,e,{options.operation.max_commits}));out.initial_slots=main.node_slots();out.events.current=initial_work_model(main,source,literal);radius_spr_optimizer_lane lane{&lane_score};radius_spr_optimizer_job job{};job.working=&main;job.algorithm=t::algorithm(0,2);job.algorithm.numeric_source_removal=true;job.operation=options.operation;job.lanes=&lane;job.lane_count=1;job.output=&output;job.output_options={.memory=&owner,.root_boundary=main.boundary()};job.accepted=audit::accepted;job.normalized=audit::normalized;job.accepted_context=&out.events;
  out.success=executor.run_radius_spr_optimizer(job,e);out.problem=e;out.status=job.status;out.report=job.report;out.final_slots=main.node_slots();
  A388(!main.trial_pending()&&out.report.accepted_moves==out.events.accepted_count&&out.report.normalization_contractions==out.events.normal_count&&out.report.normalization_initial_contractions==out.events.initial_count);
  A388(out.events.initial_count<=out.events.normal_count&&out.report.normalization_completed<=out.report.normalization_attempts&&out.events.last_boundary<=out.report.passes_started);
  A388(out.report.sources_visited<=options.operation.max_source_visits&&out.report.pairs_considered<=options.operation.max_pairs&&out.report.accepted_moves<=options.operation.max_commits&&t::add(out.report.normalization_work,out.report.materialization_work)<=options.operation.max_publication_work);
  if(options.max_nodes)A388(main.node_slots()<=options.max_nodes);out.actual=t::from_work(main,literal);t::same_topology(out.actual,out.events.current);out.truth=t::score(out.actual);
  if(out.report.score_known){const auto initial=t::score(literal);A388(out.report.initial_score==initial.total&&out.report.initial_ua_score==initial.ua&&out.report.score==out.truth.total&&out.report.ua_score==out.truth.ua);}if(out.events.accepted_count)A388(out.report.score_known);
  working_fitch_metrics fresh{};A388(score_working_tree(main,independent,t::algorithm(3),fresh,e)&&fresh.score==out.truth.total&&fresh.ua_score==out.truth.ua);A388(!independent.current()&&!lane_score.current());executor.stop();
 }A388(!controller.current()&&!working.current()&&!lane_score.current()&&!independent.current());
 if(out.report.published){A388(output.finalized&&output.memory==&owner&&owner.current());d::assigned(output,literal);const auto actual=d::logical_model(output,literal);t::same_topology(actual,out.actual);const auto truth=t::score(actual);A388(truth.total==out.truth.total&&truth.ua==out.truth.ua);}
 if(!options.operation.normalize_zero_edges)A388(!out.events.normal_count&&!out.report.normalization_attempts&&!out.report.normalization_completed&&!out.report.normalization_work&&!out.report.normalization_contractions&&!out.report.normalization_reprepares);
 return out;
}
void normal(const result& r){A388(r.success&&r.status==sampling_job_status::succeeded&&r.report.score_known&&r.report.published);}
void plateau(const result& r,const config& c){normal(r);A388(r.report.completed&&r.report.converged&&r.report.stop==radius_spr_optimizer_stop::full_plateau&&r.report.full_passes);const auto best=full_oracle(r.actual,c.operation.radius);A388(best.total==r.truth.total);}
void progress(const result& r){A388(r.events.initial_count&&r.events.normal_count>r.events.initial_count&&r.events.later_after_accept&&r.events.progress_after_initial&&r.events.accepted_count>=2&&r.report.promotions>=r.events.accepted_count&&r.report.normalization_reprepares&&r.report.normalization_work&&r.report.materialization_work&&r.truth.total==3&&!r.truth.ua);}
void controls_and_limits(){
 t::phase="Normalization Original coherent zero witness/pass and exact-slot caps";const auto data=d::progress_case();A388(full_oracle(data,2).total==4);memory_budget source{64*t::mib},owner{64*t::mib};
 {graph input{};t::build_graph(input,source,data);result reference{};
  {graph whole{};config c{};c.operation.normalize_zero_edges=false;const auto r=run(input,data,c,whole,owner);plateau(r,c);A388(r.truth.total==3&&!r.truth.ua&&r.events.accepted_count>=2);}A388(!owner.current());
  {graph whole{};config c{};reference=run(input,data,c,whole,owner);plateau(reference,c);progress(reference);}A388(!owner.current());
  for(unsigned kind=0;kind<2;++kind){{graph whole{};config c{};if(!kind){c.operation.max_commits=1;c.max_nodes=t::add(reference.initial_slots,c.operation.max_commits);}else c.operation.max_passes=1;
    const auto r=run(input,data,c,whole,owner);normal(r);A388(!r.report.completed&&!r.report.converged&&r.events.initial_count&&r.events.progress_after_initial);
    if(!kind){A388(r.report.stop==radius_spr_optimizer_stop::commit_limit&&r.events.accepted_count==1&&r.truth.total==4&&r.initial_slots==reference.initial_slots&&r.final_slots<=c.max_nodes);}else {A388(r.report.stop==radius_spr_optimizer_stop::pass_limit&&r.truth.total==3&&r.events.normal_count>r.events.initial_count&&r.events.later_after_accept);}
   }A388(!owner.current());}
  const auto normalization=reference.report.normalization_work,materialization=reference.report.materialization_work;A388(normalization&&materialization);const auto combined=t::add(normalization,materialization),one_phase=normalization>materialization?normalization:materialization;A388(one_phase<combined);
  for(unsigned kind=0;kind<2;++kind){{graph whole{};config c{};c.operation.max_publication_work=kind?one_phase:1;const auto r=run(input,data,c,whole,owner);::printf("Normalization work refusal kind=%u cap=%llu success=%u stop=%u error=%u contractions=%llu accepts=%llu normalization_work=%llu materialization_work=%llu\n",kind,(unsigned long long)c.operation.max_publication_work,unsigned(r.success),unsigned(r.report.stop),unsigned(r.problem.code),(unsigned long long)r.events.normal_count,(unsigned long long)r.events.accepted_count,(unsigned long long)r.report.normalization_work,(unsigned long long)r.report.materialization_work);A388(!r.success&&!r.report.published&&r.problem.code==errc::resource_limit&&r.report.stop==radius_spr_optimizer_stop::resource_limit);if(kind)A388(r.report.normalization_work&&r.events.normal_count);else A388(!r.events.accepted_count);}
   A388(!owner.current());}
  ::printf("Normalization Original actual initial=%llu total_contractions=%llu accepted=%llu normalization_work=%llu materialization_work=%llu initial_physical_slots=%llu\n",(unsigned long long)reference.events.initial_count,(unsigned long long)reference.events.normal_count,(unsigned long long)reference.events.accepted_count,(unsigned long long)normalization,(unsigned long long)materialization,(unsigned long long)reference.initial_slots);
  d::logical_observations(input,data);
 }A388(!source.current());
 ::puts("Normalization Original: independent coherent per-boundary witness, actual initial+later contractions and later SPR progress, truthful capped stops, exact physical-slot budget and shared trace/publication work refusal");
}
void nonempty_ua(){
 t::phase="Normalization Original nonempty fixed-UA owner after boundary/source retirement";auto data=d::progress_case();data.sites=4;data.reference[3]=0;data.boundary[3]=1;for(unsigned l=0;l<data.leaves;++l)data.state[l][3]=2;A388(t::score(data).total==7&&t::score(data).ua==1);
 memory_budget boundary_owner{64*t::mib},source{64*t::mib},owner{64*t::mib};d::terminal_payload original{};
 {graph whole{};{graph input{};
   {t::model boundary{1,data.sites};boundary.finish(1);for(unsigned p=0;p<data.sites;++p){boundary.reference[p]=boundary.boundary[p]=data.reference[p];boundary.state[0][p]=data.boundary[p];}graph donor{};t::build_graph(donor,boundary_owner,boundary);A388(donor.nodes[1].genome.count);t::build_graph(input,source,data,{&donor.genome_storage,donor.nodes[1].genome});}
   A388(!boundary_owner.current()&&input.nodes[input.root].genome.count);d::logical_observations(input,data);original=d::terminal_observations(input,data);config c{};const auto r=run(input,data,c,whole,owner);plateau(r,c);A388(r.events.initial_count&&r.events.normal_count>r.events.initial_count&&r.events.later_after_accept&&r.events.progress_after_initial&&r.events.accepted_count>=2&&r.truth.total==4&&r.truth.ua==1);d::included(original,whole,data);
  }A388(!source.current());A388(whole.nodes[whole.root].genome.count);d::assigned(whole,data);d::included(original,whole,data);A388(t::score(d::logical_model(whole,data)).total==4&&t::score(d::logical_model(whole,data)).ua==1);
 }A388(!owner.current()&&!boundary_owner.current());
}
void owned(const char* directory){
 t::phase="Normalization Original owned output/source retirement/normal reload";const auto data=d::progress_case();memory_budget source{64*t::mib},owner{64*t::mib},writer{64*t::mib};d::terminal_payload original{};result expected{};char path[1024]{},receipt[1024]{};t::path(path,directory,"normalized-owned.pb");t::path(receipt,directory,"normalized-owned.identity");
 {graph whole{};{graph input{};d::raw_input(input,source,data,false);original=d::terminal_observations(input,data);A388(original.count==8);config c{};expected=run(input,data,c,whole,owner);plateau(expected,c);progress(expected);d::included(original,whole,data);}
  A388(!source.current());d::assigned(whole,data);d::included(original,whole,data);error e{};native_save_metrics saved{};A388(save_native(whole,path,writer,e,saved)&&!writer.current());d::clade_row rows[t::max_nodes]{};const auto count=d::identity(expected.actual,rows);FILE* f=::fopen(receipt,"wx");A388(f&&::fprintf(f,"NormalizedOwned1 3 0 %u\n",count)>0);for(unsigned n=0;n<count;++n)A388(::fprintf(f,"%llu %u\n",(unsigned long long)rows[n].mask,rows[n].degree)>0);A388(!::fclose(f));
 }A388(!owner.current()&&!writer.current());
 {graph loaded{};d::load_owned(path,owner,loaded);d::assigned(loaded,data);d::wire_included(original,loaded,data);const auto actual=d::logical_model(loaded,data);t::same_topology(actual,expected.actual);A388(t::score(actual).total==3&&!t::score(actual).ua);}A388(!owner.current());
}
void fresh(const char* directory){
 t::phase="Normalization Original separate normal reload/exact logical identity";const auto data=d::progress_case();char path[1024]{},receipt[1024]{};t::path(path,directory,"normalized-owned.pb");t::path(receipt,directory,"normalized-owned.identity");FILE* f=::fopen(receipt,"r");A388(f);char tag[32]{};unsigned long long total{},ua{};unsigned count{};d::clade_row expected[t::max_nodes]{};A388(::fscanf(f,"%31s %llu %llu %u",tag,&total,&ua,&count)==4&&!::strcmp(tag,"NormalizedOwned1")&&total==3&&ua==0&&count&&count<t::max_nodes);
 for(unsigned n=0;n<count;++n){unsigned long long mask{};A388(::fscanf(f,"%llu %u",&mask,&expected[n].degree)==2&&mask&&mask<(uint64_t{1}<<data.leaves)&&expected[n].degree<=t::max_degree);expected[n].mask=mask;}char extra{};A388(::fscanf(f," %c",&extra)==EOF&&!::ferror(f)&&!::fclose(f));memory_budget source{64*t::mib},owner{64*t::mib};d::terminal_payload original{};
 {graph input{};d::raw_input(input,source,data,false);original=d::terminal_observations(input,data);}A388(!source.current());
 {graph loaded{};d::load_owned(path,owner,loaded);d::assigned(loaded,data);d::wire_included(original,loaded,data);const auto model=d::logical_model(loaded,data);const auto value=t::score(model);A388(value.total==total&&value.ua==ua);d::clade_row actual[t::max_nodes]{};A388(d::identity(model,actual)==count);for(unsigned n=0;n<count;++n)A388(actual[n].mask==expected[n].mask&&actual[n].degree==expected[n].degree);}A388(!owner.current());
 ::puts("Normalization Original fresh owned reload: original reference/full names/literal leaf observations, exact normalized clade+degree identity and independent TOTAL3 UA0");
}
} // namespace
int main(int argc,char** argv){A388(argc==2||(argc==3&&!::strcmp(argv[2],"fresh")));if(argc==3)fresh(argv[1]);else {controls_and_limits();nonempty_ua();owned(argv[1]);}return 0;}
