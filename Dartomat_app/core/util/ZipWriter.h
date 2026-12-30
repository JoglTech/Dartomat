#ifndef DARTOMAT_CORE_UTIL_ZIPWRITER_H
#define DARTOMAT_CORE_UTIL_ZIPWRITER_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace dartomat::core {

// Writes a plain ZIP file that every system opens without extra software
// (Windows Explorer, macOS Finder, Linux file managers, unzip). The files
// are stored as they are, not compressed: what goes in (JPEG pictures, a
// log) is small or already compressed. Up to 4 GB and 65535 files (no
// ZIP64). Names use "/" for folders and are written as UTF-8.
class ZipWriter
{
public:
    ZipWriter() = default;
    ZipWriter(const ZipWriter &) = delete;
    ZipWriter &operator=(const ZipWriter &) = delete;
    ~ZipWriter();

    // Starts the file, replacing one that is there. False if it can't be
    // written.
    bool open(const std::filesystem::path &path);

    // Adds a file with these bytes. False if the ZIP couldn't be written
    // or the limits are reached; the ZIP is then unusable.
    bool add(std::string_view name, std::string_view bytes);

    // Writes the table of contents and closes the file. False if that
    // failed or an earlier step did.
    bool close();

    static std::uint32_t crc32(std::string_view bytes);

private:
    struct Entry
    {
        std::string name;
        std::uint32_t crc = 0;
        std::uint32_t size = 0;
        std::uint32_t offset = 0;
    };

    std::ofstream mFile;
    std::vector<Entry> mEntries;
    std::uint64_t mOffset = 0;
    bool mFailed = false;
    std::uint16_t mTime = 0;
    std::uint16_t mDate = 0;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_UTIL_ZIPWRITER_H
