// Voice Lab setup: one borderless window in the app's style.
// Built twice from this file: VoiceLabSetup.exe (payload resource -> install mode) and
// Uninstall.exe (no payload -> uninstall mode). See build_installer.cmd.
#ifndef UNICODE
#define UNICODE
#endif
#include "setup_core.h"
#include "setup_draw.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <shellapi.h>
#include <thread>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

using namespace setup;

enum class Page { Welcome, Working, Done, Failed };
enum Hit { NONE, CLOSE, PRIMARY, SECONDARY, BROWSE, DESKTOP, LAUNCH };

HWND window;
HFONT fTitle, fHead, fBody, fSmall, fIcon, fLogo, fIconBig;
Payload payload;
bool uninstallMode = false;
Page page = Page::Welcome;
fs::path installDir;
bool desktopLink = true, launchAfter = true;
Progress progress;
double shown = 0; // eased progress value on screen
int hoverHit = NONE, pressHit = NONE;
std::vector<std::pair<int, RECT>> hits;
constexpr UINT FINISHED = WM_APP + 1;
constexpr int W = 600, H = 430;

void AddHit(int id, RECT r) { hits.push_back({id, r}); }

void Button(int id, RECT r, const std::wstring &text, bool primary, Rgb fill = kAccent)
{
    AddHit(id, r);
    bool hot = hoverHit == id, down = hot && pressHit == id;
    float radius = float(S(8));
    if (primary)
    {
        Rgb c = fill;
        if (hot)
            c = {BYTE(c.r * .86), BYTE(c.g * .86), BYTE(c.b * .86)};
        Round(r, radius, c.C());
        if (down)
            Round(r, radius, gp::Color(30, 0, 0, 0));
    }
    else
        Round(r, radius, hot ? kSoft.C() : kCard.C(), kLine.C());
    Text(r, text, fBody, primary ? kCard : kInk, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void PaintAll(HDC target)
{
    dc = target;
    gp::Graphics graphics(target);
    graphics.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(gp::PixelOffsetModeHighQuality);
    g = &graphics;
    hits.clear();
    int w = S(W), h = S(H), m = S(40);
    g->Clear(kCard.C());

    // Header band: soft gradient + animated waves
    RECT band = {0, 0, w, S(168)};
    gp::LinearGradientBrush bg(gp::PointF(0, 0), gp::PointF(0, float(band.bottom)), kAccentSoft.C(), kCard.C());
    g->FillRectangle(&bg, RF(band));
    Waves(band, GetTickCount64() / 1000.0);

    // Close button
    RECT close = Rc(w - S(46), 0, S(46), S(36));
    AddHit(CLOSE, close);
    if (hoverHit == CLOSE)
    {
        gp::SolidBrush red(gp::Color(255, 196, 43, 28));
        g->FillRectangle(&red, RF(close));
    }
    Text(close, L"", fIcon, hoverHit == CLOSE ? kCard : kMuted,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    Logo(Rc(m, S(44), S(68), S(68)), fLogo);
    Text(Rc(m + S(88), S(46), S(400), S(36)), uninstallMode ? L"Удаление Voice Lab" : L"Voice Lab", fTitle, kInk);
    Text(Rc(m + S(88), S(84), S(440), S(24)),
         uninstallMode ? L"Программа и ярлыки будут удалены"
                       : std::wstring(L"Анализ голоса на базе Praat · версия ") + kVersion,
         fBody, kMuted);

    int y = S(190);
    RECT primary = Rc(w - m - S(150), h - S(32) - S(42), S(150), S(42));
    RECT secondary = Rc(primary.left - S(12) - S(110), primary.top, S(110), S(42));

    switch (page)
    {
    case Page::Welcome:
        if (!uninstallMode)
        {
            Text(Rc(m, y, S(300), S(20)), L"Папка установки", fSmall, kMuted);
            RECT field = Rc(m, y + S(26), w - 2 * m, S(44));
            Round(field, float(S(8)), kBg.C(), kLine.C());
            Text({field.left + S(12), field.top, field.left + S(40), field.bottom}, L"", fIcon, kMuted,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RECT change = {field.right - S(104), field.top + S(6), field.right - S(6), field.bottom - S(6)};
            Text({field.left + S(46), field.top, change.left - S(8), field.bottom}, installDir.wstring(), fBody, kInk,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
            Button(BROWSE, change, L"Изменить", false);
            AddHit(DESKTOP, Toggle(m, y + S(96), desktopLink, hoverHit == DESKTOP, L"Ярлык на рабочем столе", fBody));
            Text(Rc(m, h - S(32) - S(36), S(260), S(32)), L"Не требует прав администратора\nPraat 6.1.38 · GPL-3.0",
                 fSmall, kFaint, DT_LEFT | DT_TOP);
            Button(PRIMARY, primary, L"Установить", true);
        }
        else
        {
            Text(Rc(m, y, w - 2 * m, S(70)),
                 L"Будет удалена папка\n" + installDir.wstring() +
                     L"\nДневник голоса в %APPDATA%\\VoiceLab останется на месте.",
                 fBody, kMuted, DT_LEFT | DT_TOP | DT_PATH_ELLIPSIS);
            Button(PRIMARY, primary, L"Удалить", true, kRec);
        }
        Button(SECONDARY, secondary, L"Отмена", false);
        break;
    case Page::Working: {
        Text(Rc(m, y, S(400), S(28)), uninstallMode ? L"Удаляем…" : L"Устанавливаем…", fHead, kInk);
        RECT track = Rc(m, y + S(52), w - 2 * m, S(10));
        Round(track, float(S(5)), kSoft.C());
        int fill = int((track.right - track.left) * std::clamp(shown, 0.0, 1.0));
        if (fill > S(10))
        {
            RECT bar = {track.left, track.top, track.left + fill, track.bottom};
            gp::LinearGradientBrush b(gp::PointF(float(bar.left), 0), gp::PointF(float(track.right), 0),
                                      gp::Color(255, 28, 128, 150), kAccent.C());
            gp::GraphicsPath p;
            float d = float(S(10));
            gp::RectF f = RF(bar);
            p.AddArc(f.X, f.Y, d, d, 90, 180);
            p.AddArc(f.GetRight() - d, f.Y, d, d, 270, 180);
            p.CloseFigure();
            g->FillPath(&b, &p);
            // moving highlight
            double t = std::fmod(GetTickCount64() / 1200.0, 1.0);
            float hx = float(bar.left + (bar.right - bar.left) * t);
            g->SetClip(&p);
            gp::LinearGradientBrush shine(gp::PointF(hx - S(60), 0), gp::PointF(hx + S(60), 0),
                                          gp::Color(0, 255, 255, 255), gp::Color(0, 255, 255, 255));
            gp::Color colors[] = {gp::Color(0, 255, 255, 255), gp::Color(90, 255, 255, 255), gp::Color(0, 255, 255, 255)};
            gp::REAL pos[] = {0, .5f, 1};
            shine.SetInterpolationColors(colors, pos, 3);
            g->FillRectangle(&shine, gp::RectF(hx - S(60), f.Y, float(S(120)), f.Height));
            g->ResetClip();
        }
        std::wstring step = uninstallMode ? L"Удаляем файлы и ярлыки"
                            : progress.step == 0 ? L"Распаковываем файлы программы и Praat"
                                                 : L"Создаём ярлыки";
        Text(Rc(m, y + S(74), S(400), S(24)), step, fSmall, kMuted);
        Text(Rc(w - m - S(80), y + S(74), S(80), S(24)), std::to_wstring(int(shown * 100 + .5)) + L" %", fSmall,
             kMuted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case Page::Done: {
        RECT badge = Rc(m, y, S(40), S(40));
        Round(badge, float(S(20)), kGood.C());
        Text(badge, L"", fIcon, kCard, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Text(Rc(m + S(54), y - S(2), S(440), S(26)), uninstallMode ? L"Voice Lab удалён" : L"Готово! Voice Lab установлен",
             fHead, kInk);
        Text(Rc(m + S(54), y + S(22), S(460), S(22)),
             uninstallMode ? L"Спасибо, что пользовались программой"
             : desktopLink ? L"Ярлыки — в меню «Пуск» и на рабочем столе"
                           : L"Ярлык — в меню «Пуск»",
             fSmall, kMuted);
        if (!uninstallMode)
            AddHit(LAUNCH, Toggle(m, y + S(76), launchAfter, hoverHit == LAUNCH, L"Запустить Voice Lab", fBody));
        Button(PRIMARY, primary, L"Готово", true);
        break;
    }
    case Page::Failed:
        Text(Rc(m, y, S(400), S(28)), L"Не получилось", fHead, kRec);
        Text(Rc(m, y + S(34), w - 2 * m, S(110)), progress.error, fBody, kMuted, DT_LEFT | DT_TOP | DT_WORDBREAK);
        Button(PRIMARY, primary, L"Закрыть", true);
        break;
    }
    // hairline border around the borderless window
    gp::Pen border(kLine.C(), 1);
    g->DrawRectangle(&border, 0.f, 0.f, float(w - 1), float(h - 1));
    g->Flush(gp::FlushIntentionSync);
    g = nullptr;
}

// ---------- Actions ----------
void Browse()
{
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dlg->SetTitle(L"Куда установить Voice Lab");
    if (SUCCEEDED(dlg->Show(window)))
    {
        IShellItem *item = nullptr;
        PWSTR path = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        {
            fs::path chosen = path;
            installDir = chosen.filename() == kAppName ? chosen : chosen / kAppName;
            CoTaskMemFree(path);
        }
        if (item)
            item->Release();
    }
    dlg->Release();
}
void Start()
{
    page = Page::Working;
    shown = 0;
    std::thread([] {
        if (uninstallMode)
            Uninstall(installDir, progress);
        else
            Install(payload, installDir, desktopLink, progress);
        PostMessageW(window, FINISHED, 0, 0);
    }).detach();
}
void Finish()
{
    if (page == Page::Done && !uninstallMode && launchAfter)
        ShellExecuteW(nullptr, L"open", (installDir / L"VoiceLab.exe").c_str(), nullptr, installDir.c_str(), SW_SHOW);
    DestroyWindow(window);
}
void Activate(int id)
{
    switch (id)
    {
    case CLOSE:
    case SECONDARY:
        if (page != Page::Working)
            DestroyWindow(window);
        break;
    case BROWSE: Browse(); break;
    case DESKTOP: desktopLink = !desktopLink; break;
    case LAUNCH: launchAfter = !launchAfter; break;
    case PRIMARY:
        if (page == Page::Welcome) Start();
        else Finish();
        break;
    }
    InvalidateRect(window, nullptr, FALSE);
}
int HitAt(POINT p)
{
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if (PtInRect(&it->second, p))
            return it->first;
    return NONE;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hWnd, &p);
        return HitAt(p) == NONE ? HTCAPTION : HTCLIENT; // drag by any empty area
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hWnd, &ps), mem = CreateCompatibleDC(screen);
        RECT rc;
        GetClientRect(hWnd, &rc);
        HBITMAP bmp = CreateCompatibleBitmap(screen, rc.right, rc.bottom);
        auto old = SelectObject(mem, bmp);
        PaintAll(mem);
        BitBlt(screen, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_TIMER:
        shown += (progress.fraction.load() - shown) * .18;
        InvalidateRect(hWnd, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, hWnd, 0};
        TrackMouseEvent(&t);
        int h = HitAt({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        if (h != hoverHit) { hoverHit = h; InvalidateRect(hWnd, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE: hoverHit = NONE; InvalidateRect(hWnd, nullptr, FALSE); return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && hoverHit != NONE) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_LBUTTONDOWN: pressHit = HitAt({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}); SetCapture(hWnd); return 0;
    case WM_LBUTTONUP: {
        int h = HitAt({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        ReleaseCapture();
        if (h != NONE && h == pressHit) Activate(h);
        pressHit = NONE;
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN) Activate(PRIMARY);
        if (wp == VK_ESCAPE) Activate(SECONDARY);
        return 0;
    case FINISHED:
        shown = progress.fraction;
        page = progress.error.empty() ? Page::Done : Page::Failed;
        InvalidateRect(hWnd, nullptr, FALSE);
        return 0;
    case WM_CLOSE:
        if (page == Page::Working) return 0;
        break;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

HFONT MakeFont(int px, int weight, const wchar_t *face = L"Segoe UI")
{
    return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
}

// The uninstaller cannot delete its own running file: run a temp copy, which removes itself afterwards.
bool RelaunchFromTemp(const fs::path &dir)
{
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    fs::path copy = fs::path(tmp) / L"VoiceLab-Uninstall.exe";
    if (!CopyFileW(self, copy.c_str(), FALSE))
        return false;
    std::wstring args = L"/dir \"" + dir.wstring() + L"\"";
    return int(INT_PTR(ShellExecuteW(nullptr, L"open", copy.c_str(), args.c_str(), nullptr, SW_SHOW))) > 32;
}
void DeleteSelfLater()
{
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring cmd = L"cmd.exe /c ping 127.0.0.1 -n 3 >nul & del /f /q \"" + std::wstring(self) + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
    {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int show)
{
    SetProcessDPIAware();
    HDC screen = GetDC(nullptr);
    dpi = GetDeviceCaps(screen, LOGPIXELSX) / 96.0;
    ReleaseDC(nullptr, screen);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gp::GdiplusStartupInput startup;
    ULONG_PTR token = 0;
    gp::GdiplusStartup(&token, &startup, nullptr);

    payload = FindPayload();
    uninstallMode = !payload.Valid();
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool fromTemp = false;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::wstring(argv[i]) == L"/dir")
        {
            installDir = argv[i + 1];
            fromTemp = true;
        }
    LocalFree(argv);
    if (uninstallMode && !fromTemp)
    {
        wchar_t self[MAX_PATH];
        GetModuleFileNameW(nullptr, self, MAX_PATH);
        if (RelaunchFromTemp(fs::path(self).parent_path()))
            return 0;
        installDir = fs::path(self).parent_path();
    }
    if (!uninstallMode)
        installDir = DefaultInstallDir();

    fTitle = MakeFont(28, FW_SEMIBOLD, L"Segoe UI Semibold");
    fHead = MakeFont(18, FW_SEMIBOLD);
    fBody = MakeFont(14, FW_NORMAL);
    fSmall = MakeFont(12, FW_NORMAL);
    fIcon = MakeFont(14, FW_NORMAL, L"Segoe MDL2 Assets");
    fLogo = MakeFont(30, FW_NORMAL, L"Segoe MDL2 Assets");

    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"VoiceLabSetup";
    RegisterClassExW(&wc);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = S(W), h = S(H);
    window = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName,
                             uninstallMode ? L"Удаление Voice Lab" : L"Установка Voice Lab", WS_POPUP | WS_MINIMIZEBOX,
                             work.left + (work.right - work.left - w) / 2, work.top + (work.bottom - work.top - h) / 2,
                             w, h, nullptr, nullptr, instance, nullptr);
    // Windows 11 rounded corners for the borderless window
    DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(window, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
    SetTimer(window, 1, 16, nullptr);
    ShowWindow(window, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    for (HFONT f : {fTitle, fHead, fBody, fSmall, fIcon, fLogo})
        DeleteObject(f);
    gp::GdiplusShutdown(token);
    CoUninitialize();
    if (uninstallMode && fromTemp)
        DeleteSelfLater();
    return 0;
}
