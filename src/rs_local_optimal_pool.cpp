#include "rs_local_optimal_pool_internal.hpp"
#include "rs_local_refinement_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"
namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& out,uint64_t value,error& err) noexcept {
  return checked_add(out,value,out)||fail(err,errc::overflow,0,"optimal display pool counter overflows");
}
bool descendant(const values& model,uint64_t child,uint64_t root,bool& result,meter& work) noexcept {
  result=false;
  for(size_t steps=0;child!=none&&steps<=model.ports.size();++steps){
    if(!work.take())return false;
    if(child>=model.ports.size())return fail(work.err,errc::invalid_graph,child,"optimal pool parent escapes PLAN");
    if(child==root){result=true;return true;}
    child=model.ports[size_t(child)].parent;
  }
  return child==none||fail(work.err,errc::invalid_graph,root,"optimal pool PLAN hierarchy cycles");
}
bool choice(const values& model,uint64_t port,uint64_t selector,rs_conditional_chart_choice& out,meter& work) noexcept {
  if(port>=model.ports.size())return fail(work.err,errc::invalid_graph,port,"optimal pool port escapes PLAN");
  const auto span=model.ports[size_t(port)].partitions;
  if(!valid_range(span,model.partitions.size()))return fail(work.err,errc::invalid_graph,port,"optimal pool partitions are invalid");
  for(uint64_t i=0;i<span.count;++i){
    if(!work.take())return false;
    const auto& part=model.partitions[size_t(span.first+i)];uint64_t product{};
    if(!part.contexts[1].count||!checked_mul(part.contexts[0].count,part.contexts[1].count,product))
      return fail(work.err,errc::overflow,port,"optimal pool selector product overflows");
    if(selector>=product){selector-=product;continue;}
    out={port,i,selector/part.contexts[1].count,selector%part.contexts[1].count};return true;
  }
  return fail(work.err,errc::invalid_graph,port,"optimal pool selector is unavailable");
}
bool subtree_word(const values& model,uint64_t root,const buffer<uint64_t>& selectors,
    buffer<rs_conditional_chart_choice>& word,memory_budget& scratch,meter& work) noexcept {
  struct action {range nodes{};uint64_t node{},port{none};};
  buffer<action> pending{scratch,true};buffer<uint8_t> seen{scratch,true};word.clear();
  if(!seen.resize(model.ports.size(),work.err))return false;
  const auto push=[&](action next) noexcept {if(!work.take()||!pending.push(next,work.err))return false;scratch.note_copy(sizeof(next));return true;};
  if(!push({{},0,root}))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto next=pending[pending.size()-1];pending.pop();
    if(next.port!=none){
      if(next.port>=model.ports.size()||seen[size_t(next.port)])return fail(work.err,errc::invalid_graph,next.port,"optimal pool repeats a reached port");
      bool inside{};if(!descendant(model,next.port,root,inside,work))return false;
      if(!inside)return fail(work.err,errc::invalid_graph,next.port,"optimal pool reference escapes part");
      seen[size_t(next.port)]=1;scratch.note_copy(1);rs_conditional_chart_choice selected{};
      if(!choice(model,next.port,selectors[size_t(next.port)],selected,work)||!work.take()||!word.push(selected,work.err))return false;
      scratch.note_copy(sizeof(selected));const auto& port=model.ports[size_t(next.port)];
      const auto& part=model.partitions[size_t(port.partitions.first+selected.partition)];
      for(unsigned side=2;side-- >0;){
        const auto span=part.contexts[side];const auto index=side?selected.right:selected.left;
        if(!valid_range(span,model.contexts.size())||index>=span.count)return fail(work.err,errc::invalid_graph,next.port,"optimal pool context is unavailable");
        const auto nodes=model.contexts[size_t(span.first+index)].nodes;
        if(!valid_range(nodes,model.nodes.size())||!nodes.count||!push({nodes,nodes.count-1,none}))return false;
      }
    }else{
      if(!valid_range(next.nodes,model.nodes.size())||next.node>=next.nodes.count)return fail(work.err,errc::invalid_graph,next.node,"optimal pool annotation is unavailable");
      const auto& node=model.nodes[size_t(next.nodes.first+next.node)];
      if(node.kind==rs_conditional_annotation_kind::selected_reference){if(!push({{},0,node.value}))return false;}
      else if(node.kind==rs_conditional_annotation_kind::binary){
        if(node.left>=next.node||node.right>=next.node||node.left==node.right)return fail(work.err,errc::invalid_graph,next.node,"optimal pool binary annotation is invalid");
        if(!push({next.nodes,node.right,none})||!push({next.nodes,node.left,none}))return false;
      }else if(node.kind!=rs_conditional_annotation_kind::logical_leaf)return fail(work.err,errc::invalid_graph,next.node,"optimal pool annotation kind is invalid");
    }
  }
  return work.take(0);
}
bool canonical_key(const rs_materialize_detail::tree& tree,buffer<uint64_t>& key,memory_budget& scratch,meter& work) noexcept {
  buffer<uint64_t> minimum{scratch,true},pending{scratch,true};key.clear();
  if(tree.nodes.empty()||!minimum.resize(tree.nodes.size(),work.err))return false;
  for(size_t id=tree.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& node=tree.nodes[id];
    if(node.logical_leaf!=none)minimum[id]=node.logical_leaf;
    else {if(node.child_count!=2||node.children_begin>=tree.children.size()||tree.children.size()-node.children_begin<2)return fail(work.err,errc::invalid_graph,id,"optimal pool decoded binary geometry differs");
      const auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(a<=id||b<=id||a>=tree.nodes.size()||b>=tree.nodes.size())return fail(work.err,errc::invalid_graph,id,"optimal pool decoded child order differs");
      minimum[id]=minimum[size_t(a)]<minimum[size_t(b)]?minimum[size_t(a)]:minimum[size_t(b)];}
    scratch.note_copy(sizeof(uint64_t));
  }
  if(!work.take()||!pending.push(0,work.err))return false;
  scratch.note_copy(sizeof(uint64_t));
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto& node=tree.nodes[size_t(id)];
    if(!key.push(uint64_t(node.logical_leaf==none),work.err))return false;
    scratch.note_copy(sizeof(uint64_t));
    if(!key.push(node.logical_leaf==none?0:node.logical_leaf,work.err))return false;
    scratch.note_copy(sizeof(uint64_t));
    if(node.logical_leaf==none){auto a=tree.children[size_t(node.children_begin)],b=tree.children[size_t(node.children_begin+1)];
      if(minimum[size_t(b)]<minimum[size_t(a)]){const auto tmp=a;a=b;b=tmp;}
      if(!pending.push(b,work.err))return false;
      scratch.note_copy(sizeof(uint64_t));
      if(!pending.push(a,work.err))return false;
      scratch.note_copy(sizeof(uint64_t));}
  }
  return true;
}
bool inside_rows(const rs_tree& observations,const rs_materialize_detail::tree& tree,
    buffer<rs_context_detail::cost_row>& rows,uint64_t& total,memory_budget& scratch,meter& work) noexcept {
  using rs_context_detail::cost_row;buffer<cost_row> plane{scratch,true};total=0;
  if(!plane.resize(tree.nodes.size(),work.err)||!rows.resize(size_t(observations.class_count()),work.err))return false;
  for(uint64_t cls=0;cls<observations.class_count();++cls){
    if(!work.take())return false;
    const auto* info=observations.class_info(cls);
    if(!info||!info->weight)return fail(work.err,errc::invalid_graph,cls,"optimal pool class is unavailable");
    for(size_t id=tree.nodes.size();id-- >0;){
      if(!work.take())return false;
      const auto& node=tree.nodes[id];auto& out=plane[id];
      if(node.logical_leaf!=none){uint8_t mask{};
        if(!work.take()||!observations.mask(node.logical_leaf,info->representative_site,mask,work.err))return false;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;out.cost[a]=(mask&(1u<<a))?0:none;}
      }else{
        if(node.child_count!=2||node.children_begin>=tree.children.size()||tree.children.size()-node.children_begin<2)return fail(work.err,errc::invalid_graph,id,"optimal pool inside binary geometry is invalid");
        for(unsigned a=0;a<4;++a){out.cost[a]=0;
          for(unsigned side=0;side<2;++side){const auto child=tree.children[size_t(node.children_begin+side)];uint64_t best=none;
            if(child<=id||child>=tree.nodes.size())return fail(work.err,errc::invalid_graph,child,"optimal pool inside child is unavailable");
            for(unsigned b=0;b<4;++b){uint64_t value{};if(!work.take()||!rs_context_detail::sum_cost(plane[size_t(child)].cost[b],uint64_t(a!=b),value,work.err))return false;if(value<best)best=value;}
            if(!rs_context_detail::sum_cost(out.cost[a],best,out.cost[a],work.err))return false;
          }
        }
      }
      scratch.note_copy(sizeof(cost_row));
    }
    const auto root=plane[0];uint64_t best=none;for(const auto cost:root.cost){if(!work.take())return false;if(cost<best)best=cost;}
    uint64_t weighted{};if(best==none||!checked_mul(best,info->weight,weighted)||!add(total,weighted,work.err))return work.err.code!=errc::none?false:fail(work.err,errc::overflow,cls,"optimal pool weighted inside score overflows");
    rows[size_t(cls)]=root;scratch.note_copy(sizeof(cost_row));
  }
  // The caller journals this completed objective before its cancellation cut.
  return true;
}
template<class T> bool append(buffer<T>& out,const buffer<T>& source,memory_budget& memory,meter& work) noexcept {
  for(const auto& value:source){if(!work.take()||!out.push(value,work.err))return false;memory.note_copy(sizeof(T));}return true;
}
}

bool build_optimal_display_pools(const values& model,const rs_fold& carrier,optimal_display_pools& out,
    memory_budget& scratch,rs_context_limits limits,rs_local_optimal_pool_limits policy,
    rs_local_optimal_pool_metrics& report,error& err) noexcept {
  report={};report.classes=model.classes;const bool whole=has_whole_envelope(model);
  report.ports=model.ports.size()-uint64_t(whole);meter work{limits,report.work,report.cancelled,err};
  if(!policy.max_words_per_port||!policy.retain_per_port||!policy.max_displays||!carrier.usable()||
     model.classes!=carrier.observations().class_count()||model.classes>limits.max_classes||
     !out.ports.empty()||!out.members.empty()||!out.words.empty()||!out.keys.empty()||!out.rows.empty()||!out.envelopes.empty())return fail(err,errc::invalid_graph,0,"optimal display pools need a fresh output and full explicit domain");
  const auto before_owner=out.memory.tracked_copy_bytes(),before_scratch=scratch.tracked_copy_bytes();
  const auto finish=[&](bool okay) noexcept {const auto a=out.memory.tracked_copy_bytes(),b=scratch.tracked_copy_bytes();
    if(a<before_owner||b<before_scratch||!checked_add(a-before_owner,b-before_scratch,report.copy_bytes))return fail(err,errc::overflow,0,"optimal pool copies overflow");
    report.completed=okay;report.all_ports_optimal=okay&&report.complete_ports==report.ports;return okay;};
  const auto remaining=[&]() noexcept {auto next=limits;next.work.max_work=report.work<=limits.work.max_work?limits.work.max_work-report.work:0;return next;};
  buffer<uint64_t> selectors{scratch,true},radices{scratch,true},digits{scratch,true},key{scratch,true},canonical{scratch,true};
  buffer<rs_conditional_chart_choice> word{scratch,true};buffer<rs_context_detail::cost_row> rows{scratch,true};
  if(!selectors.resize(model.ports.size(),err)||!radices.resize(model.ports.size(),err))return finish(false);
  if(whole){if(!work.take()||!out.ports.push({},err))return finish(false);out.memory.note_copy(sizeof(optimal_pool_port));}
  for(uint64_t root=uint64_t(whole);root<model.ports.size();++root){
    if(!work.take())return finish(false);
    digits.clear();optimal_pool_port port{};port.members.first=out.members.size();port.envelope.first=out.envelopes.size();port.inside_total=none;
    const auto words_begin=out.words.size(),keys_begin=out.keys.size(),rows_begin=out.rows.size();uint64_t product=1;bool product_available=true;
    for(uint64_t p=0;p<model.ports.size();++p){bool inside{};if(!descendant(model,p,root,inside,work)||!work.take(2))return finish(false);selectors[size_t(p)]=0;radices[size_t(p)]=0;scratch.note_copy(2*sizeof(uint64_t));
      if(!inside)continue;
      const auto span=model.ports[size_t(p)].partitions;uint64_t count{};
      if(!valid_range(span,model.partitions.size()))return finish(fail(err,errc::invalid_graph,p,"optimal pool partitions escape model"));
      for(uint64_t i=0;i<span.count;++i){if(!work.take())return finish(false);const auto& part=model.partitions[size_t(span.first+i)];uint64_t count_here{};
        if(!checked_mul(part.contexts[0].count,part.contexts[1].count,count_here)||!add(count,count_here,err))return finish(false);}
      if(!count)return finish(fail(err,errc::invalid_graph,p,"optimal pool port has no selectors"));
      if(!work.take(2))return finish(false);
      radices[size_t(p)]=count;scratch.note_copy(sizeof(uint64_t));
      if(!digits.push(p,err))return finish(false);
      scratch.note_copy(sizeof(uint64_t));
      if(product_available&&!checked_mul(product,count,product))product_available=false;
    }
    port.domain_words_available=product_available;port.domain_words=product_available?product:0;bool exhausted{};
    while(port.words_enumerated<policy.max_words_per_port){
      const auto enumeration_begin=report.work;const bool word_ready=subtree_word(model,root,selectors,word,scratch,work);
      if(!add(report.enumeration_work,report.work-enumeration_begin,err)||!word_ready)return finish(false);
      ogi::span<const uint64_t> members{};if(!member_view(model,model.ports[size_t(root)].members,members,err))return finish(false);
      metrics keyed{};const bool expanded=refinement_word_key(model,root,{word.data(),word.size()},members,{},&key,scratch,remaining(),keyed,err);
      scratch.note_copy(keyed.copy_bytes);
      if(!add(report.work,keyed.work,err)||!add(report.key_work,keyed.work,err)||!expanded){report.cancelled|=keyed.cancelled;return finish(false);}
      rs_materialize_detail::tree tree{scratch};uint64_t decoded{};bool cancelled{};
      const bool ready=rs_local_endpoint_detail::decode_key({key.data(),key.size()},members,tree,scratch,remaining(),decoded,cancelled,err);
      if(!add(report.work,decoded,err)||!add(report.key_work,decoded,err)||!ready){report.cancelled|=cancelled;return finish(false);}
      const auto canonical_begin=report.work;if(!canonical_key(tree,canonical,scratch,work)||!add(report.key_work,report.work-canonical_begin,err))return finish(false);
      if(report.displays_scored>=policy.max_displays)return finish(fail(err,errc::resource_limit,report.displays_scored,"optimal display pool objective allowance is exhausted"));
      uint64_t total{};const auto score_begin=report.work;
      const bool scored=inside_rows(carrier.observations(),tree,rows,total,scratch,work);
      if(!add(report.score_work,report.work-score_begin,err)||!scored)return finish(false);
      if(!add(report.displays_scored,1,err)||!add(report.words_enumerated,1,err)||!add(port.words_enumerated,1,err))return finish(false);
      if(!work.take(0))return finish(false);
      if(total<port.inside_total){port.inside_total=total;port.members.count=0;port.diversity_capped=false;
        if(!out.members.resize(size_t(port.members.first),err)||!out.words.resize(words_begin,err)||!out.keys.resize(keys_begin,err)||!out.rows.resize(rows_begin,err))return finish(false);}
      if(total==port.inside_total){bool duplicate{};
        for(uint64_t i=0;i<port.members.count&&!duplicate;++i){const auto& saved=out.members[size_t(port.members.first+i)];if(saved.key.count!=canonical.size())continue;bool same=true;
          for(size_t j=0;j<canonical.size();++j){if(!work.take())return finish(false);if(out.keys[size_t(saved.key.first+j)]!=canonical[j]){same=false;break;}}duplicate=same;}
        if(duplicate){if(!add(report.duplicates,1,err))return finish(false);}
        else if(port.members.count==policy.retain_per_port)port.diversity_capped=true;
        else {optimal_pool_member member{{out.words.size(),word.size()},{out.keys.size(),canonical.size()},{out.rows.size(),rows.size()}};
          if(!append(out.words,word,out.memory,work)||!append(out.keys,canonical,out.memory,work)||!append(out.rows,rows,out.memory,work)||!work.take()||!out.members.push(member,err))return finish(false);
          out.memory.note_copy(sizeof(member));++port.members.count;}
      }
      bool carry=true;
      for(size_t d=digits.size();carry&&d-- >0;){if(!work.take())return finish(false);auto& digit=selectors[size_t(digits[d])];++digit;
        if(digit<radices[size_t(digits[d])])carry=false;else digit=0;scratch.note_copy(sizeof(uint64_t));}
      if(carry){exhausted=true;break;}
    }
    port.optimal=exhausted;port.envelope.count=model.classes;
    if(!port.members.count)return finish(fail(err,errc::invalid_graph,root,"optimal pool has no complete feasible display"));
    for(uint64_t cls=0;cls<model.classes;++cls){rs_context_detail::cost_row envelope{};for(auto& cost:envelope.cost)cost=none;
      for(uint64_t i=0;i<port.members.count;++i){const auto& member=out.members[size_t(port.members.first+i)];const auto& response=out.rows[size_t(member.rows.first+cls)];
        for(unsigned state=0;state<4;++state){if(!work.take())return finish(false);if(response.cost[state]<envelope.cost[state])envelope.cost[state]=response.cost[state];}}
      if(!out.envelopes.push(envelope,err))return finish(false);
      out.memory.note_copy(sizeof(envelope));}
    if(!work.take()||!out.ports.push(port,err))return finish(false);
    out.memory.note_copy(sizeof(port));uint64_t response_rows{};
    if(!checked_mul(port.members.count,model.classes,response_rows)||!add(report.retained_displays,port.members.count,err)||!add(report.response_rows,response_rows,err)||
       !add(port.optimal?report.complete_ports:report.capped_ports,1,err)||(port.diversity_capped&&!add(report.diversity_capped_ports,1,err)))return finish(false);
  }
  return finish(work.take(0));
}

bool apply_optimal_pool_member(const values& model,const optimal_display_pools& pools,uint64_t port,
    uint64_t member,buffer<uint64_t>& selectors,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  if(port>=pools.ports.size()||port>=model.ports.size()||selectors.size()!=model.ports.size())return fail(err,errc::invalid_graph,port,"optimal pool application has stale coordinates");
  const auto span=pools.ports[size_t(port)].members;
  if(!valid_range(span,pools.members.size())||member<span.first||member-span.first>=span.count)return fail(err,errc::invalid_graph,member,"optimal pool member is unavailable");
  const auto& selected=pools.members[size_t(member)];
  if(!valid_range(selected.word,pools.words.size()))return fail(err,errc::invalid_graph,member,"optimal pool word is invalid");
  for(uint64_t p=0;p<model.ports.size();++p){bool inside{};if(!descendant(model,p,port,inside,work))return false;if(inside){selectors[size_t(p)]=0;if(!add(report.copy_bytes,sizeof(uint64_t),err))return false;}}
  for(uint64_t i=0;i<selected.word.count;++i){if(!work.take())return false;const auto& next=pools.words[size_t(selected.word.first+i)];bool inside{};
    if(!descendant(model,next.port,port,inside,work)||!inside)return err.code!=errc::none?false:fail(err,errc::invalid_graph,next.port,"optimal pool word escapes requested subtree");
    const auto parts=model.ports[size_t(next.port)].partitions;uint64_t ordinal{};
    if(!valid_range(parts,model.partitions.size())||next.partition>=parts.count)return fail(err,errc::invalid_graph,next.port,"optimal pool partition is stale");
    for(uint64_t p=0;p<next.partition;++p){if(!work.take())return false;const auto& part=model.partitions[size_t(parts.first+p)];uint64_t count{};
      if(!checked_mul(part.contexts[0].count,part.contexts[1].count,count)||!add(ordinal,count,err))return false;}
    const auto& part=model.partitions[size_t(parts.first+next.partition)];uint64_t local{};
    if(next.left>=part.contexts[0].count||next.right>=part.contexts[1].count||!checked_mul(next.left,part.contexts[1].count,local)||!add(local,next.right,err)||!add(ordinal,local,err))return err.code!=errc::none?false:fail(err,errc::invalid_graph,next.port,"optimal pool context is stale");
    selectors[size_t(next.port)]=ordinal;if(!add(report.copy_bytes,sizeof(uint64_t),err))return false;
  }
  if(!work.take(0))return false;
  report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
