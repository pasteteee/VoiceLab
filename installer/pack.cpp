// Packs files into installer\payload.bin (LZMS, 1 MiB blocks so the installer can show smooth progress).
// Usage: pack.exe <output> <root> <relative path>...
//
// Format: "VLPK1" u32 files; per file: u16 path bytes (UTF-8, '\'), path, u64 size, u32 blocks;
//         per block: u32 original, u32 compressed, bytes.
#define NOMINMAX
#include <windows.h>
#include <compressapi.h>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#pragma comment(lib, "cabinet.lib")

namespace fs = std::filesystem;

template <class T> void Put(std::ofstream &out, T v)
{
    out.write(reinterpret_cast<const char *>(&v), sizeof(v));
}

int wmain(int argc, wchar_t **argv)
{
    if (argc < 4)
    {
        fwprintf(stderr, L"usage: pack <output> <root> <files...>\n");
        return 2;
    }
    COMPRESSOR_HANDLE compressor = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &compressor))
        return 3;
    std::ofstream out(argv[1], std::ios::binary | std::ios::trunc);
    out.write("VLPK1", 5);
    Put<uint32_t>(out, uint32_t(argc - 3));
    const size_t kBlock = 1 << 20;
    uint64_t total = 0, packed = 0;
    for (int i = 3; i < argc; ++i)
    {
        fs::path source = fs::path(argv[2]) / argv[i];
        std::ifstream in(source, std::ios::binary);
        if (!in)
        {
            fwprintf(stderr, L"missing: %s\n", source.c_str());
            return 4;
        }
        std::vector<char> data((std::istreambuf_iterator<char>(in)), {});
        std::wstring rel = argv[i];
        int bytes = WideCharToMultiByte(CP_UTF8, 0, rel.c_str(), int(rel.size()), nullptr, 0, nullptr, nullptr);
        std::string path(bytes, '\0');
        WideCharToMultiByte(CP_UTF8, 0, rel.c_str(), int(rel.size()), path.data(), bytes, nullptr, nullptr);
        Put<uint16_t>(out, uint16_t(path.size()));
        out.write(path.data(), path.size());
        Put<uint64_t>(out, data.size());
        uint32_t blocks = uint32_t((data.size() + kBlock - 1) / kBlock);
        Put<uint32_t>(out, blocks);
        std::vector<char> buffer(kBlock * 2 + 4096);
        for (uint32_t b = 0; b < blocks; ++b)
        {
            size_t offset = size_t(b) * kBlock, size = std::min(kBlock, data.size() - offset);
            SIZE_T written = 0;
            if (!Compress(compressor, data.data() + offset, size, buffer.data(), buffer.size(), &written))
                return 5;
            Put<uint32_t>(out, uint32_t(size));
            Put<uint32_t>(out, uint32_t(written));
            out.write(buffer.data(), written);
            packed += written;
        }
        total += data.size();
        wprintf(L"  %-34s %9.1f KB\n", argv[i], data.size() / 1024.0);
    }
    CloseCompressor(compressor);
    wprintf(L"payload: %.1f MB -> %.1f MB\n", total / 1048576.0, packed / 1048576.0);
    return out ? 0 : 6;
}
