// The bitmap font of Rebirth's service menu (233b0 and what it calls), drawn point by point
// as the program does. The extractor copies it from the user's PIU.EXE into piu.fnt: the
// 0x5010 bytes from 0x13BD40, which hold
//   +0x0000  256 ASCII glyphs, 8x16, a byte a row (23078)
//   +0x1000  the Hangul initials: 8 sets of 20 glyphs, 16x16, two bytes a row
//   +0x2400  the medials: 4 sets of 22
//   +0x2F00  the finals: 4 sets of 28
//   +0x3D00  the 2,350 syllables of KS X 1001 (CP949 0xB0A1-0xC8FE) as Johab codes (23049)
//   +0x4F5C  six small tables: the glyph of each Johab initial, medial and final, and which set
//            each part takes (2310f).
// A byte below 0x80 is an 8-pixel glyph; two bytes from 0x80 are one 16-pixel syllable. Each
// row r of a glyph lights the pixels at height y + 16 - r (the program's y goes up).

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/gl2d.h"

namespace piu {

class ServiceFont {
 public:
  static constexpr std::size_t kSize = 0x5010;

  bool load(const std::string& bytes);
  bool valid() const { return data_.size() == kSize; }
  // The text at (x, y) in the current color, with `white` as the texture of its pixels.
  void text(Gl2D& gl, TextureId white, int x, int y, std::string_view text) const;
  // The 16 rows of a syllable (two bytes each), composed as 2310f does; empty past the table.
  std::vector<std::uint8_t> syllable(int first, int second) const;

 private:
  std::vector<std::uint8_t> data_;
};

}  // namespace piu
