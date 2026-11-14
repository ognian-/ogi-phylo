#include <ogi_phylo/rs_tree.hpp>
#include <ogi/external_id_index.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t hash_seed=ogi::fnv1a_init();
uint64_t hash_byte(uint64_t hash,uint8_t value) noexcept {return ogi::fnv1a_fold(hash,value);}
uint64_t hash_number(uint64_t hash,uint64_t value) noexcept {
  return ogi::fnv1a_fold(hash,value);
}
bool consume(rs_limits limits,rs_score_metrics& report,uint64_t count,error& err) noexcept {
  if(count>limits.max_work-report.work)return fail(err,errc::resource_limit,report.work,"RS work limit reached");
  report.work+=count;return true;
}
rs_status failure_status(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
bool index_size(uint64_t count,size_t& size,error& err) noexcept {
  if(count>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"RS hash index span overflows");
  size=16;while(size<size_t(count)*2){
    if(size>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"RS hash index capacity overflows");
    size*=2;
  }return true;
}
bool observation_index_failure(ogi::external_id_index_errc reason,error& err) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"RS hash index span overflows":"RS observation index is invalid");
}
int reference_state(uint8_t ch) noexcept {
  switch(ch){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
bool valid_text(const graph& g,text_ref text) noexcept {
  return text.offset<=g.strings.size()&&text.size<=g.strings.size()-text.offset;
}
}

void rs_tree::summary(rs_score_metrics& report) const noexcept {
  report.nodes=nodes_.size();report.edges=edges_;report.physical_leaves=physical_.size();
  report.logical_leaves=leaves_.size();report.payloads=payloads_.size();
  report.sites=reference_.size();report.classes=classes_.size();
  report.observation_entries=entries_.size();report.prepared=ready_;
}
uint8_t rs_tree::payload_mask(uint64_t payload,uint64_t site) const noexcept {
  const auto& row=payloads_[size_t(payload)];size_t low=size_t(row.begin),high=size_t(row.begin+row.count);
  while(low<high){const auto middle=low+(high-low)/2;if(entries_[middle].site<site)low=middle+1;else high=middle;}
  return low<size_t(row.begin+row.count)&&entries_[low].site==site?entries_[low].mask:uint8_t(1u<<reference_[size_t(site-1)]);
}
byte_view rs_tree::name(uint64_t leaf) const noexcept {
  if(!ready_||leaf>=leaves_.size())return {};
  const auto text=leaves_[size_t(leaf)].name;return {names_.data()+size_t(text.offset),size_t(text.size)};
}
byte_view rs_tree::reference_identity() const noexcept {
  return ready_?byte_view{reference_identity_.data(),reference_identity_.size()}:byte_view{};
}
uint64_t rs_tree::payload_id(uint64_t leaf) const noexcept {
  return ready_&&leaf<leaves_.size()?leaves_[size_t(leaf)].payload:__UINT64_MAX__;
}
bool rs_tree::mask(uint64_t leaf,uint64_t site,uint8_t& result,error& err) const noexcept {
  if(!ready_||leaf>=leaves_.size()||!site||site>reference_.size())return fail(err,errc::invalid_graph,site,"RS observation index is invalid");
  result=payload_mask(leaves_[size_t(leaf)].payload,site);return true;
}
uint64_t rs_tree::site_class(uint64_t site) const noexcept {
  return ready_&&site&&site<=site_classes_.size()?site_classes_[size_t(site-1)]:__UINT64_MAX__;
}
const rs_site_class* rs_tree::class_info(uint64_t id) const noexcept {
  return ready_&&id<classes_.size()?&classes_[size_t(id)]:nullptr;
}

bool rs_tree::clone_exact(const rs_tree& source,memory_budget& memory,rs_limits limits,
    uint64_t& work,bool& cancelled,uint64_t& copied,error& err,ogi::stop_token cancellation) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"RS observation clone initialized twice");
  attempted_=true;
  if(!source.ready_||!source.memory_||source.memory_==&memory)
    return fail(err,errc::invalid_graph,0,"RS observation clone needs a distinct ready provider");
  memory_=&memory;
  const auto take=[&](uint64_t count=1) noexcept {
    if(cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,"RS observation clone cancelled");
    }
    if(work>limits.max_work||count>limits.max_work-work)
      return fail(err,errc::resource_limit,work,"RS observation clone work limit reached");
    work+=count;return true;
  };
  // Charge each copied live record/byte once. Buffer allocation and zero-fill
  // retain the ordinary byte-budget scope, rather than pretending to be DP.
  const auto copy=[&](auto& destination,const auto& input) noexcept {
    using element=ogi::remove_cv_t<ogi::remove_reference_t<decltype(input[0])>>;
    uint64_t bytes{},total{};
    if(!checked_mul(input.size(),sizeof(element),bytes)||!checked_add(copied,bytes,total))
      return fail(err,errc::overflow,0,"RS observation clone copy bytes overflow");
    destination=buffer<element>{memory};
    if(!take(0)||!destination.resize(input.size(),err))return false;
    for(size_t i=0;i<input.size();++i){
      if(!take())return false;
      destination[i]=input[i];copied+=sizeof(element);memory.note_copy(sizeof(element));
    }
    return true;
  };
  if(!copy(nodes_,source.nodes_)||!copy(children_,source.children_)||
     !copy(topological_,source.topological_)||!copy(physical_,source.physical_)||
     !copy(site_classes_,source.site_classes_)||!copy(entries_,source.entries_)||
     !copy(payloads_,source.payloads_)||!copy(leaves_,source.leaves_)||
     !copy(names_,source.names_)||!copy(reference_,source.reference_)||
     !copy(reference_identity_,source.reference_identity_)||!copy(classes_,source.classes_))return false;
  uint64_t total{};
  if(!checked_add(copied,3*sizeof(uint64_t),total))
    return fail(err,errc::overflow,0,"RS observation clone scalar bytes overflow");
  if(!take(3))return false;
  root_=source.root_;ua_=source.ua_;edges_=source.edges_;
  copied=total;memory.note_copy(3*sizeof(uint64_t));
  if(!take(0))return false;
  ready_=true;return true;
}

bool rs_tree::initialize(const graph& source,const load_options& options,rs_limits limits,rs_score_metrics& report,error& err) noexcept {
  report={};if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS observation owner initialized twice");}
  attempted_=true;
  const bool success=[&]() noexcept {
    if(!options.memory||options.memory==source.memory)return fail(err,errc::invalid_graph,0,"RS observation owner needs a distinct private budget");
    if(options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count)return fail(err,errc::unsupported,0,"RS Stage1 supports only the original reference UA");
    if(!source.finalized||!source.memory||source.root>=source.nodes.size()||!valid_text(source,source.reference_sequence)||!source.reference_sequence.size)return fail(err,errc::invalid_graph,0,"RS needs a finalized observation tree with a reference");
    if(source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges)return fail(err,errc::resource_limit,0,"RS source exceeds graph limits");
    if(source.reference_sequence.size>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS reference span overflows");
    const auto& ua=source.nodes[source.root];
    if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count)return fail(err,errc::unsupported,source.root,"RS source UA must be the original reference");
    if(ua.outgoing_count!=1)return fail(err,errc::unsupported,source.root,"RS Stage1 requires exactly one UA attachment child");
    if(source.edges.size()+1!=source.nodes.size())return fail(err,errc::unsupported,0,"RS Stage1 requires a fixed tree, not a DAG");
    for(uint64_t i=0;i<source.nodes.size();++i){if(!consume(limits,report,1,err))return false;
      if(i!=source.root&&source.nodes[i].incoming_count!=1)return fail(err,errc::unsupported,i,"RS Stage1 requires one incoming edge per tree node");}
    if(!validate_semantics(source,options,err))return false;
    memory_=options.memory;
    nodes_=buffer<tree_node>{*memory_};children_=buffer<uint64_t>{*memory_};topological_=buffer<uint64_t>{*memory_};
    physical_=buffer<uint64_t>{*memory_};site_classes_=buffer<uint64_t>{*memory_};entries_=buffer<mask_entry>{*memory_};
    payloads_=buffer<observation_payload>{*memory_};leaves_=buffer<logical_leaf>{*memory_};
    names_=buffer<uint8_t>{*memory_};reference_=buffer<uint8_t>{*memory_};reference_identity_=buffer<uint8_t>{*memory_};classes_=buffer<rs_site_class>{*memory_};
    if(source.reference_id.size>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS reference identity span overflows");
    if(!reference_identity_.resize(size_t(source.reference_id.size),err))return false;
    for(uint64_t i=0;i<source.reference_id.size;++i){
      if(!consume(limits,report,1,err))return false;
      reference_identity_[size_t(i)]=source.strings[source.reference_id.offset+i];
    }
    memory_->note_copy(source.reference_id.size);
    if(!nodes_.resize(size_t(source.nodes.size()),err)||!children_.reserve(size_t(source.edges.size()),err)||
       !topological_.resize(size_t(source.nodes.size()),err)||!reference_.resize(size_t(source.reference_sequence.size),err)||
       !site_classes_.resize(size_t(source.reference_sequence.size),err))return false;
    ua_=source.root;edges_=source.edges.size();uint64_t names_count{},physical_count{};
    for(size_t i=0;i<nodes_.size();++i){
      const auto& input=source.nodes[i];auto& output=nodes_[i];topological_[i]=source.topological[i];
      output.children_begin=children_.size();output.children_count=input.outgoing_count;
      for(uint64_t child=0;child<input.outgoing_count;++child){
        if(!consume(limits,report,1,err)||!children_.push(source.edges[source.outgoing[input.outgoing_begin+child]].child,err))return false;}
      if(!input.outgoing_count&&i!=ua_){
        output.names=input.sample_count?input.sample_count:uint64_t(input.compat_sample_present);
        if(!output.names)return fail(err,errc::invalid_graph,i,"RS terminal has no logical sample name");
        if(!checked_add(names_count,output.names,names_count)||!checked_add(physical_count,1,physical_count))return fail(err,errc::overflow,i,"RS logical leaf count overflows");
      }
    }
    root_=children_[size_t(nodes_[size_t(ua_)].children_begin)];
    if(names_count>__SIZE_MAX__)return fail(err,errc::overflow,0,"RS logical leaf span overflows");
    if(!leaves_.reserve(size_t(names_count),err)||!physical_.reserve(size_t(physical_count),err))return false;
    for(size_t site=0;site<reference_.size();++site){
      if(!consume(limits,report,1,err))return false;
      const auto state=reference_state(source.strings[source.reference_sequence.offset+site]);
      if(state<0)return fail(err,errc::unsupported,site+1,"RS reference must contain only unambiguous A/C/G/T");
      reference_[site]=uint8_t(state);
    }
    size_t name_capacity{},payload_capacity{};
    if(!index_size(names_count,name_capacity,err)||!index_size(physical_count,payload_capacity,err))return false;
    buffer<uint64_t> name_index{*memory_,true},payload_index{*memory_,true};
    if(!name_index.resize(name_capacity,err)||!payload_index.resize(payload_capacity,err))return false;
    const auto add_name=[&](uint64_t node_id,text_ref input) noexcept {
      if(!valid_text(source,input)||!input.size)return fail(err,errc::invalid_graph,node_id,"RS sample names must be nonempty");
      uint64_t hash=hash_seed;
      for(uint64_t i=0;i<input.size;++i){if(!consume(limits,report,1,err))return false;hash=hash_byte(hash,source.strings[input.offset+i]);}
      if(options.force_hash_collisions)hash=1;
      struct name_request {
        const rs_tree& owner;const graph& source;text_ref input;
        rs_limits limits;rs_score_metrics& report;error& err;
      } request{*this,source,input,limits,report,err};
      const auto position=ogi::probe_external_ids({name_index.data(),name_index.size()},hash,
        {&request,[](void* context,uint64_t id) noexcept {
          using action=ogi::external_id_index_action;
          auto& value=*static_cast<name_request*>(context);if(!id)return action::next;
          if(!consume(value.limits,value.report,1,value.err))return action::reject;
          const auto& other=value.owner.leaves_[size_t(id-1)].name;
          if(other.size==value.input.size){
            for(uint64_t i=0;i<value.input.size;++i){
              if(!consume(value.limits,value.report,1,value.err))return action::reject;
              if(value.owner.names_[size_t(other.offset+i)]!=value.source.strings[value.input.offset+i])return action::next;
            }
            return action::match;
          }
          return action::next;
        }});
      if(!position)return observation_index_failure(position.error(),err);
      if(position->id)return fail(err,errc::invalid_graph,node_id,"RS logical sample name is duplicated");
      const auto begin=names_.size();for(uint64_t i=0;i<input.size;++i)if(!names_.push(source.strings[input.offset+i],err))return false;
      memory_->note_copy(input.size);
      if(!leaves_.push({node_id,__UINT64_MAX__,{begin,input.size}},err))return false;
      name_index[position->slot]=leaves_.size();return true;
    };
    for(size_t i=0;i<nodes_.size();++i)if(nodes_[i].names){
      if(!physical_.push(i,err))return false;
      const auto& input=source.nodes[i];
      if(input.sample_count){
        for(uint64_t name_id=0;name_id<input.sample_count;++name_id){
          const auto text=source.samples[input.samples_begin+name_id];
          if(!add_name(i,text))return false;
        }
      }else if(!add_name(i,input.compat_sample))return false;
    }
    const auto row_begin=report.work;
    const bool rows_prepared=[&]() noexcept {
      struct frame {uint64_t node{},next{},undo_begin{};};
      struct undo_entry {uint64_t site{};uint8_t mask{};};
      buffer<frame> stack{*memory_,true};buffer<undo_entry> undo{*memory_,true};
      buffer<uint8_t> current{*memory_,true};
      buffer<uint64_t> site_slots{*memory_,true},active_sites{*memory_,true},ordered{*memory_,true};
      if(!consume(limits,report,reference_.size(),err))return false;
      const auto state_begin=memory_->scratch_current();
      const bool state_ready=current.resize(reference_.size(),err)&&site_slots.resize(reference_.size(),err);
      report.row_state_bytes=memory_->scratch_current()-state_begin;
      if(!state_ready)return false;
      for(size_t i=0;i<current.size();++i)current[i]=uint8_t(1u<<reference_[i]);
      // Sites are zero-based. Slots are one-based, reserving zero for absence.
      // This same checked transition is used for forward events and undo.
      const auto transition=[&](uint64_t site,uint8_t mask) noexcept {
        if(!consume(limits,report,1,err))return false;
        if(site>=current.size()||!mask||mask>15)
          return fail(err,errc::invalid_graph,site,"RS row mask transition is invalid");
        const auto slot=site_slots[size_t(site)];const auto reference=uint8_t(1u<<reference_[size_t(site)]);
        if((slot&&(slot>active_sites.size()||active_sites[size_t(slot-1)]!=site||current[size_t(site)]==reference))||
           (!slot&&current[size_t(site)]!=reference))
          return fail(err,errc::invalid_graph,site,"RS active-site membership is inconsistent");
        if(mask!=reference&&!slot){
          const auto before=memory_->scratch_current();const bool inserted=active_sites.push(site,err);
          report.row_active_bytes+=memory_->scratch_current()-before;
          if(!inserted)return false;
          site_slots[size_t(site)]=active_sites.size();
        }else if(mask==reference&&slot){
          const auto moved=active_sites[active_sites.size()-1];
          active_sites[size_t(slot-1)]=moved;site_slots[size_t(moved)]=slot;
          active_sites.pop();site_slots[size_t(site)]=0;
        }
        current[size_t(site)]=mask;++report.row_state_updates;
        if(active_sites.size()>report.row_peak_active)report.row_peak_active=active_sites.size();
        return true;
      };
      struct row_sort_context {rs_limits limits;rs_score_metrics* report;error* problem;};
      row_sort_context sorting{limits,&report,&err};
      const auto compare_sites=[](void* raw,uint64_t a,uint64_t b,int& order) noexcept {
        auto& context=*static_cast<row_sort_context*>(raw);
        if(!consume(context.limits,*context.report,1,*context.problem))return false;
        ++context.report->row_sort_comparisons;order=a<b?-1:a>b?1:0;return true;
      };
      const auto enter=[&](uint64_t node_id) noexcept {
        if(!consume(limits,report,1,err))return false;
        const auto undo_begin=undo.size();
        if(node_id!=ua_){
          const auto& incoming=source.edges[source.incoming[source.nodes[node_id].incoming_begin]];
          for(uint64_t i=0;i<incoming.mutation_count;++i){
            const auto& mutation=source.mutations[incoming.mutation_begin+i];
            if(!consume(limits,report,1,err))return false;
            if(!mutation.allele_count)return fail(err,errc::unsupported,incoming.mutation_begin+i,"RS empty allele list is not a missing observation");
            uint8_t mask{};for(uint64_t a=0;a<mutation.allele_count;++a){
              if(!consume(limits,report,1,err))return false;
              mask|=uint8_t(1u<<source.alleles[mutation.alleles_begin+a]);}
            const auto site=uint64_t(mutation.position-1);
            if(site>=current.size())return fail(err,errc::invalid_graph,site,"RS row event site is invalid");
            if(!undo.push({site,current[size_t(site)]},err)||!transition(site,mask))return false;
          }
        }
        if(!stack.push({node_id,0,undo_begin},err))return false;
        if(!nodes_[size_t(node_id)].names)return true;
        const auto before=memory_->scratch_current();const bool snapshot_ready=ordered.resize(active_sites.size(),err);
        report.row_snapshot_bytes+=memory_->scratch_current()-before;
        if(!snapshot_ready)return false;
        for(size_t i=0;i<active_sites.size();++i){
          if(!consume(limits,report,1,err))return false;
          const auto site=active_sites[i];
          if(site>=current.size()||site_slots[size_t(site)]!=i+1||current[size_t(site)]==uint8_t(1u<<reference_[size_t(site)]))
            return fail(err,errc::invalid_graph,site,"RS terminal active site is invalid");
          ordered[i]=site;++report.row_active_entries;memory_->note_copy(sizeof(uint64_t));
        }
        if(!ogi::fallible_sort_u64(ordered.data(),ordered.size(),compare_sites,&sorting))return false;
        uint64_t hash=hash_seed;
        for(const auto site:ordered){
          if(!consume(limits,report,1,err))return false;
          hash=hash_byte(hash_number(hash,site+1),current[size_t(site)]);
        }
        if(options.force_hash_collisions)hash=1;
        struct payload_request {
          const rs_tree& owner;const buffer<uint64_t>& ordered;const buffer<uint8_t>& current;
          uint64_t hash;rs_limits limits;rs_score_metrics& report;error& err;
        } request{*this,ordered,current,hash,limits,report,err};
        const auto position=ogi::probe_external_ids({payload_index.data(),payload_index.size()},hash,
          {&request,[](void* context,uint64_t id) noexcept {
            using action=ogi::external_id_index_action;
            auto& value=*static_cast<payload_request*>(context);if(!id)return action::next;
            if(!consume(value.limits,value.report,1,value.err))return action::reject;
            const auto& candidate=value.owner.payloads_[size_t(id-1)];
            if(candidate.hash==value.hash&&candidate.count==value.ordered.size()){
              for(size_t i=0;i<value.ordered.size();++i){
                if(!consume(value.limits,value.report,1,value.err))return action::reject;
                const auto& entry=value.owner.entries_[size_t(candidate.begin)+i];const auto site=value.ordered[i];
                if(entry.site!=site+1||entry.mask!=value.current[size_t(site)])return action::next;
              }
              return action::match;
            }
            return action::next;
          }});
        if(!position)return observation_index_failure(position.error(),err);
        uint64_t payload=position->id?position->id-1:__UINT64_MAX__;
        if(payload==__UINT64_MAX__){
          payload=payloads_.size();const auto begin=entries_.size();
          for(const auto site:ordered){
            if(!consume(limits,report,1,err)||!entries_.push({site+1,current[size_t(site)]},err))return false;
            memory_->note_copy(sizeof(mask_entry));
          }
          if(!payloads_.push({begin,ordered.size(),hash},err))return false;
          payload_index[position->slot]=payload+1;
        }
        nodes_[size_t(node_id)].payload=payload;return true;
      };
      if(!enter(ua_))return false;
      while(!stack.empty()){
        auto& active=stack[stack.size()-1];const auto& node=nodes_[size_t(active.node)];
        if(active.next<node.children_count){const auto child=children_[size_t(node.children_begin+active.next++)];if(!enter(child))return false;}
        else {const auto mark=active.undo_begin;
          while(undo.size()>mark){if(!consume(limits,report,1,err))return false;
            const auto entry=undo[undo.size()-1];if(!transition(entry.site,entry.mask))return false;undo.pop();}stack.pop();}
      }
      if(!consume(limits,report,1,err))return false;
      if(!active_sites.empty())return fail(err,errc::invalid_graph,0,"RS row traversal left active sites");
      for(auto& leaf:leaves_){
        if(!consume(limits,report,1,err))return false;
        leaf.payload=nodes_[size_t(leaf.node)].payload;
      }
      return true;
    }();
    report.row_prepare_work=report.work-row_begin;
    if(!rows_prepared)return false;
    // Neither row traversal nor name/payload hash scratch overlaps the class pass.
    name_index=buffer<uint64_t>{};payload_index=buffer<uint64_t>{};
    if(!prepare_site_classes(options.force_hash_collisions,limits,report,err))return false;
    ready_=true;
    return true;
  }();
  summary(report);report.status=success?rs_status::ready:failure_status(err);return success;
}
bool rs_tree::score(rs_limits limits,rs_score_metrics& report,error& err) const noexcept {
  report={};summary(report);
  if(!ready_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS observation owner is not ready");}
  struct message {uint64_t baseline{};uint8_t states{};};
  const bool success=[&]() noexcept {
    buffer<message> messages{*memory_,true};if(!messages.resize(nodes_.size(),err))return false;
    for(const auto& site_class:classes_){
      for(size_t ordinal=topological_.size();ordinal-- >0;){
        const auto node_id=topological_[ordinal];if(node_id==ua_)continue;
        const auto& node=nodes_[size_t(node_id)];auto& result=messages[size_t(node_id)];
        if(node.names){
          if(!consume(limits,report,1,err))return false;
          // A condensed free star has M(t)=[t outside mask], for every k>=1
          // independent terminals sharing that mask and one incoming edge.
          result={0,payload_mask(node.payload,site_class.representative_site)};continue;
        }
        uint64_t inside[4]{};
        for(unsigned state=0;state<4;++state)for(uint64_t child=0;child<node.children_count;++child){
          if(!consume(limits,report,1,err))return false;
          const auto& part=messages[size_t(children_[size_t(node.children_begin+child)])];uint64_t cost{};
          if(!checked_add(part.baseline,uint64_t(!(part.states&(1u<<state))),cost)||!checked_add(inside[state],cost,inside[state]))return fail(err,errc::overflow,node_id,"RS inside cost overflows");
        }
        uint64_t minimum=inside[0];for(unsigned state=1;state<4;++state)if(inside[state]<minimum)minimum=inside[state];
        uint8_t states{};for(unsigned state=0;state<4;++state)if(inside[state]==minimum)states|=uint8_t(1u<<state);
        result={minimum,states};
      }
      const auto& root=messages[size_t(root_)];
      if(!consume(limits,report,1,err))return false;
      // Prefer reference inside argmin, otherwise its lowest state. UA is in
      // TOTAL once and also reported for this deterministic assignment tie.
      const uint64_t ua=!(root.states&(1u<<site_class.reference));uint64_t score{},weighted{},weighted_ua{};
      if(!checked_add(root.baseline,ua,score)||!checked_mul(score,site_class.weight,weighted)||!checked_mul(ua,site_class.weight,weighted_ua)||
         !checked_add(report.score,weighted,report.score)||!checked_add(report.ua_score,weighted_ua,report.ua_score))return fail(err,errc::overflow,site_class.representative_site,"RS weighted score overflows");
    }
    return true;
  }();
  if(!success){report.score=0;report.ua_score=0;}
  report.completed=success;report.status=success?rs_status::complete:failure_status(err);return success;
}
bool rs_tree::matches_genome(uint64_t leaf,const genome_store& store,genome_handle genome,
    rs_limits limits,uint64_t& work,bool& equal,error& err) const noexcept {
  equal=false;
  const auto take=[&](uint64_t n=1) noexcept {
    if(work>limits.max_work||n>limits.max_work-work)
      return fail(err,errc::resource_limit,work,"RS sparse genome comparison work limit reached");
    work+=n;return true;
  };
  if(!ready_||leaf>=leaves_.size())return fail(err,errc::invalid_graph,leaf,"RS sparse genome comparison leaf is unavailable");
  int valid{};if(!store.compare(genome,genome,valid,err))return false;
  const auto& payload=payloads_[size_t(leaves_[size_t(leaf)].payload)];uint64_t at{};
  auto cursor=store.begin(genome);genome_entry current{};genome_work scanned{};
  for(;;){
    const auto branches=scanned.branch_visits,leaves=scanned.leaf_visits;
    const bool present=store.next(cursor,current,&scanned);
    uint64_t visited{};
    if(!checked_add(scanned.branch_visits-branches,scanned.leaf_visits-leaves,visited)||!take(visited))return false;
    if(!present)break;
    if(!take())return false;
    if(current.position<=0||uint64_t(current.position)>reference_.size()||current.base<0||current.base>3)
      return fail(err,errc::invalid_graph,leaf,"RS ordinary genome entry is invalid");
    const auto site=uint64_t(current.position);
    if(current.base==reference_[size_t(site-1)])continue;
    if(at>=payload.count)return true;
    const auto& expected=entries_[size_t(payload.begin+at++)];
    if(expected.site!=site||expected.mask!=uint8_t(1U<<unsigned(current.base)))return true;
  }
  if(at!=payload.count)return true;
  equal=true;return true;
}
} // namespace ogi_phylo
