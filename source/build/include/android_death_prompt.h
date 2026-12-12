#pragma once

constexpr int TOUCH_SCREEN_DEATH_PROMPT = 9;
constexpr int TOUCH_SCREEN_DEATH_CAMERA = 10;

enum class AndroidDeathScreen { Inactive, Prompt, Camera };
inline AndroidDeathScreen androidDeathScreen = AndroidDeathScreen::Inactive;

struct savebrief_t;
inline savebrief_t *androidDeathSave = nullptr;
