#include "beader.h"

void beader_read_file(FILE *file, char *line_buf, size_t line_size,
                      const char *format, char *key_buf,
                      const Array<BeaderEntity> &entities) {
  while (fgets(line_buf, line_size, file)) {
    ulong value;
    if (sscanf(line_buf, format, key_buf, &value) == 2) {
      for (const BeaderEntity &entity : entities) {
        if (strcmp(key_buf, entity.name) == 0) {
          *entity.out_value = value;
          break;
        }
      }
    }
  }
}
