#pragma once
#include "json_reader.h"
#include "sim.h"
namespace vor {
// Reads a piece of music from its file in assets/songs. How such a file is written is explained in assets/songs/README.md.
SongDef::Piece readPiece(const jsonio::Node&, const MusicDef&, float notes);        // notes: see SongDef
// All pieces in a folder, in the order of their names.
std::vector<SongDef::Piece> readPieces(const std::string& folder, const MusicDef&, float notes, std::vector<std::string>& files);
}
