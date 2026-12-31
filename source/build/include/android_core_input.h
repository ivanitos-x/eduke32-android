#pragma once
#include <cstdint>
#include <cstdio>
#include <atomic>

namespace CoreInput {
struct Settings { float pitch=5, yaw=5, forward=5, strafe=5; };
enum class Load { Missing, Invalid, Ready };
Load loadSettings(const char *path, Settings &settings);
// Serialization only: callers retain their existing atomic-write and rollback policy.
// Keep each legacy writer byte-identical until the settings migration is explicit.
enum class SettingsText { Exact, OneDecimal };
bool writeSettings(std::FILE *file, const Settings &settings, SettingsText format);

struct Frame { int pitch, yaw; uint64_t held, pressed; };
// Per-client storage; caller retains ownership, routing, and reset policy.
// All operations keep the historical sequentially consistent atomics.
class ButtonMailbox
{
public:
    void button(int action, bool down);
    uint64_t held() const;
    uint64_t consumePressed(uint64_t mask = ~uint64_t{0});
    void clear(int action, bool clearPressed);
    void reset();
private:
    std::atomic<uint64_t> active{0}, taps{0};
};
// Client-owned movement mailboxes share only the packed axis arithmetic.
// Invalid inputs report failure; callers leave their mailbox untouched.
// Ordering/reset remain local; a small value return needs no stack out-param.
struct PackedMovement { uint32_t axes; uint32_t valid; };
PackedMovement packMovement(float side, float forward);
void unpackMovement(uint32_t packed, float *side, float *forward);
void move(float side, float forward);
void movement(float *side, float *forward);
void look(float yaw, float pitch, bool stick);
void button(int action, bool down);
uint64_t held();
// Atomically consume only the requested pressed edges; other edges stay pending.
// The NBlood simulation retains quick-save/load edges for its later local-key pass.
uint64_t consumePressed(uint64_t mask = ~uint64_t{0});
void resetButtons();
Frame poll(float pitch, float yaw, float stickTicks);
void reset();

// Callers serialize their own counts. Only the first press and last release emit an action.
bool updateHolders(unsigned &count, bool down);

enum class Mode { Game, Menu, Other, Automap };
// Shared Android touch contract. USER_MAP is the file picker, not the automap.
constexpr int AutomapTouchMode = 6;
constexpr int MapAction = 15;
constexpr int BackAction = 8;
constexpr bool automapAction(int action) { return action == MapAction || action == BackAction; }
struct Bindings {
    int standard[16], custom[21], directions[4];
    int menuDown, select, back, functions;
    void (*emit)(int down, int action);
};
void route(const Bindings &game, Mode mode, int action, bool down, bool custom);
void release(const Bindings &game);
}
