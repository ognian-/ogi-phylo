#include "native_writer_internal.hpp"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

namespace ogi_phylo::native_detail {
writer::writer(memory_budget& memory,error& err,native_save_metrics& metrics) noexcept
  :data_{memory,true},memory_{memory},err_{err},metrics_{metrics}{}
void writer::synchronize() noexcept {
  const auto& actual=sink_.metrics();metrics_.encoded_bytes=actual.accepted_bytes;
  metrics_.bytes_written=actual.bytes_written;metrics_.write_calls=actual.write_calls;
}
writer::~writer(){synchronize();}
bool writer::prepare() noexcept {
  if(!data_.empty())return true;
  const auto live=memory_.current();if(!data_.resize(writer_buffer_bytes,err_))return false;
  metrics_.buffer_bytes=data_.size();metrics_.scratch_charge_bytes=memory_.current()-live;return true;
}
bool writer::open(const char* path) noexcept {
  if(sink_.owns_descriptor())return fail(err_,errc::invalid_graph,0,"native output writer already open");
  if(!prepare())return false;
  if(sink_.open_exclusive(path))return fail(err_,errc::io,0,"cannot exclusively create native output");
  return !sink_.bind_buffer({data_.data(),data_.size()})||
    fail(err_,errc::invalid_graph,0,"native output buffer could not bind");
}
bool writer::attach(int descriptor) noexcept {
  if(sink_.owns_descriptor()){
    (void)sink_.adopt(descriptor);
    return fail(err_,errc::invalid_graph,0,"native output writer already open");
  }
  if(sink_.adopt(descriptor))return fail(err_,errc::invalid_graph,0,"native output descriptor is invalid");
  return prepare()&&(!sink_.bind_buffer({data_.data(),data_.size()})||
    fail(err_,errc::invalid_graph,0,"native output buffer could not bind"));
}
bool writer::flush() noexcept {
  const auto problem=sink_.flush();synchronize();
  return !problem||fail(err_,errc::io,0,"native output write failed");
}
bool writer::byte(uint8_t value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  return !sink_.byte(value)||fail(err_,errc::io,0,"native output write failed");
}
bool writer::raw(byte_view value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  if(value.size&&!value.data)return fail(err_,errc::invalid_graph,0,"native output byte range is invalid");
  return !sink_.raw({value.data,value.size})||fail(err_,errc::io,0,"native output write failed");
}
bool writer::integer(uint64_t value) noexcept {
  while(value>127){if(!byte(uint8_t(value)|128))return false;value>>=7;}
  return byte(uint8_t(value));
}
bool writer::scalar(uint8_t field,uint64_t value) noexcept{return byte(uint8_t(field<<3))&&integer(value);}
bool writer::message(uint8_t field,uint64_t size) noexcept{return byte(uint8_t((field<<3)|2))&&integer(size);}
bool writer::text(uint8_t field,byte_view value) noexcept{return message(field,value.size)&&raw(value);}
bool writer::finish() noexcept {
  const auto problem=sink_.finish();synchronize();
  return !problem||fail(err_,errc::io,0,
    sink_.error_operation()==ogi::io::owned_buffered_fd_operation::close?
      "native output close failed":"native output write failed");
}
} // namespace ogi_phylo::native_detail
