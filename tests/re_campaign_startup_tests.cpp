// Exercise the desktop engine with disposable preferences and real campaign data.
#include "re_test_original_data.h"
#include "core/dk_globals.h"
#include "core/mlstring.h"
#include "core/tactics.h"
#include "editor/me.h"
#include "menus/mm_instant_poll.h"
#include "net/net_compat.h"
#include "platform/audio_backend.h"
#include "ui/shell.h"
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace {
using namespace dk;
namespace fs = std::filesystem;
std::string_view mission;
bool initialized{}, finished{};
bool enhanced{}, gpu_frame{};

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::abort(); } } while (false)

Uint32 quit_after_frames(Uint32, void*) {
    SDL_Event event{};
    event.type = SDL_QUIT;
    SDL_PushEvent(&event);
    return 0;
}

void check_label(const char* key) {
    const auto* value = MLString_KeyLookupPtrDef(key, 1, nullptr);
    CHECK(value && *value);
    std::printf("%s = %s\n", key, value);
}
} // namespace

namespace dk {
void standalone_startup_stage(const char* name) {
    const std::string_view stage(name);
    std::puts(name);
    const bool menu = mission == "menu" || mission == "menu-original";
    const bool expansion = mission == "menu" || mission.starts_with("sh") || mission.starts_with("fgx");
    if (stage == "Enhanced Visuals: GPU gameplay frame presented") {
        gpu_frame = true;
    } else if (stage == "Tactics_ScreenUpdate") {
        CHECK(enhanced_visuals == enhanced);
        CHECK(Tactics_ExpansionInstalled());
        CHECK(Tactics_ExpansionEditionSelected() == expansion);
        check_label("SS_START_NEW_GAME");
        check_label("SS_EXPANSION_PACK");
        check_label("SS_ADDON_CREDITS");
        if (menu) {
            shellNextMainMenu();
            return;
        }
        // Follow the campaign picker's selection without playing cinematics.
        g_single_player = 1;
        Tactics_SelectCampaignRules(expansion);
        shell_progress.scenario_mode = 235;
        if (expansion) {
            const int number = mission.back() - '0';
            shellScenarioSet(203 + number, mission.starts_with("sh") ? 221 : 222);
        } else if (mission.starts_with("t")) {
            shellScenarioSet(199 + (mission.back() - '0'), 219);
        } else {
            const int number = 10 * (mission[1] - '0') + (mission[2] - '0');
            shellScenarioSet(203 + number, mission.ends_with("i") ? 220 : 219);
        }
        CHECK(mission == scenario_paths.name);
        CHECK(shell_progress.scenario_title[0] && std::string_view(shell_progress.scenario_title) != "Undefined");
        if (expansion) {
            shellBriefingLoad(scenario_paths.name);
            const auto* briefing = shellBriefingFind(1);
            CHECK(briefing && *briefing);
        }
        std::printf("Mission title: %s\n", shell_progress.scenario_title);
        g_video_state = 2;
    } else if (stage == "MAIN MENU" && menu) {
        initialized = true;
        CHECK(SDL_AddTimer(1500, quit_after_frames, nullptr));
    } else if (stage == "Tactics_MainGameLoop: scenario initialized") {
        CHECK(mission == scenario_paths.name);
        CHECK(!!g_active_expansion_rules == expansion);
        for (unsigned i = 0; i < std::size(game_message_slots); ++i) {
            const bool extra = (i >= 71 && i <= 78) || i >= 97;
            CHECK(!!game_message_slots[i] == (expansion || !extra));
        }
        if (expansion) {
            check_label("MSG_FLAGMAP");
            check_label("MSG_CHANGESPEED");
        }
        initialized = true;
        CHECK(SDL_AddTimer(1200, quit_after_frames, nullptr));
    } else if (stage == "Tactics_Main: clean return") {
        std::printf("cycles=%u frames=%u\n", unsigned(g_timer_cycles), unsigned(display_cycle_count));
        CHECK(menu || (g_timer_cycles >= 5 && display_cycle_count >= 5));
        CHECK(menu || gpu_frame == enhanced);
        finished = true;
    }
}
} // namespace dk

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    mission = argv[1];
    std::setbuf(stdout, nullptr);
    SDL_SetMainReady();
    posix::ConfigureRoots("../gamedata", "conf", "save");
    CHECK(posix::SeedUserConfig());
    fs::copy_file("../gamedata/TACTICS.CFG", "conf/TACTICS.CFG", fs::copy_options::overwrite_existing);
    CHECK(WritePrivateProfileStringA("Gameplay", "RunInBackground", "1", "TACTICS.CFG"));
    CHECK(WritePrivateProfileStringA("Gameplay", "MouseCapture", "0", "TACTICS.CFG"));
    enhanced = std::getenv("DARKREIGN_TEST_ENHANCED") != nullptr;
    CHECK(WritePrivateProfileStringA("Display", "EnhancedVisuals", enhanced ? "1" : "0", "TACTICS.CFG"));
    const bool expansion = mission == "menu" || mission.starts_with("sh") || mission.starts_with("fgx");
    CHECK(WritePrivateProfileStringA("DarkReignRE", "Edition", expansion ? "Expansion" : "Original", "TACTICS.CFG"));
    CHECK(LoadTestOriginalData("../gamedata/dkreign.exe"));
    net_compat::Initialize();
    original_data::RefreshGraphRuntimeData();
    original_data::RefreshShellRuntimeData();
    audio::set_asset_root("gamedata");
    me::InitializeEditorSingleton();
    mm_instant::InitializeChatWaitEvents();
    char command[] = "";
    const auto result = Tactics_WinMain(nullptr, nullptr, command, 0);
    mm_instant::DestroyChatWaitEvents();
    SDL_Quit();
    CHECK(result == 0 && initialized && finished);
    if (!fs::exists("tactics.log")) return 0; // The logger opens the file on first diagnostic.
    std::ifstream log("tactics.log");
    CHECK(log);
    for (std::string line; std::getline(log, line);) {
        if (line.find("No ML!") != std::string::npos || line.find("Missing game message") != std::string::npos) {
            std::fprintf(stderr, "%s\n", line.c_str());
            return 1;
        }
    }
}
