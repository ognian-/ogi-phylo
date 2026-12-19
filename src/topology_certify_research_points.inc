// File input is specific to the manual campaign.
bool counter_points::load(const char* path, size_t columns, topology_bound_meter& work, error& err) noexcept {
  ogi::io::owned_readonly_file input{};
  ogi::io::readonly_file_status s{};
  if (!path || input.open_readonly(path, true) || input.inspect(s) || !s.regular || s.negative_size ||
      !s.bytes || s.bytes > byte_limit || input.map_readonly(s.bytes))
    return fail(err, errc::io, 0, "cannot read point file (limit 64 MiB)");
  return parse({reinterpret_cast<const char*>(input.view().data), input.view().size()}, columns, work, err);
}
