// Unit tests for core/util/ZipWriter: reads the written ZIP back the way
// unzip tools do (end record -> table of contents -> each file) and checks
// names, contents and checksums.
// Plain executable, registered with CTest -- no external test framework.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
#include <string>

#include "core/util/ZipWriter.h"

using dartomat::core::ZipWriter;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

std::uint32_t get16(const std::string &bytes, std::size_t at)
{
    return static_cast<unsigned char>(bytes[at]) | (static_cast<unsigned char>(bytes[at + 1]) << 8);
}

std::uint32_t get32(const std::string &bytes, std::size_t at)
{
    return get16(bytes, at) | (get16(bytes, at + 2) << 16);
}

std::string readFile(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

// The files of a ZIP, read through its table of contents; empty and a
// failure noted if anything doesn't add up.
std::map<std::string, std::string> readZip(const std::string &zip)
{
    std::map<std::string, std::string> files;
    if (zip.size() < 22 || get32(zip, zip.size() - 22) != 0x06054b50) {
        expect(false, "the ZIP ends with its end record");
        return files;
    }
    const std::size_t end = zip.size() - 22;
    const std::uint32_t count = get16(zip, end + 10);
    expect(get16(zip, end + 8) == count, "the entry counts agree");
    const std::uint32_t centralSize = get32(zip, end + 12);
    std::size_t at = get32(zip, end + 16);
    expect(at + centralSize == end, "the table of contents is right before the end record");

    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + 46 > end || get32(zip, at) != 0x02014b50) {
            expect(false, "table of contents entry " + std::to_string(i));
            return {};
        }
        const std::uint32_t method = get16(zip, at + 10);
        const std::uint32_t crc = get32(zip, at + 16);
        const std::uint32_t packed = get32(zip, at + 20);
        const std::uint32_t size = get32(zip, at + 24);
        const std::uint32_t nameLength = get16(zip, at + 28);
        const std::uint32_t extra = get16(zip, at + 30);
        const std::uint32_t comment = get16(zip, at + 32);
        const std::uint32_t local = get32(zip, at + 42);
        const std::string name = zip.substr(at + 46, nameLength);
        expect(method == 0 && packed == size, name + " is stored");
        expect((get16(zip, at + 8) & 0x800) != 0, name + " is marked as UTF-8");

        // The local header repeats it all.
        expect(get32(zip, local) == 0x04034b50, name + ": local header");
        expect(get32(zip, local + 14) == crc && get32(zip, local + 22) == size, name + ": local sizes");
        const std::uint32_t localName = get16(zip, local + 26);
        const std::uint32_t localExtra = get16(zip, local + 28);
        expect(zip.substr(local + 30, localName) == name, name + ": local name");
        const std::string data = zip.substr(local + 30 + localName + localExtra, size);
        expect(data.size() == size, name + ": all the bytes are there");
        expect(ZipWriter::crc32(data) == crc, name + ": checksum");
        files[name] = data;
        at += 46 + nameLength + extra + comment;
    }
    return files;
}

void testCrc()
{
    expect(ZipWriter::crc32("") == 0, "CRC-32 of nothing");
    expect(ZipWriter::crc32("123456789") == 0xcbf43926u, "the standard CRC-32 check value");
}

void testRoundTrip(const std::filesystem::path &folder)
{
    std::string picture(300000, '\0');
    std::mt19937 random(7);
    for (char &byte : picture) {
        byte = static_cast<char>(random() & 0xff);
    }

    const auto path = folder / "test.zip";
    {
        ZipWriter zip;
        expect(zip.open(path), "the ZIP is created");
        expect(zip.add("Dartomat-diagnostics/info.txt", "Dartomat 0.1.0\n"), "a text is added");
        expect(zip.add("Dartomat-diagnostics/unclear/2026-12-30_20-15-01/camera1.jpg", picture), "a picture is added");
        expect(zip.add("Dartomat-diagnostics/empty.log", ""), "an empty file is added");
        expect(zip.add("Dartomat-diagnostics/Spieler Jürgen.txt", "ü"), "a name with umlauts is added");
        expect(zip.close(), "the ZIP is closed");
        expect(!zip.add("late.txt", "x"), "nothing is added after closing");
    }

    const auto files = readZip(readFile(path));
    expect(files.size() == 4, "four files are in the ZIP");
    expect(files.count("Dartomat-diagnostics/info.txt") && files.at("Dartomat-diagnostics/info.txt") == "Dartomat 0.1.0\n",
           "the text comes back");
    const auto it = files.find("Dartomat-diagnostics/unclear/2026-12-30_20-15-01/camera1.jpg");
    expect(it != files.end() && it->second == picture, "the picture comes back byte for byte");
    expect(files.count("Dartomat-diagnostics/empty.log") && files.at("Dartomat-diagnostics/empty.log").empty(),
           "the empty file comes back");
    expect(files.count("Dartomat-diagnostics/Spieler Jürgen.txt") == 1, "the UTF-8 name comes back");
}

void testEmptyAndFailures(const std::filesystem::path &folder)
{
    const auto path = folder / "empty.zip";
    {
        ZipWriter zip;
        expect(zip.open(path), "an empty ZIP is created");
        expect(zip.close(), "and closed");
    }
    const std::string bytes = readFile(path);
    expect(bytes.size() == 22, "an empty ZIP is just its end record");
    expect(readZip(bytes).empty(), "and has no files");

    ZipWriter bad;
    expect(!bad.open(folder / "missing-folder" / "x.zip"), "a ZIP in a missing folder fails");
    expect(!bad.add("a.txt", "a"), "adding to it fails");
    expect(!bad.close(), "and closing it fails");

    ZipWriter noName;
    noName.open(folder / "noname.zip");
    expect(!noName.add("", "a"), "a file without a name is refused");
    expect(!noName.close(), "and the ZIP counts as failed");
}

} // namespace

int main()
{
    const auto folder = std::filesystem::temp_directory_path() / "dartomat_test_zip_writer";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    testCrc();
    testRoundTrip(folder);
    testEmptyAndFailures(folder);

    std::filesystem::remove_all(folder);
    if (gFailures == 0) {
        std::cout << "All ZIP writer tests passed\n";
        return 0;
    }
    std::cerr << gFailures << " failure(s)\n";
    return 1;
}
