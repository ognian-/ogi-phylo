#include "staging_fixture.hpp"
namespace s=staging372;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
uint64_t cuts{},committed_partial{},short_prefix{},cancelled_prefix{};
struct source_info {uint64_t primary{};s::objective score{};s::topology original{};};
source_info write_source(const char* file){const auto literal=s::old::make_tree(101,2);const s::data input{};memory_budget raw{64*s::mib},backing{128*s::mib};
 {graph g{};s::graph_for(g,raw,literal,input);error e{};S372(save_native(g,file,raw,e));}S372(!raw.current());source_info result{};
 {input_source source{};graph g{};rs_fold f{};error e{};rs_fold_metrics m{};const load_options options{.memory=&raw,.max_nodes=100000,.max_edges=400000};
  S372(source.open(file,{},raw,e)&&load_native(source.view(),options,g,e)&&finalize_graph(g,options,e));S372(f.initialize_checkpoint(g,{.memory=&backing},rs_normalization::explicit_binary,{s::work},m,e)&&m.prepared);
  result.primary=s::geometry(f);S372(result.primary==s::old::cut(f,s::old::members(literal,literal.primary))&&result.primary!=f.root());result.score=s::direct(f,input);s::whole(f,input,result.score.total,result.score.ua);result.original=s::shape(f);
 }S372(!raw.current()&&!backing.current());return result;
}
rs_local_domain_metrics inspect(workspace& ws,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};S372(ws.inspect_rs_local_domain(h,r,e));return r.domain;}
rs_local_domain_handle begin(workspace& ws,const char* file,const source_info& source,uint64_t cap){const rs_conditional_port_spec plan[]{{source.primary,rs_conditional_port_role::mandatory}};rs_local_domain_handle h{};resident_rs_local_domain_report r{};error e{};
 const bool ok=ws.begin_rs_local_experiment("staging_owner",file,plan,1,{101,300},source.primary,19,s::old::policy(1),{cap,113,s::work,227},h,r,e);if(!ok)fprintf(stderr,"App372 staging workspace begin err=%u offset=%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");S372(ok&&r.published);const auto initial=inspect(ws,h);s::previous::empty(initial.attempt);S372(initial.score==source.score.total&&initial.ua==source.score.ua);
 rs_locus_trajectory_limits p{};rs_local_experiment_geometry geometry{};S372(ws.inspect_rs_local_domain_policy(h,p,geometry,e)&&p.experiment==rs_locus_experiment_kind::moderate&&p.max_loci==1&&p.search.starts==10&&p.search.max_sweeps==3&&p.search.perturbations==16&&p.search.local.cut_batch==8);return h;
}
void members(workspace& ws,rs_local_domain_handle h){error e{};for(uint64_t i=0;i<101;++i){uint64_t leaf=__UINT64_MAX__;S372(ws.inspect_rs_local_domain_locus_member(h,0,i,leaf,e)&&leaf==i);}}
rs_fold_handle finish(workspace& ws,rs_local_domain_handle h,const char* name){error e{};rs_fold_handle f{};resident_rs_local_domain_report r{};S372(ws.finish_rs_local_domain(name,h,f,r,e));return f;}
void rollback(workspace& ws,rs_local_domain_handle h,const source_info& source,const rs_local_domain_metrics& before,const rs_local_domain_metrics& after){s::previous::canonical(before,after,false);S372(!after.attempt.committed&&!after.published);error e{};rs_local_locus_metrics missing{};S372(!ws.inspect_rs_local_domain_locus(h,before.loci,missing,e));const auto held=finish(ws,h,"staging_old");const auto* f=ws.rs_fold_view(held,e);S372(f);s::same_shape(source.original,*f);s::whole(*f,{},before.score,before.ua);S372(ws.drop_rs_fold(held,e));}
void retain(workspace& ws,rs_local_domain_handle h,const rs_local_domain_metrics& after,const char* directory){char file[1024]{};s::previous::path(file,directory,"staging.workspace.archive");resident_rs_local_persistence_report saved{};error e{};
 S372(ws.checkpoint_rs_local_domain(h,file,s::previous::persistence(),saved,e)&&saved.persistence.completed&&saved.persistence.published&&saved.persistence.carrier.verified&&saved.persistence.carrier.reload_score.completed);s::previous::same_attempt(after.attempt,saved.persistence.domain.attempt);
 archive372::bytes bytes;bytes.read(file);const auto frame=s::read_archive(bytes,after.moves);S372((frame.version==2||frame.version==3)&&frame.epoch_words==37&&frame.epoch[30]==1);
 const auto held=finish(ws,h,"staging_held");S372(ws.drop_rs_local_domain(h,e));uint64_t extra{};rs_local_domain_handle fresh{};resident_rs_local_persistence_report loaded{};
 S372(ws.restore_rs_local_domain("staging_restored",file,s::previous::persistence(),extra,fresh,loaded,e)&&loaded.persistence.completed&&loaded.persistence.restored);const auto restored=inspect(ws,fresh);s::restored(saved.persistence.domain,restored);s::previous::empty(loaded.persistence.domain.attempt);members(ws,fresh);
 rs_local_locus_metrics history{};S372(ws.inspect_rs_local_domain_locus(fresh,0,history,e)&&history.committed&&history.member_count==101&&history.moves==after.moves&&history.starts==after.starts);
 const auto reloaded=finish(ws,fresh,"staging_reloaded");S372(ws.drop_rs_local_domain(fresh,e));const auto* one=ws.rs_fold_view(held,e);const auto* two=ws.rs_fold_view(reloaded,e);S372(one&&two);s::whole(*one,{},after.score,after.ua);s::whole(*two,{},after.score,after.ua);
 workspace_snapshot inventory{};S372(ws.list_objects(inventory,e)&&!inventory.has_local_domain&&inventory.fold_count==2);S372(ws.drop_rs_fold(held,e)&&ws.drop_rs_fold(reloaded,e));archive372::bytes unchanged;unchanged.read(file);S372(bytes.size==unchanged.size&&!memcmp(bytes.data,unchanged.data,size_t(bytes.size))&&unlink(file)==0);
}
struct baseline {uint64_t initial_work{},call_work{};};
baseline control(const char* file,const source_info& source){memory_budget main{256*s::mib};baseline result{};
 {workspace ws{main,s::old::workspace_options()};const auto h=begin(ws,file,source,s::work);const auto before=inspect(ws,h);resident_rs_local_domain_report out{};error e{};ws.advance_rs_local_domain(h,1,out,e);const auto after=inspect(ws,h);s::previous::closed(before,out.domain,after);rs_local_locus_metrics row{};S372(ws.inspect_rs_local_domain_locus(h,0,row,e));s::row(before,out.domain,row,{});S372(s::useful(before,after,row)&&row.search.starts_finished);members(ws,h);
  const auto held=finish(ws,h,"staging_control_whole");S372(ws.drop_rs_local_domain(h,e));const auto* f=ws.rs_fold_view(held,e);S372(f);s::whole(*f,{},after.score,after.ua);S372(ws.drop_rs_fold(held,e));result={before.allowances.work_spent,out.domain.work};
 }S372(!main.current()&&result.call_work);return result;
}
void partial_prefix(const char* file,const source_info& source,const baseline& high,const char* directory){bool found{};
 for(unsigned numerator:s::fractions){memory_budget main{256*s::mib};
  {workspace ws{main,s::old::workspace_options()};const auto h=begin(ws,file,source,s::lower_cap(high.initial_work,high.call_work,numerator));const auto before=inspect(ws,h);resident_rs_local_domain_report out{};error e{};ws.advance_rs_local_domain(h,1,out,e);const auto after=inspect(ws,h);s::previous::closed(before,out.domain,after);++cuts;
   if(out.domain.attempt.committed){rs_local_locus_metrics row{};S372(ws.inspect_rs_local_domain_locus(h,0,row,e));s::row(before,out.domain,row,{});members(ws,h);workspace_snapshot inventory{};S372(ws.list_objects(inventory,e)&&inventory.has_local_domain);s::previous::same_attempt(after.attempt,inventory.local_domain.domain.attempt);
    const auto checked=finish(ws,h,"staging_checked");const auto* check=ws.rs_fold_view(checked,e);S372(check);s::whole(*check,{},after.score,after.ua);S372(ws.drop_rs_fold(checked,e));
    if(s::partial(row)&&s::useful(before,after,row)){S372(row.search.stop!=rs_local_spr_search_stop::none);++committed_partial;found=true;retain(ws,h,after,directory);}else S372(ws.drop_rs_local_domain(h,e));
   }else{rollback(ws,h,source,before,out.domain);S372(ws.drop_rs_local_domain(h,e));}
  }S372(!main.current());if(found)break;
 }
 S372(found&&committed_partial);
}
void failures(const char* file,const source_info& source,const baseline& high){
 for(unsigned mode=0;mode<2;++mode){memory_budget main{256*s::mib};
  {workspace ws{main,s::old::workspace_options()};const auto h=begin(ws,file,source,mode==0?high.initial_work+1:s::work);const auto before=inspect(ws,h);resident_rs_local_domain_report out{};error e{};ogi::stop_source stop{};if(mode==1)S372(stop.request_stop());ws.advance_rs_local_domain(h,1,out,e,stop.get_token());const auto after=inspect(ws,h);s::previous::closed(before,out.domain,after);rollback(ws,h,source,before,out.domain);if(mode==0){S372(!after.attempt.search_returned&&!after.attempt.starts_finished);++short_prefix;}else{S372(out.domain.cancelled&&out.domain.attempt.cancelled);++cancelled_prefix;}S372(ws.drop_rs_local_domain(h,e));
  }S372(!main.current());
 }
 S372(short_prefix&&cancelled_prefix);
}
}
int main(int argc,char** argv){S372(argc==2);char file[1024]{};s::previous::path(file,argv[1],"staging.workspace.pb");s::phase="explicit actual checkpoint PRIMARY and literal science";const auto source=write_source(file);s::phase="workspace fresh high-work mixed control";const auto high=control(file,source);s::phase="workspace finite WORK cuts require published partial alternative";partial_prefix(file,source,high,argv[1]);s::phase="workspace short and cancelled prefixes";failures(file,source,high);S372(unlink(file)==0);
 printf("App372 ORIGINAL staging/workspace PASS cuts=%llu committed_partial=%llu short=%llu cancelled=%llu\n",(unsigned long long)cuts,(unsigned long long)committed_partial,(unsigned long long)short_prefix,(unsigned long long)cancelled_prefix);
}
