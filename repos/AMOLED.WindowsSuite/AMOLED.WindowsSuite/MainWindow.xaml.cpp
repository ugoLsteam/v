#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <dxgi1_2.h>
#include <shellapi.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <filesystem>
#include <system_error>
#include <iterator>

#pragma comment(lib, "Psapi.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "Shell32.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::UI;

namespace
{
    Color Rgb(BYTE r, BYTE g, BYTE b) { return Color{ 255, r, g, b }; }

    SolidColorBrush MakeBrush(BYTE r, BYTE g, BYTE b)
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
        card.Background(MakeBrush(17, 17, 17));
        card.BorderBrush(MakeBrush(37, 37, 37));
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

    struct GpuInfo { std::wstring name{ L"Не удалось определить адаптер" }; ULONGLONG dedicatedMemory{}; };
    GpuInfo ReadGpuInfo()
    {
        GpuInfo result;
        IDXGIFactory1* factory = nullptr;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return result;

        ULONGLONG largestMemory = 0;
        for (UINT index = 0;; ++index) {
            IDXGIAdapter1* adapter = nullptr;
            const HRESULT enumResult = factory->EnumAdapters1(index, &adapter);
            if (enumResult == DXGI_ERROR_NOT_FOUND) break;
            if (FAILED(enumResult) || !adapter) continue;

            DXGI_ADAPTER_DESC1 description{};
            if (SUCCEEDED(adapter->GetDesc1(&description)) &&
                (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 &&
                description.DedicatedVideoMemory >= largestMemory) {
                largestMemory = description.DedicatedVideoMemory;
                result.name = description.Description;
                result.dedicatedMemory = description.DedicatedVideoMemory;
            }
            adapter->Release();
        }
        factory->Release();
        return result;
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

        refreshTimer_ = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
        refreshTimer_.Interval(Windows::Foundation::TimeSpan{ 20'000'000 });
        refreshTimer_.IsRepeating(true);
        auto weakThis = get_weak();
        refreshTimer_.Tick([weakThis](auto&&, auto&&) {
            if (auto self = weakThis.get()) {
                if (self->currentPage_ == L"tasks") self->RefreshTaskManager();
            }
        });
        refreshTimer_.Start();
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
        const auto gpu = ReadGpuInfo();
        const auto memory = ReadMemory();
        std::wstring gpuLabel = L"Видеокарта: " + gpu.name;
        if (gpu.dedicatedMemory) gpuLabel += L" • " + FormatBytes(gpu.dedicatedMemory) + L" выделенной памяти";
        details.Children().Append(MakeText(hstring(gpuLabel), 14, Rgb(190,190,190)));
        details.Children().Append(MakeText(hstring(L"Оперативная память: " + FormatBytes(memory.total)), 14, Rgb(190,190,190)));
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
        refresh.Background(MakeBrush(36,36,36));
        refresh.Foreground(MakeBrush(245,245,245));
        refresh.CornerRadius(CornerRadius{ 8,8,8,8 });
        refresh.Padding(Thickness{ 16,10,16,10 });
        refresh.Click([this](IInspectable const&, RoutedEventArgs const&) { RefreshTaskManager(); });
        processPanel.Children().Append(refresh);

        Button terminate;
        terminate.Content(box_value(L"Завершить выбранный процесс"));
        terminate.HorizontalAlignment(HorizontalAlignment::Left);
        terminate.Background(MakeBrush(75, 29, 29));
        terminate.Foreground(MakeBrush(255, 235, 235));
        terminate.CornerRadius(CornerRadius{ 8,8,8,8 });
        terminate.Padding(Thickness{ 16,10,16,10 });
        terminate.Click({ this, &MainWindow::OnTerminateClick });
        processPanel.Children().Append(terminate);
        processPanel.Children().Append(MakeText(L"Системные процессы и сам AMOLED.WindowsSuite защищены от завершения через эту кнопку. Для остальных процессов будет показано подтверждение.", 12, Rgb(135,135,135)));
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

        DWORD previouslySelectedPid = 0;
        const auto previousIndex = processList_.SelectedIndex();
        if (previousIndex >= 0 && static_cast<size_t>(previousIndex) < processIds_.size())
            previouslySelectedPid = processIds_[static_cast<size_t>(previousIndex)];

        processList_.Items().Clear();
        processIds_.clear();
        processNames_.clear();
        processCreationTimes_.clear();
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
                ULONGLONG creationTime = 0;
                HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
                if (process) {
                    PROCESS_MEMORY_COUNTERS_EX counters{};
                    if (GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)))
                        workingSet = counters.WorkingSetSize;

                    FILETIME created{}, exited{}, kernel{}, user{};
                    if (GetProcessTimes(process, &created, &exited, &kernel, &user))
                        creationTime = FileTimeValue(created);

                    CloseHandle(process);
                }
                std::wostringstream line;
                line << entry.szExeFile << L"    PID " << entry.th32ProcessID << L"    " << FormatBytes(workingSet);
                processList_.Items().Append(box_value(hstring(line.str())));
                processIds_.push_back(entry.th32ProcessID);
                processNames_.emplace_back(entry.szExeFile);
                processCreationTimes_.push_back(creationTime);
            } while (Process32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);

        if (previouslySelectedPid != 0) {
            const auto selected = std::find(processIds_.begin(), processIds_.end(), previouslySelectedPid);
            if (selected != processIds_.end())
                processList_.SelectedIndex(static_cast<int32_t>(std::distance(processIds_.begin(), selected)));
        }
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
            button.Background(MakeBrush(36,36,36));
            button.Foreground(MakeBrush(245,245,245));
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
        auto page = MakePage(L"Проводник", L"Просмотр дисков, переход по папкам и открытие файлов.");
        StackPanel browser;
        browser.Spacing(12);

        StackPanel toolbar;
        toolbar.Orientation(Orientation::Horizontal);
        toolbar.Spacing(8);
        pathInput_ = TextBox();
        pathInput_.Width(520);
        pathInput_.PlaceholderText(L"Путь к папке, например C:\\");
        toolbar.Children().Append(pathInput_);

        auto makeButton = [](hstring const& label, auto handler) {
            Button button;
            button.Content(box_value(label));
            button.Background(MakeBrush(36,36,36));
            button.Foreground(MakeBrush(245,245,245));
            button.CornerRadius(CornerRadius{ 8,8,8,8 });
            button.Padding(Thickness{ 12,8,12,8 });
            button.Click(handler);
            return button;
        };
        toolbar.Children().Append(makeButton(L"Перейти", [this](IInspectable const&, RoutedEventArgs const&) {
            LoadDirectory(std::filesystem::path(pathInput_.Text().c_str()));
        }));
        toolbar.Children().Append(makeButton(L"Вверх", [this](IInspectable const& sender, RoutedEventArgs const& args) { OnExplorerUpClick(sender, args); }));
        toolbar.Children().Append(makeButton(L"Обновить", [this](IInspectable const& sender, RoutedEventArgs const& args) { OnExplorerRefreshClick(sender, args); }));
        browser.Children().Append(toolbar);

        fileList_ = ListView();
        fileList_.MinHeight(360);
        fileList_.MaxHeight(560);
        fileList_.SelectionMode(ListViewSelectionMode::Single);
        browser.Children().Append(fileList_);

        browser.Children().Append(makeButton(L"Открыть выбранное", [this](IInspectable const& sender, RoutedEventArgs const& args) { OnExplorerOpenClick(sender, args); }));
        browser.Children().Append(MakeText(L"Файлы открываются стандартным приложением Windows. Удаление и перемещение пока отключены, чтобы исключить случайную потерю данных.", 12, Rgb(145,145,145)));
        page.Children().Append(MakeCard(browser));
        contentHost_.Content(page);

        if (currentDirectory_.empty()) {
            std::error_code pathError;
            currentDirectory_ = std::filesystem::current_path(pathError);
            if (pathError) currentDirectory_ = L"C:\\";
        }
        LoadDirectory(currentDirectory_);
    }

    void MainWindow::OnExplorerOpenClick(IInspectable const&, RoutedEventArgs const&) { OpenSelectedEntry(); }
    void MainWindow::OnExplorerUpClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (!currentDirectory_.empty() && currentDirectory_.has_parent_path())
            LoadDirectory(currentDirectory_.parent_path());
    }
    void MainWindow::OnExplorerRefreshClick(IInspectable const&, RoutedEventArgs const&) { LoadDirectory(currentDirectory_); }

    void MainWindow::LoadDirectory(std::filesystem::path const& path)
    {
        if (!fileList_ || path.empty()) return;
        std::error_code ec;
        auto absolute = std::filesystem::weakly_canonical(path, ec);
        if (ec || !std::filesystem::exists(absolute, ec) || !std::filesystem::is_directory(absolute, ec)) {
            fileList_.Items().Clear();
            fileList_.Items().Append(box_value(L"Папка не найдена или доступ запрещён."));
            return;
        }

        currentDirectory_ = absolute;
        pathInput_.Text(hstring(currentDirectory_.wstring()));
        fileList_.Items().Clear();
        explorerEntries_.clear();

        std::vector<std::filesystem::directory_entry> entries;
        for (std::filesystem::directory_iterator it(currentDirectory_, std::filesystem::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            entries.push_back(*it);
        }
        std::sort(entries.begin(), entries.end(), [](auto const& a, auto const& b) {
            std::error_code ea, eb;
            const bool da = a.is_directory(ea), db = b.is_directory(eb);
            if (da != db) return da > db;
            return a.path().filename().wstring() < b.path().filename().wstring();
        });

        for (auto const& entry : entries) {
            std::error_code itemError;
            const bool directory = entry.is_directory(itemError);
            std::wstring label = directory ? L"[ПАПКА]  " : L"[ФАЙЛ]    ";
            label += entry.path().filename().wstring();
            if (!directory) {
                const auto size = entry.file_size(itemError);
                if (!itemError) label += L"    " + FormatBytes(size);
            }
            fileList_.Items().Append(box_value(hstring(label)));
            explorerEntries_.push_back(entry.path());
        }
        if (ec) fileList_.Items().Append(box_value(L"Часть содержимого недоступна из-за ограничений доступа."));
    }

    void MainWindow::OpenSelectedEntry()
    {
        const auto index = fileList_.SelectedIndex();
        if (index < 0 || static_cast<size_t>(index) >= explorerEntries_.size()) return;
        const auto selected = explorerEntries_[static_cast<size_t>(index)];
        std::error_code ec;
        if (std::filesystem::is_directory(selected, ec)) {
            LoadDirectory(selected);
            return;
        }
        ShellExecuteW(nullptr, L"open", selected.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    winrt::fire_and_forget MainWindow::ShowNoticeAsync(hstring title, hstring message)
    {
        auto lifetime = get_strong();
        ContentDialog notice;
        notice.XamlRoot(contentHost_.XamlRoot());
        notice.Title(box_value(title));
        notice.Content(box_value(message));
        notice.CloseButtonText(L"Понятно");
        co_await notice.ShowAsync();
    }

    winrt::fire_and_forget MainWindow::OnTerminateClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto lifetime = get_strong();
        const auto index = processList_.SelectedIndex();
        if (index < 0 ||
            static_cast<size_t>(index) >= processIds_.size() ||
            static_cast<size_t>(index) >= processNames_.size() ||
            static_cast<size_t>(index) >= processCreationTimes_.size()) {
            co_return;
        }

        const size_t selectedIndex = static_cast<size_t>(index);
        const DWORD pid = processIds_[selectedIndex];
        const std::wstring processName = processNames_[selectedIndex];
        const ULONGLONG selectedCreationTime = processCreationTimes_[selectedIndex];

        const wchar_t* protectedNames[] = {
            L"system", L"registry", L"smss.exe", L"csrss.exe", L"wininit.exe",
            L"services.exe", L"lsass.exe", L"winlogon.exe", L"svchost.exe",
            L"fontdrvhost.exe", L"dwm.exe", L"lsm.exe"
        };
        const bool protectedProcess = std::any_of(std::begin(protectedNames), std::end(protectedNames),
            [&processName](wchar_t const* name) { return _wcsicmp(processName.c_str(), name) == 0; });

        if (pid <= 4 || pid == GetCurrentProcessId() || protectedProcess) {
            ShowNoticeAsync(L"Операция запрещена",
                L"Системные процессы и само приложение нельзя завершить через этот интерфейс.");
            co_return;
        }

        if (selectedCreationTime == 0) {
            ShowNoticeAsync(L"Нельзя безопасно завершить процесс",
                L"Не удалось получить время создания процесса. Обнови список и попробуй снова.");
            co_return;
        }

        HANDLE process = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
            FALSE, pid);
        if (!process) {
            ShowNoticeAsync(L"Не удалось открыть процесс",
                L"Windows отказала в доступе. Возможно, нужны права администратора или процесс уже завершился.");
            co_return;
        }

        FILETIME created{}, exited{}, kernel{}, user{};
        if (!GetProcessTimes(process, &created, &exited, &kernel, &user) ||
            FileTimeValue(created) != selectedCreationTime) {
            CloseHandle(process);
            ShowNoticeAsync(L"Список процессов устарел",
                L"Этот PID уже не соответствует выбранному процессу. Обнови список и выбери процесс заново.");
            co_return;
        }

        BOOL critical = FALSE;
        if (!IsProcessCritical(process, &critical) || critical) {
            CloseHandle(process);
            ShowNoticeAsync(L"Операция запрещена",
                L"Windows считает этот процесс критическим либо не удалось проверить его критический статус.");
            co_return;
        }

        if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT) {
            CloseHandle(process);
            ShowNoticeAsync(L"Процесс уже завершён",
                L"Выбранный процесс больше не работает. Обнови список процессов.");
            co_return;
        }

        ContentDialog dialog;
        dialog.XamlRoot(contentHost_.XamlRoot());
        dialog.Title(box_value(L"Завершить процесс?"));
        std::wostringstream message;
        message << processName << L"\nPID: " << pid
                << L"\nЭто может привести к потере несохранённых данных.";
        dialog.Content(box_value(hstring(message.str())));
        dialog.PrimaryButtonText(L"Завершить");
        dialog.CloseButtonText(L"Отмена");
        dialog.DefaultButton(ContentDialogButton::Close);

        const auto result = co_await dialog.ShowAsync();
        if (result != ContentDialogResult::Primary) {
            CloseHandle(process);
            co_return;
        }

        if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT) {
            CloseHandle(process);
            ShowNoticeAsync(L"Процесс уже завершён",
                L"Пока было открыто подтверждение, процесс завершился самостоятельно.");
            RefreshTaskManager();
            co_return;
        }

        const BOOL terminated = TerminateProcess(process, 1);
        const DWORD terminationError = terminated ? ERROR_SUCCESS : GetLastError();
        CloseHandle(process);

        if (!terminated) {
            std::wostringstream errorMessage;
            errorMessage << L"Windows не смогла завершить процесс. Код ошибки: " << terminationError;
            ShowNoticeAsync(L"Ошибка завершения", hstring(errorMessage.str()));
            co_return;
        }

        RefreshTaskManager();
    }
}
