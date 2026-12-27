// What Play Voracity does with files: read the list, notice what is missing or damaged, use an older copy, and clean up after an update.
#include "launcher/files.h"
#include <cstdio>
#include <fstream>
using namespace vor::launch;
namespace fs = std::filesystem;
namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)
void write(const fs::path& file, const std::string& text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}
bool reads(const fs::path& file, const std::string& text, List& list) {
  write(file, text);
  std::string error;
  return readList(file, list, error);
}
// Names from `git hash-object`
const std::string kHello = "ce013625030ba8dba906f756967f9e9ca394464a 6 ", kEmpty = "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391 0 ";
}
int main() {
  const fs::path top = fs::path(VOR_TEST_TMP) / "launcher", root = top / "new" / "Voracity" / "game", old = top / "old" / "voracity";
  fs::remove_all(top);
  const auto need = [&](const List& list) { return missing(root, list, olderCopies(root), [](size_t) {}); };

  List list;
  CHECK(reads(root / "files.txt", "source https://example.org/x/\n" + kHello + "assets/characters/a b.json\n" + kEmpty + "assets/empty\n", list));
  CHECK(list.source == "https://example.org/x/" && list.files.size() == 2 && list.files[0].path == "assets/characters/a b.json" && list.files[0].size == 6);
  List bad;
  CHECK(!reads(top / "bad.txt", "source x\n" + kHello + "../outside\n", bad));
  CHECK(!reads(top / "bad.txt", "source x\n" + kHello + "C:/outside\n", bad));
  CHECK(!reads(top / "bad.txt", "source x\n" + kHello + "assets/a\nce0136", bad));
  CHECK(!reads(top / "bad.txt", "", bad));

  CHECK(need(list).size() == 2 && !complete(root, list));
  write(root / "assets/characters/a b.json", "hello\n");
  write(root / "assets/empty", "");
  CHECK(shaOf(root / "assets/characters/a b.json") == "ce013625030ba8dba906f756967f9e9ca394464a");
  write(top / "long", std::string(1'000'000, 'x'));
  CHECK(shaOf(top / "long") == "8eb708f936a80a54e0daa13707cba9b938bf257b");
  CHECK(need(list).empty() && !complete(root, list));
  setComplete(root, list);
  CHECK(complete(root, list));
  write(root / "assets/characters/a b.json", "hellO\n");     // damaged, with the same size
  CHECK(need(list) == std::vector<size_t>{0});

  write(old / "assets/characters/a b.json", "hello\n");      // an older download in the folder beside it
  CHECK(need(list).empty() && shaOf(root / "assets/characters/a b.json") == list.files[0].sha);

  List next;
  CHECK(reads(root / "files.txt", "source https://example.org/y/\n" + kHello + "assets/characters/a b.json\n", next));
  CHECK(!complete(root, next));
  removeDropped(root, next);
  CHECK(!fs::exists(root / "assets/empty") && fs::exists(root / "assets/characters/a b.json") && fs::exists(old / "assets/characters/a b.json"));
  std::printf("%s\n", failures ? "FAILED" : "ok");
  return failures != 0;
}
