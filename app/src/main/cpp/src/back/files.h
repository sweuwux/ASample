#pragma once

#include <cstddef>
#include <fcntl.h>

namespace files {

    enum : int {
        GOOD = 0,
        BAD_OPEN,
        BAD_STAT,
        BAD_ALLOC,
        BAD_PREAD,
        BAD_PWRITE,
        BAD_TYPE, // На path лежит не то, что ожидается

        NO_DIR_FD = AT_FDCWD,
        /*
        STREAM_READ = O_RDONLY,
        STREAM_WRITE = O_WRONLY,
        STREAM_READ_WRITE = O_RDWR
        */
    };

    enum : size_t {
        ALWAYS_MMAP = 0,
        ALWAYS_HEAP = (size_t)-1
    };


    struct Buffer {
        char* data = nullptr;
        size_t size = 0;
        size_t written = 0; // heap-write
        int fd = -1;
        bool mmaped = false;
    };

    // Действия, которые трогают целиком файл
    int openRead(Buffer* buf, int dirFd, const char* path); // Прочитать весь файл (heap/mmap по readThreshold), не nullptr-safe
    int openWrite(Buffer* buf, int dirFd, const char* path, size_t size); // Создать/Обрезать файл (heap/mmap по writeThreshold), не nullptr-safe
    int flush(Buffer* buf, bool sync = true); // Сбросить на накопитель (после files::write), не nullptr-safe
    void close(Buffer* buf); // Очистить и закрыть все, не nullptr->safe

    /*

    // TODO: Стриминг файла
    int openStream(int dirFd, const char* path, int flags, int* fd, size_t* size); // Открыть в стриминге, ::close(fd) делает caller, flags дополняет шаблон, не nullptr->safe
    int readRange(int fd, size_t pos, size_t count, char* dst, size_t* read); // Прочитать кусочек, не nullptr->safe
    int writeRange(int fd, size_t pos, size_t count, char* src, size_t* written); // Записать кусочек, не nullptr-safe

    // TODO: Попросить на регион WILLNEED
    int prefetch(int fd, size_t offset, size_t count); // posix_fadvise(fd, offset, count, POSIX_FADV_WILLNEED)

    */

    void setReadThreshold(size_t size); // Граница heap (size < threshold) <-> mmap (size >= threshold) при чтении
    size_t getReadThreshold();

    void setWriteThreshold(size_t size); // Граница heap (size < threshold) <-> mmap (size >= threshold) при записи
    size_t getWriteThreshold();

    void setMMapAdvice(int advice); // -1 -> не нужно, MADV_NORMAL / MADV_RANDOM / MADV_SEQUENTIAL / MADV_WILLNEED
    int getMMapAdvice();

    void setPressureMode(bool on); // true -> корректирует mmapAdvice при нагрузке RAM на менее агрессивный
    bool getPressureMode();

}