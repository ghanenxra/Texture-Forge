#include "app/Application.hpp"
#include "core/Log.hpp"

#include <Windows.h>
#include <shellapi.h>

#include <string>
#include <vector>

namespace {

std::vector<std::string> get_utf8_args() {
    int argc = 0;
    LPWSTR* argv_w = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    std::vector<std::string> out;
    if (!argv_w) {
        return out;
    }
    for (int i = 1; i < argc; ++i) {
        const int needed = ::WideCharToMultiByte(CP_UTF8, 0, argv_w[i], -1, nullptr, 0, nullptr, nullptr);
        if (needed > 1) {
            std::string s(static_cast<std::size_t>(needed - 1), '\0');
            ::WideCharToMultiByte(CP_UTF8, 0, argv_w[i], -1, s.data(), needed, nullptr, nullptr);
            out.push_back(std::move(s));
        }
    }
    ::LocalFree(argv_w);
    return out;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const auto args = get_utf8_args();
    const auto opts = tf::app::parse_launch_options(args);
    auto res = tf::app::Application::run(opts);
    if (!res) {
        tf::core::log_error(res.error().message);
        ::MessageBoxA(nullptr, res.error().message.c_str(), "TextureForge Fatal Error", MB_ICONERROR | MB_OK);
        return 1;
    }
    return res.value();
}
