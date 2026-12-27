#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <shellapi.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>

#pragma comment(lib, "Psapi.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::UI;

namespace
{
    Color Rgb(BYTE r, BYTE g, BYTE b) { return Color{ 255, r, g, b }; }

    SolidColorBrush Brush(BYTE r, BYTE g, BYTE b)
    {
        return SolidColorBrush(Rgb(r, g, b));
    }

    TextBlock MakeText(hstring const& value, double size = 14,
        Color color = Color{ 255, 240, 240, 240 }, bool bold = false)
    {
        TextBlock text;
        text.Text(value);
        text.FontSize(size);
        text.Foreground(SolidColorBrush(color));
        if (bold) text.FontWeight(Windows::UI::Text::FontWeights::SemiBold());
        text.TextWrapping(TextWrapping::Wrap);
        return text;
    }

    Border MakeCard(UIElement const& child)
    {
        Border card;
        card.Background(Brush(17, 17, 17));
        card.BorderBrush(Brush(37, 37, 37));
        card.BorderThickness(Thickness{ 1 });
        card.CornerRadius(CornerRadius{ 12, 12, 12, 12 });
        card.Padding(Thickness{ 20, 18, 20, 18 });
        card.Child(child);
        return card;
    }

    StackPanel MakePage(hstring const& title, hstring const& subtitle)
    {
        StackPanel page;
        page.Padding(Thickness{ 38, 35, 38, 35 });
        page.Spacing(22);
        StackPanel heading;
        heading.Spacing(6);
        heading.Children().Append(MakeText(title, 30, Rgb(255,255,255), true));
        heading.Children().Append(MakeText(subtitle, 14, Rgb(136,136,136)));
        page.Children().Append(heading);
        return page;
    }

    std::wstring FormatBytes(ULONGLONG bytes)
    {
        const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
        double value = static_cast<double>(bytes);
        size_t unit = 0;
        while (value >= 1024.0 && unit < 4) { value /= 1024.0; ++unit; }
        std::wostringstream out;
        out << std::fixed << std::setprecision(unit == 0 ? 0 : 1) << value << L" " << units[unit];
        return out.str();
    }

    ULONGLONG FileTimeValue(FILETIME const& value)
    {
        ULARGE_INTEGER result{};
        result.LowPart = value.dwLowDateTime;
        result.HighPart = value.dwHighDateTime;
        return result.QuadPart;
    }

    double ReadCpuUsage()
    {
        static ULONGLONG previousIdle = 0, previousKernel = 0, previousUser = 0;
        FILETIME idle{}, kernel{}, user{};
        if (!GetSystemTimes(&idle, &kernel, &user)) return -1.0;
        const auto i = FileTimeValue(idle);
        const auto k = FileTimeValue(kernel);
        const auto u = FileTimeValue(user);
        if (previousKernel == 0) {
            previousIdle = i; previousKernel = k; previousUser = u;
            return 0.0;
        }
        const auto idleDelta = i - previousIdle;
        const auto totalDelta = (k - previousKernel) + (u - previousUser);
        previousIdle = i; previousKernel = k; previousUser = u;
        if (totalDelta == 0) return 0.0;
        return std::clamp(100.0 * (1.0 - static_cast<double>(idleDelta) / static_cast<double>(totalDelta)), 0.0, 100.0);
    }

    struct MemoryInfo { DWORD percent{}; ULONGLONG used{}; ULONGLONG total{}; };
    MemoryInfo ReadMemory()
    {
        MEMORYSTATUSEX status{};
        status.dwLength = sizeof(status);
        if (!GlobalMemoryStatusEx(&status)) return {};
        return { status.dwMemoryLoad, status.ullTotalPhys - status.ullAvailPhys, status.ullTotalPhys };
    }
}

namespace winrt::AMOLED_WindowsSuite::implementation
{
    MainWindow::MainWindow()
    {
        auto root = Content().as<Grid>();
        contentHost_ = root.FindName(L"ContentHost").as<ContentControl>();

        root.FindName(L"NavHome").as<Button>().Click({ this, &MainWindow::OnHomeClick });
        root.FindName(L"NavTasks").as<Button>().Click({ this, &MainWindow::OnTasksClick });
        root.FindName(L"NavSettings").as<Button>().Click({ this, &MainWindow::OnSettingsClick });
        root.FindName(L"NavExplorer").as<Button>().Click({ this, &MainWindow::OnExplorerClick });

        ShowHome();
    }

    void MainWindow::Navigate(hstring const& page)
    {
        currentPage_ = page;
        if (page == L"home") ShowHome();
        else if (page == L"tasks") ShowTaskManager();
        else if (page == L"settings") ShowSettings();
        else if (page == L"explorer") ShowExplorer();
    }

    void MainWindow::OnHomeClick(IInspectable const&, RoutedEventArgs const&) { Navigate(L"home"); }
    void MainWindow::OnTasksClick(IInspectable const&, RoutedEventArgs const&) { Navigate(L"tasks"); }
    void MainWindow::OnSettingsClick(IInspectable const&, RoutedEventArgs const&) { Navigate(L"settings"); }
    void MainWindow::OnExplorerClick(IInspectable const&, RoutedEventArgs const&) { Navigate(L"explorer"); }

    void MainWindow::ShowHome()
    {
        auto page = MakePage(L"Главная", L"AMOLED Windows Suite — панель управления Windows 11.");
        StackPanel overview;
        overview.Spacing(10);
        overview.Children().Append(MakeText(L"SYSTEM OVERVIEW", 11, Rgb(136,136,136), true));
        overview.Children().Append(MakeText(L"Система готова к работе", 23, Rgb(255,255,255), true));
        overview.Children().Append(MakeText(L"Выбери раздел слева, чтобы открыть инструменты.", 13, Rgb(153,153,153)));
        page.Children().Append(MakeCard(overview));

        StackPanel details;
        details.Spacing(10);
        details.Children().Append(MakeText(L"Конфигурация", 18, Rgb(255,255,255), true));
        details.Children().Append(MakeText(L"Процессор: Intel Core i5-13400F", 14, Rgb(190,190,190)));
        details.Children().Append(MakeText(L"Видеокарта: NVIDIA GeForce RTX 4060 Ti 16 GB", 14, Rgb(190,190,190)));
        details.Children().Append(MakeText(L"Оперативная память: 32 GB", 14, Rgb(190,190,190)));
        details.Children().Append(MakeText(L"Экран: 1920 × 1080 • 180 Hz", 14, Rgb(190,190,190)));
        page.Children().Append(MakeCard(details));

        StackPanel status;
        status.Spacing(8);
        status.Children().Append(MakeText(L"СОСТОЯНИЕ РАЗРАБОТКИ", 11, Rgb(136,136,136), true));
        status.Children().Append(MakeText(L"Навигация подключена • системный мониторинг Windows API • файловый обзор", 13, Rgb(190,190,190)));
        page.Children().Append(MakeCard(status));
        contentHost_.Content(page);
    }

    void MainWindow::ShowTaskManager()
    {
        auto page = MakePage(L"Диспетчер задач", L"Системные показатели и процессы Windows.");
        Grid metrics;
        metrics.ColumnSpacing(12);
        metrics.ColumnDefinitions().Append(ColumnDefinition());
        metrics.ColumnDefinitions().Append(ColumnDefinition());

        StackPanel cpu;
        cpu.Spacing(8);
        cpu.Children().Append(MakeText(L"ЗАГРУЗКА CPU", 11, Rgb(136,136,136), true));
        cpuValue_ = MakeText(L"Сбор данных…", 25, Rgb(255,255,255), true);
        cpu.Children().Append(cpuValue_);
        metrics.Children().Append(MakeCard(cpu));

        StackPanel memory;
        memory.Spacing(8);
        memory.Children().Append(MakeText(L"ИСПОЛЬЗОВАНИЕ RAM", 11, Rgb(136,136,136), true));
        memoryValue_ = MakeText(L"Сбор данных…", 25, Rgb(255,255,255), true);
        memory.Children().Append(memoryValue_);
        auto memoryCard = MakeCard(memory);
        Grid::SetColumn(memoryCard, 1);
        metrics.Children().Append(memoryCard);
        page.Children().Append(metrics);

        StackPanel processPanel;
        processPanel.Spacing(10);
        processPanel.Children().Append(MakeText(L"Процессы", 18, Rgb(255,255,255), true));
        processList_ = ListView();
        processList_.SelectionMode(ListViewSelectionMode::Single);
        processList_.MaxHeight(420);
        processPanel.Children().Append(processList_);

        Button refresh;
        refresh.Content(box_value(L"Обновить показатели и список"));
        refresh.HorizontalAlignment(HorizontalAlignment::Left);
        refresh.Background(Brush(36,36,36));
        refresh.Foreground(Brush(245,245,245));
        refresh.CornerRadius(CornerRadius{ 8,8,8,8 });
        refresh.Padding(Thickness{ 16,10,16,10 });
        refresh.Click([this](IInspectable const&, RoutedEventArgs const&) { RefreshTaskManager(); });
        processPanel.Children().Append(refresh);
        processPanel.Children().Append(MakeText(L"Завершение процессов добавлю с подтверждением в следующем этапе; системные процессы не должны закрываться случайно.", 12, Rgb(135,135,135)));
        page.Children().Append(MakeCard(processPanel));
        contentHost_.Content(page);
        RefreshTaskManager();
    }

    void MainWindow::RefreshTaskManager()
    {
        if (!cpuValue_ || !memoryValue_ || !processList_) return;
        const double cpu = ReadCpuUsage();
        const auto memory = ReadMemory();

        std::wostringstream cpuText;
        if (cpu < 0) cpuText << L"Недоступно";
        else cpuText << std::fixed << std::setprecision(1) << cpu << L"%";
        cpuValue_.Text(cpuText.str());

        std::wostringstream memoryText;
        memoryText << memory.percent << L"%  •  " << FormatBytes(memory.used) << L" / " << FormatBytes(memory.total);
        memoryValue_.Text(memoryText.str());

        processList_.Items().Clear();
        processIds_.clear();
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            processList_.Items().Append(box_value(L"Не удалось получить список процессов."));
            return;
        }

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        if (Process32FirstW(snapshot, &entry)) {
            do {
                ULONGLONG workingSet = 0;
                HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
                if (process) {
                    PROCESS_MEMORY_COUNTERS_EX counters{};
                    if (GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)))
                        workingSet = counters.WorkingSetSize;
                    CloseHandle(process);
                }
                std::wostringstream line;
                line << entry.szExeFile << L"    PID " << entry.th32ProcessID << L"    " << FormatBytes(workingSet);
                processList_.Items().Append(box_value(hstring(line.str())));
                processIds_.push_back(entry.th32ProcessID);
            } while (Process32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }

    void MainWindow::ShowSettings()
    {
        auto page = MakePage(L"Настройки", L"Настройки приложения и быстрый доступ к параметрам Windows.");
        StackPanel appearance;
        appearance.Spacing(10);
        appearance.Children().Append(MakeText(L"Оформление AMOLED", 18, Rgb(255,255,255), true));
        appearance.Children().Append(MakeText(L"Фон #050505 • панели #0B0B0B • карточки #141414 • текст #F0F0F0", 13, Rgb(180,180,180)));
        appearance.Children().Append(MakeText(L"Профиль: Balanced — сохраняем читаемость и плавность интерфейса.", 13, Rgb(180,180,180)));
        page.Children().Append(MakeCard(appearance));

        StackPanel links;
        links.Spacing(10);
        links.Children().Append(MakeText(L"Параметры Windows", 18, Rgb(255,255,255), true));
        auto addLink = [&links](hstring const& caption, wchar_t const* uri) {
            Button button;
            button.Content(box_value(caption));
            button.HorizontalAlignment(HorizontalAlignment::Left);
            button.Background(Brush(36,36,36));
            button.Foreground(Brush(245,245,245));
            button.CornerRadius(CornerRadius{ 8,8,8,8 });
            button.Padding(Thickness{ 16,10,16,10 });
            button.Click([uri](IInspectable const&, RoutedEventArgs const&) { ShellExecuteW(nullptr, L"open", uri, nullptr, nullptr, SW_SHOWNORMAL); });
            links.Children().Append(button);
        };
        addLink(L"Открыть параметры дисплея", L"ms-settings:display");
        addLink(L"Открыть персонализацию", L"ms-settings:personalization");
        addLink(L"Открыть специальные возможности", L"ms-settings:easeofaccess");
        page.Children().Append(MakeCard(links));
        contentHost_.Content(page);
    }

    void MainWindow::ShowExplorer()
    {
        auto page = MakePage(L"Проводник", L"Обзор доступных томов и свободного места. Пока режим только для просмотра.");
        StackPanel drives;
        drives.Spacing(10);
        drives.Children().Append(MakeText(L"Диски", 18, Rgb(255,255,255), true));

        const DWORD mask = GetLogicalDrives();
        if (mask == 0) {
            drives.Children().Append(MakeText(L"Не удалось получить список дисков.", 13, Rgb(210,120,120)));
        } else {
            for (wchar_t letter = L'A'; letter <= L'Z'; ++letter) {
                if ((mask & (1u << (letter - L'A'))) == 0) continue;
                std::wstring root{ letter, L':', L'\\', L'\0' };
                ULARGE_INTEGER available{}, total{}, free{};
                std::wostringstream line;
                line << letter << L":\\";
                if (GetDiskFreeSpaceExW(root.c_str(), &available, &total, &free))
                    line << L"    " << FormatBytes(available.QuadPart) << L" свободно из " << FormatBytes(total.QuadPart);
                else
                    line << L"    сведения о месте недоступны";
                drives.Children().Append(MakeCard(MakeText(line.str(), 14, Rgb(210,210,210))));
            }
        }

        page.Children().Append(MakeCard(drives));
        StackPanel note;
        note.Spacing(8);
        note.Children().Append(MakeText(L"Безопасность", 17, Rgb(255,255,255), true));
        note.Children().Append(MakeText(L"На этом этапе проводник не изменяет файлы. Навигацию по папкам, копирование, перемещение и удаление подключим после базового просмотра и проверок подтверждения.", 13, Rgb(155,155,155)));
        page.Children().Append(MakeCard(note));
        contentHost_.Content(page);
    }
}
