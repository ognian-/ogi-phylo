#include "larch3_script.hpp"
#include "../src/larch3_plateau_cli.hpp"
#include "../src/larch3_joint.hpp"
#include "../src/larch3_companion.hpp"

namespace {
constexpr char usage[]{
  "usage: larch3 [--script PATH|-] [--script-mode lines|submission] [--check|--stay]\n"
  "       larch3 companions --help  minimum physical donor completion\n"
  "       larch3 joint --help       joint optimization and proof replay\n"
  "       larch3 optimize --help\n"
  "  --check  Validate a named submission without running commands.\n"
  "  --stay   Continue a successful named submission in the same workspace on stdin.\n"
  "  --memory-bytes N  Named graph storage limit, default 512 MiB.\n"
  "  --chart-work N    Exact founder chart work limit.\n"
};
int optimize(int argc,char** argv,io::byte_sink output,io::byte_sink diagnostics) noexcept {
  using namespace larch3::plateau_cli;
  larch3::plateau_options options{};
  const auto status=parse_optimize(argc,argv,options);
  if(status==parse_result::help)return write_usage(output,optimize_usage,0);
  if(status==parse_result::invalid)return write_usage(diagnostics,optimize_usage,2);
  return larch3::optimize_plateau(options,output,diagnostics);
}

} // namespace

int main(int argc,char** argv) {
  const auto direct_output=io::descriptor_sink(io::standard_output);
  const auto diagnostics=io::descriptor_sink(io::standard_error);
  if(argc>1&&string_view{argv[1]}=="companions") return larch3::companions_main(argc, argv);
  if(argc>1&&string_view{argv[1]}=="joint")return larch3::joint_cli(argc,argv,direct_output,diagnostics);
  if(argc>1&&string_view{argv[1]}=="optimize")return optimize(argc,argv,direct_output,diagnostics);
  return run_script(argc,argv,usage,direct_output,diagnostics);
}
