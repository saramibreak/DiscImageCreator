#pragma once

// Path, file, error, device and other platform compatibility declarations.
// Internal compatibility header; use defineForLinux.h as the public entry point.

#define MOVEFILE_REPLACE_EXISTING 0

int Beep(int fz, int time);

int GetCurrentDirectory(size_t size, char *buf);

DWORD GetTempPath(DWORD nBufferLength, LPTSTR lpBuffer);

// https://groups.google.com/forum/#!topic/gnu.gcc.help/0dKxhmV4voE
// Abstract:   split a path into its parts
// Parameters: Path: Object to split
//             Drive: Logical drive , only for compatibility , not considered
//             Directory: Directory part of path
//             Filename: File part of path
//             Extension: Extension part of path (includes the leading point)
// Returns:    Directory Filename and Extension are changed
// Comment:    Note that the concept of an extension is not available in Linux,
//             nevertheless it is considered

void _splitpath(const char* Path, char* Drive, char* Directory, char* Filename, char* Extension);

// Abstract:   Make a path out of its parts
// Parameters: Path: Object to be made
//             Drive: Logical drive , only for compatibility , not considered
//             Directory: Directory part of path
//             Filename: File part of path
//             Extension: Extension part of path (includes the leading point)
// Returns:    Path is changed
// Comment:    Note that the concept of an extension is not available in Linux,
//             nevertheless it is considered

void _makepath(char* Path, const char* Drive, const char* Directory, const char* File, const char* Extension);

// http://stackoverflow.com/questions/3218201/find-a-replacement-for-windows-pathappend-on-gnu-linux
int PathAppend(char* path, char const* more);

int PathSet(char* path, char const* fullpath);

// https://www.quora.com/How-do-I-check-if-a-file-already-exists-using-C-file-I-O
int PathFileExists(const char *filename);

int parse_uid_gid_from_sudo(uid_t *out_uid, gid_t *out_gid);
// http://stackoverflow.com/questions/2336242/recursive-mkdir-system-call-on-unix
int MakeSureDirectoryPathExists(const char *dir);

int PathRemoveFileSpec(char* path);

int PathRemoveExtension(char* path);

// http://jajagacchi.jugem.jp/?eid=123
int PathRenameExtension(char* path, const char* ext);

const char* PathFindExtensionA(const char* path);

int MoveFileEx(const char* srcFile, const char* dstFile, int flag);

int CopyFile(const char* srcFile, const char* dstFile, int flag);

int _fseeki64(FILE* fp, LONGLONG ofs, int origin);

off_t _ftelli64(FILE* fp);

// http://pdfbjj.blogspot.com/2012/04/linuxgetmodulefilename.html
int GetModuleFileName(void* a, char* path, unsigned long size);

#include "win_nls.h"

void SetLastError(int errcode);

int GetLastError(void);

#define FILE_BEGIN SEEK_SET
#if defined(__linux__)
int CloseHandle(int fd);

int DeviceIoControl(int fd, unsigned long ioCtlCode, void* inbuf
	, unsigned long a, void* b, unsigned long c, unsigned long* d, void* e);

int ReadFile(int fd, void* inbuf, unsigned long size, unsigned long* d, void* e);

off_t SetFilePointer(int fd, off_t pos, void* a, int origin);

off64_t SetFilePointerEx(int fd, LARGE_INTEGER pos, void* a, int origin);
#elif defined(__APPLE__) && defined(__MACH__)
#define MAX_AUTHORING_DEVICE_NUM	16

typedef struct _AUTHORING_DEVICE {
	io_service_t service;
	char bsdName[16];    // "disk4". Empty while the drive holds no disc.
	char driveName[80];  // "PLEXTOR DVDR   PX-760A". There with or without a disc.
} AUTHORING_DEVICE, *PAUTHORING_DEVICE;

void CopyTrimmedProperty(CFStringRef src, char* dst, size_t dstSize);

void GetDriveBSDName(io_service_t service, char* dst, size_t dstSize);

void GetDriveName(io_service_t service, char* dst, size_t dstSize);

void OutputAvailableDrives(PAUTHORING_DEVICE pDevices, int nDeviceNum);

SCSITaskInterface** GetSCSITaskInterface(char* path);

int CloseHandle(SCSITaskInterface** task);

int DeviceIoControl(SCSITaskInterface** task, unsigned long aa, void* inbuf
	, unsigned long a, void* b, unsigned long c, unsigned long* d, void* e);

int ReadFile(SCSITaskInterface** task, void* inbuf, unsigned long size, unsigned long* d, void* e);

off_t SetFilePointer(SCSITaskInterface** task, off_t pos, void* a, int origin);
#define off64_t off_t
#define lseek64 lseek
off64_t SetFilePointerEx(SCSITaskInterface** task, LARGE_INTEGER pos, void* a, int origin);
#endif

unsigned int Sleep(unsigned long seconds);

#if defined(__APPLE__) && defined(__MACH__)
#define statvfs64 statvfs
#endif
int GetDiskFreeSpaceEx(LPCSTR lpDirectoryName, PULARGE_INTEGER lpFreeBytesAvailableToCaller, PULARGE_INTEGER lpTotalNumberOfBytes, PULARGE_INTEGER lpTotalNumberOfFreeBytes);

