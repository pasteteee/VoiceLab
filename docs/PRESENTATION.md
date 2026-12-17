# Соответствие презентации

Использована «СП презентация.pdf» из read-only каталога `sources/` проекта SP Learning. Нумерация ниже — физические страницы PDF, совпадающие с номерами слайдов.

| Слайды | Материал | Реализация |
|---|---|---|
| 12 | MSG, сообщения окна | MSG и цикл сообщений в wWinMain |
| 13–15 | WinMain, WNDCLASSEX, регистрация класса, создание окна, WndProc | Unicode-вариант wWinMain, WNDCLASSEXW, RegisterClassExW, CreateWindowW, ShowWindow, UpdateWindow, GetMessageW, TranslateMessage, DispatchMessageW, DefWindowProcW, PostQuitMessage |
| 16 | PostMessage, SendMessage | PostMessageW передаёт завершение фонового анализа в GUI |
| 17 | SetTimer, KillTimer, WM_TIMER | Анимация записи, воспроизведения и плавного масштабирования |
| 18 | События мыши | WM_LBUTTONDOWN/DBLCLK, WM_MOUSEMOVE, WM_LBUTTONUP, WM_RBUTTONDOWN, WM_MOUSEWHEEL: выделение, кнопки, масштаб, прокрутка |
| 20–21 | WM_PAINT, InvalidateRect, BeginPaint, EndPaint | Обновление графиков и карточек показателей |
| 22–23 | RGB, перья, кисти, шрифты, SelectObject, DeleteObject | Палитра интерфейса, форма сигнала, контур F0, текст |
| 28 | BitBlt | Перенос изображения из буфера в окно без мерцания |
| 70 | CreateThread, ThreadProc | Фоновый расчёт анализа, сигнатура DWORD WINAPI AnalyzeThread(void*) |

Все вспомогательные функции приложения вызываются из обычного WinAPI-каркаса; C++ используется для хранения звука, вычислений и владения памятью.

В презентации **нет** waveIn/waveOut, формата WAV, YIN, jitter, shimmer или GNE. Следующие части добавлены для выполнения задания:

- WinMM: WAVEFORMATEX, WAVEHDR, waveInOpen / PrepareHeader / AddBuffer / Start / Stop / Reset / UnprepareHeader / Close; MM_WIM_DATA.
- Прослушивание: waveOutOpen / PrepareHeader / Write / Reset / UnprepareHeader / Close; MM_WOM_DONE.
- Диалоги: OPENFILENAMEW, GetOpenFileNameW, GetSaveFileNameW.
- WAV-парсер и математические алгоритмы в analysis.cpp; формулы, параметры и ограничения в README.

Назвать эти дополнения материалом презентации было бы неверно. Они необходимы, поскольку её общий WinAPI-каркас сам по себе не умеет записывать и анализировать звук.


Дополнительно вне презентации: GDI+ (GdiplusStartup, Graphics, GraphicsPath, Pen, SolidBrush, LinearGradientBrush) для сглаженных фигур; WM_KEYDOWN для горячих клавиш; TrackMouseEvent/WM_MOUSELEAVE и WM_SETCURSOR для наведения; запись кольцом WAVEHDR с повторной постановкой буферов (waveInAddBuffer в MM_WIM_DATA).
