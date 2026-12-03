#include <ogi/magic/cstddef.hpp>
#include "spr_publication.hpp"
#include "working_fitch_search_internal.hpp"
#include <ogi/ranges.hpp>

namespace ogi_phylo::spr_publication_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct timer {
  uint64_t& value;uint64_t start{clock_ns()};
  ~timer(){const auto n=clock_ns()-start;value=n>__UINT64_MAX__-value?__UINT64_MAX__:value+n;}
};
bool add(uint64_t& a,uint64_t b,error& err) noexcept {
  return checked_add(a,b,a)||fail(err,errc::overflow,a,"sparse publication counter overflow");
}
int base(uint8_t c) noexcept {
  switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
bool same(text_ref a,text_ref b) noexcept {return a.offset==b.offset&&a.size==b.size;}
template<class Take>
bool admission(const graph& source,Take take,error& err) noexcept {
  if(!source.finalized||!source.memory||source.root>=source.nodes.size()||
     source.reference_sequence.offset>source.strings.size()||
     source.reference_sequence.size>source.strings.size()-source.reference_sequence.offset)
    return fail(err,errc::invalid_graph,0,"sparse publication needs a finalized source");
  for(uint64_t i=0;i<source.reference_sequence.size;++i){
    if(!take())return false;
    if(base(source.strings[source.reference_sequence.offset+i])<0)
      return fail(err,errc::unsupported,i,"ordinary sparse publication requires a concrete A/C/G/T reference");
  }
  for(uint64_t i=0;i<source.mutations.size();++i){
    if(!take())return false;
    const auto& m=source.mutations[i];
    if(m.alleles_begin>source.alleles.size()||m.allele_count>source.alleles.size()-m.alleles_begin)
      return fail(err,errc::invalid_graph,i,"source observation allele range is invalid");
    uint8_t mask{};
    for(uint64_t j=0;j<m.allele_count;++j){
      if(!take())return false;
      const auto allele=source.alleles[m.alleles_begin+j];
      if(allele<0||allele>3)return fail(err,errc::invalid_graph,i,"source observation allele is invalid");
      mask|=uint8_t(1u<<unsigned(allele));
    }
    if(!mask||(mask&(mask-1)))
      return fail(err,errc::unsupported,i,"ordinary sparse publication requires singleton allowed observations");
  }
  return true;
}
struct meter {
  metrics& report;uint64_t limit;error& err;ogi::stop_token stop;
  bool take(uint64_t n=1) noexcept {
    if(stop.stop_requested()){report.cancelled=true;return fail(err,errc::unsupported,report.work,"sparse publication cancelled");}
    if(report.work>limit||n>limit-report.work)
      return fail(err,errc::resource_limit,report.work,"sparse publication work limit reached");
    report.work+=n;return true;
  }
};
bool text_payload(const node& a,const node& b) noexcept {
  return a.source_id==b.source_id&&a.kind==b.kind&&same(a.label,b.label)&&same(a.compat_sample,b.compat_sample)&&
    a.compat_sample_present==b.compat_sample_present&&a.samples_begin==b.samples_begin&&a.sample_count==b.sample_count&&
    a.annotations_begin==b.annotations_begin&&a.annotation_count==b.annotation_count;
}
}

bool admit_source(const graph& source,error& err,ogi::stop_token stop) noexcept {
  const auto take=[&]() noexcept {
    return !stop.stop_requested()||fail(err,errc::unsupported,0,"ordinary source admission cancelled");
  };
  return admission(source,take,err);
}

bool publish(const working_tree& tree,const working_fitch_detail::sparse_publication_view& view,
    graph& out,const load_options& requested,memory_budget& scratch,uint64_t max_work,
    metrics& report,error& err,ogi::stop_token stop) noexcept {
  report={};report.attempted=true;timer total{report.total_ns};meter work{report,max_work,err,stop};
  struct footer {
    metrics& m;~footer(){if(!m.completed){m.assignment.score=m.assignment.ua_score=0;
      m.verification.score=m.verification.ua_score=0;}}
  } withdraw{report};
  const auto* source=tree.source();
  if(!tree.usable()||tree.trial_pending()||!source||view.tree!=&tree||view.source!=source||
     !view.owner||!view.epoch||!view.support||!view.support->initialized()||
     !requested.memory||requested.memory==source->memory||requested.memory==tree.memory()||
     &scratch==requested.memory||&scratch==source->memory||&scratch==tree.memory()||
     &out==source||out.memory||out.finalized||out.nodes.size()||out.edges.size())
    return fail(err,errc::invalid_graph,0,"sparse publication needs a current index and independent fresh output");
  if(tree.node_slots()>__SIZE_MAX__||tree.live_node_count()>__SIZE_MAX__||source->nodes.size()>__SIZE_MAX__||
     tree.live_edge_count()>__SIZE_MAX__||view.sites.size()!=view.support->site_count())
    return fail(err,errc::overflow,0,"sparse publication geometry exceeds runtime ranges");
  auto options=requested;options.root_boundary=tree.boundary();
  buffer<uint64_t> remap{scratch,true},order{scratch,true},changes{scratch,true};
  buffer<uint8_t> source_leaves{scratch,true};
  buffer<genome_handle> chosen{scratch,true};buffer<genome_entry> entries{scratch,true};
  uint64_t terminal_records{},terminal_alleles{},fresh_nodes{},first_fresh_id{};
  int64_t maximum_source_id{-1};
  {
    timer prepare{report.prepare_ns};
    if(!admission(*source,[&]() noexcept{return work.take();},err)||
       !remap.resize(size_t(tree.node_slots()),err)||!order.reserve(size_t(tree.live_node_count()),err)||
       !source_leaves.resize(size_t(source->nodes.size()),err))return false;
    for(auto& seen:source_leaves)seen=0;
    for(size_t i=0;i<remap.size();++i){if(!work.take())return false;remap[i]=none;}
    const auto root=tree.root();
    if(root>=remap.size()||!tree.node_at(root).active||tree.node_at(root).kind!=node_kind::ua)
      return fail(err,errc::invalid_graph,root,"sparse publication root is invalid");
    remap[size_t(root)]=0;if(!order.push(root,err))return false;
    for(size_t at=0;at<order.size();++at){
      if(!work.take())return false;
      const auto id=order[at];const auto& n=tree.node_at(id);
      if(id>=view.node_to_row.size()||!view.node_to_row[size_t(id)])
        return fail(err,errc::invalid_graph,id,"current sparse publication row is absent");
      const auto row=view.node_to_row[size_t(id)]-1;
      const auto* support=view.support->row_at(size_t(row));
      if(row>=view.row_to_node.size()||view.row_to_node[size_t(row)]!=id||!support||
         support->degree!=n.child_count||support->leaf!=(n.kind==node_kind::leaf))
        return fail(err,errc::invalid_graph,id,"sparse publication row differs from current topology");
      uint64_t count{};
      for(auto edge_id=n.first_child;edge_id!=spr_no_id;edge_id=tree.edge_at(edge_id).next){
        if(!work.take())return false;
        if(edge_id>=tree.edge_slots()||count++>=n.child_count)
          return fail(err,errc::invalid_graph,id,"sparse publication adjacency is cyclic or out of range");
        const auto& edge=tree.edge_at(edge_id);
        if(!edge.active||edge.parent!=id||edge.child>=remap.size()||!tree.node_at(edge.child).active||
           tree.node_at(edge.child).parent_edge!=edge_id||remap[size_t(edge.child)]!=none)
          return fail(err,errc::invalid_graph,edge_id,"sparse publication child is inactive or duplicated");
        remap[size_t(edge.child)]=order.size();if(!order.push(edge.child,err))return false;
      }
      if(count!=n.child_count||(n.kind==node_kind::leaf&&count)||
         (n.kind!=node_kind::leaf&&id!=root&&!count))
        return fail(err,errc::invalid_graph,id,"sparse publication node degree is invalid");
      if(n.source_node>=source->nodes.size()&&!add(fresh_nodes,1,err))return false;
      if(n.kind==node_kind::leaf){
        if(n.source_node>=source->nodes.size()||source->nodes[n.source_node].kind!=node_kind::leaf||
           source->nodes[n.source_node].incoming_count!=1||source_leaves[size_t(n.source_node)])
          return fail(err,errc::invalid_graph,id,"sparse publication leaf lost its frozen source");
        source_leaves[size_t(n.source_node)]=1;
        const auto& leaf=source->nodes[n.source_node];
        const auto& incoming=source->edges[source->incoming[leaf.incoming_begin]];
        if(!add(terminal_records,incoming.mutation_count,err))return false;
        for(uint64_t i=0;i<incoming.mutation_count;++i){
          if(!work.take()||!add(terminal_alleles,source->mutations[incoming.mutation_begin+i].allele_count,err))return false;
        }
      }
    }
    if(order.size()!=tree.live_node_count()||tree.live_edge_count()+1!=order.size())
      return fail(err,errc::invalid_graph,0,"sparse publication did not cover the full working tree");
    for(uint64_t i=0;i<source->nodes.size();++i){
      if(!work.take())return false;
      if(source->nodes[i].source_id>maximum_source_id)maximum_source_id=source->nodes[i].source_id;
      if(source->nodes[i].kind==node_kind::leaf&&!source_leaves[size_t(i)])
        return fail(err,errc::invalid_graph,i,"sparse publication omitted an original source leaf");
    }
    if(fresh_nodes){
      if(maximum_source_id==__INT64_MAX__)
        return fail(err,errc::overflow,0,"sparse publication source node IDs are exhausted");
      first_fresh_id=uint64_t(maximum_source_id+1);
      if(fresh_nodes-1>uint64_t(__INT64_MAX__)-first_fresh_id)
        return fail(err,errc::overflow,0,"sparse publication fresh source node ID range overflows");
    }
    for(size_t i=0;i<view.sites.size();++i){
      if(!work.take())return false;
      const auto position=view.sites[i];
      if(position<=0||uint64_t(position)>source->reference_sequence.size||(i&&view.sites[i-1]>=position)||
         view.support->reference(i)!=uint8_t(1u<<unsigned(base(source->strings[source->reference_sequence.offset+uint64_t(position-1)]))))
        return fail(err,errc::invalid_graph,i,"sparse publication site/reference basis is invalid");
    }
  }
  graph_plan plan{.nodes=order.size(),.edges=tree.live_edge_count(),.strings=source->strings.size(),
    .samples=source->samples.size(),.annotations=source->annotations.size()};
  if(!checked_add(view.total,terminal_records,plan.mutations)||!checked_add(view.total,terminal_alleles,plan.alleles))
    return fail(err,errc::overflow,0,"sparse publication exact payload plan overflows");
  if(!work.take(0)||!out.initialize(plan,options,err)||!chosen.resize(order.size(),err)||
     !changes.resize(size_t(plan.edges),err))return false;
  auto& assigned=report.assignment;assigned.nodes=plan.nodes;assigned.edges=plan.edges;assigned.active_sites=view.sites.size();
  out.format=source->format;out.reference_id=source->reference_id;out.reference_sequence=source->reference_sequence;out.newick={};
  ogi::copy(source->strings,out.strings.begin());ogi::copy(source->samples,out.samples.begin());
  ogi::copy(source->annotations,out.annotations.begin());
  uint64_t refs{},copied{};
  if(!checked_add(plan.samples,plan.annotations,refs)||!checked_mul(refs,sizeof(text_ref),refs)||
     !checked_add(plan.strings,refs,copied))return fail(err,errc::overflow,0,"sparse publication copy plan overflows");
  if(!add(report.copied_bytes,copied,err))return false;
  {
    timer assignment{assigned.emit_ns};
    auto next_fresh_id=first_fresh_id;
    for(size_t at=0;at<order.size();++at){
      if(!work.take())return false;
      const auto id=order[at];const auto& n=tree.node_at(id);auto& target=out.nodes[at];
      if(n.source_node<source->nodes.size()){
        target=source->nodes[n.source_node];if(!add(report.copied_bytes,sizeof(node),err))return false;
      }else{
        // Working slots and native source IDs are different namespaces.
        // Preserve old IDs and use only the checked fresh sequential range.
        target={};target.source_id=int64_t(next_fresh_id++);
      }
      target.kind=n.kind;target.incoming_begin=target.incoming_count=target.outgoing_begin=target.outgoing_count=0;target.genome={};
      if(!at){
        if(options.root_boundary.storage&&!out.genome_storage.import_from(*options.root_boundary.storage,
             options.root_boundary.genome,chosen[at],err))return false;
        continue;
      }
      const auto& edge=tree.edge_at(n.parent_edge);const auto parent=remap[size_t(edge.parent)];
      if(parent>=at)return fail(err,errc::invalid_graph,id,"sparse publication parent is not earlier");
      const auto row=view.node_to_row[size_t(id)]-1;const auto* support=view.support->row_at(size_t(row));
      entries.clear();uint64_t previous=none;
      for(const auto& cell:support->cells){
        if(!work.take()||!add(report.support_records,1,err))return false;
        if(cell.site>=view.sites.size()||(previous!=none&&cell.site<=previous)||!cell.mask||cell.mask>15||
           (support->leaf&&(cell.mask&(cell.mask-1))))
          return fail(err,errc::invalid_graph,id,"sparse publication inside masks are invalid");
        previous=cell.site;const auto reference=view.support->reference(size_t(cell.site));
        if(cell.mask==reference)continue;
        const auto position=view.sites[size_t(cell.site)];bool present{};int32_t parent_base{};
        if(!out.genome_storage.lookup(chosen[size_t(parent)],position,present,parent_base,err,&assigned.genome)||
           !add(report.parent_lookups,1,err))return false;
        const auto ref=base(source->strings[source->reference_sequence.offset+uint64_t(position-1)]);
        if(!present)parent_base=ref;
        uint8_t selected{};
        if(cell.mask&(1u<<unsigned(parent_base)))selected=uint8_t(parent_base);
        else while(selected<4&&!(cell.mask&(1u<<selected)))++selected;
        if(selected>3)return fail(err,errc::invalid_graph,id,"sparse publication inside mask is empty");
        if(int(selected)!=ref){
          if(!entries.push({position,int32_t(selected)},err)||!add(report.assignment_records,1,err))return false;
        }
      }
      if(!out.genome_storage.from_entries(entries.data(),entries.size(),chosen[at],err))return false;
      if(n.kind==node_kind::leaf){
        ++assigned.leaves;int comparison{};
        if(!out.genome_storage.compare(chosen[at],source->genome_storage,source->nodes[n.source_node].genome,
             comparison,err,&assigned.genome))return false;
        if(comparison)return fail(err,errc::invalid_graph,id,"sparse publication changed a source leaf genome");
      }
    }
    if(next_fresh_id-first_fresh_id!=fresh_nodes)
      return fail(err,errc::invalid_graph,0,"sparse publication fresh source node coverage changed");
    uint64_t edge_at{},mutation_at{},allele_at{},score{},ua{};
    for(size_t at=0;at<order.size();++at){
      const auto id=order[at];uint64_t clade{};
      for(auto edge_id=tree.node_at(id).first_child;edge_id!=spr_no_id;edge_id=tree.edge_at(edge_id).next){
        if(!work.take())return false;
        const auto& original=tree.edge_at(edge_id);const auto child=remap[size_t(original.child)];
        if(edge_at>=plan.edges||edge_id>uint64_t(__INT64_MAX__))return fail(err,errc::overflow,edge_id,"sparse publication edge plan overflows");
        auto& edge=out.edges[edge_at];edge={.source_id=int64_t(edge_id),.parent=at,.child=child,.clade=clade++,
          .mutation_begin=mutation_at,.weight=original.weight};
        genome_difference_cursor cursor{};genome_difference difference{};
        if(!out.genome_storage.begin_difference(chosen[at],chosen[size_t(child)],cursor,err))return false;
        while(out.genome_storage.next_difference(cursor,difference,&assigned.genome)){
          if(!work.take()||mutation_at>=plan.mutations||allele_at>=plan.alleles)
            return err.code==errc::none?fail(err,errc::invalid_graph,edge_at,"sparse publication changes exceed index score"):false;
          const auto ref=base(source->strings[source->reference_sequence.offset+uint64_t(difference.position-1)]);
          const auto parent=difference.left_present?difference.left_base:ref;
          const auto state=difference.right_present?difference.right_base:ref;
          out.mutations[mutation_at++]={.position=difference.position,.parent=parent,.reference=ref,.has_reference=true,
            .alleles_begin=allele_at,.allele_count=1};out.alleles[allele_at++]=state;++edge.mutation_count;
          if(!add(score,1,err)||(at==0&&!add(ua,1,err)))return false;
        }
        changes[size_t(edge_at)]=edge.mutation_count;
        const auto& leaf=tree.node_at(original.child);
        if(leaf.kind==node_kind::leaf){
          const auto& old=source->nodes[leaf.source_node];const auto& incoming=source->edges[source->incoming[old.incoming_begin]];
          for(uint64_t i=0;i<incoming.mutation_count;++i){
            if(!work.take())return false;
            if(mutation_at>=plan.mutations)return fail(err,errc::invalid_graph,edge_at,"terminal records exceed publication plan");
            auto copy=source->mutations[incoming.mutation_begin+i];bool present{};int32_t state{};
            if(!out.genome_storage.lookup(chosen[at],copy.position,present,state,err,&assigned.genome))return false;
            copy.parent=present?state:base(source->strings[source->reference_sequence.offset+uint64_t(copy.position-1)]);
            copy.alleles_begin=allele_at;
            for(uint64_t a=0;a<copy.allele_count;++a){
              if(!work.take())return false;
              if(allele_at>=plan.alleles)return fail(err,errc::invalid_graph,edge_at,"terminal alleles exceed publication plan");
              out.alleles[allele_at++]=source->alleles[source->mutations[incoming.mutation_begin+i].alleles_begin+a];
            }
            out.mutations[mutation_at++]=copy;++edge.mutation_count;
            uint64_t bytes{};
            if(!checked_mul(copy.allele_count,sizeof(int32_t),bytes))
              return fail(err,errc::overflow,edge_at,"sparse terminal copy bytes overflow");
            if(!add(bytes,sizeof(mutation),err)||
               !add(report.source_terminal_records,1,err)||!add(report.source_terminal_alleles,copy.allele_count,err)||
               !add(report.copied_bytes,bytes,err))return false;
          }
        }
        ++edge_at;
      }
    }
    if(edge_at!=plan.edges||mutation_at!=plan.mutations||allele_at!=plan.alleles||
       score!=view.total||ua!=view.ua_score)
      return fail(err,errc::invalid_graph,0,"sparse publication changes disagree with complete index TOTAL/UA");
    assigned.score=score;assigned.ua_score=ua;assigned.mutations=plan.mutations;assigned.alleles=plan.alleles;
  }
  assigned.payload_copied_bytes=report.copied_bytes;out.metrics.copied_bytes=report.copied_bytes;
  requested.memory->note_copy(report.copied_bytes);
  {timer finalization{assigned.finalize_ns};if(!work.take(0)||!finalize_graph(out,options,err))return false;}
  {
    timer verification{report.verify_ns};auto validation_options=options;validation_options.memory=&scratch;
    validation_metrics checked{};
    {timer semantic{report.verification.semantics_ns};if(!work.take(0)||!validate_semantics(out,validation_options,err,&checked))return false;}
    if(!checked.tree_fast_path||out.nodes.size()!=plan.nodes||out.edges.size()!=plan.edges||out.root!=0)
      return fail(err,errc::invalid_graph,0,"sparse publication output is not the exact complete tree");
    if(out.format!=source->format||!same(out.reference_id,source->reference_id)||
       !same(out.reference_sequence,source->reference_sequence)||out.newick.offset||out.newick.size||
       out.strings.size()!=source->strings.size()||out.samples.size()!=source->samples.size()||
       out.annotations.size()!=source->annotations.size())
      return fail(err,errc::invalid_graph,0,"sparse publication source metadata changed");
    for(uint64_t i=0;i<source->strings.size();++i){
      if(!work.take())return false;
      if(out.strings[i]!=source->strings[i])return fail(err,errc::invalid_graph,i,"sparse publication source bytes changed");
    }
    for(uint64_t i=0;i<source->samples.size();++i){
      if(!work.take())return false;
      if(!same(out.samples[i],source->samples[i]))return fail(err,errc::invalid_graph,i,"sparse publication samples changed");
    }
    for(uint64_t i=0;i<source->annotations.size();++i){
      if(!work.take())return false;
      if(!same(out.annotations[i],source->annotations[i]))return fail(err,errc::invalid_graph,i,"sparse publication annotations changed");
    }
    uint64_t score{},ua{},next_fresh_id=first_fresh_id;
    for(size_t i=0;i<order.size();++i){
      if(!work.take())return false;
      int comparison{};
      if(!out.genome_storage.compare(chosen[i],out.nodes[i].genome,comparison,err,&report.verification.genome))return false;
      if(comparison)return fail(err,errc::invalid_graph,i,"finalized sparse assignment changed its complete expected genome");
      const auto& n=tree.node_at(order[i]);
      if(n.source_node<source->nodes.size()&&!text_payload(source->nodes[n.source_node],out.nodes[i]))
        return fail(err,errc::invalid_graph,i,"sparse publication source payload changed");
      if(n.source_node>=source->nodes.size()&&out.nodes[i].source_id!=int64_t(next_fresh_id++))
        return fail(err,errc::invalid_graph,i,"sparse publication fresh source node ID changed");
      if(n.kind==node_kind::leaf){
        if(!out.genome_storage.compare(out.nodes[i].genome,source->genome_storage,source->nodes[n.source_node].genome,
             comparison,err,&report.verification.genome))return false;
        if(comparison)return fail(err,errc::invalid_graph,i,"owned sparse publication changed a complete original leaf");
        ++report.verification.leaves;
      }
    }
    if(next_fresh_id-first_fresh_id!=fresh_nodes)
      return fail(err,errc::invalid_graph,0,"owned sparse fresh source node ID coverage changed");
    for(uint64_t id=0;id<out.edges.size();++id){
      if(!work.take())return false;
      const auto& e=out.edges[id];genome_difference_cursor cursor{};genome_difference change{};
      if(e.source_id<0||uint64_t(e.source_id)>=tree.edge_slots())
        return fail(err,errc::invalid_graph,id,"owned sparse edge lost its working provenance");
      const auto& expected=tree.edge_at(uint64_t(e.source_id));
      if(!expected.active||expected.parent!=order[size_t(e.parent)]||expected.child!=order[size_t(e.child)]||
         ogi::magic::memcmp(&expected.weight,&e.weight,sizeof(float)))
        return fail(err,errc::invalid_graph,id,"owned sparse edge changed topology or weight bits");
      if(!out.genome_storage.begin_difference(out.nodes[e.parent].genome,out.nodes[e.child].genome,cursor,err))return false;
      uint64_t count{};
      while(out.genome_storage.next_difference(cursor,change,&report.verification.genome)){
        if(!work.take())return false;
        if(count>=changes[size_t(id)])return fail(err,errc::invalid_graph,id,"owned sparse transitions are incomplete");
        const auto& m=out.mutations[e.mutation_begin+count++];const auto ref=base(source->strings[source->reference_sequence.offset+uint64_t(change.position-1)]);
        if(m.position!=change.position||m.parent!=(change.left_present?change.left_base:ref)||m.reference!=ref||!m.has_reference||
           m.allele_count!=1||out.alleles[m.alleles_begin]!=(change.right_present?change.right_base:ref)||m.chromosome.size||m.chromosome.offset)
          return fail(err,errc::invalid_graph,id,"owned sparse transition differs from complete endpoint differences");
        if(!add(score,1,err)||(e.parent==out.root&&!add(ua,1,err))||!add(report.verified_records,1,err))return false;
      }
      if(count!=changes[size_t(id)])return fail(err,errc::invalid_graph,id,"owned sparse transitions have extra records");
      const auto& leaf=tree.node_at(order[size_t(e.child)]);uint64_t terminal{};
      if(leaf.kind==node_kind::leaf){
        const auto& old=source->nodes[leaf.source_node];const auto& incoming=source->edges[source->incoming[old.incoming_begin]];
        terminal=incoming.mutation_count;
        for(uint64_t i=0;i<terminal;++i){
          if(!work.take())return false;
          const auto& original=source->mutations[incoming.mutation_begin+i];
          const auto& actual=out.mutations[e.mutation_begin+count+i];bool present{};int32_t state{};
          if(!out.genome_storage.lookup(out.nodes[e.parent].genome,actual.position,present,state,err,&report.verification.genome))return false;
          if(actual.position!=original.position||actual.allele_count!=original.allele_count||
             actual.has_reference!=original.has_reference||actual.reference!=original.reference||!same(actual.chromosome,original.chromosome)||
             actual.parent!=(present?state:base(source->strings[source->reference_sequence.offset+uint64_t(actual.position-1)])))
            return fail(err,errc::invalid_graph,id,"owned terminal observation record changed");
          for(uint64_t a=0;a<original.allele_count;++a){
            if(!work.take())return false;
            if(source->alleles[original.alleles_begin+a]!=out.alleles[actual.alleles_begin+a])
              return fail(err,errc::invalid_graph,id,"owned terminal observation allele changed");
          }
          if(!add(report.verified_records,1,err))return false;
        }
      }
      if(e.mutation_count!=count+terminal)return fail(err,errc::invalid_graph,id,"owned terminal record coverage changed");
    }
    if(score!=view.total||ua!=view.ua_score)return fail(err,errc::invalid_graph,0,"owned sparse TOTAL/UA verification disagrees with index");
    report.verification.nodes=plan.nodes;report.verification.edges=plan.edges;report.verification.active_sites=view.sites.size();
    report.verification.score=score;report.verification.ua_score=ua;
  }
  if(!work.take(0))return false;
  report.verification.policy_ns=report.verify_ns>report.verification.semantics_ns?report.verify_ns-report.verification.semantics_ns:0;
  report.verification.total_ns=report.verify_ns;assigned.total_ns=report.prepare_ns+assigned.emit_ns+assigned.finalize_ns;
  report.completed=true;err={};return true;
}
}
