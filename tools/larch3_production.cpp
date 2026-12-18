#include "larch3_script.hpp"
#include "../src/larch3_production_optimize.hpp"
#include "../src/larch3_certificate_cli.hpp"
#include "../src/larch3_certificate_join.hpp"
#include "../src/larch3_certificate_refit.hpp"
#include "../src/larch3_solve_cli.hpp"

namespace {
constexpr char usage[]{
  "usage: larch3 COMMAND [OPTIONS]\n"
  "       larch3 [--script PATH|-] [--script-mode lines|submission] [--check|--stay]\n"
  "  solve      optimize a founder and certify the global interval\n"
  "  optimize   search for a lower scoring tree\n"
  "  certify    prove a global lower bound and check a witness\n"
  "  refit      reprice a checkpoint or combine two partitions\n"
  "  verify     independently replay a saved certificate\n"
  "Run larch3 COMMAND --help for options. With no arguments start the workspace.\n"
  "  --check  Validate a named submission without running commands.\n"
  "  --stay   Continue a successful named submission in the same workspace on stdin.\n"
  "  --memory-bytes N  Named graph storage limit, default 512 MiB.\n"
  "  --chart-work N    Exact founder chart work limit.\n"
};
} // namespace

int main(int argc,char** argv) {
  const auto output=io::descriptor_sink(io::standard_output);
  const auto diagnostics=io::descriptor_sink(io::standard_error);
  if(argc>1) {
    const string_view command{argv[1]};
    if(command=="refit")return larch3::certificate_refit_cli(argc,argv,output,diagnostics);
    if(command=="verify" && argc>2 && string_view{argv[2]}=="--joint")
      return larch3::joint_certificate_cli(argc,argv,output,diagnostics);
    if(command=="verify" && argc>2 && string_view{argv[2]}=="--solution")
      return larch3::solve_cli(argc,argv,output,diagnostics);
    if(command=="solve")return larch3::solve_cli(argc,argv,output,diagnostics);
    if(command=="optimize")return larch3::production_optimize_cli(argc,argv,output,diagnostics);
    if(command=="certify"||command=="verify")return larch3::certificate_cli(argc,argv,output,diagnostics);
  }
  return run_script(argc,argv,usage,output,diagnostics);
}
