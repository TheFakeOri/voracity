#pragma once
// Turns decoded pictures into what the graphics card reads best: smaller copies for the distance, and blocks of 4 x 4 pixels in a quarter of the memory.
#include <cstddef>
#include <vector>
namespace vor {
enum class Pixels : unsigned char { Rgba, Bc7, Bc5 };   // Bc5: two channels, see ImageData::Use
struct ImageData;
void halve(ImageData&);                                 // half the size; colour is averaged in linear light
void pack(ImageData&, bool compress);                   // adds the smaller copies and, if asked to, compresses all of them
size_t levelBytes(Pixels, int width, int height);
int levelCount(int width, int height);
}
