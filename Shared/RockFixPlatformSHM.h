#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #define ROCKFIX_PLATFORM_WINDOWS 1
#else
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <errno.h>
    #include <stdlib.h>
    #define ROCKFIX_PLATFORM_WINDOWS 0
#endif

namespace AsanovSound
{

/**
 * Cross-platform named shared memory helper (process-isolated via PID).
 * - Windows: preserves exact Win32 CreateFileMappingA("Local\\...") behavior.
 * - macOS / POSIX: uses shm_open("/rf_<key>_<pid>") strictly <= 30 chars (Darwin PSHMNAMLEN),
 *   waits safely for creator ftruncate(), and falls back to TMPDIR mmap if sandbox blocks shm_open.
 */
class RockFixSharedMemoryRegion
{
public:
    RockFixSharedMemoryRegion() = default;
    ~RockFixSharedMemoryRegion() { close(); }

    RockFixSharedMemoryRegion(const RockFixSharedMemoryRegion&) = delete;
    RockFixSharedMemoryRegion& operator=(const RockFixSharedMemoryRegion&) = delete;

    void* openOrCreate(const char* winMapPrefix, const char* posixShortKey, size_t sizeBytes, bool& outIsFirst) noexcept
    {
        close();
        outIsFirst = false;
        mappedSize = sizeBytes;

#if ROCKFIX_PLATFORM_WINDOWS
        const DWORD pid = GetCurrentProcessId();
        const std::string mapName = std::string(winMapPrefix) + std::to_string(pid);

        hMapFile = CreateFileMappingA(
            INVALID_HANDLE_VALUE,
            nullptr,
            PAGE_READWRITE,
            0,
            static_cast<DWORD>(sizeBytes),
            mapName.c_str()
        );

        if (hMapFile != nullptr)
        {
            outIsFirst = (GetLastError() != ERROR_ALREADY_EXISTS);
            void* pView = MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeBytes);
            if (pView != nullptr)
            {
                viewPtr = pView;
                return viewPtr;
            }
            CloseHandle(hMapFile);
            hMapFile = nullptr;
        }
        mappedSize = 0;
        return nullptr;
#else
        (void)winMapPrefix;
        const unsigned long pid = static_cast<unsigned long>(::getpid());
        std::string shmName = std::string("/rf_") + posixShortKey + "_" + std::to_string(pid);
        if (shmName.size() > 30)
            shmName.resize(30);

        bool isFirst = false;
        int fd = ::shm_open(shmName.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd >= 0)
        {
            isFirst = true;
            if (::ftruncate(fd, static_cast<off_t>(sizeBytes)) != 0)
            {
                ::close(fd);
                ::shm_unlink(shmName.c_str());
                fd = -1;
            }
        }
        else if (errno == EEXIST)
        {
            fd = ::shm_open(shmName.c_str(), O_RDWR, 0600);
            if (fd >= 0)
            {
                isFirst = false;
                for (int attempt = 0; attempt < 50; ++attempt)
                {
                    struct stat st {};
                    if (::fstat(fd, &st) == 0 && st.st_size >= static_cast<off_t>(sizeBytes))
                        break;
                    ::usleep(1000);
                }
            }
        }

        // Sandbox fallback: file-backed mmap inside TMPDIR or /tmp
        if (fd < 0)
        {
            const char* tmpEnv = ::getenv("TMPDIR");
            std::string tmpDir = (tmpEnv != nullptr && tmpEnv[0] != '\0') ? std::string(tmpEnv) : std::string("/tmp");
            while (tmpDir.size() > 1 && tmpDir.back() == '/')
                tmpDir.pop_back();
            std::string filePath = tmpDir + "/rf_" + posixShortKey + "_" + std::to_string(pid) + ".shm";

            fd = ::open(filePath.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
            if (fd >= 0)
            {
                isFirst = true;
                if (::ftruncate(fd, static_cast<off_t>(sizeBytes)) != 0)
                {
                    ::close(fd);
                    ::unlink(filePath.c_str());
                    fd = -1;
                }
            }
            else if (errno == EEXIST)
            {
                fd = ::open(filePath.c_str(), O_RDWR, 0600);
                if (fd >= 0)
                {
                    isFirst = false;
                    for (int attempt = 0; attempt < 50; ++attempt)
                    {
                        struct stat st {};
                        if (::fstat(fd, &st) == 0 && st.st_size >= static_cast<off_t>(sizeBytes))
                            break;
                        ::usleep(1000);
                    }
                }
            }
        }

        if (fd >= 0)
        {
            void* pView = ::mmap(nullptr, sizeBytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (pView != MAP_FAILED && pView != nullptr)
            {
                posixFd = fd;
                viewPtr = pView;
                outIsFirst = isFirst;
                return viewPtr;
            }
            ::close(fd);
        }

        mappedSize = 0;
        return nullptr;
#endif
    }

    void close() noexcept
    {
#if ROCKFIX_PLATFORM_WINDOWS
        if (viewPtr != nullptr)
        {
            UnmapViewOfFile(viewPtr);
            viewPtr = nullptr;
        }
        if (hMapFile != nullptr)
        {
            CloseHandle(hMapFile);
            hMapFile = nullptr;
        }
#else
        if (viewPtr != nullptr && mappedSize > 0)
        {
            ::munmap(viewPtr, mappedSize);
            viewPtr = nullptr;
        }
        if (posixFd >= 0)
        {
            ::close(posixFd);
            posixFd = -1;
        }
#endif
        mappedSize = 0;
    }

    void* getView() const noexcept { return viewPtr; }

private:
#if ROCKFIX_PLATFORM_WINDOWS
    HANDLE hMapFile { nullptr };
#else
    int posixFd { -1 };
#endif
    void* viewPtr { nullptr };
    size_t mappedSize { 0 };
};

inline int32_t rockfixAtomicExchange32(volatile int32_t* ptr, int32_t val) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<int32_t>(InterlockedExchange(reinterpret_cast<volatile LONG*>(ptr), static_cast<LONG>(val)));
#else
    return __atomic_exchange_n(ptr, val, __ATOMIC_SEQ_CST);
#endif
}

inline uint32_t rockfixAtomicExchangeU32(volatile uint32_t* ptr, uint32_t val) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<uint32_t>(InterlockedExchange(reinterpret_cast<volatile LONG*>(ptr), static_cast<LONG>(val)));
#else
    return __atomic_exchange_n(ptr, val, __ATOMIC_SEQ_CST);
#endif
}

inline int32_t rockfixAtomicCompareExchange32(volatile int32_t* ptr, int32_t exchange, int32_t comparand) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<int32_t>(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(ptr), static_cast<LONG>(exchange), static_cast<LONG>(comparand)));
#else
    int32_t expected = comparand;
    __atomic_compare_exchange_n(ptr, &expected, exchange, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
#endif
}

inline uint32_t rockfixAtomicCompareExchangeU32(volatile uint32_t* ptr, uint32_t exchange, uint32_t comparand) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<uint32_t>(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(ptr), static_cast<LONG>(exchange), static_cast<LONG>(comparand)));
#else
    uint32_t expected = comparand;
    __atomic_compare_exchange_n(ptr, &expected, exchange, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
#endif
}

inline int32_t rockfixAtomicIncrement32(volatile int32_t* ptr) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<int32_t>(InterlockedIncrement(reinterpret_cast<volatile LONG*>(ptr)));
#else
    return __atomic_add_fetch(ptr, 1, __ATOMIC_SEQ_CST);
#endif
}

inline uint32_t rockfixAtomicIncrementU32(volatile uint32_t* ptr) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<uint32_t>(InterlockedIncrement(reinterpret_cast<volatile LONG*>(ptr)));
#else
    return __atomic_add_fetch(ptr, 1u, __ATOMIC_SEQ_CST);
#endif
}

inline int32_t rockfixAtomicDecrement32(volatile int32_t* ptr) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<int32_t>(InterlockedDecrement(reinterpret_cast<volatile LONG*>(ptr)));
#else
    return __atomic_sub_fetch(ptr, 1, __ATOMIC_SEQ_CST);
#endif
}

inline int32_t rockfixAtomicAdd32(volatile int32_t* ptr, int32_t val) noexcept
{
#if ROCKFIX_PLATFORM_WINDOWS
    return static_cast<int32_t>(InterlockedAdd(reinterpret_cast<volatile LONG*>(ptr), static_cast<LONG>(val)));
#else
    return __atomic_add_fetch(ptr, val, __ATOMIC_SEQ_CST);
#endif
}

} // namespace AsanovSound
