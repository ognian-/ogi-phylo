// Independent recovery original: public cold construction, no search/BANK save.
// Shared code is only the reviewed independent acquisition adapter beside this.
#define main science367_acquisition_main
#include "acquire367.cpp"
#undef main

static bool recovered_domain(workspace& w,rs_part_bank_handle bank,
    rs_conditional_chart_builder_handle builder,const rs_fold& carrier,
    const plan& declared,const buffer<rs_conditional_port_spec>& ports,
    uint64_t completed_rng,error& e){
  rs_part_bank_stats b{};rs_conditional_chart_metrics c{};
  if(!w.inspect_rs_part_bank(bank,b,e)||!w.inspect_rs_conditional_chart_builder(builder,c,e))return false;
  if(b.donor_count!=49||!c.owner.ready||c.owner.donors!=49||c.owner.ports!=declared.ports.size()||ports.size()!=declared.ports.size())
    return reject(e,"reconstructed source/PLAN count mismatch");
  if(carrier.observations().leaf_count()!=33039||carrier.observations().site_count()!=29903||carrier.observations().class_count()!=14966)
    return reject(e,"reconstructed observation geometry mismatch");
  begin("reconstructed_domain");n("sources",b.donor_count+1);n("bank_version",b.version);
  n("bank_cursor_available",b.cursor_available);n("bank_cursor_rng",b.next_rng_state);n("bank_lineage_rounds",b.lineage_rounds);
  n("external_completed_rng",completed_rng);n("builder_version",c.owner.version);n("builder_donors",c.owner.donors);
  n("ports",c.owner.ports);n("mandatory_ports",c.mandatory_ports);n("optional_ports",c.optional_ports);
  n("partitions",c.owner.partitions);n("options",c.owner.options);n("compiled_nodes",c.owner.compiled_nodes);
  n("compiled_partitions",c.owner.compiled_partitions);n("compiled_slots",c.owner.compiled_slots);
  n("compiled_alternatives",c.owner.compiled_alternatives);n("active_words",c.active_words);n("active_words_available",c.active_words_available);
  n("domain_current_bytes",c.owner.domain_current_bytes);n("domain_peak_bytes",c.owner.domain_peak_bytes);
  n("band_min",13);n("band_max",1300);n("source_cap",64);n("option_cap",64);n("derivation_cap",100000);
  n("WORK",preparation_work);n("tile_classes",64);end();
  for(uint64_t i=0;i<c.owner.ports;++i){rs_conditional_port_metrics p{};
    if(!w.inspect_rs_conditional_chart_builder_port(builder,i,p,e))return false;
    if(p.ordinal!=i||p.carrier_cut!=ports[size_t(i)].carrier_cut||p.role!=declared.ports[size_t(i)].role||p.leaves!=declared.ports[size_t(i)].count||!matches(carrier,p.carrier_cut,declared,declared.ports[size_t(i)]))
      return reject(e,"reconstructed port differs from exact input PLAN");
    begin("reconstructed_port");n("ordinal",i);n("cut",p.carrier_cut);n("preorder",p.carrier_preorder);n("role",uint64_t(p.role));
    n("parent",p.parent);n("depth",p.depth);n("leaves",p.leaves);n("partitions",p.partitions);n("local_selectors",p.local_selectors);
    n("active_words",p.active_words);n("active_words_available",p.active_words_available);
    n("family_revision",p.family_revision);n("compiled_revision",p.compiled_revision);end();
  }
  return true;
}

static int recover_boundary(bool cold,const char* bank_file,const char* builder_file,
    const char* plan_file,const char* directory,uint64_t completed_rng){
  memory_budget main{2*GiB},instrumentation{256*MiB};int result{};
  {const auto configured=options(preparation_work,true);workspace w{main,configured};
    begin("recovery_contract");n("app",367);n("cold",cold);n("search_executed",0);n("BANK_checkpoint_executed",0);
    n("working_bytes",configured.working_bytes);n("aggregate_bytes",configured.aggregate_bytes);
    n("output_bytes",configured.output_bytes);n("controller_bytes",configured.controller_bytes);n("score_bytes",configured.score_bytes);end();
    error e{};auto run=[&]()->int{
      rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};
      if(cold){rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=8*GiB;
        resident_rs_part_bank_restore_report restored{};const auto t=clock_ns();
        if(!w.restore_rs_part_bank("bank",bank_file,cp,bank,restored,e))return bad("recovery_BANK_restore",e);
        begin("recovery_BANK_restore");n("completed",restored.completed);n("published",restored.published);
        n("work",restored.work);n("wire_bytes",restored.wire_bytes);n("mapped_bytes",restored.mapped_bytes);
        n("reserved_bytes",restored.reserved_bytes);n("elapsed_ns",clock_ns()-t);end();
        budget("restore_controller",restored.controller);budget("restore_backing",restored.backing);
        budget("restore_reload_graph",restored.reload_graph);budget("restore_query",restored.query);
        if(!restored.completed||!restored.published)return bad("incomplete_recovery_BANK_restore",e);
      }else if(!restore_pair(w,bank_file,builder_file,plan_file,bank,builder,instrumentation,e))return bad("recovery_matched_restore",e);
      rs_fold_handle carrier{};resident_rs_bank_carrier_report shared{};
      if(!w.share_rs_part_bank_carrier("recovery_owned_carrier",bank,carrier,shared,e))return bad("recovery_share_carrier",e);
      const auto* f=w.rs_fold_view(carrier,e);plan declared{instrumentation};buffer<rs_conditional_port_spec> ports{instrumentation};
      if(!f||!read_plan(plan_file,declared,e)||!resolve(*f,declared,ports,e))return bad("recovery_exact_PLAN",e);
      if(cold){rs_part_family_limits family{};family.kernel=kernel(preparation_work);
        resident_rs_conditional_builder_report built{};const auto t=clock_ns();
        if(!w.begin_rs_conditional_chart_builder("builder",bank,ports.data(),ports.size(),{13,1300},family,builder,built,e))return bad("recovery_cold_builder",e);
        begin("recovery_cold_builder");n("published",built.published);n("completed",built.update.update.completed);
        n("work",built.update.update.work);n("version",built.update.update.after.version);n("initial_donors",49);
        n("new_construction_epoch",1);n("old_builder_lineage_restored",0);n("elapsed_ns",clock_ns()-t);end();
        budget("recovery_domain",built.domain);budget("recovery_query",built.query);
        if(!built.published||!built.update.update.completed)return bad("incomplete_recovery_cold_builder",e);
      }
      if(!recovered_domain(w,bank,builder,*f,declared,ports,completed_rng,e))return bad("recovery_domain_check",e);
      char file[4096]{};const auto limits=chart_archive_limits();resident_rs_conditional_persistence_report saved{};const auto t=clock_ns();
      if(!path(file,directory,"final.builder",e)||!w.checkpoint_rs_conditional_chart_builder(builder,file,limits,saved,e))return bad("recovery_builder_checkpoint",e);
      begin("recovery_builder_checkpoint");n("completed",saved.persistence.completed);n("published",saved.persistence.published);
      n("work",saved.persistence.work);n("bytes",saved.persistence.bytes);n("max_bytes",limits.max_bytes);
      n("max_record_bytes",limits.max_record_bytes);n("elapsed_ns",clock_ns()-t);end();
      if(!saved.persistence.completed||!saved.persistence.published)return bad("incomplete_recovery_builder_checkpoint",e);
      if(!w.drop_rs_conditional_chart_builder(builder,e)||!w.retire_rs_part_bank(bank,e))return bad("recovery_retire_domains",e);
      rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=GiB;resident_rs_checkpoint_report whole{};const auto whole_start=clock_ns();
      if(!path(file,directory,"final.pb",e)||!w.rs_checkpoint(carrier,file,cp,whole,e))return bad("recovery_owned_PB_after_retirement",e);
      begin("recovery_owned_PB_after_retirement");n("verified",whole.checkpoint.verified);n("published",whole.checkpoint.published);
      n("total",whole.checkpoint.source_score.score);n("ua",whole.checkpoint.source_score.ua_score);
      n("reload_total",whole.checkpoint.reload_score.score);n("reload_ua",whole.checkpoint.reload_score.ua_score);
      n("classes",whole.checkpoint.classes);n("work",whole.checkpoint.work);n("elapsed_ns",clock_ns()-whole_start);end();
      checkpoint_details("recovery_owned_public_default",whole.checkpoint);
      if(!whole.checkpoint.verified||!whole.checkpoint.published||!whole.checkpoint.source_score.completed||!whole.checkpoint.reload_score.completed||whole.checkpoint.source_score.score!=59886||whole.checkpoint.source_score.ua_score!=2||whole.checkpoint.reload_score.score!=59886||whole.checkpoint.reload_score.ua_score!=2)
        return bad("recovery_whole_score_mismatch",(reject(e,"recovered carrier score mismatch"),e));
      if(!w.drop_rs_fold(carrier,e))return bad("recovery_retire_carrier",e);
      begin("recovery_boundary");n("sources",50);n("external_completed_rng",completed_rng);n("total",59886);n("ua",2);
      n("new_builder_construction_epoch",1);n("old_builder_lineage_restored",0);n("search_executed",0);n("BANK_checkpoint_executed",0);end();return 0;
    };result=run();
  }
  owned_budget("main",main);owned_budget("instrumentation",instrumentation);
  begin("destroyed");n("result",result);n("current_bytes",main.current()+instrumentation.current());end();
  return result||main.current()||instrumentation.current()?1:0;
}

int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);
  const bool cold=argc==6&&!strcmp(argv[1],"cold"),matched=argc==7&&!strcmp(argv[1],"match");
  uint64_t rng{};if((!cold&&!matched)||!number(argv[cold?5:6],rng)||rng!=6053433728574258341ULL)return 2;
  return recover_boundary(cold,argv[2],cold?nullptr:argv[3],argv[cold?3:4],argv[cold?4:5],rng);
}
