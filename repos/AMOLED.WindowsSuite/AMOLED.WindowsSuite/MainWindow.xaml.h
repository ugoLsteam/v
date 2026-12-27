#pragma once
#include "MainWindow.g.h"
#include <vector>
#include <windows.h>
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

        void OnHomeClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnTasksClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSettingsClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnExplorerClick(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        Microsoft::UI::Xaml::Controls::ContentControl contentHost_{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBlock cpuValue_{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBlock memoryValue_{ nullptr };
        Microsoft::UI::Xaml::Controls::ListView processList_{ nullptr };
        std::vector<DWORD> processIds_;
        winrt::hstring currentPage_{ L"home" };
    };
}

namespace winrt::AMOLED_WindowsSuite::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
