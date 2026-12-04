#pragma once

// Directory enumeration and file attribute compatibility declarations.
// Internal compatibility header; use defineForLinux.h as the public entry point.

#include <dirent.h>
#include <fnmatch.h>

#define FILE_ATTRIBUTE_READONLY   0x00000001
#define FILE_ATTRIBUTE_DIRECTORY  0x00000010

typedef struct _WIN32_FIND_DATAA_LINUX {
	DWORD   dwFileAttributes;
	LONGLONG nFileSize;
	char    cFileName[PATH_MAX];
} WIN32_FIND_DATAA;

#define WIN32_FIND_DATA WIN32_FIND_DATAA

typedef struct _FIND_HANDLE {
	int single_done;
	DIR* dir;
	char dirpath[PATH_MAX];
	char pattern[PATH_MAX];
} FIND_HANDLE_INTERNAL;

#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA
#define DeleteFile DeleteFileA
#define RemoveDirectory RemoveDirectoryA
#define SetFileAttributes SetFileAttributesA

HANDLE FindFirstFileA(const char* lpFileName, WIN32_FIND_DATA* lpFindFileData);
BOOL FindNextFileA(HANDLE hFindFile, WIN32_FIND_DATA* lpFindFileData);
BOOL FindClose(HANDLE hFindFile);
BOOL DeleteFileA(const char* lpFileName);
BOOL RemoveDirectoryA(const char* lpPathName);
BOOL SetFileAttributesA(const char* lpFileName, DWORD dwFileAttributes);

