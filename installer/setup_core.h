// Install / uninstall logic for the Voice Lab setup (no UI here).
#pragma once
#define NOMINMAX
#include <windows.h>
#include <compressapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <stdexcept>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#pragma comment(lib, "cabinet.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

namespace setup
{
namespace fs = std::filesystem;

constexpr const wchar_t *kAppName = L"Voice Lab";
constexpr const wchar_t *kVersion = L"1.0";
constexpr const wchar_t *kUninstallKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\VoiceLab";
constexpr int kPayloadId = 200;

struct Progress
{
    std::atomic<double> fraction{0};
    std::atomic<int> step{0};
    std::wstring error; // read after the worker finished
};

inline fs::path KnownFolder(REFKNOWNFOLDERID id)
{
    PWSTR raw = nullptr;
    fs::path p;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)))
        p = raw;
    CoTaskMemFree(raw);
    return p;
}
inline std::wstring ReadRegistry(const wchar_t *name)
{
    wchar_t buffer[MAX_PATH * 2] = {};
    DWORD size = sizeof(buffer);
    if (RegGetValueW(HKEY_CURRENT_USER, kUninstallKey, name, RRF_RT_REG_SZ, nullptr, buffer, &size) == ERROR_SUCCESS)
        return buffer;
    return {};
}
inline fs::path DefaultInstallDir()
{
    auto existing = ReadRegistry(L"InstallLocation");
    if (!existing.empty())
        return existing;
    return KnownFolder(FOLDERID_UserProgramFiles) / kAppName; // %LOCALAPPDATA%\Programs\Voice Lab
}
inline fs::path StartMenuLink()
{
    return KnownFolder(FOLDERID_Programs) / (std::wstring(kAppName) + L".lnk");
}
inline fs::path DesktopLink()
{
    return KnownFolder(FOLDERID_Desktop) / (std::wstring(kAppName) + L".lnk");
}

// ---------- Payload ----------
struct Payload
{
    const BYTE *data = nullptr;
    size_t size = 0;
    bool Valid() const
    {
        return data && size > 9 && memcmp(data, "VLPK1", 5) == 0;
    }
};
inline Payload FindPayload()
{
    Payload p;
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(kPayloadId), RT_RCDATA);
    if (!res)
        return p;
    HGLOBAL loaded = LoadResource(nullptr, res);
    p.data = static_cast<const BYTE *>(LockResource(loaded));
    p.size = SizeofResource(nullptr, res);
    return p;
}

class Reader
{
  public:
    Reader(const BYTE *d, size_t n) : d_(d), n_(n) {}
    template <class T> T Get()
    {
        Need(sizeof(T));
        T v;
        memcpy(&v, d_ + at_, sizeof(T));
        at_ += sizeof(T);
        return v;
    }
    const BYTE *Take(size_t n)
    {
        Need(n);
        auto p = d_ + at_;
        at_ += n;
        return p;
    }

  private:
    void Need(size_t n)
    {
        if (at_ + n > n_)
            throw std::runtime_error("damaged payload");
    }
    const BYTE *d_;
    size_t n_, at_ = 0;
};

inline std::wstring Wide(const std::string &s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

inline uint64_t PayloadTotal(const Payload &p)
{
    Reader r(p.data, p.size);
    r.Take(5);
    uint32_t files = r.Get<uint32_t>();
    uint64_t total = 0;
    for (uint32_t f = 0; f < files; ++f)
    {
        r.Take(r.Get<uint16_t>());
        total += r.Get<uint64_t>();
        uint32_t blocks = r.Get<uint32_t>();
        for (uint32_t b = 0; b < blocks; ++b)
        {
            r.Get<uint32_t>();
            r.Take(r.Get<uint32_t>());
        }
    }
    return total;
}

// ---------- Shortcuts and registration ----------
inline bool MakeLink(const fs::path &link, const fs::path &target, const fs::path &dir)
{
    IShellLinkW *shell = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell))))
        return false;
    shell->SetPath(target.c_str());
    shell->SetWorkingDirectory(dir.c_str());
    shell->SetIconLocation(target.c_str(), 0);
    shell->SetDescription(L"Анализ голоса на базе Praat");
    IPersistFile *file = nullptr;
    bool ok = SUCCEEDED(shell->QueryInterface(IID_PPV_ARGS(&file))) && SUCCEEDED(file->Save(link.c_str(), TRUE));
    if (file)
        file->Release();
    shell->Release();
    return ok;
}
inline void SetString(HKEY key, const wchar_t *name, const std::wstring &value)
{
    RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE *>(value.c_str()),
                   DWORD((value.size() + 1) * sizeof(wchar_t)));
}
inline void SetDword(HKEY key, const wchar_t *name, DWORD value)
{
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&value), sizeof(value));
}
inline void Register(const fs::path &dir, uint64_t bytes)
{
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kUninstallKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr))
        return;
    auto exe = (dir / L"VoiceLab.exe").wstring();
    SetString(key, L"DisplayName", kAppName);
    SetString(key, L"DisplayVersion", kVersion);
    SetString(key, L"Publisher", L"Voice Lab");
    SetString(key, L"DisplayIcon", exe);
    SetString(key, L"InstallLocation", dir.wstring());
    SetString(key, L"UninstallString", L"\"" + (dir / L"Uninstall.exe").wstring() + L"\"");
    SetDword(key, L"EstimatedSize", DWORD(bytes / 1024));
    SetDword(key, L"NoModify", 1);
    SetDword(key, L"NoRepair", 1);
    RegCloseKey(key);
}

// ---------- Install ----------
inline void Install(const Payload &payload, const fs::path &dir, bool desktop, Progress &progress)
{
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try
    {
        uint64_t total = std::max<uint64_t>(1, PayloadTotal(payload)), done = 0;
        DECOMPRESSOR_HANDLE decompressor = nullptr;
        if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &decompressor))
            throw std::runtime_error("decompressor");
        Reader r(payload.data, payload.size);
        r.Take(5);
        uint32_t files = r.Get<uint32_t>();
        std::vector<char> buffer;
        for (uint32_t f = 0; f < files; ++f)
        {
            uint16_t len = r.Get<uint16_t>();
            auto name = Wide(std::string(reinterpret_cast<const char *>(r.Take(len)), len));
            r.Get<uint64_t>();
            uint32_t blocks = r.Get<uint32_t>();
            fs::path target = dir / name;
            std::error_code ec;
            fs::create_directories(target.parent_path(), ec);
            std::ofstream out(target, std::ios::binary | std::ios::trunc);
            if (!out)
                throw std::wstring(L"Не удалось записать «" + target.wstring() +
                                   L"».\nЗакройте Voice Lab, если программа запущена, и повторите.");
            for (uint32_t b = 0; b < blocks; ++b)
            {
                uint32_t original = r.Get<uint32_t>(), compressed = r.Get<uint32_t>();
                const BYTE *data = r.Take(compressed);
                buffer.resize(original);
                SIZE_T got = 0;
                if (!Decompress(decompressor, data, compressed, buffer.data(), original, &got) || got != original)
                    throw std::runtime_error("decompress");
                out.write(buffer.data(), original);
                done += original;
                progress.fraction = 0.94 * double(done) / double(total);
            }
            if (!out)
                throw std::wstring(L"Недостаточно места на диске для «" + target.wstring() + L"»");
        }
        CloseDecompressor(decompressor);
        progress.step = 1;
        auto exe = dir / L"VoiceLab.exe";
        MakeLink(StartMenuLink(), exe, dir);
        std::error_code ec;
        if (desktop)
            MakeLink(DesktopLink(), exe, dir);
        else
            fs::remove(DesktopLink(), ec);
        Register(dir, total);
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
        progress.fraction = 1;
    }
    catch (const std::wstring &message)
    {
        progress.error = message;
    }
    catch (const std::exception &e)
    {
        progress.error = L"Установочный файл повреждён (" + Wide(e.what()) + L"). Скачайте его заново.";
    }
    if (SUCCEEDED(com))
        CoUninitialize();
}

// ---------- Uninstall ----------
inline void Uninstall(const fs::path &dir, Progress &progress)
{
    std::error_code ec;
    const wchar_t *items[] = {L"VoiceLab.exe", L"Uninstall.exe", L"scripts", L"tools"};
    int i = 0;
    for (auto item : items)
    {
        fs::remove_all(dir / item, ec);
        progress.fraction = 0.8 * ++i / std::size(items);
        Sleep(120); // short enough to be quick, long enough to read
    }
    fs::remove(dir, ec); // only if now empty
    fs::remove(StartMenuLink(), ec);
    fs::remove(DesktopLink(), ec);
    RegDeleteTreeW(HKEY_CURRENT_USER, kUninstallKey);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    if (fs::exists(dir / L"VoiceLab.exe"))
        progress.error = L"Не удалось удалить VoiceLab.exe — закройте программу и повторите.";
    progress.fraction = 1;
}
} // namespace setup
