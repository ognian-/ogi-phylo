// Bounded public inspect-only capture. No source pointer escapes the callback.
#pragma once
#include "transport384.hpp"
namespace science384 {
struct language_cells {
 uint64_t* data{};uint64_t capacity{},used{},limit{};uint64_t* paid{};uint64_t word_limit{};bool okay{true};error problem{};
 bool tick(uint64_t amount=1) noexcept {if(!okay)return false;if(amount>limit-*paid){okay=false;return fail(problem,errc::resource_limit,0,"explicit language-observation WORK exhausted");}*paid+=amount;return true;}
 bool put(uint64_t value) noexcept {if(!tick())return false;if(used==capacity){okay=false;return fail(problem,errc::resource_limit,0,"explicit language capture cells exhausted");}data[used++]=value;return true;}
 bool accept(bool result,const error& e) noexcept {if(result)return true;okay=false;problem={e.code,e.offset,"public language inspect refused"};return false;}
};
static void capture_language(void* context,const rs_conditional_chart_builder& language) noexcept {
 auto& out=*static_cast<language_cells*>(context);error e{};rs_conditional_chart_metrics m{};
 if(!out.tick()||!out.accept(language.inspect(m,e),e))return;
 if(!m.active_words_available||m.active_words>out.word_limit){out.okay=false;fail(out.problem,errc::resource_limit,0,"exact language words exceed explicit finite observation cap");return;}
 uint64_t ports{};if(!checked_add(m.mandatory_ports,m.optional_ports,ports)){out.okay=false;fail(out.problem,errc::overflow,0,"public port-count overflow");return;}
 if(!out.put(ports)||!out.put(m.mandatory_ports)||!out.put(m.optional_ports)||!out.put(m.active_words)||!out.put(m.active_words_available))return;
 for(uint64_t i=0;i<ports&&out.okay;++i){rs_conditional_port_metrics p{};if(!out.tick()||!out.accept(language.inspect_port(i,p,e),e))return;
  const uint64_t port_fields[]{p.ordinal,uint64_t(p.role),p.leaves,p.parent,p.depth,p.partitions,p.local_selectors,p.active_words,uint64_t(p.active_words_available),p.family_revision,p.compiled_revision};for(auto value:port_fields)if(!out.put(value))return;
  for(uint64_t j=0;j<p.leaves&&out.okay;++j){uint64_t rank{};if(!out.tick()||!out.accept(language.inspect_member(i,j,rank,e),e)||!out.put(rank))return;}
  for(uint64_t j=0;j<p.partitions&&out.okay;++j){rs_conditional_partition_metrics q{};if(!out.tick()||!out.accept(language.inspect_partition(i,j,q,e),e))return;
   const uint64_t partition_fields[]{q.ordinal,q.slot_leaves[0],q.slot_leaves[1],q.slot_contexts[0],q.slot_contexts[1],q.active_words,uint64_t(q.active_words_available)};for(auto value:partition_fields)if(!out.put(value))return;
   for(uint64_t side=0;side<2&&out.okay;++side){for(uint64_t k=0;k<q.slot_leaves[side]&&out.okay;++k){uint64_t rank{};if(!out.tick()||!out.accept(language.inspect_partition_member(i,j,side,k,rank,e),e)||!out.put(rank))return;}
    for(uint64_t k=0;k<q.slot_contexts[side]&&out.okay;++k){rs_conditional_context_metrics c{};if(!out.tick()||!out.accept(language.inspect_context(i,j,side,k,c,e),e))return;
     const uint64_t context_fields[]{c.ordinal,c.first_source,c.source_preorder,c.nodes,c.child_references,c.active_words,uint64_t(c.active_words_available)};for(auto value:context_fields)if(!out.put(value))return;
     for(uint64_t node=0;node<c.nodes&&out.okay;++node){rs_conditional_annotation a{};if(!out.tick()||!out.accept(language.inspect_context_node(i,j,side,k,node,a,e),e))return;const uint64_t annotation_fields[]{uint64_t(a.kind),a.value,a.left,a.right};for(auto value:annotation_fields)if(!out.put(value))return;}
    }
   }
  }
 }
}
static bool emit_language_cells(const language_cells& out,error& e){char chunk[8192]{};size_t used{};
 for(uint64_t i=0;i<out.used;++i){char word[32]{};const int count=snprintf(word,sizeof word,"%s%llu",i?",":"",old371::U(out.data[i]));if(count<=0||size_t(count)>=sizeof word)return fail(e,errc::io,0,"language scalar formatting failed");if(used+size_t(count)>sizeof chunk){if(fwrite(chunk,1,used,stdout)!=used)return fail(e,errc::io,0,"language output failed");used=0;}memcpy(chunk+used,word,size_t(count));used+=size_t(count);}
 return !used||fwrite(chunk,1,used,stdout)==used||fail(e,errc::io,0,"language output failed");
}
static bool language_capture(workspace& w,rs_local_domain_handle owner,const request& r,const char* label,uint64_t& external_W,error& e){
 memory_budget memory{r.observation_bytes};buffer<uint64_t> cells{memory};uint64_t bytes{};const uint64_t before=external_W;
 if(!checked_mul(r.observation_cells,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__||bytes>r.observation_bytes)return fail(e,errc::resource_limit,0,"language capture storage exceeds explicit byte provider");
 if(r.observation_cells>r.observation_work-external_W)return fail(e,errc::resource_limit,0,"language capture initialization exceeds remaining observation WORK");
 if(!cells.resize(size_t(r.observation_cells),e))return false;external_W+=r.observation_cells;
 language_cells out{cells.data(),r.observation_cells,0,r.observation_work,&external_W,r.observation_words};
 rs_fold_handle fold{};resident_rs_local_domain_report report{};bool okay=w.finish_rs_local_domain("language384",owner,fold,report,e);
 if(okay){const auto* f=w.rs_fold_view(fold,e);okay=f&&f->usable()&&f->observations().leaf_count()==L;
  if(okay){const auto& names=f->observations();okay=out.put(L);byte_view previous{};
   for(uint64_t i=0;i<L&&okay;++i){const auto name=names.name(i);if(!name.size||!name.data){okay=false;fail(e,errc::malformed,i,"empty logical name");break;}
    if(i){size_t j{};for(;j<previous.size&&j<name.size&&previous.data[j]==name.data[j];++j)if(!out.tick()){okay=false;break;}if(!okay)break;if(!out.tick()){okay=false;break;}if(j==name.size||(j<previous.size&&previous.data[j]>=name.data[j])){okay=false;fail(e,errc::unsupported,i,"logical-name ordering is not unsigned-byte lexical with shorter prefix first");break;}}
    okay=out.put(name.size);for(size_t j=0;j<name.size&&okay;++j)okay=out.put(name.data[j]);previous=name;
   }
  }
  error drop{};if(!w.drop_rs_fold(fold,drop)){okay=false;e=drop;}
 }
 if(okay)okay=w.inspect_rs_local_domain_language_view(owner,&out,capture_language,e)&&out.okay;
 if(!out.okay)e=out.problem;
 memory.note_copy(out.used*sizeof(uint64_t));begin("language_static");text("label",label);n("work",external_W-before);n("external_W_total",external_W);n("cells",out.used);n("capacity_cells",r.observation_cells);n("capture_bytes",bytes);printf(",\"data\":[");if(!emit_language_cells(out,e))okay=false;putchar(']');n("okay",okay);n("error",uint64_t(e.code));text("error_message",e.message);end();
 cells=buffer<uint64_t>{};old375::provider("language_observer_destroyed",memory);return okay;
}
} // namespace science384
