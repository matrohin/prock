/// Beader === Base for reader!
#pragma once

#include "base/base.h"

struct BeaderEntity {
  const char *name;
  uint64_t *out_value;
};

void beader_read_file(FILE *file, char *line_buf, size_t line_size,
                      const char *format, char *key_buf,
                      const Array<BeaderEntity> &entities);

void beader_read_file(const char *filename, char *line_buf, size_t line_size,
                      const char *format, char *key_buf,
                      const Array<BeaderEntity> &entities);
