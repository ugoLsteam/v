
#include <iostream>
#include <string>

int main()
{
    const std::string appName = "AMOLED Windows Suite";

    std::cout << "==============================\n";
    std::cout << "  " << appName << "\n";
    std::cout << "==============================\n\n";

    std::cout << "Build: Development\n";
    std::cout << "Architecture: x64\n";
    std::cout << "Language standard: C++20\n\n";

    std::cout << "Core initialized successfully!\n";

    std::cin.get();
    return 0;
}
