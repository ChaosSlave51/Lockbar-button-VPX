// SPDX-License-Identifier: GPL-3.0-or-later
#include "Overlay.h"
#include "plugins/LoggingPlugin.h"
#include "plugins/ScriptablePlugin.h"
#include "plugins/VPXPlugin.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

// PinMAMEPlugin.h assigns resource 10 to the lamps exposed to VPinMAME scripts.
constexpr unsigned vpmLampGroup = 10;
constexpr auto bridgeId = "LockbarButton.ROMReader";
constexpr std::array<unsigned, 3> standardLampIds{4, 5, 6};
constexpr std::array<std::string_view, 27> knownFamilies{
    "bm66", "aero", "swars", "gotg", "dpool", "munsters", "bksor", "jpark",
    "ehoh", "stle", "stp", "tmnt", "aiq", "lz", "mando", "godzilla",
    "rush", "jb007", "jb60", "ff", "venom", "jaws", "jw", "uxm", "mtlr",
    "dnd", "kkong"
};

const MsgPluginAPI* messages = nullptr;
VPXPluginAPI* vpx = nullptr;
ScriptablePluginAPI* scripting = nullptr;
LoggingPluginAPI* logging = nullptr;
unsigned pluginId = 0;
unsigned gameStartId, gameEndId, frameId, stateChangedId, getStateId, getControllersId, controllersChangedId;

MSGPI_INT_VAL_SETTING(horizontal, "X", "Horizontal position (%)", "0 is the left edge of the playfield window", true, 0, 100, 94);
MSGPI_INT_VAL_SETTING(vertical, "Y", "Vertical position (%)", "0 is the top edge of the playfield window", true, 0, 100, 76);
MSGPI_INT_VAL_SETTING(size, "Size", "Diameter (%)", "Percentage of the shorter edge of the playfield window", true, 1, 30, 12);
MSGPI_BOOL_VAL_SETTING(preview, "Preview", "Preview position", "Show a sample light while positioning the indicator in a supported game", true, false);
MSGPI_BOOL_VAL_SETTING(trace, "Trace", "Log lamp transitions", "Log the first 16 RGB changes to the VPX log for troubleshooting", true, false);

struct Game {
    bool active = false;
    bool sourcesDirty = true;
    bool romDirty = true;
    bool sourcePresent = false;
    Clock::time_point nextFrame{};
    Clock::time_point nextRomAttempt{};
    std::string rom;
    std::array<const StateDef*, 3> lamps{};
    LampColor previous{};
    unsigned loggedChanges = 0;
    unsigned romAttempts = 0;
};
Game game;
Overlay overlay;

void Log(const std::string& message) {
    if (logging)
        logging->Log("LockbarButton", "LockbarButton", 0, LPI_LVL_INFO, message.c_str());
}

bool IsHomeEdition(std::string_view rom) {
    return (rom.starts_with("jpark_") || rom.starts_with("swars_")) && rom.ends_with('e');
}

bool IsKnownFamily(std::string_view rom) {
    return !IsHomeEdition(rom) &&
        std::find(knownFamilies.begin(), knownFamilies.end(), rom.substr(0, rom.find('_'))) != knownFamilies.end();
}

void RecordRom(std::string_view id) {
    const auto key = PinballPlugin::Controller::CtrlGetGameKey(id);
    std::string rom;
    for (unsigned char character : key) {
        if (!std::isalnum(character) && character != '_')
            return;
        rom.push_back(static_cast<char>(std::tolower(character)));
    }
    if (!rom.empty() && rom != game.rom) {
        game.rom = std::move(rom);
        game.sourcesDirty = true;
        Log("Running ROM " + game.rom);
    }
}

// Older VPMU releases expose ROMName to the table interpreter but do not
// announce the game ID on the controller bus. This bridge only reads the
// existing object after its live output sources have appeared.
int singleton;
void NoRef(void*, int, ScriptVariant*, ScriptVariant* result) {
    if (result)
        result->vUInt32 = 1;
}
void ReportRom(void*, int, ScriptVariant* args, ScriptVariant*) {
    if (game.active && args[0].vString.string)
        RecordRom(args[0].vString.string);
}
ScriptClassDef romReader{
    {"LockbarButtonRomReader"},
    []() -> void* { return &singleton; },
    3,
    {
        {{"AddRef"}, {"uint32"}, 0, {}, NoRef},
        {{"Release"}, {"uint32"}, 0, {}, NoRef},
        {{"ReportROM"}, {"void"}, 1, {{"string"}}, ReportRom},
    }
};

template<class Entry, class Query>
std::vector<Entry> ReadEntries(unsigned messageId) {
    std::vector<Entry> entries(12);
    Query query{static_cast<unsigned>(entries.size()), 0, entries.data()};
    messages->BroadcastMsg(pluginId, messageId, &query);
    if (query.count > entries.size()) {
        entries.resize(query.count);
        query = {static_cast<unsigned>(entries.size()), 0, entries.data()};
        messages->BroadcastMsg(pluginId, messageId, &query);
    }
    entries.resize(std::min(entries.size(), static_cast<std::size_t>(query.count)));
    return entries;
}

int NamedChannel(const char* label) {
    if (!label)
        return -1;
    std::string normalized;
    for (const unsigned char character : std::string_view(label)) {
        if (std::isalnum(character))
            normalized.push_back(static_cast<char>(std::tolower(character)));
    }
    const std::string_view name = normalized;
    for (const std::string_view prefix : {"lockdownbutton", "actionbutton", "lockbarbutton"}) {
        if (!name.starts_with(prefix))
            continue;
        const auto suffix = name.substr(prefix.size());
        if (suffix == "r" || suffix == "red") return 0;
        if (suffix == "g" || suffix == "grn" || suffix == "green") return 1;
        if (suffix == "b" || suffix == "blu" || suffix == "blue") return 2;
    }
    return -1;
}

bool Complete(const std::array<const StateDef*, 3>& lamps) {
    return std::all_of(lamps.begin(), lamps.end(), [](const StateDef* lamp) { return lamp != nullptr; });
}

bool RefreshSources(unsigned vpmuId) {
    const auto sources = ReadEntries<StateSrcId, GetStateSrcMsg>(getStateId);
    for (const auto& source : sources) {
        if (source.id.endpointId != vpmuId || source.id.resId != vpmLampGroup || !source.stateDefs)
            continue;
        std::array<const StateDef*, 3> named{}, numbered{};
        for (unsigned i = 0; i < source.nStates; ++i) {
            const auto& lamp = source.stateDefs[i];
            if (!lamp.GetState || lamp.dataFormat != CTLPI_STATE_FORMAT_UINT8)
                continue;
            const int channel = NamedChannel(lamp.name);
            if (channel >= 0)
                named[channel] = &lamp;
            for (unsigned c = 0; c < numbered.size(); ++c) {
                if (lamp.mappingId == standardLampIds[c])
                    numbered[c] = &lamp;
            }
        }
        const auto previous = game.lamps;
        if (IsHomeEdition(game.rom))
            game.lamps = {};
        else if (Complete(named))
            game.lamps = named;
        else if (IsKnownFamily(game.rom) && Complete(numbered))
            game.lamps = numbered;
        else
            game.lamps = {};

        if (Complete(game.lamps) && game.lamps != previous) {
            std::string log = "Bound action RGB lamp IDs";
            for (const auto* lamp : game.lamps)
                log += " " + std::to_string(lamp->mappingId) + " [" + (lamp->name ? lamp->name : "") + "]";
            Log(log);
        }
        return true;
    }
    game.lamps = {};
    return false;
}

void ReadRom(unsigned vpmuId) {
    for (const auto& controller : ReadEntries<ControllerDef, GetControllersMsg>(getControllersId)) {
        if (controller.endpointId == vpmuId && controller.gameId) {
            RecordRom(controller.gameId);
            return;
        }
    }
    if (scripting) {
        vpx->RunScript(
            "On Error Resume Next\n"
            "Call CreatePluginObject(\"LockbarButton.ROMReader\").ReportROM(CStr(Controller.ROMName))\n"
            "On Error GoTo 0\n");
    }
}

void OnGameStart(unsigned, void*, void*) {
    game = {};
    game.active = true;
}

void OnGameEnd(unsigned, void*, void*) {
    game = {};
    overlay.Close();
}

void OnSourceChange(unsigned, void*, void*) {
    // Source pointers cease to be valid after the publisher's change event.
    game.lamps = {};
    game.sourcesDirty = true;
    game.romDirty = true;
    game.romAttempts = 0;
}

void OnControllerChange(unsigned, void*, void*) {
    game.romDirty = true;
    game.nextRomAttempt = {};
    game.romAttempts = 0;
}

void OnFrame(unsigned, void*, void*) {
    const auto now = Clock::now();
    if (!game.active || now < game.nextFrame)
        return;
    game.nextFrame = now + 16ms;
    const unsigned vpmuId = messages->GetPluginEndpoint("VPMU");
    if (game.sourcesDirty) {
        game.sourcesDirty = false;
        game.sourcePresent = vpmuId && RefreshSources(vpmuId);
    }
    if (game.sourcePresent && (game.romDirty || (game.rom.empty() && game.romAttempts < 4)) && now >= game.nextRomAttempt) {
        game.romDirty = false;
        ++game.romAttempts;
        game.nextRomAttempt = now + 1s;
        ReadRom(vpmuId);
        if (game.sourcesDirty) {
            game.sourcesDirty = false;
            game.sourcePresent = RefreshSources(vpmuId);
        }
    }
    if (!Complete(game.lamps)) {
        overlay.Hide();
        return;
    }
    LampColor color{};
    for (unsigned c = 0; c < color.size(); ++c)
        game.lamps[c]->GetState(game.lamps[c]->callContext, &color[c]);
    if (trace_Val && color != game.previous && game.loggedChanges < 16) {
        Log("RGB " + std::to_string(color[0]) + "," + std::to_string(color[1]) + "," + std::to_string(color[2]));
        ++game.loggedChanges;
    }
    game.previous = color;
    if (preview_Val)
        color = {255, 0, 0};
    overlay.Show(color, horizontal_Val, vertical_Val, size_Val);
}

unsigned Subscribe(const char* space, const char* event, msgpi_msg_callback handler) {
    const auto key = messages->GetMsgID(space, event);
    messages->SubscribeMsg(pluginId, key, handler, nullptr);
    return key;
}

void Unsubscribe(unsigned key, msgpi_msg_callback handler) {
    messages->UnsubscribeMsg(key, handler, nullptr);
    messages->ReleaseMsgID(key);
}

template<class API>
void GetAPI(const char* space, const char* name, API*& api) {
    const auto key = messages->GetMsgID(space, name);
    messages->BroadcastMsg(pluginId, key, &api);
    messages->ReleaseMsgID(key);
}
}

MSGPI_EXPORT void MSGPIAPI LockbarButtonPluginLoad(unsigned endpoint, const MsgPluginAPI* api) {
    pluginId = endpoint;
    messages = api;
    GetAPI(VPXPI_NAMESPACE, VPXPI_MSG_GET_API, vpx);
    if (!vpx)
        return;
    GetAPI(LOGPI_NAMESPACE, LOGPI_MSG_GET_API, logging);
    GetAPI(SCRIPTPI_NAMESPACE, SCRIPTPI_MSG_GET_API, scripting);
    if (scripting) {
        scripting->RegisterScriptClass(&romReader);
        scripting->SubmitTypeLibrary(pluginId);
        scripting->SetCOMObjectOverride(bridgeId, &romReader);
    }
    for (auto* setting : {&horizontal, &vertical, &size, &preview, &trace})
        messages->RegisterSetting(pluginId, setting);
    getStateId = messages->GetMsgID(CTLPI_NAMESPACE, CTLPI_STATE_GET_SRC_MSG);
    getControllersId = messages->GetMsgID(CTLPI_NAMESPACE, CTLPI_CONTROLLERS_GET_MSG);
    gameStartId = Subscribe(VPXPI_NAMESPACE, VPXPI_EVT_ON_GAME_START, OnGameStart);
    gameEndId = Subscribe(VPXPI_NAMESPACE, VPXPI_EVT_ON_GAME_END, OnGameEnd);
    frameId = Subscribe(VPXPI_NAMESPACE, VPXPI_EVT_ON_PREPARE_FRAME, OnFrame);
    stateChangedId = Subscribe(CTLPI_NAMESPACE, CTLPI_STATE_ON_SRC_CHG_MSG, OnSourceChange);
    controllersChangedId = Subscribe(CTLPI_NAMESPACE, CTLPI_CONTROLLERS_ON_CHG_MSG, OnControllerChange);
}

MSGPI_EXPORT void MSGPIAPI LockbarButtonPluginUnload() {
    if (vpx) {
        OnGameEnd(0, nullptr, nullptr);
        Unsubscribe(gameStartId, OnGameStart);
        Unsubscribe(gameEndId, OnGameEnd);
        Unsubscribe(frameId, OnFrame);
        Unsubscribe(stateChangedId, OnSourceChange);
        Unsubscribe(controllersChangedId, OnControllerChange);
        messages->ReleaseMsgID(getStateId);
        messages->ReleaseMsgID(getControllersId);
        if (scripting) {
            scripting->SetCOMObjectOverride(bridgeId, nullptr);
            scripting->UnregisterScriptClass(&romReader);
        }
    }
    messages = nullptr;
    vpx = nullptr;
    scripting = nullptr;
    logging = nullptr;
}
