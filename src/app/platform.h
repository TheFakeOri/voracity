#pragma once
#include <string>
namespace vor {
void attachParentConsole();                         // Windows: lets --log and --help reach the terminal that started the game
void showError(const std::string& message);         // message box on Windows, stderr everywhere
void logLine(const std::string& message);           // diagnostics on stderr, and in the log once it is open
void openLog();                                     // voracity.log in the settings folder, a new one each time
std::string settingsFolder();                      // where this user's settings go, made if needed; empty on failure
void rest(double seconds);                          // waits, to a fraction of a millisecond
std::string findAssets(const std::string& override, std::string& error); // empty on failure
}
