#include "android_core_input.h"
#include "android_touch_input.h"
#include <cerrno>
#include <cstdio>
#include <mutex>

namespace CoreInput {
namespace {
std::atomic<uint32_t> axes{0};
ButtonMailbox buttons;
AndroidLookAxis horizontal, vertical;
std::mutex routing;
// Zero means unmapped. Retain the original action until UP, even across menus.
int mapped[16]{}, customMapped[0x400]{};
unsigned counts[0x300]{};
}

Load loadSettings(const char *path, Settings &settings)
{
    if (!path) return Load::Missing;
    FILE *file = std::fopen(path, "r");
    if (!file) return errno == ENOENT ? Load::Missing : Load::Invalid;
    Settings candidate;
    int const n = std::fscanf(file, "%f %f %f %f", &candidate.pitch, &candidate.yaw,
                              &candidate.forward, &candidate.strafe);
    std::fclose(file);
    for (float v : {candidate.pitch, candidate.yaw, candidate.forward, candidate.strafe})
        if (!(v >= 1.f && v <= 9.f)) return Load::Invalid;
    if (n != 4) return Load::Invalid;
    settings = candidate;
    return Load::Ready;
}

bool writeSettings(std::FILE *file, const Settings &settings, SettingsText format)
{
    if (!file) return false;
    char const *pattern = format == SettingsText::OneDecimal
        ? "%.1f %.1f %.1f %.1f\n" : "%.9g %.9g %.9g %.9g\n";
    return std::fprintf(file, pattern, settings.pitch, settings.yaw,
                        settings.forward, settings.strafe) > 0;
}

PackedMovement packMovement(float side, float forward)
{
    if (!std::isfinite(side) || !std::isfinite(forward)) return {0, 0};
    float const magnitude = std::sqrt(side*side + forward*forward);
    if (magnitude > 1.f) { side /= magnitude; forward /= magnitude; }
    uint32_t const x = uint16_t(std::lrintf(side * 32767.f));
    uint32_t const y = uint16_t(std::lrintf(forward * 32767.f));
    return { x | (y << 16), 1 };
}

void unpackMovement(uint32_t packed, float *side, float *forward)
{
    *side = int16_t(packed) / 32767.f;
    *forward = int16_t(packed >> 16) / 32767.f;
}

void move(float side, float forward)
{
    auto const packed = packMovement(side, forward);
    if (packed.valid)
        axes.store(packed.axes, std::memory_order_relaxed);
}

void movement(float *side, float *forward)
{
    unpackMovement(axes.load(std::memory_order_relaxed), side, forward);
}

void look(float yaw, float pitch, bool stick)
{
    if (stick) { vertical.SetStick(pitch); horizontal.SetStick(yaw); }
    else { vertical.AddRelative(pitch); horizontal.AddRelative(yaw); }
}

void ButtonMailbox::button(int action, bool down)
{
    if (unsigned(action) >= 64) return;
    uint64_t const bit = uint64_t(1) << action;
    if (down) { active.fetch_or(bit); taps.fetch_or(bit); }
    else active.fetch_and(~bit);
}

uint64_t ButtonMailbox::held() const { return active.load(); }
uint64_t ButtonMailbox::consumePressed(uint64_t mask)
{
    if (mask == ~uint64_t{0}) return taps.exchange(0);
    return taps.fetch_and(~mask) & mask;
}

void ButtonMailbox::clear(int action, bool clearPressed)
{
    if (unsigned(action) >= 64) return;
    uint64_t const mask = ~(uint64_t(1) << action);
    active.fetch_and(mask);
    if (clearPressed) taps.fetch_and(mask);
}

void ButtonMailbox::reset()
{
    active.store(0);
    taps.store(0);
}

void button(int action, bool down) { buttons.button(action, down); }
uint64_t held() { return buttons.held(); }
uint64_t consumePressed(uint64_t mask) { return buttons.consumePressed(mask); }
void resetButtons() { buttons.reset(); }

Frame poll(float pitch, float yaw, float stickTicks)
{
    return {vertical.Read(pitch, AndroidLookAxis::PitchScale * stickTicks, pitch / 5.f),
            -horizontal.Read(yaw, AndroidLookAxis::YawScale * stickTicks, yaw / 5.f),
            buttons.held(), buttons.consumePressed()};
}

void reset()
{
    axes.store(0);
    resetButtons();
    horizontal.Reset();
    vertical.Reset();
}

bool updateHolders(unsigned &count, bool down)
{
    if (down) return count++ == 0;
    return count && --count == 0;
}

void route(const Bindings &game, Mode mode, int action, bool down, bool custom)
{
    std::lock_guard<std::mutex> lock(routing);
    int id;
    if (custom)
    {
        if (unsigned(action) >= 0x400) return;
        auto &entry = customMapped[action];
        if (down)
        {
            if (entry || (mode != Mode::Game && mode != Mode::Automap)) return;
            id = action >= 256 ? action-256 : unsigned(action)<21 ? game.custom[action] : -1;
            if (unsigned(id) >= unsigned(game.functions) || unsigned(id) >= 0x300) return;
            if (mode == Mode::Automap && id != game.standard[MapAction]) return;
            entry = id+1;
        }
        else
        {
            id = entry-1;
            entry = 0;
        }
    }
    else
    {
        if (unsigned(action) >= 16) return;
        if (!down)
        {
            id = mapped[action]-1;
            mapped[action] = 0;
        }
        else
        {
            if (mapped[action]) return;
            id = game.standard[action];
            if (mode == Mode::Game)
            {
                if (action >= 9 && action <= 12) id = game.directions[action-9];
            }
            else if (mode == Mode::Automap)
            {
                // Only MAP and Back are active. UP still releases its original binding.
                if (!automapAction(action)) return;
            }
            else if (action < 6)
                id = action==5 ? game.menuDown : action==1 || action==3 ? game.back : game.select;
            else if (mode == Mode::Menu || action == 7 || action == 8)
                id = action == 6 ? game.select : id;
            else return;
            if (unsigned(id) >= 0x300) return;
            mapped[action] = id+1;
        }
    }
    if (unsigned(id) >= 0x300) return;
    if (updateHolders(counts[id], down)) game.emit(down, id);
}

void release(const Bindings &game)
{
    std::lock_guard<std::mutex> lock(routing);
    for (int id=0; id<0x300; ++id)
        if (counts[id]) { counts[id]=0; game.emit(0,id); }
    for (int &entry : mapped) entry=0;
    for (int &entry : customMapped) entry=0;
    reset();
}
}
