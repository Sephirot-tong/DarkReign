#include "platform/audio_backend.h"
#include "platform/dk_platform.h"
#include "core/dk_data.h"
#include "editor/me.h"
#include "menus/mm_instant_poll.h"
#include "platform/sdl_video_options.h"
#include "core/tactics.h"
#include "net/net_compat.h"

#include <SDL.h>

#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#include "core/debug.h"
#include "core/tlog.h"

namespace dk {

void standalone_startup_stage(const char* stage) {
    if (!GetEnvironmentVariableA("DARKREIGN_NATIVE_TRACE_STARTUP", nullptr, 0)) return;
    std::FILE* log{};
    if (fopen_s(&log, "native-startup.log", "a") == 0) {
        std::fprintf(log, "%s\n", stage);
        std::fclose(log);
    }
}

} // namespace dk

namespace {

LONG CALLBACK record_startup_fault(EXCEPTION_POINTERS* exception) {
    const auto code = exception->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_INT_DIVIDE_BY_ZERO) return EXCEPTION_CONTINUE_SEARCH;
    std::FILE* log{};
    if (fopen_s(&log, "native-startup.log", "a") == 0) {
        std::fprintf(log, "fault %08lX instruction=%p executable base=%p\n", code,
                     exception->ExceptionRecord->ExceptionAddress,
                     static_cast<void*>(GetModuleHandleW(nullptr)));
        std::fclose(log);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show) {
    std::string data_error;
    if (!dk::original_data::LoadFromExecutable("dkreign.exe", data_error)) {
        const auto message = "Copy the original dkreign.exe from an unmodified English GOG installation "
                             "into the game directory.\n\n" + data_error;
        dk::standalone_startup_stage(message.c_str());
        MessageBoxA(nullptr, message.c_str(), "Dark Reign", MB_OK | MB_ICONERROR);
        return 1;
    }
    dk::net_compat::Initialize();
    dk::original_data::RefreshGraphRuntimeData();
    dk::original_data::RefreshShellRuntimeData();
    dk::Debug_InstallUnhandledCrashLogger(dk::tlog_append_crash_summary);
    SDL_SetMainReady();
    dk::audio::set_asset_root(std::filesystem::current_path());
    std::string legacy_command(command);
    dk::sdl_video::Config video_config{};
    const auto video_options = dk::sdl_video::ConsumeOptions(legacy_command, video_config);
    if (video_options == dk::sdl_video::OptionsResult::RetiredSoftwareRenderer) {
        constexpr auto error = "Remove --software-renderer; desktop OpenGL 2.1 or later is required";
        dk::standalone_startup_stage(error);
        MessageBoxA(nullptr, error, "Dark Reign", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (video_options == dk::sdl_video::OptionsResult::Configured) {
        dk::sdl_video::SetConfig(video_config);
        dk::standalone_startup_stage("SDL2 display options configured");
    }
    const auto observer = AddVectoredExceptionHandler(1, record_startup_fault);
    dk::me::InitializeEditorSingleton();
    dk::mm_instant::InitializeChatWaitEvents();
    const auto result = dk::Tactics_WinMain(instance, previous, legacy_command.data(), show);
    dk::mm_instant::DestroyChatWaitEvents();
    SDL_Quit();
    if (observer) RemoveVectoredExceptionHandler(observer);
    return result;
}
#else
#include <cstdlib>
#ifdef __APPLE__
#include "render/video.h"
#include <SDL_opengl.h>
#include <filesystem>
#include <string_view>
#include <vector>

namespace {
int video_test() {
    using namespace dk;
    Video_SetMouseCapture(false);
    const auto window = Video_CreateWindow(nullptr, nullptr, "Dark Reign - Video Test", 0);
    const struct Cleanup {
        ~Cleanup() { dk::Video_DestroyWindow(); SDL_Quit(); }
    } cleanup;
    if (!window || !Video_Init(window, 640, 480, 8, 1)) return 1;

    constexpr PALETTEENTRY bars[] = {
        {255,255,255,0}, {255,255,0,0}, {0,255,255,0}, {0,255,0,0},
        {255,0,255,0}, {255,0,0,0}, {0,0,255,0}, {0,0,0,0}
    };
    if (Video_SetPalette(bars, 0, 8) || Video_LockOffScreen()) return 1;
    auto* pixels = Video_OffScreenPtr();
    const int pitch = Video_OffScreenPitch();
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x)
            pixels[y * pitch + x] = static_cast<std::uint8_t>(x / 80);
    if (Video_UnlockOffScreen() || Video_BlitOffScreen() || Video_FlipPages()) return 1;

    // Verify the engine uploaded the converted palette to the actual GL texture.
    GLint width{}, height{};
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    if (width != 640 || height != 480) return 1;
    std::vector<std::uint32_t> texture(width * height);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, texture.data());
    if (glGetError() != GL_NO_ERROR) return 1;
    for (int i = 0; i < 8; ++i) {
        const auto& c = bars[i];
        if (texture[i * 80 + 40] != Video_PackPaletteEntry(c.peRed, c.peGreen, c.peBlue, 5)) {
            std::fprintf(stderr, "Video test failed at color bar %d.\n", i);
            return 1;
        }
    }
    const auto start = SDL_GetTicks();
    while (SDL_GetTicks() - start < 1500 && Video_PumpEvents(false, nullptr)) {
        Video_ServicePendingPresent();
        SDL_Delay(10);
    }
    if (Video_StartupPresentFailed()) return 1;
    std::puts("Video test passed: 640x480 indexed framebuffer, desktop OpenGL.");
    return 0;
}

bool select_runtime_directory() {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::is_regular_file("gamedata/dkreign.exe", ec)) return true;
    char* base = SDL_GetBasePath();
    if (!base) {
        std::fprintf(stderr, "SDL_GetBasePath: %s\n", SDL_GetError());
        return false;
    }
    const fs::path directory(base);
    SDL_free(base);
    if (!fs::is_regular_file(directory / "gamedata/dkreign.exe", ec)) {
        std::fprintf(stderr, "Missing English GOG v1.4 game data in %s. "
            "See the macOS section of README.md for import instructions.\n",
            (directory / "gamedata").c_str());
        return false;
    }
    fs::current_path(directory, ec);
    if (ec) std::fprintf(stderr, "Cannot enter %s: %s\n", directory.c_str(), ec.message().c_str());
    return !ec;
}
} // namespace
#endif

namespace dk {

void standalone_startup_stage(const char* stage) {
    if (!std::getenv("DARKREIGN_NATIVE_TRACE_STARTUP")) return;
    if (auto* log = std::fopen("native-startup.log", "a")) {
        std::fprintf(log, "%s\n", stage);
        std::fclose(log);
    }
}

} // namespace dk

int main(int argc, char** argv) {
    SDL_SetMainReady();
#ifdef __APPLE__
    if (argc == 2 && std::string_view(argv[1]) == "--video-test") return video_test();
    if (!select_runtime_directory()) return 1;
#endif
    if (!dk::posix::InstallCrashHandler()) {
        std::fputs("Could not install the fatal signal handler.\n", stderr);
        return 1;
    }
    dk::posix::ConfigureRoots("gamedata", "conf", "save");
    if (!dk::posix::SeedUserConfig()) {
        std::fputs("Could not initialize conf/ and save/ from gamedata/.\n", stderr);
        return 1;
    }
    std::string error;
    const auto input = dk::posix::ResolveAssetPath("gamedata/dkreign.exe", false);
    if (!dk::original_data::LoadFromExecutable(input.c_str(), error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    dk::net_compat::Initialize();
    dk::original_data::RefreshGraphRuntimeData();
    dk::original_data::RefreshShellRuntimeData();
    dk::audio::set_asset_root(std::filesystem::current_path() / "gamedata");
    std::string legacy_command;
    for (int i = 1; i < argc; ++i) {
        if (i > 1) legacy_command += ' ';
        legacy_command += argv[i];
    }
    dk::sdl_video::Config video_config{};
#ifdef DARKREIGN_PORTMASTER
    video_config.fullscreen = true;
#endif
    if (dk::sdl_video::ConsumeOptions(legacy_command, video_config) ==
        dk::sdl_video::OptionsResult::RetiredSoftwareRenderer) {
#ifdef DARKREIGN_PORTMASTER
        std::fputs("Remove --software-renderer; PortMaster requires OpenGL ES 2.0.\n", stderr);
#elif defined(__APPLE__)
        std::fputs("Remove --software-renderer; desktop OpenGL 2.1 is required.\n", stderr);
#else
        std::fputs("Remove --software-renderer; OpenGL ES 2.0 is required.\n", stderr);
#endif
        SDL_Quit();
        return 1;
    }
    dk::sdl_video::SetConfig(video_config);
    dk::me::InitializeEditorSingleton();
    dk::mm_instant::InitializeChatWaitEvents();
    const auto result = dk::Tactics_WinMain(nullptr, nullptr, legacy_command.data(), 0);
    dk::mm_instant::DestroyChatWaitEvents();
    SDL_Quit();
    return result;
}
#endif
