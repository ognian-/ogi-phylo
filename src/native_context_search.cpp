#include "native_context_search_internal.hpp"
#include <ogi/ranges.hpp>

namespace ogi_phylo::native_context_detail {
uint64_t state::weighted(uint64_t bits,uint64_t w) const noexcept {
  if(!bits)return 0;if(words[size_t(w)].uniform)return uint64_t(__builtin_popcountll(bits))*words[size_t(w)].uniform;
  uint64_t sum{};while(bits){const auto at=unsigned(__builtin_ctzll(bits));sum+=column_weights[size_t(w*64+at)];bits&=bits-1;}return sum;
}
uint64_t state::mask_at(uint64_t n,uint64_t s,uint64_t w,bool trial) const noexcept {
  const auto at=size_t((n*4+s)*word_count+w);return trial&&done[size_t(n)]==generation?trial_masks[at]:masks[at];
}
bool state::calculate(uint64_t id,bool trial,uint64_t& own) noexcept {
  const auto& n=nodes[size_t(id)];auto& out=trial?trial_masks:masks;own=0;
  if(!n.children){
    if(n.witness_leaf>=ordinals().size()||ordinals()[size_t(n.witness_leaf)]==none)return fail(err,errc::invalid_graph,id,"native context empty/unobserved terminal");
    const auto l=ordinals()[size_t(n.witness_leaf)];for(unsigned s=0;s<4;++s)for(uint64_t w=0;w<word_count;++w){if(!take())return false;out[size_t((id*4+s)*word_count+w)]=leaf_planes[size_t((l*4+s)*word_count+w)];}return true;
  }
  if(n.children==2){
    const auto a=n.first,b=nodes[size_t(a)].next;
    for(uint64_t w=0;w<word_count;++w){
      if(!take(8))return false;uint64_t left[4]{},right[4]{},same[4]{},any{};
      for(unsigned s=0;s<4;++s){left[s]=mask_at(a,s,w,trial);right[s]=mask_at(b,s,w,trial);same[s]=left[s]&right[s];any|=same[s];}
      const auto empty=words[size_t(w)].valid&~any;
      for(unsigned s=0;s<4;++s)out[size_t((id*4+s)*word_count+w)]=same[s]|((left[s]|right[s])&empty);
      own+=weighted(empty,w);
    }return true;
  }
  for(uint64_t w=0;w<word_count;++w){
    uint64_t chosen[4]{};auto pending=words[size_t(w)].valid;
    while(pending){const auto bit=unsigned(__builtin_ctzll(pending));const auto flag=uint64_t{1}<<bit;pending&=pending-1;uint64_t support[4]{};
      for(auto child=n.first;child!=none;child=nodes[size_t(child)].next){if(!take(4))return false;for(unsigned s=0;s<4;++s)support[s]+=bool(mask_at(child,s,w,trial)&flag);}
      auto maximum=support[0];for(unsigned s=1;s<4;++s)if(support[s]>maximum)maximum=support[s];
      for(unsigned s=0;s<4;++s)if(support[s]==maximum)chosen[s]|=flag;own+=(n.children-maximum)*column_weights[size_t(w*64+bit)];
    }
    for(unsigned s=0;s<4;++s)out[size_t((id*4+s)*word_count+w)]=chosen[s];
  }return true;
}
uint64_t state::attached(uint64_t candidate_root,bool trial) const noexcept {
  uint64_t sum=report.baseline_constant;
  for(uint64_t w=0;w<word_count;++w){uint64_t common{};for(unsigned s=0;s<4;++s)common|=mask_at(candidate_root,s,w,trial)&outside_planes[size_t(s*word_count+w)];sum+=weighted(words[size_t(w)].valid&~common,w);}return sum;
}
bool state::initialize_cache() noexcept {
  queue.clear();for(size_t i=0;i<nodes.size();++i){costs[i]=0;remaining[i]=0;}
  if(!queue.push(root,err))return false;remaining[size_t(root)]=1;
  for(size_t at=0;at<queue.size();++at){if(!take())return false;const auto id=queue[at];const auto& n=nodes[size_t(id)];uint64_t count{};
    if(!n.active)return fail(err,errc::invalid_graph,id,"native context topology reaches inactive row");
    for(auto c=n.first;c!=none;c=nodes[size_t(c)].next){if(c>=slots||nodes[size_t(c)].parent!=id||remaining[size_t(c)]||++count>n.children)return fail(err,errc::invalid_graph,id,"native context topology is not a TREE");remaining[size_t(c)]=1;if(!queue.push(c,err))return false;}
    if(count!=n.children)return fail(err,errc::invalid_graph,id,"native context child count differs");
  }
  base_internal=0;for(size_t at=queue.size();at-- >0;){const auto id=queue[at];if(!calculate(id,false,costs[size_t(id)]))return false;base_internal+=costs[size_t(id)];}
  if(!take(word_count))return false;current_score=base_internal+attached(root,false);return true;
}
bool state::legal(uint64_t source,uint64_t destination,bool root_edge) noexcept {
  if(!take())return false;
  if(source>=slots||destination>=slots||source==root||source==destination||!nodes[size_t(source)].active||!nodes[size_t(destination)].active||(!root_edge&&destination==root))return false;
  const auto parent=nodes[size_t(source)].parent;if(parent==none||nodes[size_t(parent)].children<2)return false;
  if(nodes[size_t(parent)].children==2&&(destination==parent||nodes[size_t(destination)].parent==parent))return false;
  for(auto id=destination;id!=none;id=nodes[size_t(id)].parent){if(!take())return false;if(id==source)return false;}return true;
}
bool state::save_for_edit(edit& move,uint64_t id) noexcept {
  if(id==none)return true;
  for(size_t i=0;i<move.count;++i)if(move.saved[i].id==id)return true;
  if(id>=slots||move.count==16)return fail(err,errc::invalid_graph,id,"native context constant edit log overflow");
  move.saved[move.count++]={id,nodes[size_t(id)]};return true;
}
bool state::replace_slot(edit& move,uint64_t parent,uint64_t old,uint64_t fresh,const local_node& old_slot) noexcept {
  const auto previous=old_slot.previous,next=old_slot.next;
  if(!save_for_edit(move,old)||!save_for_edit(move,fresh)||!save_for_edit(move,parent)||
     !save_for_edit(move,previous)||!save_for_edit(move,next))return false;
  auto& n=nodes[size_t(fresh)];n.parent=parent;n.previous=previous;n.next=next;
  if(parent==none)root=fresh;else{auto& p=nodes[size_t(parent)];if(p.first==old)p.first=fresh;if(p.last==old)p.last=fresh;}
  if(previous!=none)nodes[size_t(previous)].next=fresh;
  if(next!=none)nodes[size_t(next)].previous=fresh;
  return true;
}
bool state::begin(uint64_t source,uint64_t destination,edit& move) noexcept {
  move={};move.root=root;move.active=true;
  const auto save=[&](uint64_t id) noexcept {return save_for_edit(move,id);};
  const auto parent=nodes[size_t(source)].parent;uint64_t graft{};
  if(nodes[size_t(parent)].children==2){
    const auto sibling=nodes[size_t(parent)].first==source?nodes[size_t(source)].next:nodes[size_t(parent)].first;
    move.old_changed=nodes[size_t(parent)].parent;graft=parent;
    if(!replace_slot(move,move.old_changed,parent,sibling,nodes[size_t(parent)])||!save(source)||!save(parent))return false;nodes[size_t(parent)]={};
  }else{
    auto& p=nodes[size_t(parent)];const auto previous=nodes[size_t(source)].previous,next=nodes[size_t(source)].next;
    if(!save(parent)||!save(source)||!save(previous)||!save(next))return false;
    if(previous!=none)nodes[size_t(previous)].next=next;else p.first=next;
    if(next!=none)nodes[size_t(next)].previous=previous;else p.last=previous;--p.children;move.old_changed=parent;
    graft=none;for(uint64_t n=0;n<slots;++n)if(!nodes[size_t(n)].active){graft=n;break;}
    if(graft==none||!save(graft))return fail(err,errc::resource_limit,slots,"native context local graft slots exhausted");
  }
  nodes[size_t(source)].parent=nodes[size_t(source)].previous=nodes[size_t(source)].next=none;
  const auto destination_parent=nodes[size_t(destination)].parent;
  if(!replace_slot(move,destination_parent,destination,graft,nodes[size_t(destination)])||!save(destination))return false;
  auto& g=nodes[size_t(graft)];g.active=true;g.witness_leaf=none;g.first=destination;g.last=source;g.children=2;
  auto& a=nodes[size_t(destination)];a.parent=graft;a.previous=none;a.next=source;
  auto& b=nodes[size_t(source)];b.parent=graft;b.previous=destination;b.next=none;move.graft=graft;return true;
}
bool state::begin_exchange(uint64_t source,uint64_t destination,edit& move) noexcept {
  // The source occupies an inner child slot and the destination a slot of
  // its parent. Capture both old slots before either replacement changes them.
  if(source>=slots||destination>=slots)
    return fail(err,errc::invalid_graph,source,"native context exchange child outside local topology");
  const auto source_slot=nodes[size_t(source)],destination_slot=nodes[size_t(destination)];
  const auto inner=source_slot.parent,outer=destination_slot.parent;
  if(inner>=slots||outer>=slots)return fail(err,errc::invalid_graph,source,"unattached native context exchange child");
  const auto& connector=nodes[size_t(inner)];
  const auto& parent=nodes[size_t(outer)];
  if(connector.parent!=outer||destination==inner||connector.children<2||parent.children<2||
     (connector.children==2&&parent.children==2))
    return fail(err,errc::invalid_graph,source,"invalid native context multifurcation exchange");
  move={};move.root=root;move.active=true;move.old_changed=inner;move.graft=outer;
  return replace_slot(move,inner,source,destination,source_slot)&&
         replace_slot(move,outer,destination,source,destination_slot);
}
void state::rollback(edit& move) noexcept {if(!move.active)return;for(size_t i=move.count;i-- >0;)nodes[size_t(move.saved[i].id)]=move.saved[i].value;root=move.root;move.active=false;}
bool state::evaluate(edit& move,uint64_t& result) noexcept {
  if(generation==none)return fail(err,errc::overflow,0,"native context trial generation exhausted");++generation;dirty_list.clear();queue.clear();
  const auto mark=[&](uint64_t id) noexcept {for(;id!=none;id=nodes[size_t(id)].parent){if(!take())return false;if(dirty[size_t(id)]==generation)break;dirty[size_t(id)]=generation;if(!dirty_list.push(id,err))return false;}return true;};
  if(!mark(move.old_changed)||!mark(move.graft))return false;auto subtotal=base_internal;
  for(const auto id:dirty_list){if(!take())return false;subtotal-=costs[size_t(id)];remaining[size_t(id)]=0;
    for(auto c=nodes[size_t(id)].first;c!=none;c=nodes[size_t(c)].next)if(dirty[size_t(c)]==generation)++remaining[size_t(id)];
    if(!remaining[size_t(id)]&&!queue.push(id,err))return false;}
  for(size_t at=0;at<queue.size();++at){const auto id=queue[at];if(!calculate(id,true,trial_costs[size_t(id)]))return false;done[size_t(id)]=generation;subtotal+=trial_costs[size_t(id)];
    const auto parent=nodes[size_t(id)].parent;if(parent!=none&&dirty[size_t(parent)]==generation&&!--remaining[size_t(parent)]&&!queue.push(parent,err))return false;}
  if(queue.size()!=dirty_list.size()||done[size_t(root)]!=generation)return fail(err,errc::invalid_graph,root,"native context dirty closure is incomplete");
  if(!take(word_count))return false;result=subtotal+attached(root,true);return true;
}
bool state::retain_best(uint64_t score,bool trial) noexcept {
  if(score>=best_score)return true;if(!take(slots)||!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;ogi::copy(nodes,best_nodes.begin());owner.note_copy(slots*sizeof(local_node));best_root=root;best_score=report.score=score;outcomes.remember_primary(*this,score,trial);return true;
}
bool state::commit(edit& move,uint64_t score) noexcept {
  const auto bytes=dirty_list.size()*4*word_count*sizeof(uint64_t);if(!arithmetic(report.copy_bytes,bytes))return false;
  for(const auto id:dirty_list){base_internal-=costs[size_t(id)];base_internal+=trial_costs[size_t(id)];costs[size_t(id)]=trial_costs[size_t(id)];
    for(unsigned s=0;s<4;++s)for(uint64_t w=0;w<word_count;++w)masks[size_t((id*4+s)*word_count+w)]=trial_masks[size_t((id*4+s)*word_count+w)];}
  owner.note_copy(bytes);move.active=false;current_score=score;return true;
}
bool state::query(uint64_t source,uint64_t destination,bool root_edge,uint64_t& score,bool& eligible) noexcept {
  eligible=false;if(!boundary())return false;if(!limits.multifurcation_exchange&&!legal(source,destination,root_edge))return !halted;
  if(report.trials>=limits.max_trials){halted=true;report.stop=native_context_stop::trial_limit;return fail(err,errc::resource_limit,report.trials,"native context trial allowance exhausted");}
  ++report.trials;edit move{};
  const auto started=limits.multifurcation_exchange?begin_exchange(source,destination,move):begin(source,destination,move);
  if(!started){rollback(move);return false;}
  const bool scored=evaluate(move,score);bool retained=false;if(scored){retained=retain_best(score,true);if(retained&&local_report)outcomes.capture(*this,score);}rollback(move);if(!scored||!retained)return false;eligible=true;return true;
}
void state::notify(native_context_event_kind kind,uint64_t start,uint64_t step,uint64_t previous,uint64_t cut,uint64_t destination,bool changed) noexcept {
  outcomes.observe(*this,kind,start,step);
  if(!limits.observer)return;
  const native_context_event event{.kind=kind,.start=start,.step=step,.generator_seed=report.starts[start].seed,.root=root,.score=current_score,.previous_score=previous,.best_score=best_score,.cut=cut,.target=destination,.nodes=nodes.data(),.node_count=nodes.size(),.root_changed=changed};limits.observer(limits.observer_context,event);
}
bool state::seed(uint64_t ordinal) noexcept {
  if(!take(slots))return false;
  if(!ordinal){ogi::copy(identity,nodes.begin());root=identity_root;rng=limits.seed;report.starts[ordinal].seed=0;report.starts[ordinal].kind=native_context_start_kind::identity;}
  else if(ordinal<=warm_count){
    const auto row=ordinal-1;for(uint64_t at=0;at<slots;++at)nodes[size_t(at)]=warm_nodes[size_t(row*slots+at)];
    root=warm_roots[row];rng=limits.seed+ordinal*0x9e3779b97f4a7c15ULL;
    report.starts[ordinal].kind=native_context_start_kind::warm;report.starts[ordinal].input=warm_inputs[row];
  }
  else{
    report.starts[ordinal].kind=native_context_start_kind::random;
    for(auto& n:nodes)n={};pool.clear();for(const auto id:leaves())if(!pool.push(id,err))return false;
    rng=limits.seed+ordinal*0x9e3779b97f4a7c15ULL;report.starts[ordinal].seed=rng;
    for(size_t n=pool.size();n>1;--n){const auto j=size_t(draw(n));const auto swap=pool[n-1];pool[n-1]=pool[j];pool[j]=swap;}
    for(size_t n=0;n<pool.size();++n){nodes[n].active=true;nodes[n].witness_leaf=pool[n];minimum[n]=pool[n];pool[n]=n;}auto fresh=uint64_t(pool.size());
    while(pool.size()>1){if(!take())return false;const auto a=size_t(draw(pool.size()));auto left=pool[a];pool[a]=pool[pool.size()-1];pool.pop();const auto b=size_t(draw(pool.size()));auto right=pool[b];
      if(minimum[size_t(left)]>minimum[size_t(right)]){const auto swap=left;left=right;right=swap;}
      if(fresh>=slots)return fail(err,errc::invalid_graph,fresh,"native context random tree exceeds admitted slots");
      auto& n=nodes[size_t(fresh)];n.active=true;n.first=left;n.last=right;n.children=2;nodes[size_t(left)].parent=nodes[size_t(right)].parent=fresh;nodes[size_t(left)].next=right;nodes[size_t(right)].previous=left;minimum[size_t(fresh)]=minimum[size_t(left)];pool[b]=fresh++;}
    root=pool[0];
  }
  owner.note_copy(slots*sizeof(local_node));if(!arithmetic(report.copy_bytes,slots*sizeof(local_node))||!initialize_cache())return false;
  if(ordinal&&ordinal<=warm_count&&current_score!=warm_scores[ordinal-1])return fail(err,errc::invalid_graph,ordinal,"native context warm seed repricing changed");
  return true;
}
bool state::canonical_key() noexcept {
  for(size_t at=queue.size();at-- >0;){const auto id=queue[at];const auto& n=nodes[size_t(id)];minimum[size_t(id)]=n.children?none:n.witness_leaf;for(auto c=n.first;c!=none;c=nodes[size_t(c)].next)if(minimum[size_t(c)]<minimum[size_t(id)])minimum[size_t(id)]=minimum[size_t(c)];}
  key.clear();pool.clear();if(!pool.push(root,err))return false;
  while(!pool.empty()){if(!take())return false;const auto id=pool[pool.size()-1];pool.pop();const auto& n=nodes[size_t(id)];if(!key.push(n.children?0:1,err)||!key.push(n.children?n.children:n.witness_leaf,err))return false;
    sort_children.clear();for(auto c=n.first;c!=none;c=nodes[size_t(c)].next)if(!sort_children.push(c,err))return false;
    ogi::heap_sort_in_place(sort_children.begin(),sort_children.end(),[&](uint64_t a,uint64_t b){if(!take())return false;return minimum[size_t(a)]<minimum[size_t(b)];});
    if(halted)return false;for(size_t j=sort_children.size();j-- >0;)if(!pool.push(sort_children[j],err))return false;}
  return true;
}
bool state::duplicate_seed(bool& duplicate) noexcept {
  duplicate=false;if(!canonical_key())return false;
  for(size_t s=0;s<key_offsets.size();++s){if(key_counts[s]!=key.size())continue;bool same=true;for(size_t j=0;j<key.size();++j){if(!take())return false;if(keys[size_t(key_offsets[s])+j]!=key[j]){same=false;break;}}if(same){duplicate=true;return true;}}
  if(!key_offsets.push(keys.size(),err)||!key_counts.push(key.size(),err))return false;for(const auto token:key)if(!keys.push(token,err))return false;return true;
}
bool state::accept_pair(uint64_t source,uint64_t destination,uint64_t expected,uint64_t start,uint64_t step,bool nni) noexcept {
  if(report.accepted>=limits.max_accepts){halted=true;report.stop=native_context_stop::accept_limit;return fail(err,errc::resource_limit,report.accepted,"native context accept allowance exhausted");}
  if(!boundary())return false;if(report.trials>=limits.max_trials){halted=true;report.stop=native_context_stop::trial_limit;return fail(err,errc::resource_limit,report.trials,"native context acceptance revalidation exhausted trial allowance");}
  ++report.trials;edit move{};
  const auto started=limits.multifurcation_exchange?begin_exchange(source,destination,move):begin(source,destination,move);
  if(!started){rollback(move);return false;}uint64_t score{};const auto previous=current_score;
  if(!evaluate(move,score)||score!=expected||score>=previous){rollback(move);return err.code!=errc::none?false:fail(err,errc::invalid_graph,source,"native context accepted score differs from strict exact candidate");}
  if(!retain_best(score,true)){rollback(move);return false;}const bool changed=move.root!=root;if(!commit(move,score)){rollback(move);return false;}++report.accepted;++report.starts[start].accepted;
  if(limits.multifurcation_exchange){++report.exchange_accepted;++report.starts[start].exchange_accepted;}
  else if(nni){++report.nni_accepted;++report.starts[start].nni_accepted;}
  else{++report.spr_accepted;++report.starts[start].spr_accepted;}
  if(changed)++report.root_changes;notify(native_context_event_kind::accepted,start,step,previous,source,destination,changed);return true;
}
bool state::full_round(uint64_t start,uint64_t step,bool& improved) noexcept {
  active_start=start;active_step=step;
  improved=false;uint64_t selected_source=none,selected_target=none,selected_score=current_score;
  for(uint64_t source=0;source<slots;++source)if(nodes[size_t(source)].active&&source!=root)for(uint64_t destination=0;destination<slots;++destination){uint64_t score{};bool eligible{};if(!query(source,destination,true,score,eligible))return false;if(eligible&&score<selected_score){selected_source=source;selected_target=destination;selected_score=score;}}
  if(selected_source==none)return true;improved=true;return accept_pair(selected_source,selected_target,selected_score,start,step,false);
}
bool state::nni_round(uint64_t start,uint64_t step,bool& improved) noexcept {
  active_start=start;active_step=step;
  improved=false;
  for(uint64_t child=0;child<slots;++child){const auto& c=nodes[size_t(child)];if(!c.active||c.children!=2||c.parent==none)continue;const auto parent=c.parent;const auto& p=nodes[size_t(parent)];if(p.children!=2)continue;const auto sibling=p.first==child?nodes[size_t(child)].next:p.first;
    for(auto source=c.first;source!=none;source=nodes[size_t(source)].next){uint64_t score{};bool eligible{};if(!query(source,sibling,false,score,eligible))return false;if(eligible&&score<current_score){improved=true;return accept_pair(source,sibling,score,start,step,true);}}}
  return true;
}
bool state::exchange_round(uint64_t start,uint64_t step,bool& improved) noexcept {
  active_start=start;active_step=step;
  improved=false;
  uint64_t selected_source=none,selected_target=none,selected_score=current_score;
  for(uint64_t inner=0;inner<slots;++inner){
    if(!boundary()||!take())return false;
    const auto& connector=nodes[size_t(inner)];
    if(!connector.active||connector.children<2||connector.parent==none)continue;
    const auto& parent=nodes[size_t(connector.parent)];
    if(parent.children<2||(parent.children==2&&connector.children==2))continue;
    for(auto target=parent.first;target!=none;target=nodes[size_t(target)].next){
      if(!take())return false;
      if(target==inner)continue;
      for(auto source=connector.first;source!=none;source=nodes[size_t(source)].next){
        uint64_t score{};bool eligible{};
        if(!query(source,target,false,score,eligible))return false;
        if(eligible&&score<selected_score){selected_source=source;selected_target=target;selected_score=score;}
      }
    }
  }
  if(selected_source==none)return true;
  improved=true;
  return accept_pair(selected_source,selected_target,selected_score,start,step,false);
}
bool state::sampled_round(uint64_t start,uint64_t step,bool& improved) noexcept {
  active_start=start;active_step=step;
  improved=false;
  for(uint64_t source=0;source<slots;++source){if(!nodes[size_t(source)].active||source==root)continue;pool.clear();
    for(uint64_t destination=0;destination<slots;++destination){if(legal(source,destination,false)){if(!pool.push(destination,err))return false;}else if(halted)return false;}
    auto count=uint64_t(pool.size());if(count>limits.sampled_targets)count=limits.sampled_targets;
    for(uint64_t j=0;j<count;++j){const auto selected=j+draw(pool.size()-size_t(j));const auto swap=pool[size_t(j)];pool[size_t(j)]=pool[size_t(selected)];pool[size_t(selected)]=swap;uint64_t score{};bool eligible{};if(!query(source,pool[size_t(j)],false,score,eligible))return false;if(eligible&&score<current_score){improved=true;return accept_pair(source,pool[size_t(j)],score,start,step,false);}}}
  return true;
}
bool state::search() noexcept {
  if(!limits.outcomes.response_diversity)outcomes.initialize(*this);
  bool all_complete=true;uint64_t nni_scans{};
  for(uint64_t s=0;s<limits.starts;++s){
    if(!boundary()){all_complete=false;break;}if(!seed(s)||!retain_best(current_score)){all_complete=false;break;}
    auto& item=report.starts[s];item.started=true;item.initial_score=current_score;item.final_score=current_score;++report.started;
    notify(native_context_event_kind::start,s,0,current_score);
    bool duplicate{};if(!duplicate_seed(duplicate)){item.stop=report.stop;all_complete=false;notify(native_context_event_kind::finished,s,0,current_score);break;}item.duplicate=duplicate;
    if(duplicate){item.completed=true;item.stop=native_context_stop::none;++report.completed_starts;notify(native_context_event_kind::finished,s,0,current_score);continue;}
    ++report.distinct_starts;const auto trials_before=report.trials;
    for(uint64_t round=0;round<limits.rounds;++round){
      if(!boundary())break;++item.rounds;bool improved{};
      if(report.engine==native_context_engine::full){
        const auto scanned=limits.multifurcation_exchange?exchange_round(s,item.accepted+1,improved):
            full_round(s,item.accepted+1,improved);
        if(!scanned)break;
        if(!improved){item.completed=true;item.complete_neighborhood=true;item.stop=native_context_stop::plateau;break;}
      }else{
        for(;;){
          if(nni_scans==limits.max_nni_steps){halted=true;report.stop=native_context_stop::round_limit;fail(err,errc::resource_limit,nni_scans,"native context NNI scan allowance exhausted");break;}
          ++nni_scans;if(!nni_round(s,item.accepted+1,improved))break;if(!improved)break;
        }
        if(halted||err.code!=errc::none)break;if(!sampled_round(s,item.accepted+1,improved))break;
        if(!improved){item.completed=true;item.sampled_no_gain=true;item.stop=native_context_stop::sampled_no_gain;break;}
      }
    }
    item.final_score=current_score;item.trials=report.trials-trials_before;
    if(halted||err.code!=errc::none){item.stop=report.stop;all_complete=false;notify(native_context_event_kind::finished,s,item.accepted,current_score);break;}
    if(item.completed)++report.completed_starts;else{item.stop=native_context_stop::round_limit;all_complete=false;}
    notify(native_context_event_kind::finished,s,item.accepted,current_score);
  }
  report.score=best_score;report.improved=best_score<report.initial_score;report.completed=all_complete&&report.started==limits.starts;
  if(!halted&&err.code==errc::none)report.stop=report.completed?(report.engine==native_context_engine::full?native_context_stop::plateau:native_context_stop::sampled_no_gain):native_context_stop::round_limit;
  return err.code==errc::none||halted;
}
}

namespace ogi_phylo {
bool search_native_context(const graph& witness,uint64_t target,memory_budget& owner,memory_budget& scratch,
    graph& output,const load_options& output_options,native_context_limits limits,
    native_context_report& report,error& err,ogi::stop_token stop) noexcept {
  const auto finite=[](uint64_t n) noexcept{return n&&n!=__UINT64_MAX__;};
  if(!witness.finalized||!witness.memory||&owner==witness.memory||&scratch==witness.memory||&owner==&scratch||
     !output_options.memory||output_options.memory==&owner||output_options.memory==&scratch||output_options.memory==witness.memory||
     &output==&witness||output.memory||output.finalized||output.nodes.size()||output.edges.size()||output_options.root_boundary.storage||output_options.root_boundary.genome.id||output_options.root_boundary.genome.count||
     unsigned(limits.engine)>unsigned(native_context_engine::incremental)||limits.starts>native_context_max_starts||
     limits.rounds==__UINT64_MAX__||!finite(limits.sampled_targets)||!finite(limits.max_target_leaves)||!finite(limits.max_nodes)||
     !finite(limits.max_classes)||!finite(limits.max_work)||!finite(limits.max_trials)||!finite(limits.max_accepts)||
     !finite(limits.max_nni_steps)||!finite(limits.max_publication_work)||limits.max_scan_ns==__UINT64_MAX__)
    return fail(err,errc::invalid_graph,0,"native context requires finite bounds and independent providers/fresh output");
  report={};err={};report.attempted=true;const auto began=clock_ns();
  struct footer {native_context_report& r;error& e;uint64_t began;~footer(){r.total_ns=clock_ns()-began;if(!r.published&&r.stop==native_context_stop::none)r.stop=e.code==errc::resource_limit?native_context_stop::memory_limit:native_context_stop::invalid;}} finish{report,err,began};
  native_context_detail::state state{witness,target,owner,scratch,limits,report,err,stop};
  auto before=clock_ns();if(!state.prepare()){report.prepare_ns=clock_ns()-before;report.stop_error=err;return false;}report.prepare_ns=clock_ns()-before;
  before=clock_ns();const bool searched=state.search();const auto searched_ns=clock_ns()-before;
  report.search_ns=searched_ns>=report.outcomes.retention_ns?searched_ns-report.outcomes.retention_ns:0;report.stop_error=err;
  if(!searched||report.cancelled)return false;if(err.code!=errc::none&&!state.halted)return false;
  err={};if(!state.publish(output,output_options)){
    report.stop_error=err;
    if(stop.stop_requested()){report.cancelled=true;report.stop=native_context_stop::cancelled;}
    else report.stop=native_context_stop::publication_failure;
    return false;
  }
  state.outcomes.finish(state);state.outcomes.publish(state,output_options);return true;
}
}
