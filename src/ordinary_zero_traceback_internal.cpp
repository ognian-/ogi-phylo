#include "ordinary_zero_traceback_internal.hpp"
#include "working_fitch_search_internal.hpp"

namespace ogi_phylo::ordinary_zero_traceback_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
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
  buffer<uint8_t> source_leaves{scratch,true};buffer<genome_handle> chosen{scratch,true};
  buffer<genome_entry> entries{scratch,true};
  storage_pool pool;genome_store assigned;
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
  if(!work.take(0)||!pool.initialize(scratch,storage_backend::chain,err)||
      !assigned.initialize(scratch,pool,genome_mode::shared,err)||!chosen.resize(order.size(),err))return false;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;
    const auto id=order[at];const auto& node=tree.node_at(id);genome_handle selected_genome{};
    if(!at){
      if(!assigned.import_from(*boundary.storage,boundary.genome,selected_genome,err))return false;
    }else{
      const auto& incoming=tree.edge_at(node.parent_edge);const auto parent=remap[size_t(incoming.parent)];
      if(parent>=at)return fail(err,errc::invalid_graph,id,"zero traceback parent is not earlier");
      const auto row=view.node_to_row[size_t(id)]-1;const auto* support=view.support->row_at(size_t(row));
      entries.clear();uint64_t previous=none;
      // The canonical choice is deliberately identical to sparse publication:
      // prefer the current chosen parent if allowed, else the lowest mask bit.
      for(const auto& cell:support->cells){
        if(!work.take()||!add(report.support_records,1,err))return false;
        if(cell.site>=view.sites.size()||(previous!=none&&cell.site<=previous)||!cell.mask||cell.mask>15||
            (support->leaf&&(cell.mask&(cell.mask-1))))
          return fail(err,errc::invalid_graph,id,"zero traceback inside masks are invalid");
        previous=cell.site;const auto reference=view.support->reference(size_t(cell.site));
        if(cell.mask==reference)continue;
        const auto position=view.sites[size_t(cell.site)];bool present{};int32_t parent_base{};
        if(!assigned.lookup(chosen[size_t(parent)],position,present,parent_base,err,&report.genome)||
            !add(report.parent_lookups,1,err))return false;
        const auto ref=reference_base(*source,position);if(!present)parent_base=ref;
        if(parent_base<0||parent_base>3)return fail(err,errc::invalid_graph,id,"zero traceback parent base is invalid");
        uint8_t selected{};
        if(cell.mask&(1U<<unsigned(parent_base)))selected=uint8_t(parent_base);
        else while(selected<4&&!(cell.mask&(1U<<selected)))++selected;
        if(selected>3)return fail(err,errc::invalid_graph,id,"zero traceback optimum mask is empty");
        if(int(selected)!=ref){
          if(!put(entries,genome_entry{position,int32_t(selected)},scratch,err)||!add(report.assignment_records,1,err))return false;
        }
      }
      if(!work.take(0)||!assigned.from_entries(entries.data(),entries.size(),selected_genome,err))return false;
    }
    chosen[at]=selected_genome;scratch.note_copy(sizeof(genome_handle));
    if(node.kind==node_kind::leaf){
      int comparison{};if(!work.take()||!assigned.compare(chosen[at],source->genome_storage,
          source->nodes[node.source_node].genome,comparison,err,&report.genome))return false;
      if(comparison)return fail(err,errc::invalid_graph,id,"zero traceback changed a complete source leaf genome");
    }
    if(!add(report.nodes,1,err))return false;
  }
  uint64_t total{},ua{};
  for(size_t at=1;at<order.size();++at){
    if(!work.take())return false;const auto child=order[at];const auto& node=tree.node_at(child);
    const auto& edge=tree.edge_at(node.parent_edge);const auto parent=remap[size_t(edge.parent)];
    genome_difference_cursor cursor{};genome_difference difference{};
    if(parent>=at)return fail(err,errc::invalid_graph,child,"zero traceback comparison parent is not earlier");
    if(!assigned.begin_difference(chosen[size_t(parent)],chosen[at],cursor,err))return false;
    uint64_t changes{};
    while(assigned.next_difference(cursor,difference,&report.genome)){
      if(!work.take()||!add(changes,1,err)||!add(total,1,err)||
          (parent==0&&!add(ua,1,err))||!add(report.edge_differences,1,err))return false;
    }
    if(!add(report.edges,1,err))return false;
    if(!changes&&node.kind==node_kind::inner&&child!=tree.tree_root()){
      if(eligible_zero_internal_child(tree,child)){
        if(!put(staged,child,scratch,err)||!add(report.zero_internal_children,1,err))return false;
      }else if(!add(report.protected_zero_children,1,err))return false;
    }
  }
  if(total!=view.total||ua!=view.ua_score)
    return fail(err,errc::invalid_graph,0,"zero traceback complete TOTAL/UA differs from the current index");
  if(!work.take(0))return false;
  report.total=total;report.ua_score=ua;children=ogi::move(staged);report.completed=true;err={};return true;
}
} // namespace ogi_phylo::ordinary_zero_traceback_detail
