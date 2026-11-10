#pragma once
// Test-only ordered value copies. Libogi small_vector supplies actual runtime
// storage and lifetimes; the standard declaration shim is compile-time only.
#include <ogi/small_vector.hpp>
#include <ogi/byte_callback_allocator.hpp>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

namespace app368 {
namespace value_sequence_detail {
inline void* allocate(void*,ogi::size_t bytes) noexcept{return malloc(bytes);}
inline void release(void*,void* pointer) noexcept{free(pointer);}
// Every sequence, including moved nested values, borrows this stable facade.
// It owns no allocation and has trivial teardown, surviving all test values.
inline ogi::byte_callback_allocator heap{nullptr,allocate,release};
[[noreturn]] inline void bounds_failure() noexcept{
 fprintf(stderr,"App368 original value_sequence index outside live values\n");abort();
}
}

template<class T> class value_sequence {
 static_assert(alignof(T)<=alignof(max_align_t),"host model values require ordinary malloc alignment");
 using storage_type=ogi::small_vector<T,0,ogi::byte_callback_allocator>;
 storage_type values_{value_sequence_detail::heap};
 public:
 using value_type=T;
 value_sequence() noexcept=default;
 value_sequence(const value_sequence& other) noexcept:value_sequence(){
  // Skip an empty range rather than form null+0. Libogi constructs each copied
  // T and owns growth, relocation and destruction of every nested value.
  if(!other.empty())values_.append_range(other.data(),other.size());
 }
 value_sequence(value_sequence&& other) noexcept
     :values_{static_cast<storage_type&&>(other.values_)}{}
 value_sequence& operator=(const value_sequence& other) noexcept{
  if(this!=&other){value_sequence copy{other};values_=static_cast<storage_type&&>(copy.values_);}return *this;
 }
 value_sequence& operator=(value_sequence&& other) noexcept{
  if(this!=&other)values_=static_cast<storage_type&&>(other.values_);return *this;
 }
 size_t size()const noexcept{return values_.size();}
 bool empty()const noexcept{return values_.empty();}
 T* data() noexcept{return values_.data();}
 const T* data()const noexcept{return values_.data();}
 T& operator[](size_t index) noexcept{if(index>=size())value_sequence_detail::bounds_failure();return values_[index];}
 const T& operator[](size_t index)const noexcept{if(index>=size())value_sequence_detail::bounds_failure();return values_[index];}
 T* begin() noexcept{return data();}
 const T* begin()const noexcept{return data();}
 T* end() noexcept{return empty()?data():data()+size();}
 const T* end()const noexcept{return empty()?data():data()+size();}
 void push_back(const T& value) noexcept{
  // Stage before growth, preserving even a reference to an existing element.
  // Exhaustion follows Libogi's hard push contract; these host model copies
  // carry no native budget-refusal/publication oracles.
  T copy{value};values_.push_back(static_cast<T&&>(copy));
 }
};
}
