#include "beader.h"

void beader_read_file(FILE *file, char *line_buf, size_t line_size,
                      const char *format, char *key_buf,
                      const Array<BeaderEntity> &entities) {
  while (fgets(line_buf, line_size, file)) {
    ulonglong value;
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

void beader_read_file(const char *filename, char *line_buf, size_t line_size,
                      const char *format, char *key_buf,
                      const Array<BeaderEntity> &entities) {
  if (FILE *file = fopen(filename, "r")) {
    beader_read_file(file, line_buf, line_size, format, key_buf, entities);
    fclose(file);
  }
}
