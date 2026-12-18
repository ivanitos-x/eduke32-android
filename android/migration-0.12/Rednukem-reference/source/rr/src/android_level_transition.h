#pragma once

#ifdef __ANDROID__
void AndroidBeginLevelTransition();
void AndroidEndLevelTransition();

struct AndroidLevelTransition
{
    AndroidLevelTransition() { AndroidBeginLevelTransition(); }
    ~AndroidLevelTransition() { AndroidEndLevelTransition(); }
};
#endif
