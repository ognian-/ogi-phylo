// Actual private grammars and real dependency deltas, not a replacement parser.
// Separate command/CLI tests own workspace effects, scientific unions and I/O.
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
#define CHECK(v) do{if(!(v)){fprintf(stderr,"checkpoint fanout grammar:%d: %s\n",__LINE__,#v);abort();}}while(false)
// Four flat18-atom alternatives would exceed the unchanged shared cap. The
// actual recognizer below must therefore retain old54 + independently new18.
static_assert(g::max_atoms==64 && 3*18<=g::max_atoms && 4*18>g::max_atoms);
static_assert(sizeof(ckit::fact_value{}.words)/sizeof(uint64_t)==16 && ckit::delta::max_reads==24);
struct fixture {
  enum class mode { syntax,ancestor,top_level,meaning } operation{mode::syntax};
  l::budgeted_command_syntax outer{};
  l::fanout_literal_syntax inner{};
  l::budget_literal_syntax old_inner{};
  g::status outer_status{},inner_status{};
  g::native_result native{g::native_result::ready};
  size_t extra_reads{},action_count{4};
  uint64_t calls{};
};
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
ckit::region_handle find(const ckit::graph& graph,const char* name){for(size_t i=0;i<graph.region_count();++i){
  const auto at=graph.region(i).handle;if(ckit::equal(graph.token_text(graph.region_token(at,0)),ckit::literal(name)))return at;}return {};}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,
                     size_t count,ckit::fact_value& output,ckit::diagnostic& error) noexcept {
  auto& f=*static_cast<fixture*>(opaque);CHECK(action==3 && inputs && count==2);++f.calls;
  output.words[14]=inputs[1].words[14]+29;
  if(f.native==g::native_result::error)memcpy(error.message,"selected checkpoint fanout",27);
  return f.native;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if(f.operation!=fixture::mode::meaning){
    size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outer_status=l::recognize_budgeted_command(c,0,end,f.outer);if(f.outer_status!=g::status::matched)return;
    auto parent=f.outer.outer.wrapper;
    if(f.operation==fixture::mode::ancestor)parent=c.owner().grammarlet(parent.owner,parent.index).parent;
    if(f.operation==fixture::mode::top_level){l::original_arguments ignored{};
      f.inner_status=l::compose_original_arguments(c,f.outer.budget_range.begin,f.outer.budget_range.end,ignored);
    }else if(f.outer.kind==49||f.outer.kind==50)
      f.inner_status=l::recognize_budget_literal(c,f.outer.budget_range,parent,f.old_inner);
    else f.inner_status=l::recognize_search_literal(c,f.outer.budget_range,parent,f.inner);
    return;
  }
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x637066616e6f0000ULL+i);
  ckit::region_handle previous{};
  for(size_t i=0;i<c.owner().region_count();++i){const auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break;previous=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.inner_status=g::apply(l::budgeted_command_semantics(52),{inputs,2,{},leaf,&f,f.action_count},c,d);
}
uint32_t install(ckit::graph& graph,fixture& f,const char* source){uint32_t id{};
  CHECK(graph.valid()&&graph.add_rule({0x637066616e677261ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle owner){ckit::delta d;
  CHECK(graph.prepare(id,owner,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
ckit::fact_value syntax(){ckit::fact_value out{};for(size_t i=0;i<16;++i)out.words[i]=100+i;
  out.words[0]=52;out.words[5]=10;out.words[15]=1;return out;}
void publish(ckit::graph& graph,ckit::region_handle owner,const ckit::fact_value& value){
  CHECK(graph.publish_fact(owner,l::syntax_key,value,ckit::fact_domain::syntax)==ckit::result::ok);}

void groups_and_ranges(){
  const char* commands[]{
    "merger_walk_budgeted(m,1,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_checkpoints(m,1,2,3,4,5,6,budget(7,8,9));",
    "merger_walk_fanout(m,1,2,3,4,5,6,search(7,8,9,10));",
    "merger_walk_checkpoints_fanout(m,1,2,3,4,5,6,search(7,8,9,10));"
  };
  for(uint64_t i=0;i<4;++i){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,commands[i]);
    const auto at=graph.region(0).handle;commit(graph,id,at);
    CHECK(f.outer_status==g::status::matched&&f.inner_status==g::status::matched&&f.outer.kind==49+i&&
      f.outer.candidates==(uint64_t{1}<<(48+i))&&f.outer.outer.count==8&&f.outer.name.begin==2&&f.outer.name.end==3);
    for(size_t n=0;n<6;++n)CHECK(f.outer.expressions[n].begin==4+2*n&&f.outer.expressions[n].end==5+2*n);
    CHECK(!graph.fact(at,l::syntax_key).present&&!graph.fact(at,l::command_key).present);
    if(i==3){const auto outer=graph.grammarlet(at,f.outer.outer.wrapper.index),inner=graph.grammarlet(at,f.inner.inner.wrapper.index);
      CHECK(outer.closed&&outer.first_token==1&&outer.token_count==26&&inner.closed&&inner.first_token==17&&
        inner.token_count==9&&inner.parent==outer.handle&&f.inner.inner.count==4&&
        f.outer.budget_range.begin==16&&f.outer.budget_range.end==26);
      for(size_t n=0;n<4;++n)CHECK(f.inner.expressions[n].begin==18+2*n&&f.inner.expressions[n].end==19+2*n);
    }
  }
  CHECK(strlen(l::budgeted_command_signature(52))==108&&strlen(l::budgeted_command_signature(52))+1<=112);
  CHECK(&l::budgeted_command_semantics(52)!=&l::budgeted_command_semantics(51));
  const auto& meaning=l::budgeted_command_semantics(52);
  CHECK(meaning.input_count==2&&meaning.count==1&&meaning.clauses[0].native_action==3&&meaning.output_key==l::command_key);
  const uint8_t words[]{6,7,8,9,10,11,12,3,4,13};
  const l::budgeted_guard guards[]{l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::none,
    l::budgeted_guard::count,l::budgeted_guard::radius,l::budgeted_guard::cap,l::budgeted_guard::checkpoint_steps,
    l::budgeted_guard::none,l::budgeted_guard::none,l::budgeted_guard::moves};
  for(size_t i=0;i<10;++i){const auto r=l::budgeted_numeric_rule(52,i);CHECK(r.word==words[i]&&r.guard==guards[i]);}
  constexpr fixture::mode wrongs[]{fixture::mode::ancestor,fixture::mode::top_level};
  for(auto mode:wrongs){fixture f{};f.operation=mode;ckit::graph graph{options()};
    const auto id=install(graph,f,commands[3]);commit(graph,id,graph.region(0).handle);
    CHECK(f.outer_status==g::status::matched&&f.inner_status==g::status::native_error);}
}
void staged_shapes(){
  struct example{const char* source;g::status outer,inner;};
  const example cases[]{
    {"merger_walk_checkpoints_fanout(m,1+,2,3,4,5,6,search(7,8,9,10));",g::status::matched,g::status::matched},
    {"merger_walk_checkpoints_fanout(m,1,2,3,4,5,6,search((7+\n1),8,9,10));",g::status::matched,g::status::matched},
    {"merger_walk_checkpoints_fanout(m,1,2,3,4,5,6,search(7,8,9));",g::status::matched,g::status::native_error},
    {"merger_walk_checkpoints_fanout(m,1,2,3,4,5,6,search(7,8,9,10)(x));",g::status::matched,g::status::native_error},
    {"merger_walk_checkpoints_fanout(m,1,2,3,4,5,search(7,8,9,10));",g::status::native_error,{}},
    {"merger_walk_checkpoints_fanout((m),1,2,3,4,5,6,search(7,8,9,10));",g::status::native_error,{}},
    {"unrelated(m,1);",g::status::no_match,{}}
  };
  for(const auto& item:cases){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,item.source);
    commit(graph,id,graph.region(0).handle);CHECK(f.outer_status==item.outer);
    if(item.outer==g::status::matched)CHECK(f.inner_status==item.inner);}
}
void dependencies(uint32_t workers){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
  const auto id=install(graph,f,"prior; use;");const auto at=find(graph,"use"),prior=find(graph,"prior");
  publish(graph,at,syntax());commit(graph,id,at);CHECK(f.inner_status==g::status::blocked&&!f.calls);
  ckit::delta pending;CHECK(graph.prepare(id,at,pending)==ckit::result::ok);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&graph.commit(pending)==ckit::result::stale);
  CHECK(graph.run(workers).status==ckit::result::ok);const auto out=graph.fact(at,l::command_key);
  CHECK(out.present&&out.value.words[14]==29&&out.value.words[13]==113&&f.calls==1);
  ckit::delta stale;CHECK(graph.prepare(id,at,stale)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=31;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(stale)==ckit::result::stale&&!graph.fact(at,l::command_key).present);
  CHECK(graph.run(workers).status==ckit::result::ok&&graph.fact(at,l::command_key).value.words[14]==60);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok&&graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,at);CHECK(f.inner_status==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok&&graph.run(workers).status==ckit::result::ok);
  CHECK(graph.prepare(id,at,stale)==ckit::result::ok&&graph.replace(7,3,ckit::literal("next"))==ckit::result::ok&&
    !graph.contains(at)&&graph.commit(stale)==ckit::result::stale&&!graph.fact(find(graph,"next"),l::command_key).present);
}
void exact_meaning(){
  const uint64_t bad[][2]{{0,49},{0,50},{0,51},{0,53},{5,9},{5,11},{15,0},{15,2}};
  for(const auto& item:bad){fixture f{};f.operation=fixture::mode::meaning;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto at=find(graph,"use");auto v=syntax();v.words[item[0]]=item[1];
    publish(graph,at,v);commit(graph,id,at);CHECK(f.inner_status==g::status::no_match&&!f.calls&&!graph.fact(at,l::command_key).present);}
  constexpr g::native_result failures[]{g::native_result::blocked,g::native_result::error};
  for(auto native:failures){fixture f{};f.operation=fixture::mode::meaning;f.native=native;
    ckit::graph graph{options()};const auto id=install(graph,f,"use;");const auto at=find(graph,"use");publish(graph,at,syntax());commit(graph,id,at);
    CHECK(f.calls==1&&f.inner_status==(native==g::native_result::blocked?g::status::blocked:g::status::native_error)&&!graph.fact(at,l::command_key).present);}
  {fixture f{};f.operation=fixture::mode::meaning;f.action_count=3;ckit::graph graph{options()};const auto id=install(graph,f,"use;");
    const auto at=find(graph,"use");publish(graph,at,syntax());commit(graph,id,at);CHECK(f.inner_status==g::status::invalid&&!f.calls);}
  for(size_t extra=22;extra<=23;++extra){fixture f{};f.operation=fixture::mode::meaning;f.extra_reads=extra;ckit::graph graph{options()};
    const auto id=install(graph,f,"prior; use;");const auto at=find(graph,"use");publish(graph,at,syntax());
    CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
    const auto status=extra==22?ckit::result::ok:ckit::result::exhausted;
    CHECK(graph.prepare(id,at,d)==status&&graph.commit(d)==status&&f.calls==1&&graph.fact(at,l::command_key).present==(extra==22));}
}
void diagnostic_order(){
  const char* sources[]{
    "merger_walk_checkpoints_fanout(m,1+,2,3,1,3,search(2,1,1));",
    "merger_walk_checkpoints_fanout(m,1+,2,3,1,3,64,search(2,1,1));",
    "merger_walk_checkpoints_fanout(m,18446744073709551615+1,2,3,1,3,64,search(2,1,1));"
  };
  const char* diagnostics[]{l::budgeted_command_signature(52),
    "expected unsigned integer or parenthesized expression",l::search_literal_signature()};
  for(size_t i=0;i<3;++i){ogi_phylo::memory_budget memory{uint64_t{16}<<20};ogi_phylo::error error{};
    {ogi_phylo::larch3::command_frontend front{memory};
      const ogi_phylo::byte_view source{reinterpret_cast<const uint8_t*>(sources[i]),strlen(sources[i])};
      CHECK(front.begin(source,error)&&front.refine(4,error)==ogi_phylo::larch3::parse_status::invalid&&
        !strcmp(error.message,diagnostics[i]));}
    CHECK(!memory.current());
  }
}
} // namespace
int main(){groups_and_ranges();staged_shapes();dependencies(1);dependencies(4);exact_meaning();diagnostic_order();
  puts("checkpoint fanout grouped grammar, exact parents, fact16/read24 and dependencies checked");}
