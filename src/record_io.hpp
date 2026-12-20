#pragma once
#include <windows.h>
#include <cwchar>
#include "profile.hpp"
namespace pd {
inline bool recordIn(const wchar_t* dir, Profile& profile, Q model, bool save) {
    if (!model || (save && (profile.check() || model!=profile.car))) return false;
    if (save && !CreateDirectoryW(dir,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
    DWORD attr = GetFileAttributesW(dir);
    if (attr==INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    wchar_t path[1024]{};
    if (wcslen(dir)>990) return false;
    swprintf_s(path,L"%ls\\%016llX.kpd",dir,model);
    HANDLE file = CreateFileW(path,save?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ,nullptr,
                              save?CREATE_NEW:OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    Recording packet{};
    DWORD n{};
    bool ok{};
    if (save) {
        packet.profile=profile;
        packet.check=packet.checksum();
        ok = WriteFile(file,&packet,sizeof packet,&n,nullptr) && n==sizeof packet;
    } else {
        LARGE_INTEGER size{};
        ok = GetFileSizeEx(file,&size) && size.QuadPart==sizeof packet &&
             ReadFile(file,&packet,sizeof packet,&n,nullptr) && n==sizeof packet &&
             packet.intact() && packet.profile.car==model;
        if (ok) profile=packet.profile;
    }
    CloseHandle(file);
    return ok;
}
} // namespace pd
