#include "nvn/cache_file.h"
#include <windows.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>

using nx::nvn::CacheFile;
namespace fs = std::filesystem;

void check(bool condition, const char* message) {
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(1);
}
std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
int main() {
    auto root = fs::temp_directory_path() / ("wonder-cache-audit-" + std::to_string(GetCurrentProcessId()));
    check(fs::create_directory(root), "create scratch folder");
    auto target = root / "pipelines.bin";
    const auto utf8 = target.u8string();
    const std::string destination(utf8.begin(), utf8.end());
    std::ofstream(target) << "good cache";
    {
        CacheFile abandoned(destination);
        std::ofstream(fs::u8path(abandoned.path())) << "incomplete cache";
        check(read(target) == "good cache", "write staging must preserve existing output");
    }
    check(read(target) == "good cache", "abandoned staging must preserve existing output");
    {
        CacheFile writer(destination), other(destination);
        check(writer.path() != other.path(), "writers must have separate staging");
        std::ofstream(fs::u8path(writer.path())) << "new cache";
        HANDLE locked = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        check(locked != INVALID_HANDLE_VALUE, "open existing cache without sharing delete");
        const bool installed = writer.commit();
        CloseHandle(locked);
        check(!installed, "replacement must report the lock");
        check(read(target) == "good cache", "failed replacement must preserve the existing cache");
        check(writer.commit(), "replacement must succeed when lock is released");
        check(read(target) == "new cache", "new cache must replace the old cache");
    }
    check(fs::remove(target) && fs::remove(root), "staging files must be cleaned");
    std::cout << "PASS: abandoned write, independent writers, locked destination, retry and cleanup\n";
}
