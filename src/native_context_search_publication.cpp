#include "native_context_search_internal.hpp"
#include <ogi/ranges.hpp>

namespace ogi_phylo::native_context_detail {
namespace {
struct publication_meter {
  uint64_t limit{},spent{};error& err;ogi::stop_token cancellation;
  bool account(uint64_t amount) noexcept {
    if(amount>limit-spent)return fail(err,errc::resource_limit,spent,"native context publication work exhausted");
    spent+=amount;return true;
  }
  bool take(uint64_t amount=1) noexcept {
    if(cancellation.stop_requested())return fail(err,errc::unsupported,spent,"native context publication cancelled");
    return account(amount);
  }
};
struct emitted_node {uint64_t id{},parent{none};float weight{};bool local{};uint64_t clade{};};
bool plus(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,value,"native context publication extent overflows");
}
int reference_base(const graph& source,int32_t position) noexcept {
  if(position<=0||uint64_t(position)>source.reference_sequence.size)return -1;
  const auto ch=source.strings[source.reference_sequence.offset+uint64_t(position-1)];
  switch(ch){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
}

bool state::publish_local(const local_node* local_nodes,size_t local_count,uint64_t local_root,uint64_t expected_score,
    graph& output,const load_options& requested,uint64_t work_limit,publication_result& publication,error& problem) noexcept {
  error& err=problem;
  const auto started=clock_ns();
  struct elapsed {uint64_t& result;uint64_t start;~elapsed(){result=clock_ns()-start;}} timed{publication.ns,started};
  publication={};
  publication_meter work{work_limit,0,err,cancellation};
  struct spent_footer {
    uint64_t& result;const publication_meter& work;~spent_footer(){result=work.spent;}
  } observed_work{publication.work,work};
  if(!requested.memory||requested.memory==witness.memory||requested.memory==&owner||requested.memory==&scratch||
     &owner==&scratch||&owner==witness.memory||&scratch==witness.memory||
     requested.root_boundary.storage||requested.root_boundary.genome.id||requested.root_boundary.genome.count||
     &output==&witness||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     !work_limit||work_limit==none||
     !witness.finalized||target>=witness.nodes.size()||target==witness.root||
     members().size()!=witness.nodes.size()||!members()[size_t(target)]||
     !local_nodes||!local_count||local_root>=local_count||!local_nodes[size_t(local_root)].active||
     local_nodes[size_t(local_root)].parent!=none)
    return fail(err,errc::invalid_graph,target,"native context publication needs a retained local tree and fresh distinct output");

  if(!work.take(0))return false;
  // Search snapshots and independently materialized local chart trees can have
  // different storage extents; the reachable exact leaf set is checked below.
  buffer<uint8_t> local_seen{scratch,true},leaf_seen{scratch,true};
  buffer<uint64_t> local_order{scratch,true};
  if(!local_seen.resize(local_count,err)||!leaf_seen.resize(witness.nodes.size(),err)||
     !local_order.reserve(local_count,err)||!local_order.push(local_root,err))return false;
  uint64_t local_leaves{},local_inners{},initial_members{},absolute_leaf_records{};
  int64_t maximum_source_id{-1};
  for(size_t at=0;at<local_order.size();++at){
    if(!work.take())return false;
    const auto id=local_order[at];
    if(id>=local_count||local_seen[size_t(id)]||!local_nodes[size_t(id)].active)
      return fail(err,errc::invalid_graph,id,"native context retained topology repeats an inactive node");
    local_seen[size_t(id)]=1;const auto& node=local_nodes[size_t(id)];
    if(node.witness_leaf!=none){
      if(node.witness_leaf>=witness.nodes.size()||!members()[size_t(node.witness_leaf)]||
         witness.nodes[node.witness_leaf].kind!=node_kind::leaf||leaf_seen[size_t(node.witness_leaf)]||
         node.children||node.first!=none||node.last!=none)
        return fail(err,errc::invalid_graph,id,"native context retained leaf differs from original clade");
      leaf_seen[size_t(node.witness_leaf)]=1;++local_leaves;
    }else{
      if(!node.children||node.first==none||node.last==none)
        return fail(err,errc::invalid_graph,id,"native context retained inner node has no children");
      ++local_inners;uint64_t previous=none,count{};
      for(auto child=node.first;child!=none;child=local_nodes[size_t(child)].next){
        if(!work.take())return false;
        if(child>=local_count||++count>node.children||!local_nodes[size_t(child)].active||
           local_nodes[size_t(child)].parent!=id||local_nodes[size_t(child)].previous!=previous)
          return fail(err,errc::invalid_graph,id,"native context retained child chain is invalid");
        if(!local_order.push(child,err))return false;previous=child;
      }
      if(count!=node.children||previous!=node.last)
        return fail(err,errc::invalid_graph,id,"native context retained child count differs");
    }
  }
  for(uint64_t id=0;id<local_count;++id){
    if(!work.take())return false;
    if(local_nodes[size_t(id)].active&&!local_seen[size_t(id)])
      return fail(err,errc::invalid_graph,id,"native context retained topology has an unreachable node");
  }
  for(uint64_t id=0;id<witness.nodes.size();++id){
    if(!work.take())return false;
    const auto& node=witness.nodes[id];
    if(node.source_id>maximum_source_id)maximum_source_id=node.source_id;
    initial_members+=members()[size_t(id)]!=0;
    if(node.kind==node_kind::leaf){
      if(bool(members()[size_t(id)])!=bool(leaf_seen[size_t(id)]))
        return fail(err,errc::invalid_graph,id,"native context retained leaf set differs from original clade");
      if(!plus(absolute_leaf_records,node.genome.count,err))return false;
    }
  }
  if(local_leaves!=leaves().size()||initial_members!=report.target_nodes||
     initial_members>witness.nodes.size()||local_inners>uint64_t(__INT64_MAX__))
    return fail(err,errc::invalid_graph,target,"native context publication clade counts differ");
  uint64_t first_fresh{};
  if(local_inners){
    if(maximum_source_id==__INT64_MAX__)
      return fail(err,errc::overflow,target,"native context publication source IDs are exhausted");
    first_fresh=uint64_t(maximum_source_id+1);
    if(local_inners-1>uint64_t(__INT64_MAX__)-first_fresh)
      return fail(err,errc::overflow,target,"native context publication fresh source IDs overflow");
  }
  uint64_t node_count=witness.nodes.size()-initial_members;
  if(!plus(node_count,local_order.size(),err)||!node_count||node_count>__SIZE_MAX__)
    return err.code!=errc::none?false:fail(err,errc::overflow,target,"native context publication node count overflows");
  if(node_count>limits.max_nodes||node_count>requested.max_nodes||node_count-1>requested.max_edges)
    return fail(err,errc::resource_limit,node_count,"native context publication exceeds output graph bounds");
  // The single journal assignment and single verification each visit at most
  // N times the full reference length. This conservative admission prevents
  // the separate existing calls from receiving refilled publication limits.
  uint64_t one_pass{},two_passes{};
  if(!checked_mul(node_count,witness.reference_sequence.size,one_pass)||!checked_mul(one_pass,2,two_passes))
    return fail(err,errc::overflow,node_count,"native context publication numerical plan overflows");

  graph_plan plan{.nodes=node_count,.edges=node_count-1,.mutations=absolute_leaf_records,
    .alleles=absolute_leaf_records,.strings=witness.strings.size(),.samples=witness.samples.size(),
    .annotations=witness.annotations.size()};
  uint64_t copied=witness.strings.size(),text_records{};
  if(!checked_add(witness.samples.size(),witness.annotations.size(),text_records)||
     !checked_mul(text_records,sizeof(text_ref),text_records)||!plus(copied,text_records,err)||
     !work.take(copied))return false;
  buffer<emitted_node> order{scratch,true};
  if(!order.reserve(size_t(node_count),err)||!order.push({witness.root,none,0,false},err))return false;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;
    const auto item=order[at];
    if(item.local){
      if(item.id>=local_count||!local_seen[size_t(item.id)])
        return fail(err,errc::invalid_graph,item.id,"native context whole walk lost a local node");
      const auto& node=local_nodes[size_t(item.id)];
      uint64_t clade{};
      for(auto child=node.first;child!=none;child=local_nodes[size_t(child)].next){
        if(!work.take()||!order.push({child,at,1,true,clade++},err))return false;
      }
    }else{
      if(item.id>=witness.nodes.size()||members()[size_t(item.id)])
        return fail(err,errc::invalid_graph,item.id,"native context whole walk entered replaced source geometry");
      const auto& node=witness.nodes[item.id];
      if(node.outgoing_begin>witness.outgoing.size()||node.outgoing_count>witness.outgoing.size()-node.outgoing_begin)
        return fail(err,errc::invalid_graph,item.id,"native context source child extent is invalid");
      for(uint64_t j=0;j<node.outgoing_count;++j){
        if(!work.take())return false;
        const auto eid=witness.outgoing[node.outgoing_begin+j];
        if(eid>=witness.edges.size()||witness.edges[eid].parent!=item.id)
          return fail(err,errc::invalid_graph,item.id,"native context source child edge is invalid");
        const auto& edge=witness.edges[eid];
        if(edge.child==target){if(!order.push({local_root,at,edge.weight,true,edge.clade},err))return false;}
        else if(!order.push({edge.child,at,edge.weight,false,edge.clade},err))return false;
      }
    }
    if(order.size()>node_count)
      return fail(err,errc::invalid_graph,order.size(),"native context whole walk exceeds planned topology");
  }
  if(order.size()!=node_count)
    return fail(err,errc::invalid_graph,order.size(),"native context whole walk omitted nodes");
  if(two_passes>work.limit-work.spent)
    return fail(err,errc::resource_limit,work.spent,"native context publication numerical allowance is insufficient");

  auto raw_options=requested;raw_options.memory=&scratch;raw_options.root_boundary={};
  graph raw;if(!raw.initialize(plan,raw_options,err))return false;
  raw.format=witness.format;raw.reference_id=witness.reference_id;raw.reference_sequence=witness.reference_sequence;
  raw.newick={};raw.root=0;
  ogi::copy(witness.strings,raw.strings.begin());ogi::copy(witness.samples,raw.samples.begin());
  ogi::copy(witness.annotations,raw.annotations.begin());scratch.note_copy(copied);
  uint64_t mutation_at{},fresh=first_fresh;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;
    const auto item=order[at];uint64_t leaf=none;
    if(item.local){
      const auto& local=local_nodes[size_t(item.id)];leaf=local.witness_leaf;
      if(leaf!=none)raw.nodes[at]=witness.nodes[leaf];
      else{raw.nodes[at]={};raw.nodes[at].source_id=int64_t(fresh++);raw.nodes[at].kind=node_kind::inner;}
    }else{raw.nodes[at]=witness.nodes[item.id];if(raw.nodes[at].kind==node_kind::leaf)leaf=item.id;}
    auto& node=raw.nodes[at];node.genome={};node.incoming_begin=node.incoming_count=node.outgoing_begin=node.outgoing_count=0;
    if(!item.local||leaf!=none){
      if(!plus(copied,sizeof(node),err))return false;scratch.note_copy(sizeof(node));
    }
    if(!at){if(node.kind!=node_kind::ua||item.parent!=none)return fail(err,errc::invalid_graph,at,"native context publication lost ordinary UA");continue;}
    if(item.parent>=at||at-1>uint64_t(__INT64_MAX__))
      return fail(err,errc::invalid_graph,at,"native context publication parent order is invalid");
    auto& edge=raw.edges[at-1];edge={.source_id=int64_t(at-1),.parent=item.parent,.child=at,.clade=item.clade,
      .mutation_begin=mutation_at,.weight=item.weight};
    // Every raw ancestor is reference. A terminal's absolute sparse genome is
    // therefore its complete incoming observation; ordinary Fitch subsequently
    // emits canonical edge changes and preserves the exact terminal genome.
    if(leaf!=none){
      auto cursor=witness.genome_storage.begin(witness.nodes[leaf].genome);genome_entry entry{};
      uint64_t seen{};int32_t previous{};
      while(witness.genome_storage.next(cursor,entry)){
        if(!work.take())return false;
        const auto ref=reference_base(witness,entry.position);
        if(ref<0||entry.base<0||entry.base>3||entry.base==ref||entry.position<=previous||
           mutation_at>=plan.mutations)
          return fail(err,errc::invalid_graph,leaf,"native context original sparse leaf genome is invalid");
        previous=entry.position;
        raw.mutations[mutation_at]={.position=entry.position,.parent=ref,.reference=ref,.has_reference=true,
          .alleles_begin=mutation_at,.allele_count=1,.chromosome={}};
        raw.alleles[mutation_at]=entry.base;++mutation_at;++edge.mutation_count;++seen;
      }
      if(seen!=witness.nodes[leaf].genome.count)
        return fail(err,errc::invalid_graph,leaf,"native context original sparse leaf count changed");
    }
  }
  if(mutation_at!=plan.mutations||fresh-first_fresh!=local_inners)
    return fail(err,errc::invalid_graph,mutation_at,"native context publication payload plan changed");
  if(two_passes>work.limit-work.spent)
    return fail(err,errc::resource_limit,work.spent,"native context publication assembly exhausted numerical reservation");
  if(!work.take(0)||!finalize_graph(raw,raw_options,err))return false;
  for(size_t at=0;at<order.size();++at){
    const auto item=order[at];const auto leaf=item.local?local_nodes[size_t(item.id)].witness_leaf:
      witness.nodes[item.id].kind==node_kind::leaf?item.id:none;
    if(leaf==none)continue;
    int compare{};if(!work.take()||!raw.genome_storage.compare(raw.nodes[at].genome,witness.genome_storage,
      witness.nodes[leaf].genome,compare,err))return false;
    if(compare)return fail(err,errc::invalid_graph,leaf,"native context raw publication changed an original leaf");
  }
  if(two_passes>work.limit-work.spent)
    return fail(err,errc::resource_limit,work.spent,"native context publication verification reservation exhausted");

  auto query_options=requested;query_options.memory=&owner;query_options.root_boundary={};
  const auto numerical_cap=work.limit-work.spent;
  const fitch_options algorithm{.tile_sites=64,.max_active_sites=witness.reference_sequence.size?witness.reference_sequence.size:1,
    .max_node_site_work=numerical_cap,.genome_access=fitch_genome_access::stream_bulk,
    .emission=fitch_emission::transition_journal,.max_journal_entries=plan.mutations?plan.mutations:1};
  tree_fitch independent;
  if(!work.take(0)||!independent.initialize(raw,query_options,err))return false;
  const bool assigned=independent.reassign(output,requested,algorithm,publication.assignment,err);
  // These cells have already executed, including a failed pass's prefix.
  // Account them before observing a new cancellation or returning its error.
  if(!work.account(publication.assignment.node_site_cells)||!assigned||!work.take(0))return false;
  const bool verified=independent.verify(output,query_options,algorithm,err,&publication.verification);
  if(!work.account(publication.verification.node_site_cells)||!verified||!work.take(0))return false;
  if(publication.assignment.score!=expected_score||publication.verification.score!=expected_score||
     publication.assignment.ua_score!=publication.verification.ua_score||
     output.mutations.size()!=expected_score||output.alleles.size()!=expected_score)
    return fail(err,errc::invalid_graph,expected_score,"native context score and independent whole Fitch disagree");
  if(!plus(publication.copy_bytes,copied,err)||!plus(publication.copy_bytes,publication.assignment.payload_copied_bytes,err))return false;
  publication.score=publication.verification.score;publication.ua_score=publication.verification.ua_score;
  publication.published=publication.whole_verified=true;
  err={};return true;
}
bool state::publish(graph& output,const load_options& requested) noexcept {
  publication_result publication{};
  const bool success=publish_local(best_nodes.data(),best_nodes.size(),best_root,best_score,
    output,requested,limits.max_publication_work,publication,err);
  report.publication_ns=publication.ns;report.publication_work=publication.work;
  report.assignment=publication.assignment;report.verification=publication.verification;
  report.published=publication.published;report.whole_verified=publication.whole_verified;
  if(!success)return false;
  if(!arithmetic(report.copy_bytes,publication.copy_bytes)){
    report.published=report.whole_verified=false;return false;
  }
  report.score=publication.score;report.ua_score=publication.ua_score;
  report.improved=report.score<report.initial_score;return true;
}
}
