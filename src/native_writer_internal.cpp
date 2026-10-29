#include "native_writer_internal.hpp"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

namespace ogi_phylo::native_detail {
writer::writer(memory_budget& memory,error& err,native_save_metrics& metrics) noexcept
  :data_{memory,true},memory_{memory},err_{err},metrics_{metrics}{}
writer::~writer(){if(fd_>=0)close(fd_);}
bool writer::prepare() noexcept {
  if(!data_.empty())return true;
  const auto live=memory_.current();if(!data_.resize(writer_buffer_bytes,err_))return false;
  metrics_.buffer_bytes=data_.size();metrics_.scratch_charge_bytes=memory_.current()-live;return true;
}
bool writer::open(const char* path) noexcept {
  if(fd_>=0)return fail(err_,errc::invalid_graph,0,"native output writer already open");
  if(!prepare())return false;
  fd_=::open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
  return fd_>=0||fail(err_,errc::io,0,"cannot exclusively create native output");
}
bool writer::attach(int descriptor) noexcept {
  if(fd_>=0){if(descriptor>=0)close(descriptor);return fail(err_,errc::invalid_graph,0,"native output writer already open");}
  fd_=descriptor;
  if(fd_<0)return fail(err_,errc::invalid_graph,0,"native output descriptor is invalid");
  return prepare();
}
bool writer::flush() noexcept {
  size_t offset{};
  while(offset<used_){
    ++metrics_.write_calls;const auto count=::write(fd_,data_.data()+offset,used_-offset);
    if(count<0&&errno==EINTR)continue;
    if(count<=0)return fail(err_,errc::io,0,"native output write failed");
    offset+=size_t(count);metrics_.bytes_written+=uint64_t(count);
  }
  used_=0;return true;
}
bool writer::byte(uint8_t value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  if(used_==data_.size()&&!flush())return false;
  data_[used_++]=value;++metrics_.encoded_bytes;return true;
}
bool writer::raw(byte_view value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  if(value.size&&!value.data)return fail(err_,errc::invalid_graph,0,"native output byte range is invalid");
  size_t offset{};
  while(offset<value.size){
    if(used_==data_.size()&&!flush())return false;
    const auto available=data_.size()-used_,remaining=value.size-offset;
    const auto count=remaining<available?remaining:available;
    memcpy(data_.data()+used_,value.data+offset,count);used_+=count;offset+=count;metrics_.encoded_bytes+=count;
  }
  return true;
}
bool writer::integer(uint64_t value) noexcept {
  while(value>127){if(!byte(uint8_t(value)|128))return false;value>>=7;}
  return byte(uint8_t(value));
}
bool writer::scalar(uint8_t field,uint64_t value) noexcept{return byte(uint8_t(field<<3))&&integer(value);}
bool writer::message(uint8_t field,uint64_t size) noexcept{return byte(uint8_t((field<<3)|2))&&integer(size);}
bool writer::text(uint8_t field,byte_view value) noexcept{return message(field,value.size)&&raw(value);}
bool writer::finish() noexcept {
  if(!flush())return false;
  const auto descriptor=fd_;fd_=-1;
  return close(descriptor)==0||fail(err_,errc::io,0,"native output close failed");
}
} // namespace ogi_phylo::native_detail
