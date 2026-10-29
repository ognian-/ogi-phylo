#include "owned_native_file_internal.hpp"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ogi_phylo::native_detail {
owned_native_file::owned_native_file(memory_budget& memory) noexcept
  :memory_{memory},destination_{memory,true},temporary_{memory,true}{}
owned_native_file::~owned_native_file(){if(descriptor_>=0)close(descriptor_);cleanup();}
bool owned_native_file::matches_owned() const noexcept {
  struct stat value{};
  return owned_&&lstat(temporary_.data(),&value)==0&&S_ISREG(value.st_mode)&&
    uint64_t(value.st_dev)==device_&&uint64_t(value.st_ino)==inode_;
}
void owned_native_file::cleanup() noexcept {
  if(!owned_)return;
  struct stat value{};
  if(lstat(temporary_.data(),&value)<0){
    if(errno==ENOENT){owned_=false;cleaned_=true;}
    return;
  }
  if(uint64_t(value.st_dev)!=device_||uint64_t(value.st_ino)!=inode_){
    owned_=false;cleaned_=true;return;
  }
  if(unlink(temporary_.data())==0){owned_=false;cleaned_=true;}
}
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
  descriptor_=mkstemp(temporary_.data());
  if(descriptor_<0)return fail(err,errc::io,0,"cannot exclusively create native sibling temporary");
  created_=true;cleaned_=false;struct stat value{};
  int inspected{};do{inspected=fstat(descriptor_,&value);}while(inspected<0&&errno==EINTR);
  if(inspected<0){
    // Without descriptor identity, leave cleanup explicitly incomplete rather
    // than risk unlinking a pathname another actor replaced after creation.
    return fail(err,errc::io,0,"cannot inspect owned native temporary");
  }
  device_=uint64_t(value.st_dev);inode_=uint64_t(value.st_ino);owned_=true;
  if(fcntl(descriptor_,F_SETFD,FD_CLOEXEC)<0)
    return fail(err,errc::io,0,"cannot protect native temporary descriptor");
  return true;
}
int owned_native_file::release_descriptor() noexcept {const auto result=descriptor_;descriptor_=-1;return result;}
bool owned_native_file::publish_no_replace(error& err) noexcept {
  if(published_)return fail(err,errc::invalid_graph,0,"native temporary already published");
  if(descriptor_>=0||!matches_owned())return fail(err,errc::io,0,"native publication needs its closed owned temporary");
  if(link(temporary_.data(),destination_.data())<0)
    return fail(err,errc::io,0,"cannot publish native output without replacing destination");
  published_=true;cleanup();return true;
}
} // namespace ogi_phylo::native_detail
