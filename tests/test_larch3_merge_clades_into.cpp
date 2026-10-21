// Reuse reviewed tiny scientific definitions, never the old campaign runner.
#define main single_clade_runner_not_invoked
#include "test_larch3_merge_clade.cpp"
#undef main

namespace {
using into_request = larch3::resident_clade_merge_request;
using into_report = larch3::resident_clade_merge_into_report;

// Independent canonical role/arc membership counts. Snapshot graphs omit
// multiplicity; native owners expose it through otherwise opaque local IDs.
struct occurrence_oracle {
  union_oracle science{};
  uint64_t nodes[128]{}, edges[256]{};
  bool add(const tiny& value) {
    if (!science.add(value)) return false;
    role local[64]{}; uint64_t map[64]{};
    if (!roles(value, local)) return false;
    for (uint64_t n=0;n<value.nodes;++n) {
      uint64_t id{};
      while (id<science.count && !equal_role(science.nodes[id],local[n])) ++id;
      if (id==science.count) return false;
      map[n]=id; ++nodes[id];
    }
    for (uint64_t e=0;e<value.edges;++e) {
      const auto& input=value.links[e]; uint64_t id{};
      while (id<science.edges && (science.arcs[id].parent!=map[input.parent] ||
             science.arcs[id].child!=map[input.child])) ++id;
      if (id==science.edges) return false;
      ++edges[id];
    }
    return true;
  }
  bool matches(const merge_dag& owner) const {
    if (owner.node_count()!=science.count || owner.edge_count()!=science.edges) return false;
    bool used_nodes[128]{},used_edges[256]{}; uint64_t node_sum{},edge_sum{};
    for (uint64_t n=0;n<owner.node_count();++n) {
      const auto& actual=owner.node_at(n); uint64_t id{};
      while (id<science.count && (used_nodes[id] || science.nodes[id].kind!=actual.kind ||
             nodes[id]!=actual.source_count)) ++id;
      if (id==science.count) return false;
      used_nodes[id]=true; node_sum+=actual.source_count;
    }
    for (uint64_t e=0;e<owner.edge_count();++e) {
      const auto& actual=owner.edge_at(e); uint64_t id{};
      while (id<science.edges && (used_edges[id] || edges[id]!=actual.source_count ||
             larch3_test::float_bits(science.arcs[id].weight)!=larch3_test::float_bits(actual.weight))) ++id;
      if (id==science.edges) return false;
      used_edges[id]=true; edge_sum+=actual.source_count;
    }
    return node_sum==science.source_nodes && edge_sum==science.source_edges;
  }
};

// Turn our literal identity/partition union into an input DAG, independently
// of merge_dag, anchored_source and the resident bridge. The BASE really has
// alternatives, not a tree wearing a merged_result label.
bool literal_union(const union_oracle& input,tiny& output) {
  if (input.count>64 || input.edges>128) return false;
  output={}; output.nodes=input.count; output.edges=input.edges;
  for (uint64_t n=0;n<input.count;++n) {
    const auto& role=input.nodes[n]; output.kinds[n]=role.kind; output.names[n]=role.name;
    for (unsigned p=0;p<3;++p) output.bases[n][p]=role.bases[p];
  }
  for (uint64_t e=0;e<input.edges;++e) {
    const auto& arc=input.arcs[e]; const auto& from=input.nodes[arc.parent];
    uint64_t clade{};
    while (clade<from.count && from.parts[clade]!=input.nodes[arc.child].leaves) ++clade;
    if (clade==from.count) return false;
    output.links[e]={arc.parent,arc.child,clade,arc.weight};
  }
  return true;
}

bool generate_base(const char* source_path,const char* path) {
  auto options=larch3_test::options(storage_backend::chain,1);
  memory_budget raw_memory{32*mib},sample_memory{32*mib},output_memory{32*mib};
  graph raw{},sample{},output{}; error err{}; tree_sampler sampler{}; sampling_metrics metrics{};
  if (!read(source_path,raw,raw_memory,options,err) ||
      !sampler.initialize(raw,load(raw_memory,options),err) ||
      !sampler.sample(1979,12,sample,load(sample_memory,options),metrics,err)) return false;
  tiny original{},alternative{},combined{};
  if (!concrete(sample,original)) return false;
  alternative=original;
  // A new internal genome on a site untouched by the SPR input creates an
  // independent alternative, preserving every terminal genome and name.
  alternative.bases[2][2]=2;
  original.links[0].weight=0.0f; alternative.links[0].weight=0.0f;
  original.links[original.edges-1].weight=-3.5f;
  alternative.links[alternative.edges-1].weight=-3.5f;
  union_oracle oracle{};
  return oracle.add(original) && oracle.add(alternative) && literal_union(oracle,combined) &&
         combined.nodes>sample.nodes.size() && combined.edges>sample.edges.size() &&
         emit(combined,output,load(output_memory,options),err) && save_native(output,path,output_memory,err);
}

bool generate_other_universe(const char* path) {
  memory_budget memory{32*mib}; graph source{},output{}; error err{};
  const load_options options{.memory=&memory}; tiny value{};
  if (!fs::fixture(source,options,err) || !concrete(source,value)) return false;
  value.names[9]=5; // Valid, unique L5 replaces L4: a different complete universe.
  return emit(value,output,options,err) && save_native(output,path,memory,err);
}

struct into_sparse_stamp {
  uint64_t count{},index{},sizes[64]{}; genome_entry entries[64][3]{};
  bool capture(const graph& source) {
    if (source.nodes.size()>64) return false;
    count=source.nodes.size(); index=source.genome_storage.index_bytes();
    for (uint64_t n=0;n<count;++n) {
      auto cursor=source.genome_storage.begin(source.nodes[n].genome); genome_entry item{};
      while (source.genome_storage.next(cursor,item)) {
        if (sizes[n]==3) return false;
        entries[n][sizes[n]++]=item;
      }
    }
    return true;
  }
  bool unchanged(const graph& source) const {
    if (count!=source.nodes.size() || index!=source.genome_storage.index_bytes()) return false;
    for (uint64_t n=0;n<count;++n) {
      auto cursor=source.genome_storage.begin(source.nodes[n].genome); genome_entry item{}; uint64_t at{};
      while (source.genome_storage.next(cursor,item)) {
        if (at==sizes[n] || entries[n][at].position!=item.position || entries[n][at].base!=item.base) return false;
        ++at;
      }
      if (at!=sizes[n]) return false;
    }
    return true;
  }
};

bool main_parent_preserved(const graph& source,const fitch_test::frozen& before) {
  bool okay=fitch_test::frozen::size(source)==before.count;
  if (okay) before.transfer(source,nullptr,okay);
  return okay && !memcmp(&before.metrics,&source.metrics,sizeof(source.metrics)) &&
         !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof(genome_metrics));
}

bool reference_into(const graph& parent,const graph* variants,size_t count,const graph& base,
                    graph& output,memory_budget& memory,const larch3::workspace_options& options,error& err) {
  memory_budget state{32*mib}; merge_dag owner{};
  if (!owner.initialize(load(state,options),err) || !owner.add(parent,err)) return false;
  for (size_t i=0;i<count;++i) if (!owner.add(variants[i],err)) return false;
  return owner.add(base,err) && owner.snapshot(output,load(memory,options),err) &&
         validate_semantics(output,load(memory,options),err);
}

void into_reported(const larch3::workspace& workspace,larch3::object_handle output,
                   const into_report& report,size_t count,uint32_t workers) {
  const auto& r=report.clades; error err{}; const auto* graph=workspace.graph_view(output,err); REQUIRE(graph);
  CHECK(r.count==count && r.added==count && r.atlas_prepared && r.merger_initialized && r.source_bound &&
        r.snapshot_attempted && r.snapshot_complete && r.validated && r.published && !r.cancelled &&
        r.workers_requested==workers && r.workers_used==1 && report.base.attempted && report.base.added &&
        report.base.problem==errc::none && !report.base.problem_offset);
  CHECK(r.merge.graphs_added==count+2 && r.merge.add_calls==2 && r.merge.add_successes==2 &&
        !r.merge.add_failures && r.merge.anchored_calls==count && r.merge.anchored_successes==count &&
        !r.merge.anchored_failures && r.merge.snapshot_calls==1 && !r.controller.current_bytes &&
        !r.merger.current_bytes && r.output.current_bytes==graph->memory->current() &&
        r.output_nodes==graph->nodes.size() && r.output_edges==graph->edges.size() &&
        r.output_mutations==graph->mutations.size() && r.output_alleles==graph->alleles.size() &&
        r.validation.nodes_checked==graph->nodes.size() && r.validation.edges_checked==graph->edges.size() &&
        kind(workspace,output,larch3::object_kind::merged_result));
  for (size_t i=0;i<count;++i) CHECK(r.requests[i].anchor_prepared && r.requests[i].attempted &&
                                     r.requests[i].added && r.requests[i].problem==errc::none);
  for (size_t i=count;i<3;++i) CHECK(!r.requests[i].anchor_prepared && !r.requests[i].attempted && !r.requests[i].added);
}

struct into_inputs {
  larch3::object_handle source{},parent{},base{},parts[4]{},assigned[4]{},improved[4]{};
};
bool into_prepare(larch3::workspace& workspace,const char* source_path,const char* base_path,
                  into_inputs& h,error& err) {
  if (!parent(workspace,source_path,h.source,h.parent,err) || !workspace.load("base",base_path,h.base,err)) return false;
  constexpr uint64_t roots[]{2,4,5}; larch3::resident_extraction_batch_report extracted{};
  if (!workspace.extract_clades("part",h.parent,roots,3,h.parts,extracted,err)) return false;
  larch3::resident_fitch_request requests[]{{h.parts[0],"assigned_0"},{h.parts[1],"assigned_1"},{h.parts[2],"assigned_2"}};
  larch3::resident_fitch_report fitch{}; larch3::resident_spr_report spr{};
  return workspace.fitch_trees(requests,3,h.assigned,fitch,err) &&
         workspace.spr_trees("improved",&h.parts[0],1,2718,12,4,h.improved,spr,err);
}

void interleaved_native(const graph& parent,const graph& base,const graph& first,const graph& second,
                        const larch3::workspace_options& options) {
  error err{}; memory_budget atlas_memory{32*mib},state{32*mib},output_memory{32*mib};
  anchored_source atlas{}; merge_dag owner{}; graph output{};
  REQUIRE(atlas.initialize(parent,17,load(atlas_memory,options),err) &&
          owner.initialize(load(state,options),err) && owner.bind_source(atlas,err));
  anchor_handle before_growth{},after_growth{}; REQUIRE(owner.prepare_anchor(2,before_growth,err));
  const auto before_nodes=owner.node_count(),before_edges=owner.edge_count();
  const auto* stable_ua=&owner.node_at(0); const merge_node* stable_leaf{};
  for (uint64_t n=0;n<owner.node_count();++n) if (owner.node_at(n).kind==node_kind::leaf) {stable_leaf=&owner.node_at(n);break;}
  REQUIRE(owner.add(base,err));
  CHECK(owner.node_count()>before_nodes && owner.edge_count()>before_edges && &owner.node_at(0)==stable_ua);
  REQUIRE(owner.prepare_anchor(4,after_growth,err) && owner.add_anchored(before_growth,first,err) &&
          owner.add_anchored(after_growth,second,err) && owner.snapshot(output,load(output_memory,options),err));
  tiny original{},base_value{},variants[2]{}; occurrence_oracle oracle{};
  REQUIRE(concrete(parent,original) && concrete(base,base_value) && substituted(parent,2,first,variants[0]) &&
          substituted(parent,4,second,variants[1]) && oracle.add(original) && oracle.add(base_value) &&
          oracle.add(variants[0]) && oracle.add(variants[1]));
  CHECK(oracle.science.matches(output) && oracle.matches(owner) && stable_ua->source_count==4 &&
        stable_leaf && stable_leaf->source_count==4 && owner.metrics.add_calls==2 &&
        owner.metrics.anchored_successes==2 && owner.metrics.graphs_added==4);
  // Both sequences ingest PARENT first: BASE's equal +0 cannot replace -0.
  CHECK(larch3_test::float_bits(output.edges[0].weight)==0x80000000U);
}

void into_science(const char* source_path,const char* base_path,const char* saved,
                  storage_backend backing,uint32_t workers) {
  auto options=larch3_test::options(backing,workers);
  options.genome_access=fitch_genome_access::stream_bulk; options.emission=fitch_emission::transition_journal;
  memory_budget main{64*mib},retained_memory{32*mib}; graph retained{}; error err{};
  {
    larch3::workspace workspace{main,options}; into_inputs h{}; REQUIRE(into_prepare(workspace,source_path,base_path,h,err));
    const auto* source=workspace.graph_view(h.parent,err); const auto* base=workspace.graph_view(h.base,err);
    REQUIRE(source && base); CHECK(base->nodes.size()>source->nodes.size() && base->edges.size()>source->edges.size());
    validation_metrics base_validation{}; REQUIRE(validate_semantics(*base,load(main,options),err,&base_validation));
    CHECK(!base_validation.tree_fast_path);
    const auto* improved=workspace.graph_view(h.improved[0],err); REQUIRE(improved);
    fs::model model{}; larch3::resident_spr_report replay{}; larch3::object_handle checked[4]{};
    REQUIRE(workspace.spr_trees("checked",&h.parts[0],1,2718,12,4,checked,replay,err));
    CHECK(fs::replay(*workspace.graph_view(h.parts[0],err),2718,12,4,options.attempts,replay.jobs[0],model) &&
          fs::exact_output(*workspace.graph_view(h.parts[0],err),model,*improved,1,0));
    REQUIRE(workspace.drop_graph(checked[0],err));
    // A cumulative graft would change this later nested fragment's fixed
    // attachment boundary; the expected models below always use ORIGINAL.
    CHECK(larch3_test::base(*workspace.graph_view(h.assigned[1],err),0,1)==1 &&
          larch3_test::base(*source,2,1)==1 && larch3_test::base(*improved,1,1)==0);
    interleaved_native(*source,*base,*improved,*workspace.graph_view(h.assigned[1],err),options);
    const into_request recipes[3][2]{{{2,h.parts[0]},{2,h.parts[0]}},
                                    {{4,h.assigned[1]},{5,h.assigned[2]}},
                                    {{2,h.improved[0]},{4,h.assigned[1]}}};
    for (unsigned recipe=0;recipe<3;++recipe) for (size_t count=1;count<=2;++count) {
      tiny original{},base_value{},variants[2]{}; occurrence_oracle oracle{};
      memory_budget variants_memory[2]{memory_budget{16*mib},memory_budget{16*mib}},expected_memory{32*mib};
      graph full[2]{},expected{}; REQUIRE(concrete(*source,original) && concrete(*base,base_value) && oracle.add(original));
      for (size_t i=0;i<count;++i) {
        const auto* fragment=workspace.graph_view(recipes[recipe][i].fragment,err); REQUIRE(fragment);
        REQUIRE(substituted(*source,recipes[recipe][i].node,*fragment,variants[i]) && oracle.add(variants[i]) &&
                emit(variants[i],full[i],load(variants_memory[i],options),err));
      }
      REQUIRE(oracle.add(base_value) && reference_into(*source,full,count,*base,expected,expected_memory,options,err));
      CHECK(oracle.science.matches(expected));
      fitch_test::frozen parent_before{*source},base_before{*base}; into_sparse_stamp parent_sparse{},base_sparse{};
      REQUIRE(parent_sparse.capture(*source) && base_sparse.capture(*base));
      const graph* fragments[2]{workspace.graph_view(recipes[recipe][0].fragment,err),workspace.graph_view(recipes[recipe][1].fragment,err)};
      fitch_test::frozen fragment_before[2]{fitch_test::frozen{*fragments[0]},fitch_test::frozen{*fragments[1]}};
      into_sparse_stamp fragment_sparse[2]{}; REQUIRE(fragment_sparse[0].capture(*fragments[0]) && fragment_sparse[1].capture(*fragments[1]));
      const auto reserved=workspace.reserved_bytes(); larch3::object_handle result=sentinel; into_report report{};
      REQUIRE(workspace.merge_clades_into("joined",h.base,h.parent,recipes[recipe],count,result,report,err));
      into_reported(workspace,result,report,count,workers); const auto& r=report.clades;
      CHECK(equal(report.base.source,h.base) && r.reserved_bytes==reserved+options.controller_bytes+options.merge_bytes+options.output_bytes &&
            workspace.reserved_bytes()==reserved+options.output_bytes && oracle.science.matches(*workspace.graph_view(result,err)) &&
            larch3_test::same_graph(*workspace.graph_view(result,err),expected) && main_parent_preserved(*source,parent_before) &&
            main_parent_preserved(*base,base_before) && parent_sparse.unchanged(*source) && base_sparse.unchanged(*base));
      for (size_t i=0;i<count;++i) CHECK(fragment_before[i].unchanged(*fragments[i]) && fragment_sparse[i].unchanged(*fragments[i]));
      CHECK(r.merge.source_nodes==oracle.science.source_nodes && r.merge.source_edges==oracle.science.source_edges &&
            r.merge.duplicate_nodes==oracle.science.source_nodes-oracle.science.count-count-1 &&
            r.merge.duplicate_edges==oracle.science.source_edges-oracle.science.edges &&
            r.merge.anchored_outside_node_scans==count*source->nodes.size() &&
            r.merge.anchored_outside_edge_scans==count*source->edges.size());
      if (recipe==2 && count==2) REQUIRE(reference_into(*source,full,count,*base,retained,retained_memory,options,err));
      REQUIRE(workspace.drop_graph(result,err));
    }
    // All existing ordinary BASE kinds, including parent/result-variable alias.
    larch3::resident_merge_report copied{}; larch3::object_handle base_copy{};
    REQUIRE(workspace.merge_graphs("base_copy",&h.base,1,base_copy,copied,err));
    larch3::resident_fitch_request fitch_request{h.parent,"parent_fitch"}; larch3::resident_fitch_report fitch{};
    larch3::object_handle parent_fitch[4]{}; REQUIRE(workspace.fitch_trees(&fitch_request,1,parent_fitch,fitch,err));
    const larch3::object_handle base_kinds[]{h.source,h.parent,base_copy,parent_fitch[0]};
    for (auto candidate:base_kinds) {
      into_report report{}; auto reused=candidate;
      REQUIRE(workspace.merge_clades_into("alias",reused,h.parent,recipes[0],1,reused,report,err));
      into_reported(workspace,reused,report,1,workers); CHECK(!equal(reused,candidate) && workspace.graph_view(candidate,err));
      REQUIRE(workspace.drop_graph(reused,err));
    }
    into_report report{}; auto result=h.parent;
    REQUIRE(workspace.merge_clades_into("survivor",h.base,result,recipes[2],2,result,report,err));
    CHECK(larch3_test::same_graph(*workspace.graph_view(result,err),retained));
    const larch3::object_handle inputs[]{h.source,h.parent,h.base,h.parts[0],h.parts[1],h.parts[2],
      h.assigned[0],h.assigned[1],h.assigned[2],h.improved[0],base_copy,parent_fitch[0]};
    for (auto input:inputs) REQUIRE(workspace.drop_graph(input,err));
    CHECK(larch3_test::same_graph(*workspace.graph_view(result,err),retained));
    larch3::resident_validation_report validation{}; REQUIRE(workspace.validate_graphs(&result,1,validation,err));
    for (uint64_t id=12;id<16;++id) {
      larch3::object_handle sample{}; REQUIRE(workspace.sample("sample",result,1979,id,sample,err));
      CHECK(larch3_test::independent_sample(retained,*workspace.graph_view(sample,err),1979,id));
      REQUIRE(workspace.drop_graph(sample,err));
    }
    if (backing==storage_backend::chain && workers==1) {
      memory_budget writer{128*1024},reload_memory{32*mib}; graph reloaded{}; native_save_metrics metrics{};
      REQUIRE(workspace.save_graph(result,saved,writer,err,metrics) && read(saved,reloaded,reload_memory,options,err));
      CHECK(larch3_test::same_graph(retained,reloaded) && !writer.current()); CHECK(!unlink(saved));
    }
    CHECK(workspace.load_count()==2 && !workspace.inspection_count()); workspace.clear();
  }
  CHECK(!main.current());
}

errc into_cheap(larch3::workspace& workspace,memory_budget& main,const char* name,
                larch3::object_handle base,larch3::object_handle parent,const into_request* requests,size_t count) {
  const auto before=observe(main);
  const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
  const auto objects=workspace.object_count(),loads=workspace.load_count(),inspections=workspace.inspection_count();
  auto output=sentinel; into_report report{}; report.clades.published=true; report.clades.added=99; report.base.added=true; error err{};
  CHECK(!workspace.merge_clades_into(name,base,parent,requests,count,output,report,err) && equal(output,sentinel) &&
        !report.clades.added && !report.clades.published && !report.clades.atlas_prepared && !report.clades.workers_used &&
        !report.base.attempted && !report.base.added && !report.clades.controller.current_bytes &&
        !report.clades.merger.current_bytes && !report.clades.output.current_bytes && same(before,observe(main)) &&
        owned==workspace.owned_bytes() && reserved==workspace.reserved_bytes() && objects==workspace.object_count() &&
        loads==workspace.load_count() && inspections==workspace.inspection_count());
  return err.code;
}

void into_failures(const char* const* paths,storage_backend backing,uint32_t workers) {
  auto options=larch3_test::options(backing,workers); memory_budget main{64*mib},foreign_memory{64*mib}; error err{};
  {
    larch3::workspace workspace{main,options},foreign{foreign_memory,options};
    larch3::object_handle source{},tree{},fragment{},right{},stale{},other_source{},other_tree{};
    REQUIRE(parent(workspace,paths[0],source,tree,err) && extract(workspace,"fragment",tree,2,fragment,err) &&
            extract(workspace,"right",tree,5,right,err) && extract(workspace,"stale",tree,6,stale,err) &&
            workspace.drop_graph(stale,err) && parent(foreign,paths[0],other_source,other_tree,err));
    const into_request valid[2]{{2,fragment},{2,fragment}};
    into_cheap(workspace,main,"out",source,tree,nullptr,1); into_cheap(workspace,main,"out",source,tree,valid,0);
    into_cheap(workspace,main,"out",source,tree,valid,3);
    const char* names[]{nullptr,"","bad-name","source"}; for (auto name:names) into_cheap(workspace,main,name,source,tree,valid,2);
    char long_name[65]{}; memset(long_name,'x',64); into_cheap(workspace,main,long_name,source,tree,valid,2);
    const larch3::object_handle invalid[]{stale,other_tree,fragment,{}, {99,1,&workspace},{source.slot,source.generation+1,&workspace}};
    for (auto bad:invalid) into_cheap(workspace,main,"out",bad,tree,valid,2);
    const larch3::object_handle bad_fragments[]{stale,other_tree,source,{}, {99,1,&workspace},
                                               {fragment.slot,fragment.generation+1,&workspace}};
    for (auto bad:bad_fragments) {
      const into_request requests[2]{{2,fragment},{2,bad}};
      into_cheap(workspace,main,"out",source,tree,requests,2);
    }
    const into_request root[2]{{2,fragment},{0,fragment}},outside[2]{{2,fragment},{10,fragment}};
    into_cheap(workspace,main,"out",source,tree,root,2); into_cheap(workspace,main,"out",source,tree,outside,2);
    into_cheap(workspace,main,"out",source,source,valid,2); into_cheap(workspace,main,"out",source,fragment,valid,2);
    // Incompatible BASE is intentionally not screened by a fake prevalidator:
    // the actual second ordinary add fails AFTER both anchored ingestions.
    for (unsigned change=1;change<5;++change) {
      larch3::object_handle bad{}; REQUIRE(workspace.load("bad",paths[change],bad,err));
      const auto* graph=workspace.graph_view(bad,err); REQUIRE(graph); fitch_test::frozen before{*graph};
      const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes(); auto output=sentinel; into_report report{};
      CHECK(!workspace.merge_clades_into("failed",bad,tree,valid,2,output,report,err) && equal(output,sentinel));
      const auto& r=report.clades;
      CHECK(r.added==2 && r.source_bound && report.base.attempted && !report.base.added &&
            report.base.problem==err.code && report.base.problem_offset==err.offset &&
            r.merge.graphs_added==3 && r.merge.add_calls==2 && r.merge.add_successes==1 && r.merge.add_failures==1 &&
            r.merge.anchored_successes==2 && !r.snapshot_attempted && !r.published && !r.controller.current_bytes &&
            !r.merger.current_bytes && !r.output.current_bytes && owned==workspace.owned_bytes() &&
            reserved==workspace.reserved_bytes() && main_parent_preserved(*graph,before));
      for (unsigned i=0;i<2;++i) CHECK(r.requests[i].anchor_prepared && r.requests[i].attempted && r.requests[i].added);
      larch3::object_handle absent{}; CHECK(!workspace.lookup("failed",absent,err)); REQUIRE(workspace.drop_graph(bad,err));
    }
    // A failed anchored prefix never attempts BASE, and all handles are prepared.
    const into_request bad_anchor[2]{{2,fragment},{4,right}}; auto output=sentinel; into_report report{};
    CHECK(!workspace.merge_clades_into("failed",source,tree,bad_anchor,2,output,report,err) && equal(output,sentinel) &&
          report.clades.added==1 && report.clades.requests[1].anchor_prepared && report.clades.requests[1].attempted &&
          !report.clades.requests[1].added && !report.base.attempted && !report.clades.published);
    REQUIRE(workspace.merge_clades_into("failed",source,tree,valid,2,output,report,err));
    const auto old=output; REQUIRE(workspace.drop_graph(output,err) &&
      workspace.merge_clades_into("failed",source,tree,valid,2,output,report,err));
    CHECK(output.slot==old.slot && output.generation>old.generation && !workspace.graph_view(old,err));
    REQUIRE(workspace.drop_graph(output,err));
    while (workspace.object_count()<16) {
      char name[32]{}; snprintf(name,sizeof(name),"fill_%llu",(unsigned long long)workspace.object_count());
      larch3::object_handle loaded{}; REQUIRE(workspace.load(name,paths[0],loaded,err));
    }
    into_cheap(workspace,main,"full",source,tree,valid,2); workspace.clear(); foreign.clear();
  }
  CHECK(!main.current() && !foreign_memory.current());
}

void into_bounds(const char* path,storage_backend backing,uint32_t workers) {
  error err{};
  for (unsigned mode=0;mode<6;++mode) {
    auto options=larch3_test::options(backing,workers); options.aggregate_bytes=none;
    if (!mode) options.merge_bytes=1;
    if (mode==1 || mode==2) options.aggregate_bytes=64*mib+options.controller_bytes+options.merge_bytes+2*options.output_bytes-(mode==2);
    if (mode==3 || mode==4) options.merge_bytes=none-64*mib-options.controller_bytes-2*options.output_bytes+(mode==4);
    if (mode==5) options.max_search_nodes=8;
    memory_budget main{64*mib};
    {
      larch3::workspace workspace{main,options}; larch3::object_handle source{},tree{},fragment{},output=sentinel;
      REQUIRE(parent(workspace,path,source,tree,err) && extract(workspace,"fragment",tree,2,fragment,err));
      const into_request requests[2]{{2,fragment},{2,fragment}}; into_report report{};
      const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
      if (!mode) CHECK(!workspace.merge_clades_into("limited",source,tree,requests,2,output,report,err) &&
        equal(output,sentinel) && report.clades.atlas_prepared && !report.clades.source_bound &&
        !report.base.attempted && !report.clades.published && !report.clades.controller.current_bytes &&
        !report.clades.merger.current_bytes && !report.clades.output.current_bytes &&
        owned==workspace.owned_bytes() && reserved==workspace.reserved_bytes());
      else if (mode==2 || mode==4) CHECK(into_cheap(workspace,main,"limited",source,tree,requests,2)==
                                             (mode==4?errc::overflow:errc::resource_limit));
      else {
        REQUIRE(workspace.merge_clades_into("limited",source,tree,requests,2,output,report,err));
        into_reported(workspace,output,report,2,workers);
        if (mode!=5) CHECK(report.clades.reserved_bytes==options.aggregate_bytes);
        else CHECK(report.clades.output_nodes==10 && report.clades.output_nodes>options.max_search_nodes);
        if (mode==1) {
          CHECK(into_cheap(workspace,main,"held",source,tree,requests,2)==errc::resource_limit);
          REQUIRE(workspace.drop_graph(output,err));
        }
      }
      workspace.clear();
    }
    CHECK(!main.current());
  }
  auto options=larch3_test::options(backing,workers); ogi::stop_source stop{}; options.cancellation=stop.get_token();
  memory_budget main{64*mib};
  {
    larch3::workspace workspace{main,options}; larch3::object_handle source{},tree{},fragment{},output=sentinel;
    REQUIRE(parent(workspace,path,source,tree,err) && extract(workspace,"fragment",tree,2,fragment,err) && stop.request_stop());
    const auto before=observe(main),private_before=observe(*workspace.graph_view(fragment,err)->memory);
    const into_request requests[2]{{2,fragment},{2,fragment}}; into_report report{};
    CHECK(!workspace.merge_clades_into("stopped",source,tree,requests,2,output,report,err) && equal(output,sentinel) &&
          report.clades.cancelled && !report.clades.atlas_prepared && !report.clades.source_bound &&
          !report.base.attempted && !report.clades.published && same(before,observe(main)) &&
          same(private_before,observe(*workspace.graph_view(fragment,err)->memory)));
    workspace.clear();
  }
  CHECK(!main.current());
}

void into_output_quota(const char* path,storage_backend backing,uint32_t workers) {
  auto options=larch3_test::options(backing,workers); error err{};
  memory_budget raw_memory{32*mib},sample_memory{32*mib},atlas_memory{64*mib},fragment_memory{32*mib};
  graph raw{},sample{},fragment{}; tree_sampler sampler{}; sampling_metrics sampled{};
  REQUIRE(read(path,raw,raw_memory,options,err) && sampler.initialize(raw,load(raw_memory,options),err) &&
          sampler.sample(1979,12,sample,load(sample_memory,options),sampled,err));
  {
    anchored_source atlas{}; anchor_handle anchor{}; anchored_extraction_metrics extracted{};
    REQUIRE(atlas.initialize(sample,1,load(atlas_memory,options),err) && atlas.prepare_anchor(6,anchor,err) &&
            atlas.extract(anchor,fragment,load(fragment_memory,options),extracted,err) &&
            atlas.verify(anchor,fragment,load(fragment_memory,options),err));
  }
  options.output_bytes=fragment_memory.peak(); memory_budget main{64*mib};
  {
    larch3::workspace workspace{main,options}; larch3::object_handle source{},tree{},leaf{},output=sentinel;
    REQUIRE(parent(workspace,path,source,tree,err) && extract(workspace,"leaf",tree,6,leaf,err));
    const into_request requests[2]{{6,leaf},{6,leaf}}; into_report report{};
    const auto owned=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
    CHECK(!workspace.merge_clades_into("late",source,tree,requests,2,output,report,err) && equal(output,sentinel) &&
          report.clades.added==2 && report.base.attempted && report.base.added && report.clades.merge.graphs_added==4 &&
          report.clades.snapshot_attempted && report.clades.merge.snapshot_calls==1 && !report.clades.published &&
          err.code==errc::resource_limit && !report.clades.controller.current_bytes && !report.clades.merger.current_bytes &&
          !report.clades.output.current_bytes && owned==workspace.owned_bytes() && reserved==workspace.reserved_bytes());
    larch3::object_handle absent{}; CHECK(!workspace.lookup("late",absent,err)); workspace.clear();
  }
  CHECK(!main.current());
}

void into_held_runs(const char* path,storage_backend backing,uint32_t workers) {
  for (unsigned phase=0;phase<5;++phase) {
    auto options=larch3_test::options(backing,workers); if (phase==3) options.max_node_site_work=1;
    error err{}; memory_budget main{64*mib},raw_memory{32*mib},sample_memory{32*mib},controller{64*mib};
    graph raw{},sample{}; tree_sampler sampler{}; sampling_metrics sampled{};
    REQUIRE(read(path,raw,raw_memory,options,err) && sampler.initialize(raw,load(raw_memory,options),err) &&
            sampler.sample(1979,12,sample,load(sample_memory,options),sampled,err));
    {
      larch3::workspace workspace{main,options}; larch3::object_handle source{},tree{},fragment{};
      REQUIRE(parent(workspace,path,source,tree,err) && extract(workspace,"fragment",tree,2,fragment,err));
      constexpr uint64_t roots[]{2,2,2,2}; larch3::run_handle run{};
      REQUIRE(workspace.begin_run("run",tree,roots,4,2,1,2718,run,err));
      anchored_retained_session direct{}; auto plan=larch3_test::session_options(controller,options,tree.generation);
      plan.roots=roots; plan.operation.trials=1; REQUIRE(direct.initialize(sample,plan,err));
      if (phase) {
        if (phase==3) CHECK(!workspace.advance(run,err) && !direct.run_wave(err));
        else REQUIRE(workspace.advance(run,err) && direct.run_wave(err));
      }
      if (phase==2 || phase==4) REQUIRE(workspace.advance(run,err) && direct.run_wave(err));
      larch3::object_handle finished{}; if (phase==4) REQUIRE(workspace.finish("finished",run,finished,err));
      const auto* view=workspace.search_view(run,err); REQUIRE(view); charge histories[14]{};
      histories[0]=observe(*view->atlas()->memory()); histories[1]=observe(view->metrics().merge_budget);
      const graph* projections[4]{},*outputs[4]{};
      for (unsigned i=0;i<4;++i) {
        projections[i]=view->projection(i); outputs[i]=view->output(i);
        for (unsigned p=0;p<3;++p) histories[2+i*3+p]=observe(view->graph_budget(i,p));
      }
      const into_request requests[2]{{2,fragment},{2,fragment}}; into_report report{}; larch3::object_handle output{};
      REQUIRE(workspace.merge_clades_into("joined",source,tree,requests,2,output,report,err));
      into_reported(workspace,output,report,2,workers);
      CHECK(workspace.search_view(run,err)==view && larch3_test::same_session(*view,direct) &&
            same(histories[0],observe(*view->atlas()->memory())) && same(histories[1],observe(view->metrics().merge_budget)));
      for (unsigned i=0;i<4;++i) {
        CHECK(view->projection(i)==projections[i] && view->output(i)==outputs[i]);
        if (projections[i]) CHECK(larch3_test::same_graph(*projections[i],*direct.projection(i)));
        if (outputs[i]) CHECK(larch3_test::same_graph(*outputs[i],*direct.output(i)));
        for (unsigned p=0;p<3;++p) CHECK(same(histories[2+i*3+p],observe(view->graph_budget(i,p))));
      }
      REQUIRE(workspace.retire_run(run,err)); workspace.clear();
    }
    CHECK(!main.current() && !controller.current());
  }
}

void into_commands(const char* path,storage_backend backing,uint32_t workers) {
  auto options=larch3_test::options(backing,workers); memory_budget main{64*mib},arena{16*mib}; error err{};
  {
    larch3::workspace workspace{main,options}; larch3::object_handle source{},tree{},fragment{},left{},right{};
    REQUIRE(parent(workspace,path,source,tree,err) && extract(workspace,"fragment",tree,2,fragment,err) &&
            extract(workspace,"left",tree,4,left,err) && extract(workspace,"right",tree,5,right,err));
    larch3::command_frontend frontend{arena}; larch3::dispatch_result dispatched{};
    REQUIRE(frontend.begin(text("const first=1+1; const node=first; merge_clades_into(joined,source,parent,(\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    REQUIRE(frontend.append(text("node),fragment,4,left);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(dispatched.committed_commands==1);
    larch3::object_handle joined{}; REQUIRE(workspace.lookup("joined",joined,err));
    const auto old=joined,old_parent=tree,old_fragment=fragment;
    REQUIRE(workspace.drop_graph(joined,err) && workspace.drop_graph(fragment,err) && workspace.drop_graph(tree,err) &&
            workspace.sample("parent",source,1979,12,tree,err) && extract(workspace,"fragment",tree,2,fragment,err));
    CHECK(!workspace.graph_view(old_parent,err) && !workspace.graph_view(old_fragment,err));
    const into_request requests[2]{{2,fragment},{4,left}}; into_report report{};
    REQUIRE(workspace.merge_clades_into("joined",source,tree,requests,2,joined,report,err));
    CHECK(joined.slot==old.slot && joined.generation>old.generation);
    const auto replay=observe(main); REQUIRE(frontend.dispatch(workspace,nullptr,dispatched,err));
    CHECK(dispatched.committed_commands==1 && same(replay,observe(main)));
    REQUIRE(frontend.begin(text("merge_clades_into(absent,missing,parent,2,fragment); drop(parent);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto lookup_only=observe(main);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && !dispatched.committed_commands &&
          same(lookup_only,observe(main)) && workspace.graph_view(tree,err));
    REQUIRE(frontend.begin(text("merge_clades_into(failed,source,parent,2,fragment,4,right); drop(parent);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready &&
          !frontend.dispatch(workspace,nullptr,dispatched,err) && !dispatched.committed_commands && workspace.graph_view(tree,err));
    const auto failed=observe(main); CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && same(failed,observe(main)));
    REQUIRE(frontend.begin(text("merge_clades_into(failed,source,parent,2,fragment);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready); REQUIRE(frontend.dispatch(workspace,nullptr,dispatched,err));
    REQUIRE(frontend.begin(text("merge_clades_into(written,source,parent,2,fragment); drop(parent);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    FILE* full=fopen("/dev/full","w"); REQUIRE(full); CHECK(!setvbuf(full,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(workspace,full,dispatched,err) && dispatched.committed_commands==1 &&
          err.code==errc::io && workspace.graph_view(tree,err)); fclose(full);
    REQUIRE(workspace.lookup("written",joined,err) && workspace.drop_graph(joined,err));
    const auto written=observe(main); CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) &&
      dispatched.committed_commands==1 && same(written,observe(main)) && !workspace.lookup("written",joined,err));
    workspace.clear();
  }
  CHECK(!main.current() && !arena.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-clades-into-XXXXXX"; if (!mkdtemp(directory)) {perror("mkdtemp");return 1;}
  char files[5][512]{},base[512]{},saved[512]{}; const char* paths[5]{};
  for (unsigned i=0;i<5;++i) {
    snprintf(files[i],sizeof(files[i]),"%s/source_%u.pb",directory,i); paths[i]=files[i];
    if (!(i==4?generate_other_universe(paths[i]):generate(paths[i],i==3?4:i))) {
      fputs("clades-into fixture creation failed\n",stderr);return 1;
    }
  }
  snprintf(base,sizeof(base),"%s/branching.pb",directory); snprintf(saved,sizeof(saved),"%s/saved.pb",directory);
  if (!generate_base(paths[0],base)) {fputs("literal branching BASE creation failed\n",stderr);return 1;}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra}; constexpr uint32_t workers[]{1,4};
  for (auto backing:backings) for (auto count:workers) {
    into_science(paths[0],base,saved,backing,count); into_failures(paths,backing,count);
    into_bounds(paths[0],backing,count); into_output_quota(paths[0],backing,count);
    into_held_runs(paths[0],backing,count); into_commands(paths[0],backing,count);
  }
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!unlink(base)); CHECK(!rmdir(directory));
  if (!failures) puts("fused clade/BASE union independent branching science, occurrence, atomicity and lifetime controls passed");
  return failures?1:0;
}
