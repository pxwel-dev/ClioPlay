#pragma once
// Host-only filesystem bridge. Never used in the Carminat ARM runtime.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <string>
#include <filesystem>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
using cp_arg = wchar_t;
#define CP_MAIN wmain
#else
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
using cp_arg = char;
#define CP_MAIN main
#endif
namespace cp_io {
using path = std::filesystem::path;
inline int open_read(const path& p) {
#ifdef _WIN32
 return _wopen(p.c_str(), _O_RDONLY | _O_BINARY);
#else
 return ::open(p.c_str(), O_RDONLY);
#endif
}
inline int open_write(const path& p) {
#ifdef _WIN32
 return _wopen(p.c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
 return ::open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
#endif
}
inline std::int64_t size(int fd) {
#ifdef _WIN32
 struct _stat64 st{}; return _fstat64(fd,&st) ? -1 : st.st_size;
#else
 struct stat st{}; return fstat(fd,&st) ? -1 : st.st_size;
#endif
}
inline unsigned char* map_read(int fd, size_t n) {
#ifdef _WIN32
 HANDLE h=CreateFileMappingW(reinterpret_cast<HANDLE>(_get_osfhandle(fd)),nullptr,PAGE_READONLY,0,0,nullptr);
 if(!h){errno=EIO;return nullptr;}
 void* p=MapViewOfFile(h,FILE_MAP_READ,0,0,n); CloseHandle(h);
 if(!p)errno=EIO;
 return static_cast<unsigned char*>(p);
#else
 void* p=mmap(nullptr,n,PROT_READ,MAP_PRIVATE,fd,0);
 return p==MAP_FAILED?nullptr:static_cast<unsigned char*>(p);
#endif
}
inline void unmap(unsigned char* p,size_t n) {
#ifdef _WIN32
 (void)n; UnmapViewOfFile(p);
#else
 munmap(p,n);
#endif
}
inline std::int64_t write(int fd,const void* p,size_t n) {
 // _write accepts unsigned int; keep individual calls safely bounded on every OS.
 const auto count=static_cast<unsigned int>(n>1024u*1024u*64u?1024u*1024u*64u:n);
#ifdef _WIN32
 return _write(fd,p,count);
#else
 return ::write(fd,p,count);
#endif
}
inline int flush(int fd) {
#ifdef _WIN32
 return _commit(fd);
#else
 return fsync(fd);
#endif
}
inline int close(int fd) {
#ifdef _WIN32
 return _close(fd);
#else
 return ::close(fd);
#endif
}
inline int replace(const path& from,const path& to) {
#ifdef _WIN32
 if(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 0;
 errno=EIO;return -1;
#else
 return ::rename(from.c_str(),to.c_str());
#endif
}
}
