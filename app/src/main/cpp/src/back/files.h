#pragma once

#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>

namespace files {

    enum : int {
        // Ошибки
        GOOD = 0,
        BAD_OPEN,
        BAD_STAT,
        BAD_ALLOC,
        BAD_PREAD,
        BAD_PWRITE,
        BAD_TYPE, // На path лежит не то, что ожидается
        BAD_MMAP,
        BAD_TRUNC,
        BAD_FLUSH,

        // Константы
        NO_DIR_FD = AT_FDCWD,

        // Флаги
        OPEN_READ  = O_RDONLY,
        OPEN_WRITE = O_RDWR | O_CREAT | O_TRUNC,
        OPEN_PATCH = O_RDWR, // Запись в существующий файл
    };

    // Открыть файл или папку, nullptr-unsafe
    int open(int dirFd, const char* path, int flags, int* fd, mode_t mode = 0644);

    // Закрыть файл (fd может быть < 0)
    int close(int fd);

    // Обрезать/Расширить файл
    int changeSize(int fd, size_t size);

    // Получить size (байт) и mtime (нс), nullptr-safe
    int stat(int fd, size_t* size, int64_t* mtime = nullptr);

    // posix_fadvise WILLNEED
    int prefetch(int fd, size_t offset, size_t count);

    // Прочитать кусок по смещению, nullptr-unsafe (но read может быть nullptr)
    int readAt(int fd, size_t offset, char* dst, size_t count, size_t* read);

    // Записать кусок по смещению, nullptr-unsafe (но written может быть nullptr)
    int writeAt(int fd, size_t offset, const char* src, size_t count, size_t* written);

    // Сбросить буферы ядра на накопитель
    int flush(int fd);

    // Замапить диапазон файла для чтения (закрывать unmap), nullptr-unsafe, offset кратен 4KB
    int mapRead(int fd, size_t offset, size_t count, char** dst, int advice = MADV_WILLNEED);

    // Замапить диапазон файла для записи (закрывать unmap), nullptr-unsafe, offset кратен 4KB
    int mapWrite(int fd, size_t offset, size_t count, char** dst, int advice = MADV_WILLNEED);

    // Сбросить изменения mapWrite на накопитель, nullptr-unsafe
    int flushMap(char* data, size_t size);

    // Размапить, nullptr->safe
    void unmap(char* data, size_t size);

}