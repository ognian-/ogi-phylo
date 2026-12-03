#include "native_writer_internal.hpp"
#include <ogi/io/protobuf_writer.hpp>

namespace ogi_phylo::native_detail {
writer::writer(memory_budget& memory,error& err,native_save_metrics& metrics,ogi::io::prepared_output& output,
    uint64_t byte_limit) noexcept
  :data_{memory,true},sink_{output},memory_{memory},err_{err},metrics_{metrics},byte_limit_{byte_limit}{}
void writer::synchronize() noexcept {
  const auto& actual=sink_.metrics();metrics_.encoded_bytes=actual.accepted_bytes;
  metrics_.bytes_written=actual.bytes_written;metrics_.write_calls=actual.write_calls;
}
writer::~writer(){if(sink_.owns_descriptor())(void)sink_.cancel();synchronize();}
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
bool writer::attach() noexcept {
  return prepare()&&(!sink_.bind_buffer({data_.data(),data_.size()})||
    fail(err_,errc::invalid_graph,0,"native output buffer could not bind"));
}
bool writer::flush() noexcept {
  const auto problem=sink_.flush();synchronize();
  return !problem||fail(err_,errc::io,0,"native output write failed");
}
bool writer::byte(uint8_t value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  if(byte_limit_!=__UINT64_MAX__&&sink_.metrics().accepted_bytes>=byte_limit_)
    return fail(err_,errc::resource_limit,byte_limit_,"native output byte capacity reached");
  return !sink_.byte(value)||fail(err_,errc::io,0,"native output write failed");
}
bool writer::raw(byte_view value) noexcept {
  if(data_.empty())return fail(err_,errc::invalid_graph,0,"native output buffer is not prepared");
  if(value.size&&!value.data)return fail(err_,errc::invalid_graph,0,"native output byte range is invalid");
  if(byte_limit_!=__UINT64_MAX__&&value.size>byte_limit_-sink_.metrics().accepted_bytes)
    return fail(err_,errc::resource_limit,byte_limit_,"native output byte capacity reached");
  return !sink_.raw({value.data,value.size})||fail(err_,errc::io,0,"native output write failed");
}
bool writer::integer(uint64_t value) noexcept {
  return ogi::io::protobuf::write_varint(value, [this](uint8_t octet) noexcept { return byte(octet); });
}
bool writer::scalar(uint8_t field,uint64_t value) noexcept {
  return ogi::io::protobuf::write_tag(field, 0, [this](uint8_t octet) noexcept { return byte(octet); }) && integer(value);
}
bool writer::message(uint8_t field,uint64_t size) noexcept {
  return ogi::io::protobuf::write_tag(field, 2, [this](uint8_t octet) noexcept { return byte(octet); }) && integer(size);
}
bool writer::text(uint8_t field,byte_view value) noexcept{return message(field,value.size)&&raw(value);}
bool writer::finish() noexcept {
  const auto problem=sink_.finish();synchronize();
  return !problem||fail(err_,errc::io,0,
    sink_.error_operation()==ogi::io::prepared_output_operation::close?
      "native output close failed":"native output write failed");
}
} // namespace ogi_phylo::native_detail
