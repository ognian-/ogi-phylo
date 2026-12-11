#include "../src/larch3_public.hpp"

#include <ogi/io/buffered_fd_sink.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/read_fd.hpp>
#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <larch3/larch3_plateau.hpp>
#include <larch3/larch3_workspace.hpp>

namespace {
namespace larch3 = matsen::larch3;
namespace cli = larch3::public_cli;
namespace io = ogi::io;
using matsen::checked_add;
using matsen::errc;
using matsen::error;
using matsen::fail;
using ogi::string_view;

constexpr char usage[]{
  "usage: larch3 [--script PATH|-] [--script-mode lines|submission] [--check|--stay]\n"
  "       larch3 optimize --help\n"
  "  --check  Validate a named submission without running commands.\n"
  "  --stay   Continue a successful named submission in the same workspace on stdin.\n"
  "  --memory-bytes N  Named graph storage limit, default 512 MiB.\n"
  "  --chart-work N    Exact founder chart work limit.\n"
};
constexpr char optimize_usage[]{
  "usage: larch3 optimize --source TREE.pb --out NEW_DIR [options]\n"
  "  --threads N             cap SPR parallelism (default: available CPUs, unpinned)\n"
  "  --cpus A,B,C,D          pin to four CPUs on distinct physical cores\n"
  "  --no-affinity           run unpinned (the default)\n"
  "  --memory-mib N          controller memory budget (default 16384)\n"
  "  --seed N                deterministic selection seed (default 799403361)\n"
  "  --plateau-spr-seconds N SPR handoff deadline from the start (default 900)\n"
  "  --seconds N             total optimization budget (default 2400)\n"
  "  Exit status: 0 qualified plateau, 3 checked bounded result, 2 failure.\n"
};

int write_usage(io::byte_sink sink,string_view text,int status) noexcept {
  return sink.write(text)&&sink.flush()?status:2;
}

bool parse_affinity(string_view csv,unsigned (&cpus)[4]) noexcept {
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

int optimize(int argc,char** argv,io::byte_sink output,io::byte_sink diagnostics) noexcept {
  larch3::plateau_options options{};
  enum class option : unsigned { source,out,cpus,threads,memory,seed,spr,seconds,unknown };
  constexpr string_view names[]{"--source","--out","--cpus","--threads","--memory-mib","--seed",
                               "--plateau-spr-seconds","--seconds"};
  unsigned seen{};
  for (int i=2;i<argc;++i) {
    const string_view key{argv[i]};
    if (key=="--help") return write_usage(output,optimize_usage,0);
    if (key=="--no-affinity") {
      if (options.disable_affinity) return write_usage(diagnostics,optimize_usage,2);
      options.disable_affinity=true;
      continue;
    }
    unsigned index{};
    while(index<unsigned(option::unknown)&&key!=names[index])++index;
    if(index==unsigned(option::unknown)||i+1==argc||(seen&(1u<<index)))
      return write_usage(diagnostics,optimize_usage,2);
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
      case option::unknown:break;
    }
    if(!good) return write_usage(diagnostics,optimize_usage,2);
  }
  if(!options.source||!options.out)return write_usage(diagnostics,optimize_usage,2);
  return larch3::optimize_plateau(options,output,diagnostics);
}

enum class script_mode { lines, submission };
struct script_options {
  const char* script{};
  script_mode mode{};
  uint64_t memory_bytes{uint64_t{512}<<20}, chart_work{};
  bool mode_seen{}, check{}, stay{}, memory_seen{}, chart_seen{}, help{};
};
bool parse(int argc,char** argv,script_options& options) noexcept {
  for (int i=1;i<argc;++i) {
    const string_view key{argv[i]};
    if(key=="--help") {options.help=true;return true;}
    if(key=="--check"&&!options.check) {options.check=true;continue;}
    if(key=="--stay"&&!options.stay) {options.stay=true;continue;}
    if(i+1==argc)return false;
    const auto* value=argv[++i];
    if(key=="--script"&&!options.script&&*value)options.script=value;
    else if(key=="--script-mode"&&!options.mode_seen) {
      options.mode_seen=true;
      if(string_view{value}=="submission")options.mode=script_mode::submission;
      else if(string_view{value}!="lines")return false;
    } else if(key=="--memory-bytes"&&!options.memory_seen) {
      options.memory_seen=true;
      if(!ogi::parse_decimal_u64(value,options.memory_bytes)||!options.memory_bytes)return false;
    } else if(key=="--chart-work"&&!options.chart_seen) {
      options.chart_seen=true;
      if(!ogi::parse_decimal_u64(value,options.chart_work)||!options.chart_work||
         options.chart_work==__UINT64_MAX__)return false;
    } else return false;
  }
  const bool named=options.script&&string_view{options.script}!="-";
  if(options.mode==script_mode::submission)return options.mode_seen&&named&&!(options.check&&options.stay);
  return !options.check&&!options.stay;
}

class reader {
  int descriptor_;
  uint8_t bytes_[4096]{};
  size_t first_{},end_{};
public:
  explicit reader(int descriptor) noexcept : descriptor_{descriptor} {}
  // This borrows a chunk until the next call. Line mode returns at the next
  // physical newline, including it, and leaves later bytes in the same buffer.
  bool next(string_view& chunk,bool line_mode,bool& newline,error& err) noexcept {
    chunk={};newline=false;
    if(first_==end_) {
      const auto read=io::read_fd_some(descriptor_,{bytes_,sizeof(bytes_)});
      if(read.error_number)return fail(err,errc::io,0,"command input read failed");
      first_=0;end_=read.bytes_read;
      if(!end_)return true;
    }
    auto last=end_;
    if(line_mode) {
      last=first_;
      while(last<end_)if(bytes_[last++]=='\n') {newline=true;break;}
    }
    chunk={reinterpret_cast<const char*>(bytes_+first_),last-first_};
    first_=last;
    return true;
  }
};

bool submission(cli::frontend& front,int descriptor,error& err) noexcept {
  if(!front.begin(err))return false;
  reader stream{descriptor};
  bool newline{};
  char last{};
  for(;;) {
    string_view chunk{};
    if(!stream.next(chunk,false,newline,err))return false;
    if(chunk.empty())break;
    last=chunk[chunk.size()-1];
    if(!front.append(chunk,err))return false;
  }
  if(front.source_size()&&last!='\n'&&!front.append("\n",err))return false;
  const auto status=front.refine(err);
  if(status==cli::submission_status::incomplete)
    return fail(err,errc::malformed,front.source_size(),"EOF in incomplete command");
  return status==cli::submission_status::ready;
}

bool lines(cli::frontend& front,larch3::workspace& space,int descriptor,bool interactive,
           io::byte_sink output,io::byte_sink diagnostics,uint64_t& committed,error& err) noexcept {
  reader stream{descriptor};
  bool continuation{};
  const auto stopped=[&]() noexcept {
    (void)cli::report_failure(diagnostics,committed,err);return false;
  };
  for(;;) {
    if(!continuation&&!front.begin(err))return stopped();
    if(interactive&&(!output.write(continuation?"... ":"larch3> ")||!output.flush())) {
      fail(err,errc::io,0,"prompt output failed");return stopped();
    }
    bool eof{},newline{};
    do {
      string_view chunk{};
      if(!stream.next(chunk,true,newline,err))return stopped();
      eof=chunk.empty();
      if(eof&&!front.source_size())return true;
      if(eof&&!front.append("\n",err))return stopped();
      if(!eof&&!front.append(chunk,err))return stopped();
    } while(!newline&&!eof);
    const auto status=front.refine(err);
    if(status==cli::submission_status::incomplete) {
      if(eof) {
        fail(err,errc::malformed,front.source_size(),"EOF in incomplete command");return stopped();
      }
      continuation=true;continue;
    }
    cli::dispatch_result result{};
    const auto okay=status==cli::submission_status::ready&&front.dispatch(space,output,diagnostics,result,err);
    if(!checked_add(committed,result.committed,committed)) {
      fail(err,errc::overflow,0,"committed command count overflow");return stopped();
    }
    if(!okay) {
      if(!interactive||eof)return stopped();
      (void)cli::report_failure(diagnostics,committed,err);
    }
    if(result.quit||eof)return okay;
    continuation=false;
  }
}

bool open_script(const char* path,io::owned_readonly_file& file,int& descriptor,error& err) noexcept {
  descriptor=io::standard_input;
  if(!path||string_view{path}=="-")return true;
  if(file.open_readonly(path,true))return fail(err,errc::io,0,"could not open command script");
  io::readonly_file_status status{};
  if(file.inspect(status)||!status.regular||status.negative_size)
    return fail(err,errc::io,0,"command script must be a regular file");
  descriptor=file.descriptor();
  return true;
}
} // namespace

int main(int argc,char** argv) {
  const auto direct_output=io::descriptor_sink(io::standard_output);
  const auto diagnostics=io::descriptor_sink(io::standard_error);
  if(argc>1&&string_view{argv[1]}=="optimize")return optimize(argc,argv,direct_output,diagnostics);
  script_options options{};
  if(!parse(argc,argv,options))return write_usage(diagnostics,usage,2);
  if(options.help)return write_usage(direct_output,usage,0);

  error err{};
  uint8_t output_bytes[16u<<10];
  io::buffered_fd_sink output_buffer;
  if(output_buffer.bind(io::standard_output,{output_bytes,sizeof(output_bytes)})) {
    fail(err,errc::io,0,"command output buffer could not be bound");
    (void)cli::report_failure(diagnostics,0,err);
    return 1;
  }
  const auto output=io::buffered_writer_sink(output_buffer);
  io::owned_readonly_file file;
  int descriptor{};
  if(!open_script(options.script,file,descriptor,err)) {
    (void)cli::report_failure(diagnostics,0,err);
    return 1;
  }
  cli::frontend frontend;
  const bool whole=options.mode==script_mode::submission;
  if(whole) {
    if(!submission(frontend,descriptor,err)||file.finish()) {
      if(err.code==errc::none)fail(err,errc::io,0,"command script close failed");
      (void)cli::report_failure(diagnostics,0,err);
      return 1;
    }
    if(options.check)return 0;
  }
  matsen::memory_budget memory{options.memory_bytes};
  larch3::workspace_options workspace_options{};
  if(options.chart_work)workspace_options.native_chart.limits.max_work=options.chart_work;
  larch3::workspace space{memory,workspace_options};
  cli::dispatch_result setup{};
  if(whole) {
    if(!frontend.dispatch(space,output,diagnostics,setup,err)) {
      (void)cli::report_failure(diagnostics,setup.committed,err);
      return 1;
    }
    if(!options.stay||setup.quit)return 0;
    descriptor=io::standard_input;
  }
  const bool interactive=descriptor==io::standard_input&&io::is_terminal(descriptor);
  if(!lines(frontend,space,descriptor,interactive,output,diagnostics,setup.committed,err))return 1;
  if(file.owns_descriptor()&&file.finish()) {
    fail(err,errc::io,0,"command script close failed");
    (void)cli::report_failure(diagnostics,setup.committed,err);
    return 1;
  }
  return 0;
}
