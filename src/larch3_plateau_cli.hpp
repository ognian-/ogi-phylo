#pragma once

#include <larch3/larch3_plateau.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::plateau_cli {
using ogi::string_view;

inline constexpr char optimize_usage[]{
  "usage: larch3 optimize --source TREE.pb --out NEW_DIR [options]\n"
  "  --threads N             cap SPR parallelism (default: available CPUs, unpinned)\n"
  "  --cpus A,B,C,D          pin to four CPUs on distinct physical cores\n"
  "  --no-affinity           run unpinned (the default)\n"
  "  --memory-mib N          controller memory budget (default 16384)\n"
  "  --seed N                deterministic selection seed (default 799403361)\n"
  "  --plateau-spr-seconds N SPR handoff deadline (default 900, 0 skips SPR with --clade-exchange)\n"
  "  --seconds N             total optimization budget (default 2400)\n"
  "  --repair                add separately metered replacement jobs after paid jobs\n"
  "  --repair-portfolio      combine compatible repairs (requires --repair)\n"
  "  --repair-loss-rows N    resolve 1 to 3 weighted losses independently (requires --repair, default 1)\n"
  "  --wide-releases         add a two-release pass on debits 9 through 20\n"
  "  --chain-releases        restrict that extra pass to small nested chains (excludes --wide-releases)\n"
  "  --path-releases         try indexed 3–6 edge paths (requires --repair)\n"
  "  --path-work N           path search budget (requires --path-releases, default 500000000)\n"
  "  --clade-exchange        exchange named clades across retained checked trees\n"
  "  --donor PATH            add a TREE or DAG to exchange (repeat up to 6, requires --clade-exchange)\n"
  "  --exchange-source       include the live owner DAG (requires --clade-exchange)\n"
  "  --paid-first            schedule paid depths zero and one before regional work\n"
  "  --paired-seeds          seed regional work by attempt across schedules\n"
  "  --sparse-chart          use sparse profiles in owner and regional charts\n"
  "  --adaptive-chart        let each chart select dense or sparse (excludes --sparse-chart)\n"
  "  Exit status: 0 qualified plateau, 3 checked bounded result, 2 failure.\n"
};

inline bool parse_affinity(string_view csv,unsigned (&cpus)[4]) noexcept {
  size_t first{};
  for (size_t i=0;i<4;++i) {
    auto last=first;
    while(last<csv.size()&&csv[last]!=',')++last;
    if((i<3)!=(last<csv.size()))return false;
    uint64_t value{};
    if(!ogi::parse_decimal_u64({csv.data()+first,last-first},value)||value>__UINT32_MAX__)return false;
    cpus[i]=unsigned(value);
    first=last+1;
  }
  return true;
}

enum class parse_result { run, help, invalid };

inline parse_result parse_optimize(int argc,char** argv,plateau_options& options) noexcept {
  enum class option : unsigned { source,out,cpus,threads,memory,seed,spr,seconds,loss_rows,path_work,unknown };
  constexpr string_view names[]{"--source","--out","--cpus","--threads","--memory-mib","--seed",
                               "--plateau-spr-seconds","--seconds","--repair-loss-rows","--path-work"};
  unsigned seen{};
  for (int i=2;i<argc;++i) {
    const string_view key{argv[i]};
    if (key=="--help") return parse_result::help;
    if(key=="--donor"){
      if(i+1==argc||options.donor_count==plateau_options::donor_capacity||!*argv[i+1])
        return parse_result::invalid;
      options.donors[options.donor_count++]=argv[++i];
      continue;
    }
    bool* flag{};
    if(key=="--no-affinity")flag=&options.disable_affinity;
    else if(key=="--repair")flag=&options.repair;
    else if(key=="--repair-portfolio")flag=&options.repair_portfolio;
    else if(key=="--wide-releases")flag=&options.wide_releases;
    else if(key=="--chain-releases")flag=&options.chain_releases;
    else if(key=="--path-releases")flag=&options.path_releases;
    else if(key=="--clade-exchange")flag=&options.clade_exchange;
    else if(key=="--exchange-source")flag=&options.exchange_source;
    else if(key=="--adaptive-chart")flag=&options.adaptive_chart;
    else if(key=="--paid-first")flag=&options.paid_first;
    else if(key=="--paired-seeds")flag=&options.paired_seeds;
    else if(key=="--sparse-chart")flag=&options.sparse_chart;
    if(flag){
      if(*flag)return parse_result::invalid;
      *flag=true;
      continue;
    }
    unsigned index{};
    while(index<unsigned(option::unknown)&&key!=names[index])++index;
    if(index==unsigned(option::unknown)||i+1==argc||(seen&(1u<<index)))
      return parse_result::invalid;
    seen|=1u<<index;
    auto* value=argv[++i];
    bool good{};
    switch(option(index)) {
      case option::source:options.source=value;good=*value!=0;break;
      case option::out:options.out=value;good=*value!=0;break;
      case option::cpus:good=options.explicit_cpu_list=parse_affinity(value,options.cpus);break;
      case option::threads:good=ogi::parse_decimal_u64(value,options.threads)&&options.threads;break;
      case option::memory:good=ogi::parse_decimal_u64(value,options.memory_mib);break;
      case option::seed:good=ogi::parse_decimal_u64(value,options.seed);break;
      case option::spr:good=ogi::parse_decimal_u64(value,options.spr_seconds);break;
      case option::seconds:good=ogi::parse_decimal_u64(value,options.seconds);break;
      case option::loss_rows:good=ogi::parse_decimal_u64(value,options.repair_loss_rows);break;
      case option::path_work:good=ogi::parse_decimal_u64(value,options.path_work);break;
      case option::unknown:break;
    }
    if(!good) return parse_result::invalid;
  }
  if(!options.source||!options.out||(!options.repair&&(seen&(1u<<unsigned(option::loss_rows))))||
     (!options.path_releases&&(seen&(1u<<unsigned(option::path_work)))))
    return parse_result::invalid;
  return parse_result::run;
}

} // namespace matsen::larch3::plateau_cli
