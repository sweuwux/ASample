#include "files.h"

#include <atomic>
#include <cstring>

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <cerrno>

#include <new>

namespace files {
    namespace {

        std::atomic<size_t> threshold{64 * 1024}; // 64 КБ

    }

    int read(Buffer* buf, const char* path) {
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) return BAD_OPEN;

        struct stat st;
        if (fstat(fd, &st) < 0) { ::close(fd); return BAD_STAT; }

        size_t size = st.st_size;
        if (size == 0) { buf->size = size; buf->data = nullptr; buf->mmaped = false; ::close(fd); return GOOD; }

        if (size >= threshold.load(std::memory_order_relaxed)) {
            void* ptr = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (ptr == MAP_FAILED) { ::close(fd); return BAD_MMAP; }
            madvise(ptr, size, MADV_SEQUENTIAL);
            ::close(fd); // mmap останется
            buf->data = (char*)ptr; buf->size = size; buf->mmaped = true;
            return GOOD;
        }

        char* ptr = new (std::nothrow) char[size];
        if (!ptr) { ::close(fd); return BAD_ALLOC; }

        ssize_t total = 0;
        while (total < (ssize_t)size) {
            ssize_t plus = pread(fd, ptr + total, size - total, total);
            if (plus > 0) total += plus;
            else if (plus == 0) {
                if (total == 0) { delete[] ptr; ::close(fd); buf->data = nullptr; buf->size = 0; buf->mmaped = false; return GOOD; }
                size = (size_t)total;
                char* ptr2 = new (std::nothrow) char[size];
                if (!ptr2) { ::close(fd); delete[] ptr; return BAD_ALLOC; }
                ::memcpy(ptr2, ptr, size);
                delete[] ptr;
                ::close(fd);
                buf->data = ptr2; buf->size = size; buf->mmaped = false;
                return GOOD;
            }
            else if (plus < 0) {
                if (errno == EINTR) continue; // Ядро прервало чтение сигналом
                delete[] ptr;
                ::close(fd);
                return BAD_PREAD;
            }
        }

        ::close(fd);
        buf->data = ptr; buf->size = size; buf->mmaped = false;
        return GOOD;
    }

    int write(Buffer* buf, const char* path, size_t size) {
        // Разделения heap <-> mmap для записи файла нет, потому что Buffer не хранит fd
        if (size == 0) {
            int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644 ); // rw-r--r--
            if (fd < 0) return BAD_OPEN;
            ::close(fd);
            buf->data = nullptr;
            buf->size = 0;
            buf->mmaped = false;
            return GOOD;
        }
        int fd = open(path, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644 ); // rw-r--r--
        if (fd < 0) return BAD_OPEN;
        if (ftruncate(fd, (ssize_t)size) < 0) { ::close(fd); return BAD_TRUNC; }
        fallocate(fd, 0, 0, (ssize_t)size);
        void* ptr = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (ptr == MAP_FAILED) { ::close(fd); return BAD_MMAP; }
        ::close(fd); // mmap останется
        buf->size = size;
        buf->data = (char*)ptr;
        buf->mmaped = true;
        return GOOD;
    }

    void flush(Buffer* buf) {
        if (buf->data && buf->mmaped && buf->size > 0) msync(buf->data, buf->size, MS_SYNC);
    }

    void close(Buffer* buf) {
        if (!buf->data) return;

        if (buf->mmaped) munmap((void*)buf->data, buf->size);
        else delete[] buf->data;

        buf->mmaped = false;
        buf->size = 0;
        buf->data = nullptr;
    }


    void setThreshold(size_t size) {
        threshold.store(size, std::memory_order_relaxed); // aarch64: str вместо stlr
    }

    size_t getThreshold() {
        return threshold.load(std::memory_order_relaxed); // aarch64: ldr вместо ldar
    }

}