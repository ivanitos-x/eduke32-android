#pragma once

constexpr int TOUCH_SCREEN_DEATH_PROMPT = 9;
constexpr int TOUCH_SCREEN_DEATH_CAMERA = 10;

enum class AndroidDeathScreen { Inactive, Prompt, Camera };
inline AndroidDeathScreen androidDeathScreen = AndroidDeathScreen::Inactive;

struct savebrief_t;
inline savebrief_t *androidDeathSave = nullptr;

// Call after consuming Escape or a confirm binding in the game's input layer.
inline bool AndroidDeathConfirm(bool back)
{
    if (!back && androidDeathScreen == AndroidDeathScreen::Prompt) return true;
    androidDeathScreen = androidDeathScreen == AndroidDeathScreen::Prompt
        ? AndroidDeathScreen::Camera : AndroidDeathScreen::Prompt;
    return false;
}
