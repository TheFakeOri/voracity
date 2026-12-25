#pragma once
#include <string>
namespace vor {
void attachParentConsole();                         // Windows: lets --log and --help reach the terminal that started the game
void showError(const std::string& message);         // message box on Windows, stderr everywhere
void logLine(const std::string& message);           // diagnostics on stderr
std::string findAssets(const std::string& override, std::string& error); // empty on failure
}
