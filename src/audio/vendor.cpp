// The one place where the audio libraries are compiled: miniaudio only talks to the sound device, stb_vorbis reads the .ogg files.
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4701 4456 4457 4244 4245)
#endif
#define MINIAUDIO_IMPLEMENTATION
#include "device.h"
#include <stb_vorbis.c>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
