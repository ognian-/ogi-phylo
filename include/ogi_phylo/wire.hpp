#pragma once

#include <ogi/io/protobuf_reader.hpp>

// Public Newick and the FASTA/VCF text importers still name wire::slice.
// This declaration-only bridge preserves their include/type contract. Retire
// it with a coordinated public slice migration when those users no longer
// require this include; no private executable parser remains here.
namespace ogi_phylo::wire {
using ogi::io::protobuf::slice;
using ogi::io::protobuf::fault;
using ogi::io::protobuf::field;
using ogi::io::protobuf::reader;
using ogi::io::protobuf::as_int32;
using ogi::io::protobuf::as_int64;
using ogi::io::protobuf::describe;
} // namespace ogi_phylo::wire
