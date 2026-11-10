#include "bootstrap_fixture.hpp"
namespace q=app372_bootstrap;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
byte_view bytes(const std::string& text){return {reinterpret_cast<const uint8_t*>(text.data()),text.size(),0};}
void parse(const std::string& source,parse_status expected,uint32_t workers){
  memory_budget memory{64*q::mib};{command_frontend frontend{memory};error e{};CHECK372(frontend.begin(bytes(source),e));const auto result=frontend.refine(workers,e);CHECK372(result==expected);if(result==parse_status::ready){const auto before=frontend.metrics();CHECK372(frontend.refine(workers,e)==parse_status::ready);CHECK372(frontend.metrics().source_bytes==before.source_bytes);}}CHECK372(!memory.current());
}
}
int main(){
  const std::string new_command="rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,227);";
  const std::string old_command="rs_local_domain_begin(old,builder,19,1,3,4000000000,4000000000,113,227);";
  for(uint32_t workers:{1u,4u}){
    q::phase="new10-old9-authored-whole-signatures";parse(new_command,parse_status::ready,workers);parse(old_command,parse_status::ready,workers);
    for(const auto& bad:std::vector<std::string>{
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113);",
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,227,0);",
      "rs_local_domain_experiment(fresh,\"not-opened.pb\",\"M:1\",1,19,2,4000000000,4000000000,113,\"227\");",
      "rs_local_domain_begin(old,builder,19,1,3,4000000000,4000000000,113,227,0);"})parse(bad,parse_status::invalid,workers);
    q::phase="tenth-original-role-append-resume";memory_budget memory{64*q::mib};{
      command_frontend frontend{memory};error e{};const auto split=new_command.find("227");CHECK372(split!=std::string::npos);const auto head=new_command.substr(0,split),tail=new_command.substr(split);CHECK372(frontend.begin(bytes(head),e));CHECK372(frontend.refine(workers,e)==parse_status::need_input);CHECK372(frontend.append(bytes(tail),e));CHECK372(frontend.refine(workers,e)==parse_status::ready);
    }CHECK372(!memory.current());
  }
  std::printf("App372 frontend originals PASS new10 old9 workers1/4 append_tenth_role no_effectful_dispatch\n");
}
