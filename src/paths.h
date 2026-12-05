#pragma once

#include <cstdint>

inline constexpr size_t PATH_LIMIT = 512;
using Path = char[PATH_LIMIT];

void paths_default_out_dir(const char *subdir, Path *path);

bool paths_ensure_parent_dir(const char *out_path);

void paths_format_time_suffix(char *out, uint32_t size);
