#include "ordinary_zero_traceback_internal.hpp"
#include "working_fitch_search_internal.hpp"

namespace ogi_phylo::ordinary_zero_traceback_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct csr_range {uint64_t begin{},count{};};
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,amount,"zero traceback counter overflows");
}
int reference_base(const graph& source,int32_t position) noexcept {
  const auto c=source.strings[source.reference_sequence.offset+uint64_t(position-1)];
  switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
struct meter {
  trace_metrics& report;uint64_t limit;error& err;ogi::stop_token stop;
  bool take(uint64_t count=1) noexcept {
    if(stop.stop_requested()){report.cancelled=true;return fail(err,errc::unsupported,report.work,"zero traceback cancelled");}
    if(report.work>limit||count>limit-report.work)
      return fail(err,errc::resource_limit,report.work,"zero traceback publication allowance exhausted");
    report.work+=count;return true;
  }
};
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,error& err) noexcept {
  if(out.size()>=__SIZE_MAX__/sizeof(T))return fail(err,errc::overflow,out.size(),"zero traceback record extent overflows");
  if(!out.push(value,err))return false;
  memory.note_copy(sizeof(T));return true;
}
}

bool eligible_zero_internal_child(const working_tree& tree,uint64_t child) noexcept {
  if(!tree.usable()||tree.trial_pending()||child>=tree.node_slots()||child==tree.root()||child==tree.tree_root())return false;
  const auto& node=tree.node_at(child);
  if(!node.active||node.kind!=node_kind::inner)return false;
  const auto* source=tree.source();if(!source)return false;
  if(node.source_node==spr_no_id)return true;
  if(node.source_node>=source->nodes.size())return false;
  const auto& original=source->nodes[node.source_node];
  return original.kind==node_kind::inner&&!original.sample_count&&!original.compat_sample_present;
}

bool collect_zero_internal_children(const working_tree& tree,
    const working_fitch_detail::sparse_publication_view& view,memory_budget& scratch,
    uint64_t max_work,buffer<uint64_t>& children,trace_metrics& report,error& err,
    ogi::stop_token stop) noexcept {
  report={};report.attempted=true;report.epoch=view.epoch;
  const auto began=clock_ns(),copy_begin=scratch.tracked_copy_bytes();
  struct account {
    memory_budget& memory;trace_metrics& report;uint64_t began,copied;
    ~account(){const auto now=clock_ns();report.total_ns=now>=began?now-began:0;
      const auto after=memory.tracked_copy_bytes();report.copy_bytes=after==__UINT64_MAX__?after:after-copied;
      report.provider_peak_bytes=memory.peak();report.provider_current_bytes=memory.current();
      if(!report.completed)report.total=report.ua_score=0;}
  } accounting{scratch,report,began,copy_begin};
  meter work{report,max_work,err,stop};
  const auto* source=tree.source();
  if(!tree.usable()||tree.trial_pending()||!source||!source->finalized||!source->memory||
      &scratch==source->memory||&scratch==tree.memory()||view.tree!=&tree||view.source!=source||
      !view.owner||!view.epoch||!view.support||!view.support->initialized()||
      view.sites.size()!=view.support->site_count()||view.row_to_node.size()!=tree.live_node_count()||
      view.node_to_row.size()!=tree.node_slots()||view.row_to_node.size()>view.support->row_capacity()||
      (view.sites.size()&&!view.sites.data)||(view.row_to_node.size()&&!view.row_to_node.data)||
      (view.node_to_row.size()&&!view.node_to_row.data))
    return fail(err,errc::invalid_graph,0,"zero traceback requires a fresh current whole ordinary index view");
  if(tree.node_slots()>__SIZE_MAX__||tree.live_node_count()>__SIZE_MAX__||source->nodes.size()>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"zero traceback geometry exceeds runtime ranges");
  if(source->reference_sequence.offset>source->strings.size()||
      source->reference_sequence.size>source->strings.size()-source->reference_sequence.offset)
    return fail(err,errc::invalid_graph,0,"zero traceback reference extent is invalid");
  const auto root=tree.root();const auto boundary=tree.boundary();
  if(root>=tree.node_slots())return fail(err,errc::invalid_graph,root,"zero traceback UA is absent");
  const auto& ua_node=tree.node_at(root);
  if(!ua_node.active||ua_node.kind!=node_kind::ua||ua_node.parent_edge!=spr_no_id||ua_node.child_count!=1||
      boundary.storage!=&source->genome_storage||boundary.genome.id!=ua_node.genome.id||
      boundary.genome.count!=ua_node.genome.count)
    return fail(err,errc::invalid_graph,root,"zero traceback needs the exact current fixed-UA boundary");
  buffer<uint64_t> remap{scratch,true},order{scratch,true},staged{scratch,true};
  buffer<uint8_t> source_leaves{scratch,true};
  buffer<genome_entry> values{scratch,true};buffer<csr_range> chosen{scratch,true};
  uint64_t maximum_records=boundary.genome.count;
  int checked_boundary{};
  if(!boundary.storage->compare(boundary.genome,*boundary.storage,boundary.genome,checked_boundary,err))return false;
  if(!work.take(0)||!remap.resize(size_t(tree.node_slots()),err)||
      !order.reserve(size_t(tree.live_node_count()),err)||!source_leaves.resize(size_t(source->nodes.size()),err))return false;
  for(size_t i=0;i<remap.size();++i){if(!work.take())return false;remap[i]=none;}
  remap[size_t(root)]=0;if(!put(order,root,scratch,err))return false;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;
    const auto id=order[at];const auto& node=tree.node_at(id);
    if(!node.active||id>=view.node_to_row.size()||!view.node_to_row[size_t(id)])
      return fail(err,errc::invalid_graph,id,"zero traceback current row is absent");
    const auto row=view.node_to_row[size_t(id)]-1;
    if(row>=view.row_to_node.size())return fail(err,errc::invalid_graph,id,"zero traceback row exceeds its current domain");
    const auto* support=view.support->row_at(size_t(row));
    if(view.row_to_node[size_t(row)]!=id||!support||
        support->degree!=node.child_count||support->leaf!=(node.kind==node_kind::leaf))
      return fail(err,errc::invalid_graph,id,"zero traceback support differs from current topology");
    if(id!=root&&!checked_add(maximum_records,support->cells.size(),maximum_records))
      return fail(err,errc::overflow,id,"canonical CSR record bound overflows");
    uint64_t count{};
    for(auto edge_id=node.first_child;edge_id!=spr_no_id;){
      if(!work.take())return false;
      if(edge_id>=tree.edge_slots()||count>=node.child_count)
        return fail(err,errc::invalid_graph,id,"zero traceback child list exceeds degree");
      const auto& edge=tree.edge_at(edge_id);
      if(!edge.active||edge.parent!=id||edge.child>=remap.size()||!tree.node_at(edge.child).active||
          tree.node_at(edge.child).parent_edge!=edge_id||remap[size_t(edge.child)]!=none)
        return fail(err,errc::invalid_graph,edge_id,"zero traceback child is inactive or repeated");
      remap[size_t(edge.child)]=order.size();if(!put(order,edge.child,scratch,err))return false;
      ++count;edge_id=edge.next;
    }
    if(count!=node.child_count||(node.kind==node_kind::leaf&&count)||
        (id!=root&&node.kind!=node_kind::leaf&&(node.kind!=node_kind::inner||!count)))
      return fail(err,errc::invalid_graph,id,"zero traceback node kind/degree is invalid");
    if(node.kind==node_kind::leaf){
      if(node.source_node>=source->nodes.size()||source->nodes[node.source_node].kind!=node_kind::leaf||
          source_leaves[size_t(node.source_node)])
        return fail(err,errc::invalid_graph,id,"zero traceback leaf lost its exact source observation");
      source_leaves[size_t(node.source_node)]=1;
    }
  }
  uint64_t expected_nodes{};
  if(!checked_add(tree.live_edge_count(),1,expected_nodes))
    return fail(err,errc::overflow,0,"zero traceback edge count overflows");
  if(order.size()!=tree.live_node_count()||order.size()!=expected_nodes)
    return fail(err,errc::invalid_graph,0,"zero traceback did not cover the whole current tree");
  for(uint64_t id=0;id<source->nodes.size();++id){
    if(!work.take())return false;
    if(source->nodes[id].kind==node_kind::leaf&&!source_leaves[size_t(id)])
      return fail(err,errc::invalid_graph,id,"zero traceback omitted an original source leaf");
  }
  for(size_t site=0;site<view.sites.size();++site){
    if(!work.take())return false;const auto position=view.sites[site];
    if(position<=0||uint64_t(position)>source->reference_sequence.size||(site&&view.sites[site-1]>=position))
      return fail(err,errc::invalid_graph,site,"zero traceback site coordinates are invalid");
    const auto ref=reference_base(*source,position);
    if(ref<0||view.support->reference(site)!=uint8_t(1U<<unsigned(ref)))
      return fail(err,errc::invalid_graph,site,"zero traceback reference basis changed");
  }
  if(maximum_records>__SIZE_MAX__/sizeof(genome_entry))
    return fail(err,errc::overflow,maximum_records,"canonical CSR allocation bound exceeds runtime range");
  if(!work.take(0)||!values.reserve(size_t(maximum_records),err)||
      !chosen.resize(size_t(tree.node_slots()),err))return false;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;
    const auto id=order[at];const auto& node=tree.node_at(id);const auto begin=values.size();
    if(!at){
      auto cursor=boundary.storage->begin(boundary.genome);genome_entry entry{};uint64_t count{},previous{};
      while(boundary.storage->next(cursor,entry,&report.genome)){
        if(!work.take())return false;
        if(entry.position<=0||uint64_t(entry.position)>source->reference_sequence.size||
            (count&&uint64_t(entry.position)<=previous)||entry.base<0||entry.base>3||
            entry.base==reference_base(*source,entry.position)||values.size()>=maximum_records)
          return fail(err,errc::invalid_graph,id,"canonical CSR UA entries are invalid or exceed its bound");
        if(!put(values,entry,scratch,err))return false;
        previous=uint64_t(entry.position);++count;
      }
      if(count!=boundary.genome.count)return fail(err,errc::invalid_graph,id,"canonical CSR UA cursor did not reach exact count/EOF");
    }else{
      const auto& incoming=tree.edge_at(node.parent_edge);const auto parent=remap[size_t(incoming.parent)];
      if(parent>=at)return fail(err,errc::invalid_graph,id,"canonical CSR parent is not earlier");
      const auto parent_range=chosen[size_t(incoming.parent)];
      if(parent_range.begin>values.size()||parent_range.count>values.size()-parent_range.begin)
        return fail(err,errc::invalid_graph,id,"canonical CSR parent range is invalid");
      const auto row=view.node_to_row[size_t(id)]-1;const auto* support=view.support->row_at(size_t(row));
      uint64_t previous=none;
      for(const auto& cell:support->cells){
        if(!work.take()||!add(report.support_records,1,err))return false;
        if(cell.site>=view.sites.size()||(previous!=none&&cell.site<=previous)||!cell.mask||cell.mask>15||
            (support->leaf&&(cell.mask&(cell.mask-1))))
          return fail(err,errc::invalid_graph,id,"canonical CSR inside masks are invalid");
        previous=cell.site;if(cell.mask==view.support->reference(size_t(cell.site)))continue;
        const auto position=view.sites[size_t(cell.site)];const auto ref=reference_base(*source,position);
        int32_t parent_base=ref;uint64_t lo=parent_range.begin,hi=lo+parent_range.count;
        if(!add(report.parent_lookups,1,err))return false;
        // Binary lookup avoids rescanning a long parent for sparse children.
        while(lo<hi){
          if(!work.take())return false;
          const auto middle=lo+(hi-lo)/2;
          if(values[size_t(middle)].position<position)lo=middle+1;else hi=middle;
        }
        if(lo<parent_range.begin+parent_range.count&&values[size_t(lo)].position==position)
          parent_base=values[size_t(lo)].base;
        uint8_t selected{};
        if(cell.mask&(1U<<unsigned(parent_base)))selected=uint8_t(parent_base);
        else while(selected<4&&!(cell.mask&(1U<<selected)))++selected;
        if(selected>3)return fail(err,errc::invalid_graph,id,"canonical CSR optimum mask is empty");
        if(int(selected)!=ref){
          if(values.size()>=maximum_records)
            return fail(err,errc::invalid_graph,id,"canonical CSR records exceed their explicit row bound");
          if(!put(values,genome_entry{position,int32_t(selected)},scratch,err)||
              !add(report.assignment_records,1,err))return false;
        }
      }
    }
    const auto count=values.size()-begin;
    chosen[size_t(id)]=count?csr_range{begin,count}:csr_range{};scratch.note_copy(sizeof(csr_range));
    if(node.kind==node_kind::leaf){
      const auto original=source->nodes[node.source_node].genome;
      int checked_leaf{};
      if(!source->genome_storage.compare(original,source->genome_storage,original,checked_leaf,err))return false;
      auto cursor=source->genome_storage.begin(original);genome_entry actual{};uint64_t seen{};
      while(source->genome_storage.next(cursor,actual,&report.genome)){
        if(!work.take())return false;
        if(seen>=count||values[begin+size_t(seen)].position!=actual.position||
            values[begin+size_t(seen)].base!=actual.base)
          return fail(err,errc::invalid_graph,id,"canonical CSR changed a complete source leaf genome");
        ++seen;
      }
      if(!work.take()||seen!=count||seen!=original.count)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,id,"canonical CSR leaf cursor did not reach exact equality/EOF");
    }
    if(!add(report.nodes,1,err))return false;
  }
  uint64_t total{},ua{};
  for(size_t at=1;at<order.size();++at){
    if(!work.take())return false;const auto child=order[at];const auto& node=tree.node_at(child);
    const auto parent=tree.edge_at(node.parent_edge).parent;
    const auto left=chosen[size_t(parent)],right=chosen[size_t(child)];
    uint64_t i{},j{},changes{};
    while(i<left.count||j<right.count){
      if(!work.take())return false;
      const auto lp=i<left.count?values[size_t(left.begin+i)].position:__INT32_MAX__;
      const auto rp=j<right.count?values[size_t(right.begin+j)].position:__INT32_MAX__;
      const auto position=i<left.count&&(j==right.count||lp<rp)?lp:rp;
      const auto ref=reference_base(*source,position);int32_t a=ref,b=ref;
      if(i<left.count&&lp==position)a=values[size_t(left.begin+i++)].base;
      if(j<right.count&&rp==position)b=values[size_t(right.begin+j++)].base;
      if(a!=b&&(!add(changes,1,err)||!add(total,1,err)||(parent==root&&!add(ua,1,err))))return false;
    }
    if(!add(report.edges,1,err))return false;
    if(!changes&&node.kind==node_kind::inner&&child!=tree.tree_root()){
      if(ordinary_zero_traceback_detail::eligible_zero_internal_child(tree,child)){
        if(!put(staged,child,scratch,err)||!add(report.zero_internal_children,1,err))return false;
      }else if(!add(report.protected_zero_children,1,err))return false;
    }
    if(!add(report.edge_differences,changes,err))return false;
  }
  if(total!=view.total||ua!=view.ua_score)
    return fail(err,errc::invalid_graph,0,"canonical CSR complete TOTAL/UA differs from the current index");
  if(!work.take(0))return false;
  children=ogi::move(staged);
  report.total=total;report.ua_score=ua;report.completed=true;err={};return true;
}
} // namespace ogi_phylo::ordinary_zero_traceback_detail
