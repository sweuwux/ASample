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

        std::atomic<size_t> readThreshold{512 * 1024}; // 512 КБ
        std::atomic<size_t> writeThreshold{512 * 1024}; // 512 КБ
        std::atomic<int> mmapAdvice{MADV_WILLNEED};
        std::atomic<bool> pressure;

        inline int openInDir(int dirFd, const char* path, int flags = O_RDONLY) { // flags не должен содержать O_NOATIME, только O_RDONLY/O_WRONLY/O_RDWR
            int fd = ::openat(dirFd, path, flags | O_CLOEXEC | O_NOATIME);
            if (fd < 0 && errno == EPERM) fd = ::openat(dirFd, path, flags | O_CLOEXEC);
            return fd;
        }

    }

    int openRead(Buffer* buf, int dirFd, const char* path) {
        int fd = openInDir(dirFd, path);
        if (fd < 0) return BAD_OPEN;

        struct stat st;
        if (fstat(fd, &st) < 0) { ::close(fd); return BAD_STAT; }
        if (!S_ISREG(st.st_mode)) { ::close(fd); return BAD_TYPE; }

        size_t size = st.st_size;
        if (size == 0) { buf->size = size; buf->data = nullptr; buf->mmaped = false; buf->written = 0; buf->fd = -1; ::close(fd); return GOOD; }

        size_t th = readThreshold.load(std::memory_order::relaxed);
        if (size >= th) {
            void* ptr = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (ptr == MAP_FAILED) { goto heap_branch; }

            int advice = mmapAdvice.load(std::memory_order::relaxed);
            if (advice >= 0) {
                if (pressure.load(std::memory_order::relaxed)) advice = MADV_NORMAL;
                ::madvise(ptr, size, advice);
            }

            ::close(fd);
            buf->data = (char*)ptr; buf->size = size; buf->mmaped = true; buf->fd = -1; buf->written = 0;
            return GOOD;
        }
        heap_branch: {
            char* ptr = new (std::nothrow) char[size];
            if (!ptr) { ::close(fd); return BAD_ALLOC; }
            ::posix_fadvise(fd, 0, 0, POSIX_FADV_WILLNEED);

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
            buf->data = (char*)ptr; buf->size = size; buf->mmaped = false; buf->fd = -1; buf->written = 0;
            return GOOD;
        }
        return GOOD;
    }

    int openWrite(Buffer* buf, int dirFd, const char* path, size_t size) {
        if (size == 0) {
            int fd = ::openat(dirFd, path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
            if (fd < 0) return BAD_OPEN;
            ::close(fd);
            buf->data = nullptr; buf->size = 0; buf->mmaped = false; buf->fd = -1; buf->written = 0;
            return GOOD;
        }
        int fd;
        size_t th = writeThreshold.load(std::memory_order::relaxed);
        if (size >= th) {
            fd = ::openat(dirFd, path, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
            if (fd < 0) return BAD_OPEN;
            int r = ::fallocate(fd, 0, 0, (ssize_t)size);
            if (r != 0) { goto heap_fallback; }
            void* ptr = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (ptr == MAP_FAILED) { goto heap_fallback; }
            ::close(fd);
            buf->data = (char*)ptr; buf->size = size; buf->mmaped = true; buf->fd = -1; buf->written = 0;
            return GOOD;
        }
        fd = ::openat(dirFd, path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (fd < 0) return BAD_OPEN;
        heap_fallback: {
            char* ptr = new (std::nothrow) char[size];
            if (!ptr) { ::close(fd); return BAD_ALLOC; }
            buf->data = ptr; buf->size = size; buf->written = 0; buf->fd = fd; buf->mmaped = false;
            // fd остается
            return GOOD;
        }
        return GOOD;
    }

    int flush(Buffer* buf, bool sync) {
        char* data = buf->data;
        size_t size = buf->size;
        if (!data || size == 0) return GOOD;

        if (buf->mmaped) {
            ::msync(data, size, sync ? MS_SYNC : MS_ASYNC);
            return GOOD;
        }

        size_t written = buf->written;
        int fd = buf->fd;
        if (fd < 0) return BAD_OPEN;

        while (written < size) {
            ssize_t plus = pwrite(fd, data + written, size - written, (ssize_t)written);
            if (plus > 0) written += plus;
            else if (plus == 0) {
                return GOOD;
            } else {
                if (errno == EINTR) continue;
                buf->written = written; return BAD_PWRITE;
            }
        }
        buf->written = written;
        if (sync) ::fsync(fd);
        return GOOD;
    }

    void close(Buffer* buf) {
        char* data = buf->data;
        if (data) {
            if (buf->mmaped) ::munmap(data, buf->size);
            else delete[] data;
            buf->data = nullptr;
        }
        if (buf->fd >= 0) {
            ::close(buf->fd);
            buf->fd = -1;
        }
        buf->size = 0;
        buf->written = 0;
        buf->mmaped = false;
    }



    void setReadThreshold(size_t size) {
        readThreshold.store(size, std::memory_order_relaxed); // aarch64: str вместо stlr
    }
    size_t getReadThreshold() {
        return readThreshold.load(std::memory_order_relaxed); // aarch64: ldr вместо ldar
    }

    void setWriteThreshold(size_t size) {
        writeThreshold.store(size, std::memory_order_relaxed);
    }
    size_t getWriteThreshold() {
        return writeThreshold.load(std::memory_order_relaxed);
    }

    void setMMapAdvice(int advice) {
        mmapAdvice.store(advice, std::memory_order_relaxed);
    }
    int getMMapAdvice() {
        return mmapAdvice.load(std::memory_order_relaxed);
    }

    void setPressureMode(bool on) {
        pressure.store(on, std::memory_order_relaxed);
    }
    bool getPressureMode() {
        return pressure.load(std::memory_order_relaxed);
    }

}