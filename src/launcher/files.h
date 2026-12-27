#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
// Which files the game needs, which of them are there, and which have to be downloaded. No Windows in here, so it can be tested anywhere.
namespace vor::launch {
struct File {
  std::string sha;             // what git calls the file: SHA-1 of "blob <size>\0" and the content
  uint64_t size = 0;
  std::string path;            // below the game's folder, with forward slashes
};
struct List {
  std::string source;          // where the files are: this address and the path
  std::vector<File> files;
};
bool readList(const std::filesystem::path& file, List& out, std::string& error);
std::filesystem::path place(const std::filesystem::path& root, const std::string& path);
std::string shaOf(const std::filesystem::path& file);        // empty if it can't be read

// True if the last download was finished for exactly this list and every file still has its size.
bool complete(const std::filesystem::path& root, const List& list);
void setComplete(const std::filesystem::path& root, const List& list);
// Files of the previous list that the new one doesn't have. The game reads whole folders, so they must not stay.
void removeDropped(const std::filesystem::path& root, const List& list);

// Folders near `root` that hold an older copy of the game.
std::vector<std::filesystem::path> olderCopies(const std::filesystem::path& root);
// Uses what is already in `root` or in an older copy, and returns the numbers of the files still missing, largest first.
// `step` gets how many files are done.
std::vector<size_t> missing(const std::filesystem::path& root, const List& list, const std::vector<std::filesystem::path>& older,
                            const std::function<void(size_t)>& step);
}
