/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "libretro.h"
#include <cstdint>
#include <string>
#include <vector>

namespace OpenRCT2::Libretro::VFS
{
    /**
     * Initialize the VFS system with the frontend's VFS interface.
     * Must be called during retro_init() or retro_load_game().
     *
     * @param envCallback The environment callback to request VFS from frontend
     * @return true if VFS interface was obtained from frontend, false if using native fallback
     */
    bool Initialize(retro_environment_t envCallback);

    /**
     * Shutdown the VFS system.
     * Call during retro_deinit().
     */
    void Shutdown();

    /**
     * Check if frontend VFS is available.
     * @return true if using frontend VFS, false if using native fallback
     */
    bool IsUsingFrontendVFS();

    /**
     * Get VFS API version provided by frontend.
     * @return VFS API version (1, 2, or 3), or 0 if using native fallback
     */
    uint32_t GetVFSVersion();

    /**
     * Normalize a path to libretro VFS format:
     * - Convert backslashes to forward slashes
     * - Ensure at least one forward slash exists
     * - Remove redundant slashes
     *
     * @param path The path to normalize
     * @return Normalized path suitable for VFS operations
     */
    std::string NormalizePath(const std::string& path);

    // File operations (VFS v1)

    /**
     * Check if a file exists.
     * @param path Path to check
     * @return true if file exists and is accessible
     */
    bool FileExists(const std::string& path);

    /**
     * Get file size in bytes.
     * @param path Path to file
     * @return File size in bytes, or 0 if file doesn't exist or error
     */
    uint64_t GetFileSize(const std::string& path);

    /**
     * Get file last modified time.
     * @param path Path to file
     * @return Last modified time as Unix timestamp, or 0 on error
     */
    uint64_t GetFileLastModified(const std::string& path);

    /**
     * Read entire file into memory.
     * @param path Path to file
     * @return File contents as byte vector, empty if error
     */
    std::vector<uint8_t> ReadAllBytes(const std::string& path);

    /**
     * Read entire text file.
     * @param path Path to file
     * @return File contents as string, empty if error
     */
    std::string ReadAllText(const std::string& path);

    /**
     * Read all lines from a text file.
     * @param path Path to file
     * @return Vector of lines, empty if error
     */
    std::vector<std::string> ReadAllLines(const std::string& path);

    /**
     * Write data to file.
     * @param path Path to file
     * @param buffer Data to write
     * @param length Number of bytes to write
     * @return true on success
     */
    bool WriteAllBytes(const std::string& path, const void* buffer, size_t length);

    /**
     * Write text to file.
     * @param path Path to file
     * @param text Text to write
     * @return true on success
     */
    bool WriteAllText(const std::string& path, const std::string& text);

    /**
     * Delete a file.
     * @param path Path to file to delete
     * @return true on success
     */
    bool RemoveFile(const std::string& path);

    /**
     * Rename/move a file.
     * @param oldPath Source path
     * @param newPath Destination path
     * @return true on success
     */
    bool RenameFile(const std::string& oldPath, const std::string& newPath);

    /**
     * Copy a file.
     * @param srcPath Source file path
     * @param dstPath Destination file path
     * @param overwrite Whether to overwrite existing file
     * @return true on success
     */
    bool CopyFile(const std::string& srcPath, const std::string& dstPath, bool overwrite);

    // Directory operations (VFS v3)

    /**
     * Check if a directory exists.
     * @param path Path to check
     * @return true if directory exists
     */
    bool DirectoryExists(const std::string& path);

    /**
     * Create a directory.
     * @param path Path to directory to create
     * @return true on success or if already exists
     */
    bool MakeDirectory(const std::string& path);

    /**
     * Get list of files in a directory.
     * @param path Directory path
     * @param pattern Optional pattern to match (not implemented, reserved for future)
     * @return Vector of filenames (not full paths, just names)
     */
    std::vector<std::string> GetFiles(const std::string& path, const std::string& pattern = "*");

    /**
     * Get list of subdirectories in a directory.
     * @param path Directory path
     * @return Vector of directory names (not full paths, just names)
     */
    std::vector<std::string> GetDirectories(const std::string& path);

    /**
     * Get all items (files and directories) in a directory.
     * @param path Directory path
     * @param includeHidden Whether to include hidden files
     * @return Vector of entry names (not full paths, just names)
     */
    std::vector<std::string> GetAllEntries(const std::string& path, bool includeHidden = false);

    /**
     * Check if path is a directory.
     * @param path Path to check
     * @return true if path is a directory
     */
    bool IsDirectory(const std::string& path);

    // Low-level file handle operations for advanced usage

    struct FileHandle;

    /**
     * Open a file for reading/writing.
     * @param path File path
     * @param mode Access mode flags (RETRO_VFS_FILE_ACCESS_*)
     * @param hints Access hint flags (RETRO_VFS_FILE_ACCESS_HINT_*)
     * @return File handle, or nullptr on failure
     */
    FileHandle* OpenFile(const std::string& path, unsigned mode, unsigned hints = RETRO_VFS_FILE_ACCESS_HINT_NONE);

    /**
     * Close a file handle.
     * @param handle File handle to close
     */
    void CloseFile(FileHandle* handle);

    /**
     * Read from file handle.
     * @param handle File handle
     * @param buffer Buffer to read into
     * @param length Number of bytes to read
     * @return Number of bytes actually read, or -1 on error
     */
    int64_t ReadFile(FileHandle* handle, void* buffer, uint64_t length);

    /**
     * Write to file handle.
     * @param handle File handle
     * @param buffer Buffer to write from
     * @param length Number of bytes to write
     * @return Number of bytes actually written, or -1 on error
     */
    int64_t WriteFile(FileHandle* handle, const void* buffer, uint64_t length);

    /**
     * Seek to position in file.
     * @param handle File handle
     * @param offset Offset to seek to
     * @param whence Seek position (RETRO_VFS_SEEK_POSITION_*)
     * @return New position, or -1 on error
     */
    int64_t SeekFile(FileHandle* handle, int64_t offset, int whence);

    /**
     * Get current position in file.
     * @param handle File handle
     * @return Current position, or -1 on error
     */
    int64_t TellFile(FileHandle* handle);

    /**
     * Flush pending writes.
     * @param handle File handle
     * @return true on success
     */
    bool FlushFile(FileHandle* handle);

} // namespace OpenRCT2::Libretro::VFS
