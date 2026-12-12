#pragma once

#include "base/base.h"

struct ProcessStat;

// Parse /proc/[pid]/stat content.
// Does NOT set comm, cmdline, pid, wchan, or io fields.
// Returns false if stat_buf is malformed (no closing paren).
bool proc_util_parse_stat(const char *stat_buf, ProcessStat *out);

// Read /proc/[pid]/comm into out (null-terminated, trailing newline stripped).
// Sets out to an empty string on failure.
void proc_util_read_comm(Pid pid, char *out, size_t out_size);

// Read /proc/[pid]/cmdline into out with args space-joined and trailing
// separators trimmed (null-terminated). Returns the length, 0 on failure or
// empty cmdline.
size_t proc_util_read_cmdline(Pid pid, char *out, size_t out_size);

// Basename of the first argument of a space-joined cmdline. Returns nullptr
// (len untouched) if cmdline is empty or has no useful basename.
const char *proc_util_cmdline_basename(const char *cmdline, uint32_t *len);

// Display name a process is listed under: basename of the first cmdline
// argument, comm as fallback. Sets out to an empty string on failure.
void proc_util_read_display_name(Pid pid, char *out, size_t out_size);
