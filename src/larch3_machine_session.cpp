#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <errno.h>
#include <sys/types.h>

namespace ogi_phylo::larch3 {
#if defined(OGI_PHYLO_HAVE_FOPENCOOKIE) && OGI_PHYLO_HAVE_FOPENCOOKIE
namespace {
constexpr size_t header_bytes=64,data_bytes=4096;
enum class header_status { ready,end,failed };
header_status read_header(FILE* input,char (&header)[header_bytes],size_t& size,error& err) noexcept {
  size=0;
  for(;;){
    const int value=fgetc(input);
    if(value==EOF){
      if(ferror(input)){fail(err,errc::io,size,"machine header read failed");return header_status::failed;}
      if(!size)return header_status::end;
      fail(err,errc::malformed,size,"EOF in machine request header");return header_status::failed;
    }
    if(value=='\n')return header_status::ready;
    if(size==header_bytes-1){fail(err,errc::resource_limit,header_bytes,"machine request header exceeds64 bytes");return header_status::failed;}
    header[size++]=char(value);
  }
}
bool parse_header(const char* header,size_t size,uint64_t& id,uint64_t& bytes,error& err) noexcept {
  constexpr char prefix[]="request ";constexpr size_t first=sizeof(prefix)-1;
  if(size<=first||memcmp(header,prefix,first))return fail(err,errc::malformed,0,"expected request ID BYTES followed by LF");
  size_t stop=first;while(stop<size&&header[stop]!=' ')++stop;
  if(stop==first||stop==size||stop+1==size||
     !ogi::parse_decimal_u64(ogi::string_view{header+first,stop-first},id)||
     !ogi::parse_decimal_u64(ogi::string_view{header+stop+1,size-stop-1},bytes))
    return fail(err,errc::malformed,first,"machine request ID and byte count must be uint64 decimals");
  return true;
}
void diagnostic(FILE* output,uint64_t id,const char* phase,const error& err,uint64_t committed=0) noexcept {
  if(!output)return;
  // Render before a later begin can retire frontend-owned message storage.
  (void)fprintf(output,"larch3-machine: id=%llu phase=%s committed_commands=%llu code=%u offset=%llu: %s\n",
    static_cast<unsigned long long>(id),phase,static_cast<unsigned long long>(committed),
    unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);
  (void)fflush(output);
}
bool fatal_record(FILE* output,FILE* diagnostics,const char* phase,error& err) noexcept {
  if(diagnostics){
    (void)fprintf(diagnostics,"larch3-machine: fatal phase=%s code=%u offset=%llu: %s\n",phase,
      unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);
    (void)fflush(diagnostics);
  }
  if(fprintf(output,"fatal code=%u offset=%llu phase=%s\n",unsigned(err.code),
       static_cast<unsigned long long>(err.offset),phase)<0||fflush(output))fail(err,errc::io,0,"machine protocol output failed");
  return false;
}
bool done_record(FILE* output,uint64_t id,bool okay,bool fatal,const dispatch_result& result,
    const error& problem,const char* phase,error& err) noexcept {
  if(fprintf(output,"done id=%llu ok=%u fatal=%u committed_commands=%llu code=%u offset=%llu quit=%u phase=%s\n",
       static_cast<unsigned long long>(id),unsigned(okay),unsigned(fatal),
       static_cast<unsigned long long>(result.committed_commands),unsigned(problem.code),
       static_cast<unsigned long long>(problem.offset),unsigned(result.quit),phase)<0||fflush(output))
    return fail(err,errc::io,0,"machine completion output failed");
  return true;
}
struct framed_output {FILE* transport{};FILE* stream{};uint64_t id{};bool failed{},writing{};};
ssize_t write_data(void* context,const char* bytes,size_t size) noexcept {
  auto& out=*static_cast<framed_output*>(context);
  if(!size)return 0;
  static_assert(sizeof(ssize_t)==sizeof(size_t));
  if(out.failed||out.writing||!out.transport||out.transport==out.stream||size>(__SIZE_MAX__>>1)){
    out.failed=true;errno=EIO;return 0;
  }
  out.writing=true;
  for(size_t at=0;at<size;){
    const auto remaining=size-at;const auto count=remaining<data_bytes?remaining:data_bytes;
    if(fprintf(out.transport,"data %llu %zu\n",static_cast<unsigned long long>(out.id),count)<0||
       fwrite(bytes+at,1,count,out.transport)!=count||fflush(out.transport)){
      out.failed=true;out.writing=false;errno=EIO;return 0;
    }
    at+=count;
  }
  out.writing=false;
  // GNU cookie writers return0 on error, never negative:
  // https://sourceware.org/glibc/manual/latest/html_node/Hook-Functions.html
  return static_cast<ssize_t>(size);
}
}
bool run_machine_session(FILE* input,FILE* output,FILE* diagnostics,workspace& workspace,
    command_frontend& frontend,uint32_t workers,error& err) noexcept {
  err={};
  if(!input||!output||input==output||(diagnostics&&(diagnostics==input||diagnostics==output)))
    return fail(err,errc::invalid_graph,0,"machine session needs distinct input, output and diagnostic streams");
  const auto limits=frontend.options();
  if(!limits.max_source_bytes||limits.max_source_bytes>__SIZE_MAX__||!limits.memory_bytes||
     limits.memory_bytes>__SIZE_MAX__||!limits.max_commands||limits.max_commands>65536||(workers!=1&&workers!=4)){
    fail(err,errc::resource_limit,0,"machine session parser limits or workers are invalid");
    return fatal_record(output,diagnostics,"startup",err);
  }
  if(fprintf(output,"session protocol=1 max_source_bytes=%llu max_commands=%u data_chunk_bytes=%zu id_rule=increasing\n",
       static_cast<unsigned long long>(limits.max_source_bytes),unsigned(limits.max_commands),data_bytes)<0||fflush(output))
    return fail(err,errc::io,0,"machine session startup output failed");
  bool have_id{};uint64_t last_id{};char header[header_bytes]{};uint8_t payload[data_bytes]{};
  for(;;){
    err={};size_t header_size{};uint64_t id{},bytes{};
    const auto status=read_header(input,header,header_size,err);
    if(status==header_status::end)return true;
    if(status==header_status::failed||!parse_header(header,header_size,id,bytes,err))return fatal_record(output,diagnostics,"header",err);
    dispatch_result result{};error problem{};const char* phase="complete";bool rejected{};
    if(bytes>limits.max_source_bytes){
      fail(err,errc::resource_limit,bytes,"machine payload exceeds the parser source cap");diagnostic(diagnostics,id,"header",err);
      const auto saved=err;(void)done_record(output,id,false,true,result,saved,"header",err);return false;
    }
    if(have_id&&id<=last_id){
      rejected=true;phase="id";fail(problem,errc::malformed,id,"machine IDs must increase strictly; no replay is performed");
    }else{
      have_id=true;last_id=id;
      if(!frontend.begin({},problem)){
        rejected=true;phase="begin";
        if(problem.code==errc::none)fail(problem,errc::resource_limit,0,"machine request could not begin");
      }
    }
    uint64_t remaining=bytes,received{};uint8_t last{};
    while(remaining){
      const auto wanted=remaining<data_bytes?size_t(remaining):data_bytes;
      const auto size=fread(payload,1,wanted,input);
      // fread returns at most wanted<=remaining, so subtraction and the
      // received prefix stay inside the already admitted uint64 byte count.
      uint64_t next{};
      if(size>remaining||!checked_add(received,size,next)){
        fail(err,errc::overflow,received,"machine payload byte count overflow");
        diagnostic(diagnostics,id,"payload",err);const auto saved=err;
        (void)done_record(output,id,false,true,result,saved,"payload",err);return false;
      }
      received=next;remaining-=size;
      if(size)last=payload[size-1];
      if(size&&!rejected&&!frontend.append({payload,size,0},problem)){
        rejected=true;phase="append";
        if(problem.code==errc::none)fail(problem,errc::malformed,received,"machine request append failed");
      }
      if(size!=wanted||ferror(input)){
        fail(err,ferror(input)?errc::io:errc::malformed,received,ferror(input)?"machine payload read failed":"EOF in machine payload");
        diagnostic(diagnostics,id,"payload",err);const auto saved=err;
        (void)done_record(output,id,false,true,result,saved,"payload",err);return false;
      }
    }
    if(!rejected&&(!bytes||last!='\n')){
      constexpr uint8_t newline='\n';
      if(bytes==limits.max_source_bytes||!frontend.append({&newline,1,0},problem)){
        rejected=true;phase="append";
        if(problem.code==errc::none)fail(problem,errc::resource_limit,bytes,"machine final LF exceeds parser source cap");
      }
    }
    if(!rejected){
      const auto parsed=frontend.refine(workers,problem);
      if(parsed!=parse_status::ready){
        rejected=true;phase="refine";
        if(parsed==parse_status::need_input||problem.code==errc::none)
          fail(problem,errc::malformed,frontend.metrics().source_bytes,"incomplete or invalid framed submission");
      }
    }
    if(!rejected){
      framed_output framed{output,nullptr,id};char buffer[data_bytes]{};
      cookie_io_functions_t hooks{};hooks.write=write_data;
      FILE* stream=fopencookie(&framed,"w",hooks);framed.stream=stream;
      if(!stream){rejected=true;phase="output_setup";fail(problem,errc::resource_limit,0,"machine result stream could not be created");}
      else{
        if(setvbuf(stream,buffer,_IOFBF,sizeof(buffer))){
          rejected=true;phase="output_setup";fail(problem,errc::io,0,"machine result buffer could not be installed");
        }else if(!frontend.dispatch(workspace,stream,result,problem)){
          rejected=true;phase="dispatch";
          if(problem.code==errc::none)fail(problem,errc::invalid_graph,0,"machine request dispatch failed");
        }
        const bool closed=fclose(stream)==0;framed.stream=nullptr;
        if(!closed||framed.failed||ferror(output)){
          fail(err,errc::io,id,"machine result transport failed after the request committed prefix");
          diagnostic(diagnostics,id,"output",err,result.committed_commands);return false;
        }
      }
    }
    if(rejected)diagnostic(diagnostics,id,phase,problem,result.committed_commands);
    else problem={};
    if(!done_record(output,id,!rejected,false,result,problem,phase,err)){
      diagnostic(diagnostics,id,"completion",err,result.committed_commands);return false;
    }
    if(result.quit){err={};return true;}
    // Borrowed diagnostics were rendered before the next begin retires them.
  }
}
#else
bool run_machine_session(FILE*,FILE*,FILE*,workspace&,command_frontend&,uint32_t,error& err) noexcept {
  return fail(err,errc::unsupported,0,"machine sessions require build-detected compatible fopencookie support");
}
#endif
}  // namespace ogi_phylo::larch3
