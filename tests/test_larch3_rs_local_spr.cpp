#include "rs_local_spr_original_fixture.hpp"
#include "rs_preparation_reuse_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace f=local357;namespace p=preparation356;namespace l=ogi_phylo::larch3;
namespace {
uint64_t commands{},complete{},prefix{},owned_checks{},denials{},grammar_checks{},builder_adds{};
struct files {
  char source[768]{},donor[768]{},wrong[768]{},owned[768]{},old[768]{},coordinates[768]{};
  explicit files(const char* dir){CHECK357(snprintf(source,sizeof source,"%s/locus.pb",dir)>0);
    CHECK357(snprintf(donor,sizeof donor,"%s/outside-donor.pb",dir)>0);
    CHECK357(snprintf(wrong,sizeof wrong,"%s/wrong.pb",dir)>0);
    CHECK357(snprintf(owned,sizeof owned,"%s/owned.pb",dir)>0);CHECK357(snprintf(old,sizeof old,"%s/old.pb",dir)>0);
    CHECK357(snprintf(coordinates,sizeof coordinates,"%s/coordinates.tsv",dir)>0);}
};
f::tree outside_donor(){auto donor=f::workspace_tree();const int a=donor.nodes[11].parent,b=donor.nodes[12].parent;
  CHECK357(a>=0&&b>=0&&a!=b&&donor.nodes[unsigned(a)].right==11&&donor.nodes[unsigned(b)].left==12);
  donor.nodes[unsigned(a)].right=12;donor.nodes[unsigned(b)].left=11;donor.nodes[11].parent=b;donor.nodes[12].parent=a;
  CHECK357(f::members(donor,donor.part)==15&&f::members(donor,donor.anchor)==31);
  CHECK357(!f::same_unordered(donor,donor.root,f::workspace_tree(),f::workspace_tree().root));return donor;}
void emit(const files& q){const auto source=f::workspace_tree();const f::data data{};f::write(q.source,source,data);
  f::write(q.donor,outside_donor(),data);
  auto wrong=data;wrong.wrong_mask=true;f::write(q.wrong,source,wrong);
  memory_budget memory{128*f::mib};
  {rs_fold fold{};f::initialize(fold,memory,source,data);uint64_t ids[f::max_nodes]{};
   f::coordinates(fold,fold.root(),source,source.root,ids);FILE* output=fopen(q.coordinates,"wx");CHECK357(output);
   for(unsigned id=0;id<source.count;++id)CHECK357(fprintf(output,"%u %llu\n",id,(unsigned long long)ids[id])>0);
   CHECK357(!fclose(output));}
  CHECK357(!memory.current());}
struct answer {f::tree source{},best{};f::objective seed{},optimum{};uint64_t cut{f::none},target{f::none};f::moves legal{};};
answer expected(const rs_fold& source){answer out{};out.source=out.best=f::workspace_tree();const f::data data{};
  out.seed=out.optimum=f::score(out.source,data);out.legal=f::enumerate(out.source);CHECK357(out.legal.count==18&&out.legal.stems==4);
  uint64_t ids[f::max_nodes]{};f::coordinates(source,source.root(),out.source,out.source.root,ids);unsigned order[256]{};
  for(unsigned i=0;i<out.legal.count;++i)order[i]=i;
  for(unsigned i=0;i<out.legal.count;++i)for(unsigned j=i+1;j<out.legal.count;++j){const auto a=out.legal.rows[order[i]],b=out.legal.rows[order[j]];
    if(ids[b.cut]<ids[a.cut]||(ids[b.cut]==ids[a.cut]&&ids[b.target]<ids[a.target])){const auto swap=order[i];order[i]=order[j];order[j]=swap;}}
  for(unsigned i=0;i<out.legal.count;++i){const auto pair=out.legal.rows[order[i]];int bridge{};
    const auto moved=f::graft(out.source,f::residual(out.source,pair.cut,bridge),pair.cut,pair.target);const auto score=f::score(moved,data);
    if(score.total<out.optimum.total){out.optimum=score;out.best=moved;out.cut=ids[pair.cut];out.target=ids[pair.target];}}
  CHECK357(out.optimum.total<out.seed.total);return out;
}
uint64_t literal_cut(const f::tree& source,uint64_t bits){uint64_t result=f::none;
  for(unsigned id=0;id<source.count;++id)if(f::members(source,int(id))==bits){CHECK357(result==f::none);result=id;}CHECK357(result!=f::none);return result;}
void empty(l::workspace& w){error e{};l::workspace_snapshot r{};CHECK357(w.list_objects(r,e));
  CHECK357(!w.object_count()&&!r.graph_count&&!r.fold_count&&!r.has_part_bank&&!r.private_owned_bytes&&!r.private_reserved_bytes);}
void report(const l::resident_rs_locus_spr_report& r,const answer& oracle,bool full,uint64_t trials){
  CHECK357(r.attempted&&r.published&&r.anchor_leaves==5&&r.part_leaves==4&&!r.slot);
  CHECK357(r.context.prepared&&r.preparation.prepared&&r.preparation.nodes==7&&r.preparation.leaves==4&&r.preparation.moves==18);
  CHECK357(r.optimization.prepared&&r.optimization.retained&&r.optimization.completed==full&&r.optimization.seed_verification.completed);
  CHECK357(r.optimization.moves_scored==(full?18:trials)&&r.max_trials==trials);
  CHECK357(r.optimization.seed_verification.score==oracle.seed.total&&r.optimization.seed_verification.ua_score==oracle.seed.ua);
  const auto truth=full?oracle.optimum:oracle.seed;
  CHECK357(r.optimization.score==truth.total&&r.optimization.ua_score==truth.ua);
  CHECK357(r.optimization.improved==full&&r.optimization.retained_is_seed==!full);
  if(full)CHECK357(r.optimization.selected.cut==oracle.cut&&r.optimization.selected.target==oracle.target);
  CHECK357(r.selector_work<=r.work&&r.context_work<=r.work&&r.preparation_work<=r.work&&r.sweep_work<=r.work);
  CHECK357(r.work<=r.max_work&&r.optimization.work<=r.sweep_work);
  CHECK357(r.context_owner.current_bytes<=r.context_owner.limit_bytes&&r.owner.current_bytes<=r.owner.limit_bytes);
  CHECK357(r.scratch.current_bytes<=r.scratch.limit_bytes&&r.output.current_bytes<=r.output.limit_bytes);
}
void run(const files& q,storage_backend storage,bool full){
  f::phase="authored locus optimizer result feeds CHART_ADD and optional-port builder";
  memory_budget memory{64*f::mib};
  {l::workspace w{memory,p::options(storage)};error e{};const auto source=p::load(w,"source",q.source);
   const auto* input=w.rs_fold_view(source,e);CHECK357(input);const auto oracle=expected(*input);uint64_t ids[f::max_nodes]{};
   f::coordinates(*input,input->root(),oracle.source,oracle.source.root,ids);
   l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report started{};
   CHECK357(w.begin_rs_part_bank("bank",source,{p::text("local357-leaf-006"),2},{},l::rs_part_bank_mode::partitioned,bank,started,e));
   // Held workspace builders require at least one donor. This whole-new source
   // changes only frozen outside topology: every selected port is identical.
   const auto initial=p::load(w,"outside_donor",q.donor);const auto* donor=w.rs_fold_view(initial,e);CHECK357(donor);
   f::verify(*donor,outside_donor(),{});l::resident_rs_part_bank_chart_add_report seeded{};
   CHECK357(w.add_rs_part_bank_chart(bank,initial,22,22,{},seeded,e)&&seeded.published&&seeded.source_added&&!seeded.primary_changed);
   CHECK357(seeded.after.donor_count==1&&w.drop_rs_fold(initial,e));
   const rs_conditional_port_spec plan[]{{ids[unsigned(oracle.source.anchor)],rs_conditional_port_role::mandatory},
     {ids[unsigned(oracle.source.part)],rs_conditional_port_role::mandatory},
     {ids[literal_cut(oracle.source,3)],rs_conditional_port_role::optional},
     {ids[literal_cut(oracle.source,192)],rs_conditional_port_role::mandatory}};
   l::rs_conditional_chart_builder_handle builder{};l::resident_rs_conditional_builder_report built{};
   const bool prepared=w.begin_rs_conditional_chart_builder("builder",bank,plan,4,{2,5},{},builder,built,e);
   if(!prepared){fprintf(stderr,"local357 builder begin code=%u offset=%llu message=%s donor_count=%llu work=%llu plan=",
     unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",(unsigned long long)seeded.after.donor_count,
     (unsigned long long)built.update.update.work);
     for(const auto& port:plan){fprintf(stderr," %llu:%u",(unsigned long long)port.carrier_cut,unsigned(port.role));}
     fputc('\n',stderr);}
   CHECK357(prepared&&built.update.after_active_words_available&&built.update.after_active_words==1);
   l::rs_conditional_chart_session_handle old{};l::resident_rs_conditional_session_report old_before{};
   CHECK357(w.begin_rs_conditional_chart_search("old",builder,{},old,old_before,e));
   const uint64_t trials=full?18:0;rs_local_spr_limits limits{};limits.max_trials=trials;
   l::rs_fold_handle result{};l::resident_rs_locus_spr_report r{};
   CHECK357(w.create_rs_locus_spr("winner",source,{p::text("local357-leaf-000"),5},0,limits,result,r,e)==
     (full?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete));++commands;
   report(r,oracle,full,trials);full?++complete:++prefix;
   const auto* point=w.rs_fold_view(result,e);CHECK357(point);f::verify(*point,full?oracle.best:oracle.source,{});++owned_checks;
   l::resident_rs_part_bank_chart_add_report added{};
   CHECK357(w.add_rs_part_bank_chart(bank,result,4,4,{},added,e)&&added.completed);
   l::resident_rs_conditional_builder_report update{};
   CHECK357(w.add_rs_conditional_chart_builder(builder,result,{},update,e));
   if(full){CHECK357(added.published&&added.source_added&&!added.primary_changed&&added.append.family_reused&&added.append.context_reused);
     CHECK357(update.update.update.completed&&update.update.update.source_added&&update.update.update.after.version==update.update.update.before.version+1);++builder_adds;}
   else{CHECK357(added.whole_duplicate&&!added.published&&!added.source_added&&update.update.update.whole_duplicate);}
   l::resident_rs_conditional_session_report old_after{};CHECK357(w.inspect_rs_conditional_chart_session(old,old_after,e));
   CHECK357(old_after.progress.version==old_before.progress.version&&old_after.progress.work==old_before.progress.work&&old_after.progress.prefixes_completed==old_before.progress.prefixes_completed);
   CHECK357(w.drop_rs_fold(source,e)&&w.drop_rs_conditional_chart_builder(builder,e)&&w.retire_rs_part_bank(bank,e));
   point=w.rs_fold_view(result,e);CHECK357(point);f::verify(*point,full?oracle.best:oracle.source,{});++owned_checks;
   l::resident_rs_checkpoint_report checkpoint{};CHECK357(w.rs_checkpoint(result,q.owned,{},checkpoint,e)&&checkpoint.checkpoint.completed&&checkpoint.checkpoint.verified&&checkpoint.checkpoint.published);
   l::rs_fold_handle previous{};CHECK357(w.finish_rs_conditional_chart_session("old_point",old,previous,old_after,e));
   const auto* old_point=w.rs_fold_view(previous,e);CHECK357(old_point);f::verify(*old_point,oracle.source,{});++owned_checks;
   CHECK357(w.drop_rs_conditional_chart_session(old,e)&&w.drop_rs_fold(previous,e)&&w.drop_rs_fold(result,e));
   const auto reloaded=p::load(w,"reload",q.owned);point=w.rs_fold_view(reloaded,e);CHECK357(point);f::verify(*point,full?oracle.best:oracle.source,{});++owned_checks;
   CHECK357(w.drop_rs_fold(reloaded,e)&&!unlink(q.owned));empty(w);
  }
  CHECK357(!memory.current());
}
void negatives(const files& q){
  f::phase="named proper anchor, slot, stale source and no-publication controls";
  memory_budget memory{64*f::mib};
  {l::workspace w{memory,p::options()};error e{};const auto source=p::load(w,"source",q.source);
   for(unsigned mode=0;mode<7;++mode){auto handle=source;l::rs_part_anchor_selector anchor{p::text("local357-leaf-000"),5};uint64_t slot{};rs_local_spr_limits limits{};
     if(mode==0)anchor.descendant=p::text("absent-local357-leaf");
     if(mode==1)anchor.leaves=22;if(mode==2)slot=2;if(mode==3)++handle.generation;
     if(mode==4)limits.kernel.work.max_work=0;if(mode==5)limits.max_nodes=6;if(mode==6)limits.max_moves=17;
     l::rs_fold_handle result{};l::resident_rs_locus_spr_report r{};
     CHECK357(w.create_rs_locus_spr("forbidden",handle,anchor,slot,limits,result,r,e)==rs_local_spr_outcome::unavailable);
     CHECK357(!r.published&&!r.optimization.retained&&!result.generation);l::rs_fold_handle absent{};
     CHECK357(!w.lookup_rs_fold("forbidden",absent,e));++denials;
   }
   // Slot1 is one leaf, so it has a genuinely empty local move domain.
   l::rs_fold_handle unchanged{};l::resident_rs_locus_spr_report no_moves{};rs_local_spr_limits none{};none.max_trials=0;
   CHECK357(w.create_rs_locus_spr("leaf",source,{p::text("local357-leaf-000"),5},1,none,unchanged,no_moves,e)==rs_local_spr_outcome::complete);
   CHECK357(no_moves.published&&no_moves.part_leaves==1&&no_moves.optimization.completed&&no_moves.optimization.no_eligible&&!no_moves.optimization.moves_scored);
   const auto* point=w.rs_fold_view(unchanged,e);CHECK357(point);f::verify(*point,f::workspace_tree(),{});++owned_checks;
   CHECK357(w.drop_rs_fold(unchanged,e)&&w.drop_rs_fold(source,e));empty(w);
  }
  CHECK357(!memory.current());
}
void grammar(){
  f::phase="same authored six-argument command through workers1/4";
  const char* bad[]{"rs_locus_spr(dst,src,\"local357-leaf-000\",5,0);",
    "rs_locus_spr(dst,src,\"local357-leaf-000\",5,0,18,7,8);",
    "rs_locus_spr(dst,src,7,5,0,18);","rs_locus_spr(dst,src,\"local357-leaf-000\",5,0,1+);"};
  const char* good[]{"rs_locus_spr(dst,src,\"local357-leaf-000\",5,0,18);",
    "const leaves=2+3;const trials=3*6;rs_locus_spr(dst,src,\"local357-leaf-000\",leaves,0,trials);"};
  const unsigned workers[]{1,4};
  for(unsigned worker:workers){memory_budget memory{16*f::mib};
    {for(auto program:bad){l::command_frontend front{memory};error e{};CHECK357(front.begin(p::text(program),e)&&front.refine(worker,e)==l::parse_status::invalid);++grammar_checks;}
     for(auto program:good){l::command_frontend front{memory};error e{};CHECK357(front.begin(p::text(program),e)&&front.refine(worker,e)==l::parse_status::ready);++grammar_checks;}}
    CHECK357(!memory.current());}
}
}
int main(int argc,char** argv){
  if(argc==3&&!strcmp(argv[1],"--emit")){files q{argv[2]};emit(q);return 0;}
  CHECK357(argc==1);char directory[]="/tmp/ogi-locus357-resident-XXXXXX";CHECK357(mkdtemp(directory));files q{directory};emit(q);
  run(q,storage_backend::chain,true);run(q,storage_backend::cdra,true);run(q,storage_backend::chain,false);negatives(q);grammar();
  CHECK357(commands==3&&complete==2&&prefix==1&&builder_adds==2&&denials==7&&grammar_checks==12);
  printf("locus357 resident commands=%llu complete=%llu incomplete=%llu builder_adds=%llu whole=%llu denials=%llu grammar=%llu artifacts=%s PASS\n",
    (unsigned long long)commands,(unsigned long long)complete,(unsigned long long)prefix,(unsigned long long)builder_adds,
    (unsigned long long)owned_checks,(unsigned long long)denials,(unsigned long long)grammar_checks,directory);
}
