#ifndef FILEIO_H
#define FILEIO_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

int file_exists(const char* path);
size_t get_file_size(const char* path);
int read_file_chunk(const char* path, size_t offset, char* buffer, size_t size);
int write_file_chunk(const char* path, const char* data, size_t size, int append);
int create_empty_file(const char* path);
int remove_file(const char* path);

#ifdef __cplusplus
}
#endif

#endif