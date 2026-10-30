#include "owned_native_file_internal.hpp"
#include <errno.h>

namespace ogi_phylo::native_detail {
owned_native_file::owned_native_file(memory_budget& memory) noexcept
  :memory_{memory},destination_{memory,true},temporary_{memory,true}{}
bool owned_native_file::create(const char* destination,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"native temporary initialized twice");
  attempted_=true;
  if(!destination||!*destination)return fail(err,errc::malformed,0,"native output path is empty");
  size_t length{};while(length<4096&&destination[length])++length;
  if(length==4096)return fail(err,errc::resource_limit,0,"native output path exceeds4095 bytes");
  constexpr char suffix[]=".tmp.XXXXXX";
  if(!destination_.resize(length+1,err)||!temporary_.resize(length+sizeof suffix,err))return false;
  memcpy(destination_.data(),destination,length+1);memcpy(temporary_.data(),destination,length);
  memcpy(temporary_.data()+length,suffix,sizeof suffix);memory_.note_copy(length*2+1+sizeof suffix);
  if(!file_.create(destination_.data(),temporary_.data()))return true;
  if(file_.error_operation()==ogi::io::owned_temporary_operation::inspect)
    return fail(err,errc::io,0,"cannot inspect owned native temporary");
  if(file_.error_operation()==ogi::io::owned_temporary_operation::protect)
    return fail(err,errc::io,0,"cannot protect native temporary descriptor");
  return fail(err,errc::io,0,"cannot exclusively create native sibling temporary");
}
int owned_native_file::release_descriptor() noexcept {return file_.release_descriptor();}
bool owned_native_file::publish_no_replace(error& err) noexcept {
  const auto problem=file_.publish_no_replace();
  if(!problem)return true;
  if(file_.error_operation()==ogi::io::owned_temporary_operation::state){
    if(problem==EALREADY)return fail(err,errc::invalid_graph,0,"native temporary already published");
    return fail(err,errc::io,0,"native publication needs its closed owned temporary");
  }
  return fail(err,errc::io,0,"cannot publish native output without replacing destination");
}
} // namespace ogi_phylo::native_detail
