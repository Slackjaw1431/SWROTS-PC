// Native graphics menu, built from the retail Settings screen as the co-op menu is.
// SettingsScreenOnOffControl (0x5D7000): draw slot 3, event slot 4, clone slot 10.
// Value/default slots are replaced so these controls never write the save profile.
#include "game/graphicsmenu.h"
#include <algorithm>
#include <cstring>
#include "core/log.h"
#include "core/settings.h"
#include "game/menus.h"
#include "game/resources.h"

namespace swrots::game {
namespace {
constexpr char kGraphicsScreenName[] = "pause_graphics";
constexpr char kGraphicsScreen[] = "interfc\\pause_graphics.xml";
constexpr char kSettingsScreen[] = "interfc\\pause_settings.xml";
struct Row { const char* name; const char* textId; };
constexpr Row kGraphicsRows[] = {
    {"gfx0", "IDS_PORT_GFX0"}, {"gfx1", "IDS_PORT_GFX1"},
    {"gfx2", "IDS_PORT_GFX2"}, {"gfx3", "IDS_PORT_GFX3"},
    {"gfx4", "IDS_PORT_GFX4"}, {"gfx5", "IDS_PORT_GFX5"},
    {"gfx6", "IDS_PORT_GFX6"}, {"gfx7", "IDS_PORT_GFX7"}
};
constexpr const char* kSettingsRows[] = { "controller", "vibration", "subtitles", "musicvolume", "effectsvolume",
    "dialoguevolume", "difficulty", "restoredefaults" };
int g_Page = 0;
uint32_t g_Vtable[32];
using DrawFn = char(__fastcall*)(uint8_t*, void*, uint32_t);
using EventFn = char(__fastcall*)(uint8_t*, void*, int, int);
DrawFn g_Draw;
EventFn g_Event;
template<class T> T& Field(uint8_t* p, size_t at) { return *reinterpret_cast<T*>(p + at); }
int RowOf(uint8_t* handler) {
    auto* item = Field<uint8_t*>(handler, 8);
    if (item) for (int i = 0; i < 8; ++i)
        if (Field<uint32_t>(item, 4) == MenuKey(kGraphicsRows[i].name)) return i;
    return -1;
}
const wchar_t* OnOff(bool on) { return on ? L"On" : L"Off"; }
constexpr int kSizes[][2] = {{1280,720},{1920,1080},{2560,1440},{3440,1440},{3840,1600},{3840,2160},{5120,1440}};
constexpr float kRatios[] = {0, 4.f/3, 16.f/9, 21.f/9, 32.f/9};
constexpr const wchar_t* kRatioNames[] = {L"Auto",L"4:3",L"16:9",L"21:9",L"32:9"};
template<class T, size_t N> int Index(T value, const T (&choices)[N]) {
    auto it = std::find(std::begin(choices), std::end(choices), value);
    return it == std::end(choices) ? 0 : int(it - choices);
}
template<class T, size_t N> void Cycle(T& value, const T (&choices)[N], int step) {
    value = choices[(Index(value, choices) + int(N) + step) % N];
}
void UpdateTexts() {
    const Settings s = GraphicsSettings();
    const wchar_t* labels[2][8] = {
        {L"Resolution *",L"Widescreen *",L"Texture upscale",L"Filtering",L"Bloom",L"VSync *",L"Frame rate",L"More settings"},
        {L"Window size *",L"Fullscreen *",L"Aspect ratio *",L"HUD width",L"HUD at edges",L"Skip movies",L"Skip cutscenes",L"Graphics"}
    };
    std::wstring values[8];
    if (!g_Page) {
        values[0] = s.resolutionScale ? std::to_wstring(s.resolutionScale) + L"x" : L"Auto";
        values[1] = s.widescreen == 2 ? L"Hor+" : s.widescreen == 1 ? L"16:9" : L"4:3";
        values[2] = s.textureScale == 1 ? L"Native" : std::to_wstring(s.textureScale) + L"x";
        values[3] = std::to_wstring(s.anisotropy) + L"x";
        values[4] = OnOff(s.bloom); values[5] = OnOff(s.vsync);
        values[6] = std::to_wstring(s.fpsLimit);
    } else {
        values[0] = std::to_wstring(s.width) + L"x" + std::to_wstring(s.height);
        values[1] = OnOff(s.fullscreen);
        values[2] = kRatioNames[Index(s.aspectRatio, kRatios)];
        values[3] = kRatioNames[Index(s.hudAspect, kRatios)];
        values[4] = OnOff(s.hudAnchor); values[5] = OnOff(s.allowSkipMovies);
        values[6] = OnOff(s.allowSkipCutscenes);
    }
    values[7] = L">";
    for (int i = 0; i < 8; ++i) {
        SetMenuText(kGraphicsRows[i].textId, labels[g_Page][i]);
        SetMenuText(("IDS_PORT_GFX_VALUE" + std::to_string(i)).c_str(), values[i]);
    }
}
void Step(int row, int step) {
    Settings s = GraphicsSettings();
    if (row == 7) g_Page = 1 - g_Page;
    else if (!g_Page) {
        constexpr int textures[] = {1,2,4}, filtering[] = {1,2,4,8,16}, fps[] = {30,60};
        switch (row) {
        case 0: s.resolutionScale = (s.resolutionScale + 9 + step) % 9; break;
        case 1: s.widescreen = (s.widescreen + 3 + step) % 3; break;
        case 2: Cycle(s.textureScale, textures, step); break;
        case 3: Cycle(s.anisotropy, filtering, step); break;
        case 4: s.bloom = !s.bloom; break;
        case 5: s.vsync = !s.vsync; break;
        case 6: Cycle(s.fpsLimit, fps, step); break;
        }
    } else {
        switch (row) {
        case 0: {
            int i = 0;
            for (int j = 0; j < int(std::size(kSizes)); ++j)
                if (s.width == kSizes[j][0] && s.height == kSizes[j][1]) i = j;
            i = (i + int(std::size(kSizes)) + step) % int(std::size(kSizes));
            s.width = kSizes[i][0]; s.height = kSizes[i][1]; break;
        }
        case 1: s.fullscreen = !s.fullscreen; break;
        case 2: Cycle(s.aspectRatio, kRatios, step); break;
        case 3: Cycle(s.hudAspect, kRatios, step); break;
        case 4: s.hudAnchor = !s.hudAnchor; break;
        case 5: s.allowSkipMovies = !s.allowSkipMovies; break;
        case 6: s.allowSkipCutscenes = !s.allowSkipCutscenes; break;
        }
    }
    SaveGraphicsSettings(s);
    UpdateTexts();
}
char __fastcall Draw(uint8_t* handler, void*, uint32_t value) {
    int row = RowOf(handler);
    if (row < 0) return g_Draw(handler, nullptr, value);
    auto* manager = *reinterpret_cast<uint8_t**>(uintptr_t(0x7E8F24));
    auto* profile = manager ? reinterpret_cast<uint8_t*(__fastcall*)(uint8_t*, void*)>(uintptr_t(0x24CC50))(manager, nullptr) : nullptr;
    uint8_t saved = profile ? profile[0x2A] : 0;
    Field<uint8_t>(handler, 0x23C) = 0;
    if (profile) profile[0x2A] = 0;
    std::string id = "IDS_PORT_GFX_VALUE" + std::to_string(row);
    SetOnOffTexts(id.c_str(), id.c_str());
    char result = g_Draw(handler, nullptr, value);
    SetOnOffTexts(nullptr, nullptr);
    if (profile) profile[0x2A] = saved;
    return result;
}
void __fastcall NoWrite(uint8_t*, void*) {}
char __fastcall Event(uint8_t* handler, void*, int event, int value) {
    if (event == 0x26) return reinterpret_cast<EventFn>(uintptr_t(0x2C62D0))(handler, nullptr, event, value);
    int row = RowOf(handler);
    if (row >= 0 && (event == 0x1F || event == 0x20 || event == 0x23)) {
        g_Event(handler, nullptr, event, value);
        Step(row, event == 0x1F ? -1 : 1);
        return 1;
    }
    return g_Event(handler, nullptr, event, value);
}
uint8_t* MakeGraphicsOption() {
    auto* handler = reinterpret_cast<uint8_t*(__cdecl*)()>(uintptr_t(0x2D9690))();
    if (handler) *reinterpret_cast<uint32_t**>(handler) = g_Vtable;
    return handler;
}
uint8_t* __fastcall Clone(uint8_t*, void*) { return MakeGraphicsOption(); }
bool GenerateGraphicsScreen(const std::string& lowerName, std::vector<uint8_t>& data)
{
    if (lowerName != kGraphicsScreen || !ReadDiscResource(kSettingsScreen, data))
        return false;
    size_t templateBegin, templateEnd;
    if (!MenuRowBlock(data, "subtitles", templateBegin, templateEnd)) {
        LOG_WARN("Graphics: the Settings screen is not as expected; no graphics screen");
        return false;
    }
    const std::vector<uint8_t> templateRow(data.begin() + templateBegin, data.begin() + templateEnd);
    const size_t nameAt = MenuString("screenItem").size();
    float x;
    int removed = 0;
    // From the last row back: replacing a row moves only what follows it.
    for (int i = int(std::size(kSettingsRows)) - 1; i >= 0; --i) {
        size_t begin, end;
        if (!MenuRowBlock(data, kSettingsRows[i], begin, end)) {
            LOG_WARN("Graphics: the Settings screen's %s row is missing; no graphics screen", kSettingsRows[i]);
            return false;
        }
        std::vector<uint8_t> original(data.begin() + begin, data.begin() + end);
        float y;
        MenuItemPosition(original, &x, &y, false);
        const int rows = int(std::size(kGraphicsRows));
        if (i >= rows) { // a row the screen does not need
            data.erase(data.begin() + begin, data.begin() + end);
            ++removed;
            continue;
        }
        std::vector<uint8_t> row = templateRow;
        const std::string name = kGraphicsRows[i].name;
        const std::string down = kGraphicsRows[(i + 1) % rows].name;
        const std::string up = kGraphicsRows[(i + rows - 1) % rows].name;
        size_t rowEnd = row.size();
        bool ok = MenuReplaceString(row, 0, rowEnd, "subtitles", name) &&
                  MenuReplaceString(row, nameAt + 4, rowEnd, "IDS_SHELL_SUBTITLES", kGraphicsRows[i].textId) &&
                  MenuReplaceString(row, nameAt + 4, rowEnd, "musicvolume", down) &&
                  MenuReplaceString(row, nameAt + 4, rowEnd, "vibration", up) &&
                  MenuReplaceString(row, nameAt + 4, rowEnd, "SettingsScreenOnOffControl", "GraphicsOption");
        if (!ok) {
            LOG_WARN("Graphics: the Settings screen's Subtitles row is not as expected; no graphics screen");
            return false;
        }
        MenuItemPosition(row, &x, &y, true);
        data.erase(data.begin() + begin, data.begin() + end);
        data.insert(data.begin() + begin, row.begin(), row.end());
    }
    // The screen's name and its first item, then its number of items (after them), then the title.
    size_t end = 64;
    if (!MenuReplaceString(data, 0, end, "pause_settings", kGraphicsScreenName) ||
        !MenuReplaceString(data, 0, end, "controller", kGraphicsRows[0].name)) {
        LOG_WARN("Graphics: the Settings screen's header is not as expected; no graphics screen");
        return false;
    }
    const size_t countAt = 4 + MenuString(kGraphicsScreenName).size() + MenuString(kGraphicsRows[0].name).size();
    uint32_t count;
    std::memcpy(&count, data.data() + countAt, 4);
    count -= removed;
    std::memcpy(data.data() + countAt, &count, 4);
    end = data.size();
    if (!MenuReplaceString(data, 0, end, "IDS_SETTINGS", "IDS_PORT_GRAPHICS_TITLE"))
        LOG_WARN("Graphics: the Settings screen's title is not as expected");
    return true;
}


} // namespace

// Called by the existing pause-screen patch (also in Versus), after its co-op row.
// Work on a copy so a different mod's menu is left intact if a required field is absent.
void AddGraphicsPauseRow(std::vector<uint8_t>& data) {
    auto copy = data;
    size_t begin, end, last, lastEnd, resume, resumeEnd;
    const char* lastName = MenuRowBlock(copy, "coop", last, lastEnd) ? "coop" : "quit";
    if (!MenuRowBlock(copy, lastName, last, lastEnd) || !MenuRowBlock(copy, "settings", begin, end)) return;
    std::vector<uint8_t> row(copy.begin()+begin, copy.begin()+end), tail(copy.begin()+last, copy.begin()+lastEnd);
    float x, y;
    if (!MenuItemPosition(tail, &x, &y, false)) return;
    y += 24;
    if (!MenuItemPosition(row, &x, &y, true)) return;
    size_t rowEnd = row.size();
    const size_t nameAt = MenuString("screenItem").size();
    if (!MenuReplaceString(row, 0, rowEnd, "settings", "graphics") ||
        !MenuReplaceString(row, nameAt+8, rowEnd, "IDS_PAUSE_SETTINGS", "IDS_PORT_GRAPHICS_MENU") ||
        !MenuReplaceString(row, nameAt+8, rowEnd, "restart", "resume") ||
        !MenuReplaceString(row, nameAt+8, rowEnd, "combat", lastName) ||
        !MenuReplaceString(row, nameAt+8, rowEnd, "pause_settings", kGraphicsScreenName) ||
        !MenuReplaceString(copy, last+nameAt+4+strlen(lastName), lastEnd, "resume", "graphics")) return;
    copy.insert(copy.begin()+lastEnd, row.begin(), row.end());
    if (!MenuRowBlock(copy, "resume", resume, resumeEnd) ||
        !MenuReplaceString(copy, resume+nameAt+10, resumeEnd, lastName, "graphics") || copy.size() < 0x21) return;
    uint32_t count;
    std::memcpy(&count, copy.data()+0x1D, 4); ++count;
    std::memcpy(copy.data()+0x1D, &count, 4);
    data.swap(copy);
    LOG_INFO("Graphics: added native pause-menu entry");
}
void InstallGraphicsMenu() {
    std::memcpy(g_Vtable, reinterpret_cast<void*>(uintptr_t(0x5D7000)), sizeof(g_Vtable));
    g_Draw = reinterpret_cast<DrawFn>(uintptr_t(g_Vtable[3]));
    g_Event = reinterpret_cast<EventFn>(uintptr_t(g_Vtable[4]));
    g_Vtable[3] = uint32_t(reinterpret_cast<uintptr_t>(&Draw));
    g_Vtable[4] = uint32_t(reinterpret_cast<uintptr_t>(&Event));
    g_Vtable[10] = uint32_t(reinterpret_cast<uintptr_t>(&Clone));
    g_Vtable[27] = g_Vtable[28] = uint32_t(reinterpret_cast<uintptr_t>(&NoWrite));
    SetMenuText("IDS_PORT_GRAPHICS_MENU", L"Graphics");
    SetMenuText("IDS_PORT_GRAPHICS_TITLE", L"Graphics (* restart game)");
    UpdateTexts();
    AddMenuHandler("GraphicsOption", &MakeGraphicsOption);
    AddMenuScreen(kGraphicsScreen);
    RegisterResourceGenerator(&GenerateGraphicsScreen);
}
} // namespace swrots::game
