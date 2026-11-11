#include "bootstrap_fixture.hpp"
namespace q=app372_bootstrap;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
byte_view frontend_bytes(const char* text){return {reinterpret_cast<const uint8_t*>(text),::strlen(text),0};}
void parse(const char* source,parse_status expected,uint32_t workers){
  memory_budget memory{64*q::mib};{command_frontend frontend{memory};error e{};CHECK372(frontend.begin(frontend_bytes(source),e));const auto result=frontend.refine(workers,e);CHECK372(result==expected);if(result==parse_status::ready){const auto before=frontend.metrics();CHECK372(frontend.refine(workers,e)==parse_status::ready);CHECK372(frontend.metrics().source_bytes==before.source_bytes);}}CHECK372(!memory.current());
}
}
int main(){
  const char new_command[]="rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,227);";
  const char old_command[]="rs_local_domain_begin(old,builder,19,1,3,4000000000,4000000000,113,227);";
  const uint32_t worker_counts[]{1,4};for(uint32_t workers:worker_counts){
    q::phase="new10-old9-authored-whole-signatures";parse(new_command,parse_status::ready,workers);parse(old_command,parse_status::ready,workers);
    const char* bad_commands[]{
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113);",
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,227,0);",
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,\"227\");",
      "rs_local_domain_begin(old,builder,19,1,3,4000000000,4000000000,113,227,0);"};for(const auto* bad:bad_commands)parse(bad,parse_status::invalid,workers);
    q::phase="tenth-original-role-append-resume";memory_budget memory{64*q::mib};{
      command_frontend frontend{memory};error e{};const auto* split=::strstr(new_command,"227");CHECK372(split);const byte_view head{reinterpret_cast<const uint8_t*>(new_command),size_t(split-new_command),0};CHECK372(frontend.begin(head,e));CHECK372(frontend.refine(workers,e)==parse_status::need_input);CHECK372(frontend.append(frontend_bytes(split),e));CHECK372(frontend.refine(workers,e)==parse_status::ready);
    }CHECK372(!memory.current());
  }
  ::printf("App372 frontend originals PASS new10 old9 workers1/4 append_tenth_role no_effectful_dispatch\n");
}
