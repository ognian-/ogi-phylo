#include <ogi_phylo/native_grammar_outside.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t no=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=no;}
struct outside_record {uint64_t node{},baseline{},masks{},edges{},edge_count{},next{no};};
struct sibling_option {uint64_t edge{},node{},state{},baseline{},masks{};};
struct sibling_group {size_t begin{},count{};};
struct witness_state {uint64_t state{},node{};};
template<class T> bool reserve_growth(buffer<T>& values,size_t wanted,error& e) noexcept {
  if(wanted<=values.capacity())return true;
  auto capacity=values.capacity();if(!capacity)capacity=16;
  while(capacity<wanted){if(capacity>__SIZE_MAX__/2){capacity=wanted;break;}capacity*=2;}
  return values.reserve(capacity,e);
}
bool soft_stop(native_grammar_outside_stop s) noexcept {
  return s==native_grammar_outside_stop::work_limit||s==native_grammar_outside_stop::product_limit||
    s==native_grammar_outside_stop::row_limit||s==native_grammar_outside_stop::context_limit;
}
}

struct native_grammar_outside::state {
  const graph* source;const graph* observations;const dag_fitch_chart* inside;
  memory_budget* owner;native_grammar_outside_limits limits;native_grammar_outside_report m{};
  dag_fitch_chart_metrics frame{};uint64_t incarnation{},source_root{},observation_root{};
  uint64_t observation_nodes{},observation_edges{},source_columns{};
  memory_budget* source_provider;memory_budget* observation_provider;
  text_ref source_reference{},observation_reference{};
  buffer<dag_fitch_chart_pattern_descriptor> patterns;
  buffer<outside_record> rows;buffer<uint8_t> masks;
  buffer<uint64_t> edges,heads,target;
  state(const graph& s,const graph& o,const dag_fitch_chart& c,memory_budget& memory,
      native_grammar_outside_limits l,native_grammar_port p) noexcept
    :source{&s},observations{&o},inside{&c},owner{&memory},limits{l},source_provider{s.memory},observation_provider{o.memory},patterns{memory},
      rows{memory},masks{memory},edges{memory},heads{memory},target{memory}{
    m.attempted=true;m.port=p;m.nodes=s.nodes.size();m.edges=s.edges.size();
    m.context_edges_retained=l.retain_context_edges;
    source_root=s.root;observation_root=o.root;observation_nodes=o.nodes.size();
    observation_edges=o.edges.size();source_columns=s.reference_sequence.size;
    source_reference=s.reference_sequence;observation_reference=o.reference_sequence;
  }
  bool invalid(error& e,uint64_t at,const char* why) noexcept {
    m.stop=native_grammar_outside_stop::invalid;m.initialized=false;
    return fail(e,errc::invalid_graph,at,why);
  }
  bool take(uint64_t n,error& e,ogi::stop_token stop) noexcept {
    if(stop.stop_requested()){m.stop=native_grammar_outside_stop::cancelled;m.cancelled=true;
      return fail(e,errc::resource_limit,m.work,"grammar outside cancelled");}
    if(n>limits.max_work-m.work){m.stop=native_grammar_outside_stop::work_limit;return false;}
    m.work+=n;return true;
  }
  bool allocation(error& e) noexcept {
    if(m.stop==native_grammar_outside_stop::none)m.stop=native_grammar_outside_stop::memory_limit;
    if(e.code==errc::none)fail(e,errc::resource_limit,m.work,"grammar outside allocation failed");
    return false;
  }
  void copied(uint64_t bytes) noexcept {
    if(!checked_add(m.copy_bytes,bytes,m.copy_bytes))m.copy_bytes=no;
  }
  bool compatible(const graph& s,const graph& o,const dag_fitch_chart& c,error& e) const noexcept {
    dag_fitch_chart_metrics now{};
    if(&s!=source||&o!=observations||&c!=inside||!incarnation||c.incarnation()!=incarnation||
       !s.finalized||!o.finalized||s.root!=source_root||o.root!=observation_root||
       s.memory!=source_provider||o.memory!=observation_provider||
       s.reference_sequence.offset!=source_reference.offset||o.reference_sequence.offset!=observation_reference.offset||
       o.reference_sequence.size!=observation_reference.size||
       s.nodes.size()!=m.nodes||s.edges.size()!=m.edges||s.reference_sequence.size!=source_columns||
       o.nodes.size()!=observation_nodes||o.edges.size()!=observation_edges||
       !c.is_pattern_basis_for(s,o)||!c.inspect(now,e)||!now.initialized||!now.completed||!now.optimal||
       now.objective!=dag_fitch_chart_objective::reference_ua||now.profile_basis||
       !now.pattern_descriptors_ready||now.extension.pending||now.extension.generation!=frame.extension.generation||
       now.patterns!=frame.patterns||now.states!=frame.states||now.combinations!=frame.combinations||
       now.best_score!=frame.best_score||now.work!=frame.work)
      return fail(e,errc::invalid_graph,0,"grammar outside Source/chart frame is stale or unsupported");
    return true;
  }
  bool next_product(error& e,ogi::stop_token stop) noexcept {
    if(!take(1,e,stop))return false;
    if(m.products==limits.max_products){m.stop=native_grammar_outside_stop::product_limit;return false;}
    ++m.products;return true;
  }
  bool append_context(buffer<uint64_t>& destination,uint64_t edge,error& e,ogi::stop_token stop) noexcept {
    if(!take(1,e,stop))return false;
    if(edge>=source->edges.size())return invalid(e,edge,"grammar outside witness edge is invalid");
    if(destination.size()>=limits.max_context_edges-edges.size()){
      m.stop=native_grammar_outside_stop::context_limit;return false;}
    if(!destination.push(edge,e))return allocation(e);copied(sizeof(uint64_t));return true;
  }
  bool append_inside(const sibling_option& option,buffer<uint64_t>& destination,
      buffer<witness_state>& stack,error& e,ogi::stop_token stop) noexcept {
    if(!append_context(destination,option.edge,e,stop))return false;
    stack.clear();if(!stack.push({option.state,option.node},e))return allocation(e);
    while(!stack.empty()){
      const auto current=stack[stack.size()-1];stack.pop();
      for(uint64_t at=0;;++at){
        if(!take(1,e,stop))return false;
        dag_fitch_chart_choice_row choice{};size_t copied{};
        if(!inside->copy_state_choices(current.state,at,&choice,1,copied,e))
          return invalid(e,current.state,"grammar outside cannot read a supporting inside state");
        if(!copied)break;
        if(choice.source_edge>=source->edges.size())return invalid(e,choice.source_edge,"grammar outside supporting edge is invalid");
        const auto& edge=source->edges[choice.source_edge];
        if(edge.parent!=current.node||edge.child!=choice.child_source_node)
          return invalid(e,choice.source_edge,"grammar outside supporting state has a different Source edge");
        if(!append_context(destination,choice.source_edge,e,stop))return false;
        if(stack.size()>=source->nodes.size())return invalid(e,current.node,"grammar outside supporting tree exceeds Source nodes");
        if(!stack.push({choice.child_state,choice.child_source_node},e))return allocation(e);
      }
    }
    return true;
  }
  bool retain(uint64_t destination,uint64_t baseline,const buffer<uint8_t>& profile,
      uint64_t ancestor,const buffer<sibling_option>& options,const buffer<sibling_group>& groups,
      const buffer<size_t>& selected,uint64_t continuation,buffer<uint64_t>& context,
      buffer<witness_state>& stack,error& e,ogi::stop_token stop) noexcept {
    uint64_t existing=no;
    for(auto id=heads[size_t(destination)];id!=no;id=rows[size_t(id)].next){
      if(!take(1,e,stop))return false;bool same=true;
      for(size_t p=0;p<profile.size();++p){if(!take(1,e,stop))return false;
        if(masks[size_t(rows[size_t(id)].masks)+p]!=profile[p]){same=false;break;}}
      if(same){existing=id;++m.deduplicated;if(baseline>=rows[size_t(id)].baseline)return true;break;}
    }
    if(existing==no&&rows.size()>=limits.max_rows){m.stop=native_grammar_outside_stop::row_limit;return false;}
    if(limits.retain_context_edges){
      context.clear();
      if(ancestor!=no){const auto from=rows[size_t(ancestor)];
        for(uint64_t i=0;i<from.edge_count;++i)
          if(!append_context(context,edges[size_t(from.edges+i)],e,stop))return false;
      }
      for(size_t g=0;g<groups.size();++g)
        if(!append_inside(options[selected[g]],context,stack,e,stop))return false;
      if(continuation!=no&&!append_context(context,continuation,e,stop))return false;
    }
    if(!take(context.size()+profile.size()+1,e,stop))return false;
    const auto edge_begin=edges.size();uint64_t edge_end{};
    if(!checked_add(edge_begin,context.size(),edge_end)||edge_end>__SIZE_MAX__)
      return invalid(e,edge_begin,"grammar outside context extent overflows");
    if(!reserve_growth(edges,size_t(edge_end),e))return allocation(e);
    if(existing!=no){for(const auto edge:context)if(!edges.push(edge,e))return allocation(e);
      auto& row=rows[size_t(existing)];row.baseline=baseline;row.edges=edge_begin;row.edge_count=context.size();
    }else{
      uint64_t mask_end{};
      if(!checked_add(masks.size(),profile.size(),mask_end)||mask_end>__SIZE_MAX__)
        return invalid(e,masks.size(),"grammar outside mask extent overflows");
      if(!reserve_growth(masks,size_t(mask_end),e)||!reserve_growth(rows,rows.size()+1,e)||
         (destination==source->nodes.size()&&!reserve_growth(target,target.size()+1,e)))return allocation(e);
      const auto mask_begin=masks.size();for(const auto mask:profile)if(!masks.push(mask,e))return allocation(e);
      for(const auto edge:context)if(!edges.push(edge,e))return allocation(e);
      const auto id=rows.size();if(!rows.push({destination,baseline,mask_begin,edge_begin,context.size(),heads[size_t(destination)]},e))return allocation(e);
      heads[size_t(destination)]=id;if(destination==source->nodes.size()&&!target.push(id,e))return allocation(e);
    }
    m.rows=rows.size();m.target_rows=target.size();m.context_edges=edges.size();m.mask_cells=masks.size();
    uint64_t bytes{};if(checked_mul(context.size(),sizeof(uint64_t),bytes)&&
       checked_add(bytes,existing==no?profile.size():0,bytes))copied(bytes);else m.copy_bytes=no;
    return true;
  }
  bool enumerate(memory_budget& scratch,error& e,ogi::stop_token stop) noexcept;
};

bool native_grammar_outside::state::enumerate(memory_budget& scratch,error& e,ogi::stop_token stop) noexcept {
  const auto n=source->nodes.size();
  buffer<uint8_t> cone{scratch,true},joined{scratch,true};
  buffer<uint64_t> queue{scratch,true},continuations{scratch,true},context{scratch,true};
  buffer<sibling_option> options{scratch,true};buffer<sibling_group> groups{scratch,true};
  buffer<size_t> selected{scratch,true};buffer<uint8_t> option_masks{scratch,true};
  buffer<dag_fitch_chart_profile_cell> cells{scratch,true};buffer<witness_state> stack{scratch,true};
  uint64_t preparation{};
  if(!checked_add(n,patterns.size(),preparation))return invalid(e,n,"grammar outside scratch extent overflows");
  if(!take(preparation,e,stop))return false;
  if(!cone.resize(size_t(n),e)||!joined.resize(patterns.size(),e)||!cells.resize(patterns.size(),e)||
     !queue.push(m.port.parent,e))return allocation(e);
  cone[size_t(m.port.parent)]=1;
  bool proper=false;
  for(size_t at=0;at<queue.size();++at){const auto node_id=queue[at];const auto& node=source->nodes[node_id];++m.ancestor_nodes;
    if(!take(1,e,stop))return false;
    if(node_id!=source->root&&node.outgoing_count>1&&
       source->edges[source->outgoing[node.outgoing_begin]].clade!=
       source->edges[source->outgoing[node.outgoing_begin+node.outgoing_count-1]].clade)proper=true;
    for(uint64_t i=0;i<node.incoming_count;++i){if(!take(1,e,stop))return false;
      const auto edge_id=source->incoming[node.incoming_begin+i];const auto parent=source->edges[edge_id].parent;
      if(!cone[size_t(parent)]){cone[size_t(parent)]=1;if(!queue.push(parent,e))return allocation(e);}
    }
  }
  if(!cone[size_t(source->root)])return invalid(e,m.port.parent,"grammar outside port is not root reachable");
  if(!proper){m.stop=native_grammar_outside_stop::unsupported;
    return fail(e,errc::unsupported,m.port.parent,"grammar outside requires a strict proper named-leaf region");}
  m.initialized=true;
  for(size_t p=0;p<patterns.size();++p)joined[p]=uint8_t(1u<<patterns[p].reference);
  const auto& ua=source->nodes[source->root];
  for(uint64_t i=0;i<ua.outgoing_count;++i){if(!take(1,e,stop))return false;
    const auto edge_id=source->outgoing[ua.outgoing_begin+i];const auto child=source->edges[edge_id].child;
    if(!cone[size_t(child)])continue;
    if(!next_product(e,stop)||!retain(child,0,joined,no,options,groups,selected,edge_id,context,stack,e,stop))return false;
  }
  for(uint64_t at=0;at<source->topological.size();++at){if(!take(1,e,stop))return false;
    const auto node_id=source->topological[at];if(node_id==source->root||!cone[size_t(node_id)])continue;
    const auto& node=source->nodes[node_id];options.clear();groups.clear();selected.clear();option_masks.clear();continuations.clear();
    uint64_t omitted=no;const bool is_target=node_id==m.port.parent;
    if(is_target)omitted=m.port.clade;
    else for(uint64_t i=0;i<node.outgoing_count;++i){if(!take(1,e,stop))return false;
      const auto id=source->outgoing[node.outgoing_begin+i];const auto& edge=source->edges[id];
      if(cone[size_t(edge.child)]){
        if(omitted!=no&&omitted!=edge.clade)return invalid(e,node_id,"grammar outside ancestor has coupled continuation groups");
        omitted=edge.clade;
      }
    }
    if(omitted==no||heads[size_t(node_id)]==no)return invalid(e,node_id,"grammar outside ancestor continuation is unavailable");
    bool found=false;
    for(uint64_t i=0;i<node.outgoing_count;){const auto first_edge=source->outgoing[node.outgoing_begin+i];
      const auto clade=source->edges[first_edge].clade;const auto begin=options.size();
      do {if(!take(1,e,stop))return false;const auto edge_id=source->outgoing[node.outgoing_begin+i];const auto& edge=source->edges[edge_id];
        if(edge.clade==omitted){found=true;if(!is_target&&cone[size_t(edge.child)]&&!continuations.push(edge_id,e))return allocation(e);}
        else {dag_fitch_chart_node_metrics info{};
          if(!inside->inspect_node(edge.child,info,e)||!info.frontier_complete||!info.frontier_rows)
            return invalid(e,edge.child,"grammar outside needs complete sibling frontiers");
          for(uint64_t ordinal=0;ordinal<info.frontier_rows;++ordinal){
            if(!take(patterns.size()+1,e,stop))return false;
            dag_fitch_chart_frontier_row row{};size_t copied{};
            if(!inside->inspect_frontier(edge.child,ordinal,row,e)||
               !inside->copy_profile(edge.child,ordinal,0,cells.data(),cells.size(),copied,e)||copied!=patterns.size())
              return invalid(e,edge.child,"grammar outside sibling profile is unavailable");
            uint64_t copied_bytes{};
            if(checked_mul(copied,sizeof(dag_fitch_chart_profile_cell),copied_bytes))this->copied(copied_bytes);
            else m.copy_bytes=no;
            const auto mask_begin=option_masks.size();
            for(size_t p=0;p<patterns.size();++p){const auto& cell=cells[p];const auto& pattern=patterns[p];
              if(cell.pattern!=p||cell.representative_site!=pattern.representative_site||cell.weight!=pattern.weight||
                 cell.reference!=pattern.reference||!cell.mask||cell.mask>15)
                return invalid(e,p,"grammar outside sibling uses a different full pattern basis");
              if(!option_masks.push(cell.mask,e))return allocation(e);
              this->copied(1);
            }
            if(!options.push({edge_id,edge.child,row.state_id,row.baseline,mask_begin},e))return allocation(e);
          }
        }
        ++i;
      }while(i<node.outgoing_count&&source->edges[source->outgoing[node.outgoing_begin+i]].clade==clade);
      if(clade!=omitted){if(options.size()==begin)return invalid(e,node_id,"grammar outside sibling group is empty");
        if(!groups.push({begin,options.size()-begin},e)||!selected.push(begin,e))return allocation(e);}
    }
    if(!found||(!is_target&&continuations.empty()))return invalid(e,node_id,"grammar outside port has no actual Source group");
    if(is_target&&!continuations.push(no,e))return allocation(e);
    for(const auto continuation:continuations){const auto destination=is_target?n:source->edges[continuation].child;
      for(auto ancestor=heads[size_t(node_id)];ancestor!=no;ancestor=rows[size_t(ancestor)].next){
        for(size_t g=0;g<groups.size();++g)selected[g]=groups[g].begin;
        bool more=true;
        while(more){if(!next_product(e,stop))return false;uint64_t baseline=rows[size_t(ancestor)].baseline;
          for(size_t g=0;g<groups.size();++g){if(!take(1,e,stop))return false;
            if(!checked_add(baseline,options[selected[g]].baseline,baseline)||baseline==no)
              return invalid(e,node_id,"grammar outside baseline overflows");}
          for(size_t p=0;p<patterns.size();++p){
            uint64_t support[4]{};const auto incoming=masks[size_t(rows[size_t(ancestor)].masks)+p];
            if(!take(4,e,stop))return false;for(unsigned s=0;s<4;++s)support[s]=bool(incoming&(1u<<s));
            for(size_t g=0;g<groups.size();++g){if(!take(4,e,stop))return false;
              const auto mask=option_masks[size_t(options[selected[g]].masks)+p];
              for(unsigned s=0;s<4;++s)support[s]+=bool(mask&(1u<<s));}
            auto best=support[0];for(unsigned s=1;s<4;++s)if(support[s]>best)best=support[s];
            uint8_t mask{};for(unsigned s=0;s<4;++s)if(support[s]==best)mask|=uint8_t(1u<<s);
            joined[p]=mask;uint64_t delta{};
            if(!checked_mul(uint64_t(groups.size())+1-best,patterns[p].weight,delta)||
               !checked_add(baseline,delta,baseline)||baseline==no)return invalid(e,p,"grammar outside weighted join overflows");
          }
          if(!retain(destination,baseline,joined,ancestor,options,groups,selected,continuation,context,stack,e,stop))return false;
          more=false;
          for(size_t g=groups.size();g;){--g;++selected[g];if(selected[g]<groups[g].begin+groups[g].count){more=true;break;}
            selected[g]=groups[g].begin;}
        }
      }
    }
    if(is_target){m.completed=true;return true;}
  }
  return invalid(e,m.port.parent,"grammar outside target was absent from Source order");
}

native_grammar_outside::~native_grammar_outside(){reset();}
void native_grammar_outside::reset() noexcept {
  if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
}
bool native_grammar_outside::initialize(const graph& source,const graph& observations,const dag_fitch_chart& inside,
    native_grammar_port port,memory_budget& owner,memory_budget& scratch,native_grammar_outside_limits limits,
    native_grammar_outside_report& report,error& e,ogi::stop_token stop) noexcept {
  e={};
  if(state_||&owner==&scratch||&owner==source.memory||&scratch==source.memory||&owner==observations.memory||&scratch==observations.memory||
     inside.is_owner_provider(owner)||inside.is_owner_provider(scratch)||
     !finite(owner.limit())||!finite(scratch.limit())||!finite(limits.max_nodes)||!finite(limits.max_edges)||
     !finite(limits.max_patterns)||!finite(limits.max_work)||!finite(limits.max_products)||!finite(limits.max_rows)||!finite(limits.max_context_edges))
    return fail(e,errc::invalid_graph,0,"grammar outside needs a fresh owner and distinct finite providers/limits");
  report={};report.attempted=true;report.port=port;
  dag_fitch_chart_metrics frame{};
  if(!source.finalized||!observations.finalized||source.root>=source.nodes.size()||port.parent>=source.nodes.size()||
     port.parent==source.root||port.clade==no||source.nodes[port.parent].kind!=node_kind::inner||source.nodes.size()>limits.max_nodes||
     source.edges.size()>limits.max_edges||source.nodes.size()>=__SIZE_MAX__||!inside.incarnation()||
     !inside.is_pattern_basis_for(source,observations)||!inside.inspect(frame,e)||!frame.initialized||!frame.completed||!frame.optimal||
     !frame.pattern_descriptors_ready||frame.profile_basis||frame.objective!=dag_fitch_chart_objective::reference_ua||
     frame.extension.pending||frame.nodes!=source.nodes.size()||frame.edges!=source.edges.size()||
     frame.sites!=source.reference_sequence.size||frame.sites!=observations.reference_sequence.size||
     frame.patterns>limits.max_patterns||frame.patterns>__SIZE_MAX__){
    report.stop=native_grammar_outside_stop::unsupported;
    return fail(e,errc::unsupported,port.parent,"grammar outside requires a proper port and completed ordinary full-basis chart");}
  const auto owner_copy_begin=owner.tracked_copy_bytes(),scratch_copy_begin=scratch.tracked_copy_bytes();
  auto* raw=owner.allocate(sizeof(state),e);if(!raw){report.stop=native_grammar_outside_stop::memory_limit;return false;}
  memory_=&owner;state_=::new(raw) state{source,observations,inside,owner,limits,port};auto& s=*state_;
  s.frame=frame;s.incarnation=inside.incarnation();s.m.patterns=frame.patterns;s.m.original_columns=frame.sites;
  const auto began=clock_ns();bool okay=false;uint64_t preparation{};
  if(!checked_add(source.nodes.size(),frame.patterns,preparation)||!checked_add(preparation,1,preparation))
    s.invalid(e,frame.patterns,"grammar outside preparation extent overflows");
  else if(s.take(preparation,e,stop)){
    if(!s.patterns.resize(size_t(frame.patterns),e)||!s.heads.resize(size_t(source.nodes.size()+1),e))s.allocation(e);
    else {for(auto& head:s.heads)head=no;size_t copied{};uint64_t weight{};bool valid=true;
      if(!inside.copy_patterns(0,s.patterns.data(),s.patterns.size(),copied,e)||copied!=s.patterns.size())valid=false;
      uint64_t copied_bytes{};if(checked_mul(copied,sizeof(dag_fitch_chart_pattern_descriptor),copied_bytes))s.copied(copied_bytes);
      else s.m.copy_bytes=no;
      for(size_t p=0;valid&&p<s.patterns.size();++p){const auto& descriptor=s.patterns[p];
        if(descriptor.pattern!=p||!descriptor.weight||!descriptor.representative_site||descriptor.representative_site>frame.sites||
           descriptor.reference>3||!checked_add(weight,descriptor.weight,weight))valid=false;}
      if(!valid||weight!=frame.sites)s.invalid(e,weight,"grammar outside full original pattern descriptors are invalid");
      else {bool found=false,scanned=true;const auto& parent=source.nodes[port.parent];
        for(uint64_t i=0;i<parent.outgoing_count;++i){if(!s.take(1,e,stop)){scanned=false;break;}
          if(source.edges[source.outgoing[parent.outgoing_begin+i]].clade==port.clade)found=true;}
        if(scanned){if(found)okay=s.enumerate(scratch,e,stop);
          else {s.m.stop=native_grammar_outside_stop::unsupported;
            fail(e,errc::unsupported,port.clade,"grammar outside port has no actual Source child group");}}
      }
    }
  }
  s.m.total_ns=clock_ns()-began;s.m.owner_current_bytes=owner.current();s.m.owner_peak_bytes=owner.peak();
  const auto owner_copy_end=owner.tracked_copy_bytes(),scratch_copy_end=scratch.tracked_copy_bytes();
  if(owner_copy_begin==no||scratch_copy_begin==no||owner_copy_end==no||scratch_copy_end==no||
     owner_copy_end<owner_copy_begin||scratch_copy_end<scratch_copy_begin||
     !checked_add(s.m.copy_bytes,owner_copy_end-owner_copy_begin,s.m.copy_bytes)||
     !checked_add(s.m.copy_bytes,scratch_copy_end-scratch_copy_begin,s.m.copy_bytes))s.m.copy_bytes=no;
  s.m.scratch_current_bytes=scratch.current();s.m.scratch_peak_bytes=scratch.peak();report=s.m;
  if(!okay&&soft_stop(s.m.stop)){e={};return true;}return okay;
}
bool native_grammar_outside::inspect(native_grammar_outside_report& report,error& e) const noexcept {
  if(!state_)return fail(e,errc::invalid_graph,0,"grammar outside owner is unavailable");
  if(state_->m.initialized&&!state_->compatible(*state_->source,*state_->observations,*state_->inside,e))return false;
  report=state_->m;report.owner_current_bytes=memory_->current();report.owner_peak_bytes=memory_->peak();e={};return true;
}
bool native_grammar_outside::inspect_row(uint64_t ordinal,native_grammar_outside_row& out,error& e) const noexcept {
  if(!state_||!state_->m.initialized||ordinal>=state_->target.size())return fail(e,errc::invalid_graph,ordinal,"grammar outside row is unavailable");
  const auto& s=*state_;if(!s.compatible(*s.source,*s.observations,*s.inside,e))return false;
  const auto& row=s.rows[size_t(s.target[size_t(ordinal)])];out={ordinal,row.baseline,row.edge_count};e={};return true;
}
bool native_grammar_outside::copy_profile(uint64_t ordinal,uint64_t first,dag_fitch_chart_profile_cell* cells,size_t capacity,size_t& copied,error& e) const noexcept {
  if(!state_||!state_->m.initialized||ordinal>=state_->target.size()||first>state_->patterns.size()||(!cells&&capacity))
    return fail(e,errc::invalid_graph,ordinal,"grammar outside profile page is unavailable");
  const auto& s=*state_;if(!s.compatible(*s.source,*s.observations,*s.inside,e))return false;
  const auto& row=s.rows[size_t(s.target[size_t(ordinal)])];
  const auto remaining=s.patterns.size()-size_t(first);const auto count=remaining<capacity?remaining:capacity;
  for(size_t i=0;i<count;++i){const auto p=size_t(first)+i;const auto& d=s.patterns[p];cells[i]={p,d.representative_site,d.weight,d.reference,s.masks[size_t(row.masks)+p]};}
  copied=count;e={};return true;
}
bool native_grammar_outside::copy_context_edges(uint64_t ordinal,uint64_t first,uint64_t* edges,size_t capacity,size_t& copied,error& e) const noexcept {
  if(!state_||!state_->m.initialized||ordinal>=state_->target.size()||(!edges&&capacity))return fail(e,errc::invalid_graph,ordinal,"grammar outside context page is unavailable");
  const auto& s=*state_;if(!s.compatible(*s.source,*s.observations,*s.inside,e))return false;
  if(!s.limits.retain_context_edges)
    return fail(e,errc::unsupported,ordinal,"grammar outside context edges were not retained");
  const auto& row=s.rows[size_t(s.target[size_t(ordinal)])];
  if(first>row.edge_count)return fail(e,errc::invalid_graph,first,"grammar outside context offset is invalid");
  const auto remaining=row.edge_count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
  for(size_t i=0;i<count;++i)edges[i]=s.edges[size_t(row.edges+first+i)];copied=count;e={};return true;
}
bool native_grammar_outside::query(const graph& source,const graph& observations,const dag_fitch_chart& inside,
    uint64_t baseline,const uint8_t* masks,size_t count,native_grammar_outside_query& out,error& e,
    ogi::stop_token stop,uint64_t max_call_work) noexcept {
  e={};out={};
  if(!state_||!state_->m.initialized||baseline==no||count!=state_->patterns.size()||(!masks&&count)){
    out.stop=native_grammar_outside_stop::invalid;return fail(e,errc::invalid_graph,0,"grammar outside query needs an initialized full-basis regional profile");}
  auto& s=*state_;
  if(!s.compatible(source,observations,inside,e)){out.stop=native_grammar_outside_stop::stale;return false;}
  if(s.m.queries==no){out.stop=native_grammar_outside_stop::invalid;
    return fail(e,errc::overflow,0,"grammar outside query counter overflows");}
  ++s.m.queries;out.lower_available=true;
  const auto allowance=max_call_work<s.limits.max_work-s.m.work?max_call_work:s.limits.max_work-s.m.work;
  const auto take=[&](uint64_t amount) noexcept {
    if(stop.stop_requested()){out.stop=native_grammar_outside_stop::cancelled;out.cancelled=true;
      fail(e,errc::resource_limit,out.work,"grammar outside query cancelled");return false;}
    if(amount>allowance-out.work){out.stop=native_grammar_outside_stop::work_limit;return false;}
    out.work+=amount;s.m.work+=amount;s.m.query_work+=amount;return true;
  };
  if(!take(1))return !out.cancelled;
  for(size_t p=0;p<count;++p){if(!take(1))return !out.cancelled;
    if(!masks[p]||masks[p]>15){out.stop=native_grammar_outside_stop::invalid;out.lower_available=false;
      return fail(e,errc::invalid_graph,p,"grammar outside query mask is not a four-state nonempty mask");}}
  for(size_t ordinal=0;ordinal<s.target.size();++ordinal){if(!take(1))return !out.cancelled;
    const auto& row=s.rows[size_t(s.target[ordinal])];uint64_t value{};
    if(!checked_add(baseline,row.baseline,value)||value==no){out.stop=native_grammar_outside_stop::invalid;out.lower_available=false;
      return fail(e,errc::overflow,ordinal,"grammar outside query baseline overflows");}
    for(size_t p=0;p<count;++p){if(!take(1))return !out.cancelled;
      if(!(masks[p]&s.masks[size_t(row.masks)+p])&&(!checked_add(value,s.patterns[p].weight,value)||value==no)){
        out.stop=native_grammar_outside_stop::invalid;out.lower_available=false;return fail(e,errc::overflow,p,"grammar outside query score overflows");}}
    ++out.rows_evaluated;if(!out.upper_available||value<out.upper_bound){out.upper_available=true;out.upper_bound=value;out.row=ordinal;}
  }
  out.complete=s.m.completed;out.exact=out.complete&&out.upper_available;
  if(out.exact)out.lower_bound=out.upper_bound;else out.stop=s.m.stop;
  return true;
}
} // namespace ogi_phylo
