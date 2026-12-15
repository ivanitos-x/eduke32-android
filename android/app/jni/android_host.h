#pragma once

#include <string>

using AndroidGameEntry = int (*)(int argc, char **argv);

extern "C" {
int AndroidRunGameSession(const char *game, AndroidGameEntry entry, int argc, char **argv);
void AndroidRegisterBloodEntry(AndroidGameEntry entry);
bool AndroidInstallBundledSoundFont(const char *path);
}

std::string AndroidGameConfigDirectory();
