#pragma once
#include "MainWindow.g.h"
#include <vector>
#include <string>
#include <filesystem>
#include <windows.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.h>

namespace winrt::AMOLED_WindowsSuite::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        void Navigate(winrt::hstring const& page);
        void ShowHome();
        void ShowTaskManager();
        void ShowSettings();
        void ShowExplorer();
        void RefreshTaskManager();
        winrt::fire_and_forget ShowNoticeAsync(winrt::hstring title, winrt::hstring message);
        winrt::fire_and_forget OnTerminateClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void LoadDirectory(std::filesystem::path const& path);
        void OpenSelectedEntry();

        void OnHomeClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnTasksClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSettingsClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnExplorerClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnExplorerOpenClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnExplorerUpClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnExplorerRefreshClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        Microsoft::UI::Xaml::Controls::ContentControl contentHost_{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBlock cpuValue_{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBlock memoryValue_{ nullptr };
        Microsoft::UI::Xaml::Controls::ListView processList_{ nullptr };
        std::vector<DWORD> processIds_;
        std::vector<std::wstring> processNames_;
        std::vector<ULONGLONG> processCreationTimes_;
        std::vector<std::filesystem::path> explorerEntries_;
        std::filesystem::path currentDirectory_;
        Microsoft::UI::Xaml::Controls::ListView fileList_{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBox pathInput_{ nullptr };
        Microsoft::UI::Dispatching::DispatcherQueueTimer refreshTimer_{ nullptr };
        winrt::hstring currentPage_{ L"home" };
    };
}

namespace winrt::AMOLED_WindowsSuite::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
