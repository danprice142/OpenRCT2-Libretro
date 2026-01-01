/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "LibretroVFS.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

#ifdef _WIN32
    #include <direct.h>
    #include <io.h>
    #include <windows.h>
    #define OPENRCT2_MKDIR(path) _mkdir(path)
    #define OPENRCT2_STAT _stat
    #define OPENRCT2_S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#else
    #include <dirent.h>
    #include <unistd.h>
    #define OPENRCT2_MKDIR(path) mkdir(path, 0755)
    #define OPENRCT2_STAT stat
    #define OPENRCT2_S_ISDIR(m) S_ISDIR(m)
#endif

namespace OpenRCT2::Libretro::VFS
{
    // Global VFS state
    static const retro_vfs_interface* g_vfsInterface = nullptr;
    static uint32_t g_vfsVersion = 0;

    // File handle wrapper
    struct FileHandle
    {
        retro_vfs_file_handle* vfsHandle = nullptr;
        FILE* nativeHandle = nullptr;
        std::string path;
        bool isVFS = false;
    };

    bool Initialize(retro_environment_t envCallback)
    {
        retro_vfs_interface_info vfsInfo = {};
        vfsInfo.required_interface_version = 3;
        vfsInfo.iface = nullptr;

        if (envCallback && envCallback(RETRO_ENVIRONMENT_GET_VFS_INTERFACE, &vfsInfo))
        {
            if (vfsInfo.iface && vfsInfo.required_interface_version >= 1)
            {
                g_vfsInterface = vfsInfo.iface;
                g_vfsVersion = vfsInfo.required_interface_version;
                return true;
            }
        }

        g_vfsInterface = nullptr;
        g_vfsVersion = 0;
        return false;
    }

    void Shutdown()
    {
        g_vfsInterface = nullptr;
        g_vfsVersion = 0;
    }

    bool IsUsingFrontendVFS()
    {
        return g_vfsInterface != nullptr;
    }

    uint32_t GetVFSVersion()
    {
        return g_vfsVersion;
    }

    std::string NormalizePath(const std::string& path)
    {
        if (path.empty())
            return "./";

        std::string normalized = path;

        // Convert backslashes to forward slashes
        std::replace(normalized.begin(), normalized.end(), '\\', '/');

        // Remove redundant slashes
        size_t writePos = 0;
        bool lastWasSlash = false;
        for (size_t i = 0; i < normalized.length(); ++i)
        {
            if (normalized[i] == '/')
            {
                if (!lastWasSlash)
                {
                    normalized[writePos++] = '/';
                    lastWasSlash = true;
                }
            }
            else
            {
                normalized[writePos++] = normalized[i];
                lastWasSlash = false;
            }
        }
        normalized.resize(writePos);

        // Ensure at least one forward slash exists
        if (normalized.find('/') == std::string::npos)
        {
            normalized = "./" + normalized;
        }

        return normalized;
    }

    // ========== File Operations ==========

    bool FileExists(const std::string& path)
    {
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->stat)
        {
            int32_t size = 0;
            int flags = g_vfsInterface->stat(normPath.c_str(), &size);
            return (flags & RETRO_VFS_STAT_IS_VALID) && !(flags & RETRO_VFS_STAT_IS_DIRECTORY);
        }

        // Native fallback
        struct OPENRCT2_STAT st;
        return (OPENRCT2_STAT(path.c_str(), &st) == 0) && !OPENRCT2_S_ISDIR(st.st_mode);
    }

    uint64_t GetFileSize(const std::string& path)
    {
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->stat)
        {
            int32_t size = 0;
            int flags = g_vfsInterface->stat(normPath.c_str(), &size);
            if (flags & RETRO_VFS_STAT_IS_VALID)
                return static_cast<uint64_t>(size);
            return 0;
        }

        // Native fallback
        struct OPENRCT2_STAT st;
        if (OPENRCT2_STAT(path.c_str(), &st) == 0)
            return static_cast<uint64_t>(st.st_size);
        return 0;
    }

    uint64_t GetFileLastModified(const std::string& path)
    {
        // VFS doesn't provide modification time, use native fallback
        struct OPENRCT2_STAT st;
        if (OPENRCT2_STAT(path.c_str(), &st) == 0)
            return static_cast<uint64_t>(st.st_mtime);
        return 0;
    }

    std::vector<uint8_t> ReadAllBytes(const std::string& path)
    {
        FileHandle* handle = OpenFile(path, RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
        if (!handle)
            return {};

        std::vector<uint8_t> data;

        if (handle->isVFS && g_vfsInterface)
        {
            int64_t size = g_vfsInterface->size(handle->vfsHandle);
            if (size > 0)
            {
                data.resize(static_cast<size_t>(size));
                int64_t bytesRead = g_vfsInterface->read(handle->vfsHandle, data.data(), size);
                if (bytesRead != size)
                {
                    data.clear();
                }
            }
        }
        else if (handle->nativeHandle)
        {
            fseek(handle->nativeHandle, 0, SEEK_END);
            long size = ftell(handle->nativeHandle);
            fseek(handle->nativeHandle, 0, SEEK_SET);

            if (size > 0)
            {
                data.resize(static_cast<size_t>(size));
                size_t bytesRead = fread(data.data(), 1, size, handle->nativeHandle);
                if (bytesRead != static_cast<size_t>(size))
                {
                    data.clear();
                }
            }
        }

        CloseFile(handle);
        return data;
    }

    std::string ReadAllText(const std::string& path)
    {
        auto bytes = ReadAllBytes(path);
        return std::string(bytes.begin(), bytes.end());
    }

    std::vector<std::string> ReadAllLines(const std::string& path)
    {
        std::vector<std::string> lines;
        std::string text = ReadAllText(path);

        std::istringstream stream(text);
        std::string line;
        while (std::getline(stream, line))
        {
            // Remove trailing \r if present
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            lines.push_back(line);
        }

        return lines;
    }

    bool WriteAllBytes(const std::string& path, const void* buffer, size_t length)
    {
        FileHandle* handle = OpenFile(path, RETRO_VFS_FILE_ACCESS_WRITE, RETRO_VFS_FILE_ACCESS_HINT_NONE);
        if (!handle)
            return false;

        bool success = false;

        if (handle->isVFS && g_vfsInterface)
        {
            int64_t written = g_vfsInterface->write(handle->vfsHandle, buffer, length);
            success = (written == static_cast<int64_t>(length));
            if (success && g_vfsInterface->flush)
            {
                g_vfsInterface->flush(handle->vfsHandle);
            }
        }
        else if (handle->nativeHandle)
        {
            size_t written = fwrite(buffer, 1, length, handle->nativeHandle);
            success = (written == length);
            if (success)
                fflush(handle->nativeHandle);
        }

        CloseFile(handle);
        return success;
    }

    bool WriteAllText(const std::string& path, const std::string& text)
    {
        return WriteAllBytes(path, text.c_str(), text.length());
    }

    bool RemoveFile(const std::string& path)
    {
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsInterface->remove)
        {
            return g_vfsInterface->remove(normPath.c_str()) == 0;
        }

        // Native fallback
        return remove(path.c_str()) == 0;
    }

    bool RenameFile(const std::string& oldPath, const std::string& newPath)
    {
        std::string normOld = NormalizePath(oldPath);
        std::string normNew = NormalizePath(newPath);

        if (g_vfsInterface && g_vfsInterface->rename)
        {
            return g_vfsInterface->rename(normOld.c_str(), normNew.c_str()) == 0;
        }

        // Native fallback
        return rename(oldPath.c_str(), newPath.c_str()) == 0;
    }

    bool CopyFile(const std::string& srcPath, const std::string& dstPath, bool overwrite)
    {
        if (!overwrite && FileExists(dstPath))
            return false;

        auto data = ReadAllBytes(srcPath);
        if (data.empty() && FileExists(srcPath))
        {
            // File exists but is empty - still copy it
            return WriteAllBytes(dstPath, nullptr, 0);
        }

        return !data.empty() && WriteAllBytes(dstPath, data.data(), data.size());
    }

    // ========== Directory Operations ==========

    bool DirectoryExists(const std::string& path)
    {
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->stat)
        {
            int32_t size = 0;
            int flags = g_vfsInterface->stat(normPath.c_str(), &size);
            return (flags & RETRO_VFS_STAT_IS_VALID) && (flags & RETRO_VFS_STAT_IS_DIRECTORY);
        }

        // Native fallback
        struct OPENRCT2_STAT st;
        return (OPENRCT2_STAT(path.c_str(), &st) == 0) && OPENRCT2_S_ISDIR(st.st_mode);
    }

    bool MakeDirectory(const std::string& path)
    {
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->mkdir)
        {
            int result = g_vfsInterface->mkdir(normPath.c_str());
            return result == 0 || result == -2; // Success or already exists
        }

        // Native fallback
        int result = OPENRCT2_MKDIR(path.c_str());
        return result == 0 || (result == -1 && DirectoryExists(path));
    }

    std::vector<std::string> GetFiles(const std::string& path, const std::string& pattern)
    {
        std::vector<std::string> files;
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->opendir)
        {
            retro_vfs_dir_handle* dir = g_vfsInterface->opendir(normPath.c_str(), false);
            if (dir)
            {
                while (g_vfsInterface->readdir(dir))
                {
                    const char* name = g_vfsInterface->dirent_get_name(dir);
                    if (name && !g_vfsInterface->dirent_is_dir(dir))
                    {
                        files.push_back(name);
                    }
                }
                g_vfsInterface->closedir(dir);
            }
        }
        else
        {
            // Native fallback
#ifdef _WIN32
            WIN32_FIND_DATAA findData;
            std::string searchPath = path + "/*";
            HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
            if (hFind != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    {
                        files.push_back(findData.cFileName);
                    }
                } while (FindNextFileA(hFind, &findData));
                FindClose(hFind);
            }
#else
            DIR* dir = opendir(path.c_str());
            if (dir)
            {
                struct dirent* entry;
                while ((entry = readdir(dir)) != nullptr)
                {
                    if (entry->d_type == DT_REG)
                    {
                        files.push_back(entry->d_name);
                    }
                    else if (entry->d_type == DT_UNKNOWN)
                    {
                        // Some filesystems don't support d_type, need to stat
                        std::string fullPath = path + "/" + entry->d_name;
                        struct OPENRCT2_STAT st;
                        if (OPENRCT2_STAT(fullPath.c_str(), &st) == 0 && !OPENRCT2_S_ISDIR(st.st_mode))
                        {
                            files.push_back(entry->d_name);
                        }
                    }
                }
                closedir(dir);
            }
#endif
        }

        return files;
    }

    std::vector<std::string> GetDirectories(const std::string& path)
    {
        std::vector<std::string> dirs;
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->opendir)
        {
            retro_vfs_dir_handle* dir = g_vfsInterface->opendir(normPath.c_str(), false);
            if (dir)
            {
                while (g_vfsInterface->readdir(dir))
                {
                    const char* name = g_vfsInterface->dirent_get_name(dir);
                    if (name && g_vfsInterface->dirent_is_dir(dir))
                    {
                        // Skip . and ..
                        if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0)
                        {
                            dirs.push_back(name);
                        }
                    }
                }
                g_vfsInterface->closedir(dir);
            }
        }
        else
        {
            // Native fallback
#ifdef _WIN32
            WIN32_FIND_DATAA findData;
            std::string searchPath = path + "/*";
            HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
            if (hFind != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        strcmp(findData.cFileName, ".") != 0 &&
                        strcmp(findData.cFileName, "..") != 0)
                    {
                        dirs.push_back(findData.cFileName);
                    }
                } while (FindNextFileA(hFind, &findData));
                FindClose(hFind);
            }
#else
            DIR* dir = opendir(path.c_str());
            if (dir)
            {
                struct dirent* entry;
                while ((entry = readdir(dir)) != nullptr)
                {
                    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                        continue;

                    if (entry->d_type == DT_DIR)
                    {
                        dirs.push_back(entry->d_name);
                    }
                    else if (entry->d_type == DT_UNKNOWN)
                    {
                        // Some filesystems don't support d_type, need to stat
                        std::string fullPath = path + "/" + entry->d_name;
                        struct OPENRCT2_STAT st;
                        if (OPENRCT2_STAT(fullPath.c_str(), &st) == 0 && OPENRCT2_S_ISDIR(st.st_mode))
                        {
                            dirs.push_back(entry->d_name);
                        }
                    }
                }
                closedir(dir);
            }
#endif
        }

        return dirs;
    }

    std::vector<std::string> GetAllEntries(const std::string& path, bool includeHidden)
    {
        std::vector<std::string> entries;
        std::string normPath = NormalizePath(path);

        if (g_vfsInterface && g_vfsVersion >= 3 && g_vfsInterface->opendir)
        {
            retro_vfs_dir_handle* dir = g_vfsInterface->opendir(normPath.c_str(), includeHidden);
            if (dir)
            {
                while (g_vfsInterface->readdir(dir))
                {
                    const char* name = g_vfsInterface->dirent_get_name(dir);
                    if (name)
                    {
                        // Skip . and .. for directories
                        if (g_vfsInterface->dirent_is_dir(dir))
                        {
                            if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0)
                                entries.push_back(name);
                        }
                        else
                        {
                            entries.push_back(name);
                        }
                    }
                }
                g_vfsInterface->closedir(dir);
            }
        }
        else
        {
            auto files = GetFiles(path);
            auto subdirs = GetDirectories(path);
            entries.insert(entries.end(), files.begin(), files.end());
            entries.insert(entries.end(), subdirs.begin(), subdirs.end());
        }

        return entries;
    }

    bool IsDirectory(const std::string& path)
    {
        return DirectoryExists(path);
    }

    // ========== Low-Level File Handle Operations ==========

    FileHandle* OpenFile(const std::string& path, unsigned mode, unsigned hints)
    {
        std::string normPath = NormalizePath(path);
        FileHandle* handle = new FileHandle();
        handle->path = path;

        if (g_vfsInterface && g_vfsInterface->open)
        {
            handle->vfsHandle = g_vfsInterface->open(normPath.c_str(), mode, hints);
            if (handle->vfsHandle)
            {
                handle->isVFS = true;
                return handle;
            }
        }

        // Native fallback
        const char* nativeMode = "rb";
        if (mode & RETRO_VFS_FILE_ACCESS_WRITE)
        {
            if (mode & RETRO_VFS_FILE_ACCESS_READ)
            {
                nativeMode = (mode & RETRO_VFS_FILE_ACCESS_UPDATE_EXISTING) ? "r+b" : "w+b";
            }
            else
            {
                nativeMode = (mode & RETRO_VFS_FILE_ACCESS_UPDATE_EXISTING) ? "ab" : "wb";
            }
        }

        handle->nativeHandle = fopen(path.c_str(), nativeMode);
        if (!handle->nativeHandle)
        {
            delete handle;
            return nullptr;
        }

        handle->isVFS = false;
        return handle;
    }

    void CloseFile(FileHandle* handle)
    {
        if (!handle)
            return;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle)
        {
            g_vfsInterface->close(handle->vfsHandle);
        }
        else if (handle->nativeHandle)
        {
            fclose(handle->nativeHandle);
        }

        delete handle;
    }

    int64_t ReadFile(FileHandle* handle, void* buffer, uint64_t length)
    {
        if (!handle)
            return -1;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle)
        {
            return g_vfsInterface->read(handle->vfsHandle, buffer, length);
        }
        else if (handle->nativeHandle)
        {
            size_t read = fread(buffer, 1, length, handle->nativeHandle);
            return static_cast<int64_t>(read);
        }

        return -1;
    }

    int64_t WriteFile(FileHandle* handle, const void* buffer, uint64_t length)
    {
        if (!handle)
            return -1;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle)
        {
            return g_vfsInterface->write(handle->vfsHandle, buffer, length);
        }
        else if (handle->nativeHandle)
        {
            size_t written = fwrite(buffer, 1, length, handle->nativeHandle);
            return static_cast<int64_t>(written);
        }

        return -1;
    }

    int64_t SeekFile(FileHandle* handle, int64_t offset, int whence)
    {
        if (!handle)
            return -1;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle)
        {
            return g_vfsInterface->seek(handle->vfsHandle, offset, whence);
        }
        else if (handle->nativeHandle)
        {
            int nativeWhence = SEEK_SET;
            if (whence == RETRO_VFS_SEEK_POSITION_CURRENT)
                nativeWhence = SEEK_CUR;
            else if (whence == RETRO_VFS_SEEK_POSITION_END)
                nativeWhence = SEEK_END;

            if (fseek(handle->nativeHandle, static_cast<long>(offset), nativeWhence) == 0)
            {
                return ftell(handle->nativeHandle);
            }
        }

        return -1;
    }

    int64_t TellFile(FileHandle* handle)
    {
        if (!handle)
            return -1;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle)
        {
            return g_vfsInterface->tell(handle->vfsHandle);
        }
        else if (handle->nativeHandle)
        {
            return ftell(handle->nativeHandle);
        }

        return -1;
    }

    bool FlushFile(FileHandle* handle)
    {
        if (!handle)
            return false;

        if (handle->isVFS && g_vfsInterface && handle->vfsHandle && g_vfsInterface->flush)
        {
            return g_vfsInterface->flush(handle->vfsHandle) == 0;
        }
        else if (handle->nativeHandle)
        {
            return fflush(handle->nativeHandle) == 0;
        }

        return false;
    }

} // namespace OpenRCT2::Libretro::VFS
