#pragma once

#include <cstddef>

namespace files {

    enum : int {
        GOOD = 0,
        BAD_OPEN,
        BAD_STAT,
        BAD_ALLOC,
        BAD_MMAP,
        BAD_PREAD,
        BAD_TRUNC
    };

    struct Buffer {
        char* data = nullptr;
        size_t size = 0;
        bool mmaped = false;
    };

    int read(Buffer* buf, const char* path); // Прочитать весь файл (перед этим files::close если буфер переиспользуется), не nullptr-safe
    int write(Buffer* buf, const char* path, size_t size); // Создать/Обрезать файл (перед этим files::close если буфер переиспользуется), не nullptr-safe
    void flush(Buffer* buf); // Сбросить на накопитель (после files::write), не nullptr-safe
    void close(Buffer* buf); // Очистить память, не nullptr->safe

    void setThreshold(size_t size); // Граница размера когда заканчивается heap (size < threshold) и начинается mmap (size >= threshold)
    size_t getThreshold();

}