// The Win32 shim's file calls given a handle that isn't an open file (#4758): INVALID_HANDLE_VALUE (a failed
// CreateFileA's), NULL, a closed handle, another kind of handle. Each fails with ERROR_INVALID_HANDLE as on Windows,
// where it used to crash (CAETrackLoader::ReadTrackHeader reads from a stream whose open failed). Run by ctest.
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

// the hang watchdog's notes (platform/hang_watchdog.cpp, not linked here)
void PortWaitNote(const char *, const void *) {}

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static const DWORD invalidHandle = 6;  // ERROR_INVALID_HANDLE

static void CheckBadHandle(HANDLE handle)
{
    char buffer[16];
    DWORD done = 1234;

    SetLastError(0);
    CHECK(!ReadFile(handle, buffer, sizeof(buffer), &done, NULL));
    CHECK(done == 0);  // Windows zeroes the count before any check
    CHECK(GetLastError() == invalidHandle);

    done = 1234;
    SetLastError(0);
    CHECK(!WriteFile(handle, buffer, sizeof(buffer), &done, NULL));
    CHECK(done == 0);
    CHECK(GetLastError() == invalidHandle);

    SetLastError(0);
    CHECK(SetFilePointer(handle, 0, NULL, FILE_CURRENT) == INVALID_FILE_SIZE);
    CHECK(GetLastError() == invalidHandle);

    SetLastError(0);
    CHECK(GetFileSize(handle, NULL) == INVALID_FILE_SIZE);
    CHECK(GetLastError() == invalidHandle);

    SetLastError(0);
    CHECK(!CloseHandle(handle));
    CHECK(GetLastError() == invalidHandle);
}

int main()
{
    char folder[] = "/tmp/win32-handles-XXXXXX";
    if (!mkdtemp(folder) || chdir(folder) != 0) {
        perror("win32_handles: a scratch folder");
        return 1;
    }

    // a failed open: what CAEDataStream::Initialise leaves in m_File
    HANDLE missing = CreateFileA("AUDIO\\STREAMS\\NOFILE", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(missing == INVALID_HANDLE_VALUE);
    CHECK(GetLastError() == 2);  // ERROR_FILE_NOT_FOUND
    CheckBadHandle(INVALID_HANDLE_VALUE);
    CheckBadHandle(NULL);

    // a real file works, and fails as the others once closed
    HANDLE file = CreateFileA("Test.DAT", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    DWORD done = 0;
    CHECK(WriteFile(file, "abcdef", 6, &done, NULL) && done == 6);
    CHECK(GetFileSize(file, NULL) == 6);
    CHECK(SetFilePointer(file, 2, NULL, FILE_BEGIN) == 2);
    char buffer[8] = {0};
    CHECK(ReadFile(file, buffer, sizeof(buffer), &done, NULL) && done == 4 && buffer[0] == 'c');
    CHECK(CloseHandle(file));
    CheckBadHandle(file);

    // another kind of handle isn't a file, and stays open
    HANDLE semaphore = CreateSemaphoreA(NULL, 0, 1, NULL);
    DWORD read = 1234;
    SetLastError(0);
    CHECK(!ReadFile(semaphore, buffer, 1, &read, NULL) && read == 0 && GetLastError() == invalidHandle);
    CHECK(GetFileSize(semaphore, NULL) == INVALID_FILE_SIZE);
    CHECK(CloseHandle(semaphore));

    // a search's handle: FindNextFileA and FindClose on a bad one fail too
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA("*.dat", &data);
    CHECK(find != INVALID_HANDLE_VALUE);
    CHECK(!FindNextFileA(find, &data) && GetLastError() == 18);  // ERROR_NO_MORE_FILES: one file
    CHECK(FindClose(find));
    SetLastError(0);
    CHECK(!FindClose(find) && GetLastError() == invalidHandle);
    CHECK(!FindNextFileA(INVALID_HANDLE_VALUE, &data) && GetLastError() == invalidHandle);

    CHECK(DeleteFileA("test.dat"));
    chdir("/");
    rmdir(folder);

    if (failures) {
        fprintf(stderr, "win32_handles: %d failed\n", failures);
        return 1;
    }
    printf("win32_handles: ok\n");
    return 0;
}
