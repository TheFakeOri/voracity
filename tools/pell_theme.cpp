// Ambrose Pell's music for the menu and for a round that he has won, played by the same band as in the game. Writes menu.wav and won.wav into the given folder:
//   g++ -std=c++20 -O2 -Isrc -Isrc/sim -Isrc/audio -isystem third_party/json -isystem third_party/glm -isystem third_party/stb -DGLM_FORCE_DEPTH_ZERO_TO_ONE tools/pell_theme.cpp src/app/band.cpp BUILD/src/audio/libvor_audio.a BUILD/src/sim/libvor_sim.a -lpthread -ldl -o pell_theme && ./pell_theme assets OUT
// Then: ffmpeg -i OUT/menu.wav -c:a libvorbis -q:a 3 assets/sounds/pell_theme_menu.ogg, and the same for won.wav and pell_triumph.ogg.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include "app/band.h"
#include "sim/notation.h"
using namespace vor;
namespace {
void add(Score& all, const Score& one) {
  for (Score::Stroke s : one.strokes) s.at += all.seconds, all.strokes.push_back(s);
  all.seconds += one.seconds, all.hall = one.hall, all.tail = one.tail, all.dark = one.dark, all.volume = one.volume;
}
void write(Audio& a, const Score& s, const std::string& path, float peak) {
  a.compose(path, s);
  std::vector<float> out(size_t(s.seconds * 48000) * 2), warm(960);
  Play p; p.placed = false;
  double at = 0;
  for (int i = 0; i < 100; ++i) a.follow(1, "score", path, p, at - 1 + i * .01), a.update(.01f), a.render(warm.data(), 480);      // one second ahead, so that the beginning holds what rings on over the end
  for (size_t i = 0; i + 960 <= out.size(); i += 960, at += .01) a.follow(1, "score", path, p, at), a.update(.01f), a.render(out.data() + i, 480);
  float most = 0;
  for (const float x : out) most = std::max(most, std::abs(x));
  std::vector<int16_t> pcm;
  for (const float x : out) pcm.push_back(int16_t(std::lround(x / most * peak * 32767)));
  std::ofstream f(path, std::ios::binary);
  const auto four = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
  const auto two = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
  const uint32_t bytes = uint32_t(pcm.size() * 2);
  f << "RIFF", four(36 + bytes), f << "WAVEfmt ", four(16), two(1), two(2), four(48000), four(48000 * 4), two(4), two(16), f << "data", four(bytes);
  f.write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(bytes));
  std::printf("%s: %.1f s\n", path.c_str(), s.seconds);
}
}
int main(int, char** v) {
  const std::string assets = v[1], out = v[2];
  Audio a;
  a.init(assets, false), a.finishLoading();
  Band band;
  band.init(assets, a);
  const SongDef::Piece& t = band.between();
  Score menu;
  const int level[] = {0, 0, 0, 1, 1, 2, 2, 3};
  for (int i = 0; i < 8; ++i) add(menu, band.score(t, t.part(i % int(t.parts.size())), 38, level[i], -1, i == 5 || i == 7));
  write(a, menu, out + "/menu.wav", .7f);
  // The chord he has been looking for: only when he wins does the piece end in major.
  std::ofstream(out + "/won/won.json") << R"({"name": "Resolved", "by": "Ambrose Pell", "band": "theme", "parts": "A", "verses": {"A": {"chords": "Gm . A7 . D . . .", "easy": "bb4 d5 c#5 e5 d5 - - -", "hard": "bb4 d5 c#5 e5 d5 - - -"}}})";
  MusicDef any; any.tempos = {60}, any.hands[0].near = any.hands[1].near = 1;
  std::vector<std::string> files;
  const std::vector<SongDef::Piece> won = readPieces(out + "/won", any, 1, files);
  Score last = band.score(won.at(0), 0, 34, 3, -1);
  std::erase_if(last.strokes, [](const Score::Stroke& s) { return s.at > 34 / 60. * 4.2; });      // the last chord is struck once and rings
  for (Score::Stroke& s : last.strokes) if (s.at > 34 / 60. * 3.9 && s.length > 0) s.length = std::max(s.length, 2.4), s.release = .9f;
  last.seconds = 7;
  write(a, last, out + "/won.wav", .8f);
}
