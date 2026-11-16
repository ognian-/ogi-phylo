#include "productive_fixture.hpp"
#include <ogi_phylo/radius_spr_optimizer.hpp>
namespace t=app388;namespace d=delivery_fixture;using namespace ogi_phylo;
namespace {
// The only new edit-domain premise is Root's public physical-B contract.
// Everything numerical below is the closed independent four-state tree DP.
t::model ancestor_case(bool weighted=false){
 t::model m{5,weighted?6u:1u};m.finish(m.pair(m.pair(m.pair(m.pair(1,2),3),4),5));
 const uint8_t outside[]{0,0,2,1,3,2},inside[]{1,1,3,1,0,2},reference[]{0,0,2,0,1,3};
 for(unsigned p=0;p<m.sites;++p){m.reference[p]=m.boundary[p]=reference[p];for(unsigned l=0;l<5;++l)m.state[l][p]=(l==0||l==4)?outside[p]:inside[p];}
 const auto value=t::score(m);A388(value.total==(weighted?11u:2u)&&value.ua==(weighted?3u:0u));return m;
}
t::model nonbinary_case(){
 t::model m{5,1};const int children[]{1,2,3,4};m.finish(m.pair(m.join(children,4),5));m.reference[0]=m.boundary[0]=0;m.state[0][0]=m.state[4][0]=0;m.state[1][0]=m.state[2][0]=m.state[3][0]=1;
 A388(t::score(m).total==2&&!t::score(m).ua);return m;
}
bool proper_source(const t::model& m,unsigned source){return source<m.count&&m.node[source].active&&source!=m.ua&&source!=unsigned(m.node[m.ua].child[0]);}
bool ancestor_destination(const t::model& m,unsigned source,unsigned destination,uint64_t radius){
 if(!proper_source(m,source)||destination>=m.count||!m.node[destination].active||destination==m.ua||destination==unsigned(m.node[m.ua].child[0])||destination==source)return false;
 const auto parent=m.node[source].parent;if(parent<0)return false;
 if(m.node[unsigned(parent)].degree==2&&destination==unsigned(parent))return false;
 uint64_t distance{};for(int at=parent;at>=0;at=m.node[unsigned(at)].parent){++distance;if(unsigned(at)==destination)return distance<=radius;}
 return false;
}
bool lateral_destination(const t::model& m,unsigned source,unsigned destination,uint64_t radius){
 if(!proper_source(m,source)||destination>=m.count||!m.node[destination].active||destination==m.ua||destination==unsigned(m.node[m.ua].child[0])||
    t::descendant(m,int(source),int(destination))||t::descendant(m,int(destination),int(source)))return false;
 const auto common=t::lca(m,source,destination);uint64_t distance{};for(int at=int(source);uint64_t(at)!=common;at=m.node[unsigned(at)].parent)++distance;for(int at=int(destination);uint64_t(at)!=common;at=m.node[unsigned(at)].parent)++distance;
 return distance<=radius+1;
}
bool allowed(const t::model& m,unsigned source,unsigned destination,uint64_t radius,bool ancestors){return lateral_destination(m,source,destination,radius)||(ancestors&&ancestor_destination(m,source,destination,radius));}
struct optimum {uint64_t total{},ua{},source{t::none},destination{t::none},valid{},invalid{};};
optimum source_oracle(const t::model& m,uint64_t source,uint64_t radius,bool ancestors){
 const auto before=t::score(m);optimum out{before.total,before.ua};
 for(unsigned destination=0;destination<m.count;++destination)if(allowed(m,unsigned(source),destination,radius,ancestors)){
  t::model next{};if(!t::regraft(m,source,destination,next)){++out.invalid;continue;}++out.valid;const auto after=t::score(next);
  if(after.total<out.total||(after.total==out.total&&out.source!=t::none&&destination<out.destination)){out.total=after.total;out.ua=after.ua;out.source=source;out.destination=destination;}
 }return out;
}
optimum full_oracle(const t::model& m,uint64_t radius,bool ancestors){
 const auto before=t::score(m);optimum out{before.total,before.ua};
 for(unsigned source=0;source<m.count;++source){const auto best=source_oracle(m,source,radius,ancestors);out.valid=t::add(out.valid,best.valid);out.invalid=t::add(out.invalid,best.invalid);
  if(best.total<out.total||(best.total==out.total&&out.source!=t::none&&best.source!=t::none&&(best.source<out.source||(best.source==out.source&&best.destination<out.destination)))){out.total=best.total;out.ua=best.ua;out.source=best.source;out.destination=best.destination;}
 }return out;
}
void literal_domain(){
 const auto m=ancestor_case();A388(m.count==10&&m.node[1].parent==6&&m.node[6].parent==7&&m.node[7].parent==8&&m.node[8].parent==9);
 A388(ancestor_destination(m,1,8,3)&&!ancestor_destination(m,1,8,2));
 A388(!allowed(m,1,0,100,true)&&!allowed(m,1,9,100,true)&&!allowed(m,1,6,100,true)&&!allowed(m,1,1,100,true));
 A388(!allowed(m,8,1,100,true)&&!allowed(m,6,2,100,true));
 A388(!lateral_destination(m,1,5,3)&&lateral_destination(m,1,5,4));
 const auto lateral=full_oracle(m,3,false),combined=full_oracle(m,3,true),near=full_oracle(m,2,true);
 A388(lateral.total==2&&lateral.source==t::none&&combined.total==1&&combined.ua==0&&combined.source==1&&combined.destination==8&&near.total==2&&near.source==t::none);
 t::model up{},side{};A388(t::regraft(m,1,8,up)&&t::regraft(m,1,5,side));A388(t::score(up).total==1&&t::score(side).total==1);
 const auto tied=source_oracle(m,1,4,true);A388(tied.total==1&&tied.destination==5); // Literal SOURCE IDs only; runtime oracle rebases below.
 const auto poly=nonbinary_case();const auto parent=unsigned(poly.node[1].parent);A388(parent==6&&poly.node[parent].degree==4&&ancestor_destination(poly,1,parent,1));A388(full_oracle(poly,1,false).total==2&&full_oracle(poly,1,false).source==t::none&&full_oracle(poly,1,true).total==1);
 t::model folded{};A388(t::regraft(poly,1,parent,folded)&&t::score(folded).total==1&&!t::score(folded).ua);
 const auto weighted=ancestor_case(true);A388(full_oracle(weighted,3,false).total==11&&full_oracle(weighted,3,true).total==7&&full_oracle(weighted,3,true).ua==3);
}
struct audit {
 t::model current{};uint64_t radius{},count{},ancestor_count{},elapsed{};bool ancestors{},source_winner{};
 radius_spr_optimizer_accepted_event events[32]{};
 static void accepted(void* context,const radius_spr_optimizer_accepted_event& event)noexcept{
  auto& a=*static_cast<audit*>(context);A388(a.count<32&&event.ordinal==a.count+1&&event.elapsed_ns>=a.elapsed);
  const auto before=t::score(a.current);A388(event.before_score==before.total&&event.before_ua_score==before.ua);
  A388(event.move.src<a.current.count&&event.move.dst<a.current.count&&allowed(a.current,unsigned(event.move.src),unsigned(event.move.dst),a.radius,a.ancestors));
  const bool is_ancestor=ancestor_destination(a.current,unsigned(event.move.src),unsigned(event.move.dst),a.radius);A388(!is_ancestor||a.ancestors);
  if(a.source_winner){const auto best=source_oracle(a.current,event.move.src,a.radius,a.ancestors);A388(best.source!=t::none&&best.destination==event.move.dst&&best.total==event.score&&best.ua==event.ua_score);}
  A388(event.move.old_parent==uint64_t(a.current.node[event.move.src].parent)&&event.move.old_destination_parent==uint64_t(a.current.node[event.move.dst].parent));
  A388(event.move.suppressed==(unsigned(a.current.node[event.move.src].parent)!=a.current.ua&&a.current.node[unsigned(a.current.node[event.move.src].parent)].degree==2));
  t::model next{};A388(t::regraft(a.current,event.move.src,event.move.dst,next));const auto local=a.current.count;A388(event.move.new_parent>=local&&event.move.new_parent<t::max_nodes);
  if(event.move.new_parent!=local){const auto value=next.node[local];next.node[local]={};next.node[event.move.new_parent]=value;next.count=unsigned(event.move.new_parent+1);for(unsigned n=0;n<next.count;++n)if(next.node[n].active){if(next.node[n].parent==int(local))next.node[n].parent=int(event.move.new_parent);for(unsigned c=0;c<next.node[n].degree;++c)if(next.node[n].child[c]==int(local))next.node[n].child[c]=int(event.move.new_parent);}}
  const auto after=t::score(next);A388(after.total<before.total&&after.total==event.score&&after.ua==event.ua_score);
  a.current=next;a.ancestor_count+=is_ancestor;a.elapsed=event.elapsed_ns;a.events[a.count++]=event;
 }
};
struct config {
 radius_spr_optimizer_options operation{};uint64_t score_bytes{64*t::mib};bool pre_cancel{};
 config(){operation.radius=3;operation.max_passes=64;operation.max_commits=32;operation.source_batch=1;operation.max_source_visits=10000;operation.max_pairs=100000;operation.max_publication_work=1000000000;operation.max_scan_ns=0;operation.include_ancestors=true;}
};
struct result {bool success{};error problem{};sampling_job_status status{sampling_job_status::pending};radius_spr_optimizer_report report{};audit events{};t::model actual{};t::objective truth{};};
// Captured public MAIN source/edge bijection: no initial WORK==SOURCE promise.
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
 result out{};out.events.radius=options.operation.radius;out.events.ancestors=options.operation.include_ancestors;out.events.source_winner=options.operation.source_batch==1;
 memory_budget controller{32*t::mib},working{64*t::mib},lane_score{options.score_bytes},independent{64*t::mib};
 {ogi::stop_source stop{};sampling_executor executor{};sampling_batch_options batch{.memory=&controller,.workers=1,.aggregate_owned_bytes=uint64_t{1}<<30,.cancellation=stop.get_token()};error e{};A388(executor.initialize(64,batch,e));
  working_tree main{};A388(main.initialize(source,t::work_options(working,source),e,{options.operation.max_commits+1}));out.events.current=initial_work_model(main,source,literal);
  radius_spr_optimizer_lane lane{&lane_score};radius_spr_optimizer_job job{};job.working=&main;job.algorithm=t::algorithm(0,2);job.algorithm.numeric_source_removal=true;job.operation=options.operation;job.lanes=&lane;job.lane_count=1;job.output=&output;job.output_options={.memory=&owner,.root_boundary=main.boundary()};job.accepted=audit::accepted;job.accepted_context=&out.events;
  if(options.pre_cancel)stop.request_stop();out.success=executor.run_radius_spr_optimizer(job,e);out.problem=e;out.status=job.status;out.report=job.report;
  A388(!main.trial_pending()&&out.report.accepted_moves==out.events.count&&out.report.ancestor_accepted_moves==out.events.ancestor_count&&out.report.ancestor_revalidated>=out.events.ancestor_count);
  if(!options.operation.include_ancestors)A388(!out.report.ancestor_revalidated&&!out.report.ancestor_accepted_moves);
  A388(out.report.sources_visited<=options.operation.max_source_visits&&out.report.pairs_considered<=options.operation.max_pairs&&out.report.accepted_moves<=options.operation.max_commits);
  out.actual=t::from_work(main,literal);t::same_topology(out.actual,out.events.current);out.truth=t::score(out.actual);
  if(out.report.score_known)A388(out.report.score==out.truth.total&&out.report.ua_score==out.truth.ua);
  if(out.events.count){A388(out.report.score_known);const auto& last=out.events.events[out.events.count-1];A388(out.report.last_move.src==last.move.src&&out.report.last_move.dst==last.move.dst&&out.report.last_move.new_parent==last.move.new_parent);}
  working_fitch_metrics fresh{};A388(score_working_tree(main,independent,t::algorithm(3),fresh,e)&&fresh.score==out.truth.total&&fresh.ua_score==out.truth.ua);A388(!independent.current()&&!lane_score.current());executor.stop();
 }A388(!controller.current()&&!working.current()&&!independent.current()&&!lane_score.current());
 if(out.report.published){A388(output.finalized&&output.memory==&owner&&owner.current());d::assigned(output,literal);const auto actual=d::logical_model(output,literal);t::same_topology(actual,out.actual);const auto truth=t::score(actual);A388(truth.total==out.truth.total&&truth.ua==out.truth.ua);}
 return out;
}
void normal(const result& r){A388(r.success&&r.status==sampling_job_status::succeeded&&r.report.score_known&&r.report.published);}
void plateau(const result& r,const config& c){normal(r);A388(r.report.completed&&r.report.converged&&r.report.stop==radius_spr_optimizer_stop::full_plateau&&r.report.full_passes);const auto best=full_oracle(r.actual,c.operation.radius,c.operation.include_ancestors);A388(best.total==r.truth.total&&best.source==t::none);}
void same_events(const result& a,const result& b){A388(a.events.count==b.events.count&&a.events.ancestor_count==b.events.ancestor_count&&a.truth.total==b.truth.total&&a.truth.ua==b.truth.ua);t::same_topology(a.actual,b.actual);for(unsigned n=0;n<a.events.count;++n){const auto& x=a.events.events[n];const auto& y=b.events.events[n];A388(x.move.src==y.move.src&&x.move.dst==y.move.dst&&x.move.new_parent==y.move.new_parent&&x.before_score==y.before_score&&x.before_ua_score==y.before_ua_score&&x.score==y.score&&x.ua_score==y.ua_score);}}
void domains_and_controls(){
 t::phase="Ancestor Original literal radius/source/destination fences";literal_domain();
 memory_budget source{64*t::mib},owner{64*t::mib};
 const auto data=ancestor_case();{graph input{};t::build_graph(input,source,data);result expected{};
  for(unsigned mode=0;mode<4;++mode){{graph whole{};config c{};if(mode==0)c.operation.include_ancestors=false;else if(mode==1)c.operation.radius=2;else if(mode==3)c.operation.event_baseline=false;
    const auto r=run(input,data,c,whole,owner);plateau(r,c);if(mode<2)A388(!r.events.count&&r.truth.total==2&&!r.truth.ua);else {A388(r.events.count==1&&r.events.ancestor_count==1&&r.truth.total==1&&!r.truth.ua&&r.report.ancestor_revalidated&&r.report.promotions);if(mode==2)expected=r;else same_events(expected,r);}
   }A388(!owner.current());}
  // Source a has a tied lateral/ancestor score1 at r4. Runtime IDs choose the
  // tie through the callback's complete per-source oracle, never literal IDs.
  {graph whole{};config c{};c.operation.radius=4;const auto r=run(input,data,c,whole,owner);plateau(r,c);A388(r.events.count==1&&r.truth.total==1&&!r.truth.ua);}A388(!owner.current());
 }A388(!source.current());
 for(unsigned mode=0;mode<2;++mode){const auto data=mode?ancestor_case(true):nonbinary_case();{graph input{},whole{};t::build_graph(input,source,data);config c{};if(!mode)c.operation.radius=1;const auto r=run(input,data,c,whole,owner);plateau(r,c);A388(r.events.count==1&&r.truth.total==(mode?7u:1u)&&r.truth.ua==(mode?3u:0u));A388(r.events.ancestor_count==1);}A388(!source.current()&&!owner.current());}
 ::puts("Ancestor Original: radius2 refusal/radius3 ancestor gain, lateralOFF/dense control, tied destinations, nonbinary parent and weighted full-UA oracle");
}
void stops(){
 t::phase="Ancestor Original caps/resource/no private-publication confusion";const auto data=ancestor_case();memory_budget source{64*t::mib};
 {graph input{};t::build_graph(input,source,data);
  for(unsigned kind=0;kind<3;++kind){memory_budget owner{64*t::mib};{graph whole{};config c{};if(!kind)c.operation.max_commits=1;else if(kind==1)c.operation.max_source_visits=1;else c.operation.max_pairs=1;
    const auto r=run(input,data,c,whole,owner);normal(r);A388(!r.report.completed&&!r.report.converged);const auto expected=!kind?radius_spr_optimizer_stop::commit_limit:kind==1?radius_spr_optimizer_stop::source_limit:radius_spr_optimizer_stop::pair_limit;A388(r.report.stop==expected);if(!kind)A388(r.events.count==1&&r.events.ancestor_count==1&&r.truth.total==1&&!r.truth.ua);
   }A388(!owner.current());}
  for(unsigned kind=0;kind<3;++kind){memory_budget owner{kind==1?uint64_t{1}:64*t::mib};{graph whole{};config c{};if(!kind)c.score_bytes=1;else if(kind==2)c.pre_cancel=true;
    const auto r=run(input,data,c,whole,owner);A388(!r.success&&!r.report.published&&r.problem.code!=errc::none);if(kind!=2)A388(r.problem.code==errc::resource_limit);if(!kind||kind==2){A388(!r.events.count);t::same_topology(data,r.actual);A388(r.truth.total==2&&!r.truth.ua);}else if(r.events.count)A388(r.events.count==1&&r.events.ancestor_count==1&&r.truth.total==1);
   }A388(!owner.current());}
  d::logical_observations(input,data);
 }A388(!source.current());
}
void owned(const char* directory){
 t::phase="Ancestor Original owned publication/source retirement/normal reload";const auto data=ancestor_case();memory_budget source{64*t::mib},owner{64*t::mib},writer{64*t::mib};result expected{};d::terminal_payload original{};char path[1024]{},receipt[1024]{};t::path(path,directory,"ancestor-owned.pb");t::path(receipt,directory,"ancestor-owned.identity");
 {graph whole{};{graph input{};t::build_graph(input,source,data);original=d::terminal_observations(input,data);A388(original.count==3);config c{};expected=run(input,data,c,whole,owner);plateau(expected,c);A388(expected.events.count==1&&expected.events.ancestor_count==1&&expected.truth.total==1&&!expected.truth.ua);d::included(original,whole,data);}
  A388(!source.current());d::assigned(whole,data);d::included(original,whole,data);error e{};native_save_metrics saved{};A388(save_native(whole,path,writer,e,saved)&&!writer.current());
  d::clade_row rows[t::max_nodes]{};const auto count=d::identity(expected.actual,rows);FILE* f=::fopen(receipt,"wx");A388(f&&::fprintf(f,"AncestorOwned1 1 0 %u\n",count)>0);for(unsigned n=0;n<count;++n)A388(::fprintf(f,"%llu %u\n",(unsigned long long)rows[n].mask,rows[n].degree)>0);A388(!::fclose(f));
 }A388(!owner.current()&&!writer.current());
 {graph loaded{};d::load_owned(path,owner,loaded);d::assigned(loaded,data);d::wire_included(original,loaded,data);const auto actual=d::logical_model(loaded,data);t::same_topology(actual,expected.actual);A388(t::score(actual).total==1&&!t::score(actual).ua);}A388(!owner.current());
}
void fresh(const char* directory){
 t::phase="Ancestor Original separate normal reload/exact identity";const auto data=ancestor_case();char path[1024]{},receipt[1024]{};t::path(path,directory,"ancestor-owned.pb");t::path(receipt,directory,"ancestor-owned.identity");
 FILE* f=::fopen(receipt,"r");A388(f);char tag[32]{};unsigned long long total{},ua{};unsigned count{};d::clade_row expected[t::max_nodes]{};A388(::fscanf(f,"%31s %llu %llu %u",tag,&total,&ua,&count)==4&&!::strcmp(tag,"AncestorOwned1")&&total==1&&ua==0&&count&&count<t::max_nodes);
 for(unsigned n=0;n<count;++n){unsigned long long mask{};A388(::fscanf(f,"%llu %u",&mask,&expected[n].degree)==2&&mask&&mask<(uint64_t{1}<<data.leaves)&&expected[n].degree<=t::max_degree);expected[n].mask=mask;}char extra{};A388(::fscanf(f," %c",&extra)==EOF&&!::ferror(f)&&!::fclose(f));
 memory_budget source{64*t::mib},owner{64*t::mib};d::terminal_payload original{};{graph input{};t::build_graph(input,source,data);original=d::terminal_observations(input,data);}A388(!source.current());
 {graph loaded{};d::load_owned(path,owner,loaded);d::assigned(loaded,data);d::wire_included(original,loaded,data);const auto actual=d::logical_model(loaded,data);const auto value=t::score(actual);A388(value.total==total&&value.ua==ua);d::clade_row rows[t::max_nodes]{};A388(d::identity(actual,rows)==count);for(unsigned n=0;n<count;++n)A388(rows[n].mask==expected[n].mask&&rows[n].degree==expected[n].degree);}A388(!owner.current());
 ::puts("Ancestor Original fresh owned reload: exact rooted degree/clades, complete names/reference/genomes and literal TOTAL1 UA0");
}
} // namespace
int main(int argc,char** argv){A388(argc==2||(argc==3&&!::strcmp(argv[2],"fresh")));if(argc==3)fresh(argv[1]);else {domains_and_controls();stops();owned(argv[1]);}return 0;}
