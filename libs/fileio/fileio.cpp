#include "fileio.h"
#include <fstream>
#include <filesystem>

int file_exists(const char* path) {
    return std::filesystem::exists(path) ? 1 : 0;
}

size_t get_file_size(const char* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return 0;
    f.seekg(0, std::ios::end);
    return static_cast<size_t>(f.tellg());
}

int read_file_chunk(const char* path, size_t offset, char* buffer, size_t size) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return 0;
    f.seekg(static_cast<std::streamoff>(offset));
    f.read(buffer, static_cast<std::streamsize>(size));
    return 1;
}

int write_file_chunk(const char* path, const char* data, size_t size, int append) {
    std::ofstream f(path, std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    if (!f) return 0;
    f.write(data, static_cast<std::streamsize>(size));
    return 1;
}

int create_empty_file(const char* path) {
    std::ofstream f(path, std::ios::binary);
    return f.good() ? 1 : 0;
}

int remove_file(const char* path) {
    return std::filesystem::remove(path) ? 1 : 0;
}