#include "files.h"

#include <cerrno>
#include <cstdint>
#include <unistd.h>
#include <sys/stat.h>

namespace files {
    namespace {

        inline int mapImpl(int fd, size_t offset, size_t count, int prot, char** dst, int advice) {
            if (count == 0) {
                *dst = nullptr;
                return GOOD;
            }

            void* ptr = ::mmap(nullptr, count, prot, (prot & PROT_WRITE) ? MAP_SHARED : MAP_PRIVATE, fd, (off_t)offset);
            if (ptr == MAP_FAILED) return (errno == ENOMEM) ? BAD_ALLOC : BAD_MMAP;

            if (advice >= 0) ::madvise(ptr, count, advice);

            *dst = (char*)ptr;
            return GOOD;
        }

    }

    int open(int dirFd, const char* path, int flags, int* fd, mode_t mode) {
        int res = ::openat(dirFd, path, flags | O_CLOEXEC | O_NOATIME, mode);
        if (res < 0 && errno == EPERM) res = ::openat(dirFd, path, flags | O_CLOEXEC, mode);
        if (res < 0) return BAD_OPEN;

        *fd = res;
        return GOOD;
    }

    int close(int fd) {
        if (fd < 0) return GOOD;
        return (::close(fd) == 0) ? GOOD : BAD_OPEN;
    }

    int changeSize(int fd, size_t size) {
        if (size > 0 && ::fallocate(fd, 0, 0, (off_t)size) == 0) return GOOD;
        if (::ftruncate(fd, (off_t)size) == 0) return GOOD;
        return BAD_TRUNC;
    }

    int stat(int fd, size_t* size, int64_t* mtime) {
        struct stat st;
        if (::fstat(fd, &st) < 0) return BAD_STAT;
        if (!S_ISREG(st.st_mode)) return BAD_TYPE;

        if (size) *size = (size_t)st.st_size;
        if (mtime) *mtime = (int64_t)st.st_mtim.tv_sec * 1000000000LL + (int64_t)st.st_mtim.tv_nsec;
        return GOOD;
    }

    int prefetch(int fd, size_t offset, size_t count) {
        return (::posix_fadvise(fd, (off_t)offset, (off_t)count, POSIX_FADV_WILLNEED) == 0) ? GOOD : BAD_OPEN;
    }

    int readAt(int fd, size_t offset, char* dst, size_t count, size_t* read) {
        size_t total = 0;
        while (total < count) {
            ssize_t plus = ::pread(fd, dst + total, count - total, (off_t)offset + (off_t)total);
            if (plus > 0) total += (size_t)plus;
            else if (plus == 0) break;
            else if (errno != EINTR) {
                if (read) *read = total;
                return BAD_PREAD;
            }
        }
        if (read) *read = total;
        return GOOD;
    }

    int writeAt(int fd, size_t offset, const char* src, size_t count, size_t* written) {
        size_t total = 0;
        while (total < count) {
            ssize_t plus = ::pwrite(fd, src + total, count - total, (off_t)offset + (off_t)total);
            if (plus > 0) total += (size_t)plus;
            else if (plus == 0) break;
            else if (errno != EINTR) {
                if (written) *written = total;
                return BAD_PWRITE;
            }
        }
        if (written) *written = total;
        return GOOD;
    }

    int flush(int fd) {
        while (::fsync(fd) < 0) { if (errno != EINTR) return BAD_FLUSH; }
        return GOOD;
    }

    int mapRead(int fd, size_t offset, size_t count, char** dst, int advice) {
        return mapImpl(fd, offset, count, PROT_READ, dst, advice);
    }

    int mapWrite(int fd, size_t offset, size_t count, char** dst, int advice) {
        return mapImpl(fd, offset, count, PROT_READ | PROT_WRITE, dst, advice);
    }

    int flushMap(char* data, size_t size) {
        if (!data || size == 0) return GOOD;
        while (::msync(data, size, MS_SYNC) < 0) { if (errno != EINTR) return BAD_FLUSH; }
        return GOOD;
    }

    void unmap(char* data, size_t size) {
        if (!data || size == 0) return;
        ::munmap(data, size);
    }

}