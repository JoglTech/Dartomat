#include "ZipWriter.h"

#include <array>
#include <ctime>
#include <limits>

namespace dartomat::core {

namespace {

constexpr std::uint32_t kLocalHeader = 0x04034b50;
constexpr std::uint32_t kCentralHeader = 0x02014b50;
constexpr std::uint32_t kEndOfCentral = 0x06054b50;
constexpr std::uint16_t kVersion = 20; // 2.0: plain stored files
constexpr std::uint16_t kUtf8Names = 1 << 11;
constexpr std::uint64_t kMaxOffset = std::numeric_limits<std::uint32_t>::max();
constexpr std::size_t kMaxEntries = std::numeric_limits<std::uint16_t>::max();

void put16(std::string &out, std::uint16_t value)
{
    out.push_back(static_cast<char>(value & 0xff));
    out.push_back(static_cast<char>(value >> 8));
}

void put32(std::string &out, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
    }
}

const std::array<std::uint32_t, 256> &crcTable()
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t {};
        for (std::uint32_t n = 0; n < 256; ++n) {
            std::uint32_t c = n;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            }
            t[n] = c;
        }
        return t;
    }();
    return table;
}

} // namespace

ZipWriter::~ZipWriter()
{
    if (mFile.is_open()) {
        close();
    }
}

std::uint32_t ZipWriter::crc32(std::string_view bytes)
{
    const auto &table = crcTable();
    std::uint32_t c = 0xffffffffu;
    for (const char byte : bytes) {
        c = table[(c ^ static_cast<unsigned char>(byte)) & 0xff] ^ (c >> 8);
    }
    return c ^ 0xffffffffu;
}

bool ZipWriter::open(const std::filesystem::path &path)
{
    mEntries.clear();
    mOffset = 0;
    mFailed = false;
    mFile.open(path, std::ios::binary | std::ios::trunc);
    if (!mFile) {
        mFailed = true;
        return false;
    }

    // The time of all files: now, in the DOS format ZIP uses (local time).
    const std::time_t now = std::time(nullptr);
    std::tm local {};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    const int year = local.tm_year + 1900;
    mDate = static_cast<std::uint16_t>(((year < 1980 ? 0 : year - 1980) << 9) | ((local.tm_mon + 1) << 5)
                                       | local.tm_mday);
    mTime = static_cast<std::uint16_t>((local.tm_hour << 11) | (local.tm_min << 5) | (local.tm_sec / 2));
    return true;
}

bool ZipWriter::add(std::string_view name, std::string_view bytes)
{
    if (mFailed || !mFile.is_open() || name.empty() || name.size() > 0xffff || mEntries.size() >= kMaxEntries
        || mOffset + 30 + name.size() + bytes.size() > kMaxOffset) {
        mFailed = true;
        return false;
    }

    Entry entry;
    entry.name = std::string(name);
    entry.crc = crc32(bytes);
    entry.size = static_cast<std::uint32_t>(bytes.size());
    entry.offset = static_cast<std::uint32_t>(mOffset);

    std::string header;
    put32(header, kLocalHeader);
    put16(header, kVersion);
    put16(header, kUtf8Names);
    put16(header, 0); // stored
    put16(header, mTime);
    put16(header, mDate);
    put32(header, entry.crc);
    put32(header, entry.size); // compressed
    put32(header, entry.size);
    put16(header, static_cast<std::uint16_t>(entry.name.size()));
    put16(header, 0); // no extra field
    header += entry.name;

    mFile.write(header.data(), static_cast<std::streamsize>(header.size()));
    mFile.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!mFile) {
        mFailed = true;
        return false;
    }
    mOffset += header.size() + bytes.size();
    mEntries.push_back(std::move(entry));
    return true;
}

bool ZipWriter::close()
{
    if (!mFile.is_open()) {
        return false;
    }
    std::string central;
    for (const Entry &entry : mEntries) {
        put32(central, kCentralHeader);
        put16(central, kVersion); // made by
        put16(central, kVersion); // needed
        put16(central, kUtf8Names);
        put16(central, 0);
        put16(central, mTime);
        put16(central, mDate);
        put32(central, entry.crc);
        put32(central, entry.size);
        put32(central, entry.size);
        put16(central, static_cast<std::uint16_t>(entry.name.size()));
        put16(central, 0); // extra
        put16(central, 0); // comment
        put16(central, 0); // disk
        put16(central, 0); // internal attributes
        put32(central, 0); // external attributes
        put32(central, entry.offset);
        central += entry.name;
    }
    if (mOffset + central.size() > kMaxOffset) {
        mFailed = true;
    }

    std::string end;
    put32(end, kEndOfCentral);
    put16(end, 0);
    put16(end, 0);
    put16(end, static_cast<std::uint16_t>(mEntries.size()));
    put16(end, static_cast<std::uint16_t>(mEntries.size()));
    put32(end, static_cast<std::uint32_t>(central.size()));
    put32(end, static_cast<std::uint32_t>(mOffset));
    put16(end, 0); // comment

    if (!mFailed) {
        mFile.write(central.data(), static_cast<std::streamsize>(central.size()));
        mFile.write(end.data(), static_cast<std::streamsize>(end.size()));
    }
    mFile.close();
    const bool ok = !mFailed && !mFile.fail();
    mFailed = true; // closed: nothing more can be added
    return ok;
}

} // namespace dartomat::core
