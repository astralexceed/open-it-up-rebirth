// See service_font.h.

#include "core/service_font.h"

namespace piu {
namespace {

constexpr std::size_t kAscii = 0x0000, kInitials = 0x1000, kMedials = 0x2400, kFinals = 0x2F00, kSyllables = 0x3D00;
constexpr std::size_t kInitialGlyph = 0x4F5C, kMedialGlyph = 0x4F7C, kFinalGlyph = 0x4F9C;
constexpr std::size_t kInitialSet = 0x4FBC, kInitialSetWithFinal = 0x4FD4, kFinalSet = 0x4FEC;

// One row of `bits` lit pixels as runs, the leftmost bit first.
void row(Gl2D& gl, TextureId white, int x, int y, unsigned bits, int width) {
  int start = -1;
  for (int b = 0; b <= width; ++b) {
    const bool on = b < width && ((bits >> (width - 1 - b)) & 1) != 0;
    if (on && start < 0) start = b;
    if (!on && start >= 0) {
      gl.fill(white, static_cast<float>(x + start), static_cast<float>(y), static_cast<float>(b - start), 1);
      start = -1;
    }
  }
}

}  // namespace

bool ServiceFont::load(const std::string& bytes) {
  if (bytes.size() != kSize) return false;
  data_.assign(bytes.begin(), bytes.end());
  return true;
}

std::vector<std::uint8_t> ServiceFont::syllable(int first, int second) const {
  // 23049: the syllable's index in KS X 1001, then its Johab code.
  const int index = (first - 0xb0) * 0x5e + (second - 0xa1);
  if (index < 0 || index >= 2350) return {};
  const unsigned code = data_[kSyllables + 2 * index] | data_[kSyllables + 2 * index + 1] << 8;
  // 2310f: its three parts and the set of glyphs each one takes.
  const int initial = data_[kInitialGlyph + (code >> 10 & 0x1f)];
  const int medial = data_[kMedialGlyph + (code >> 5 & 0x1f)];
  const int final = data_[kFinalGlyph + (code & 0x1f)];
  const int initial_set = data_[(final != 0 ? kInitialSetWithFinal : kInitialSet) + medial];
  const int medial_set = (initial == 0 || initial == 1 || initial == 0x10 ? 0 : 1) + (final != 0 ? 2 : 0);
  const int final_set = data_[kFinalSet + medial];
  std::vector<std::uint8_t> glyph(32, 0);
  if (initial != 0) {
    for (int i = 0; i < 32; ++i) glyph[i] = data_[kInitials + initial_set * 0x280 + initial * 32 + i];
  }
  if (medial != 0) {
    for (int i = 0; i < 32; ++i) glyph[i] |= data_[kMedials + medial_set * 0x2c0 + medial * 32 + i];
  }
  if (final != 0) {
    for (int i = 0; i < 32; ++i) glyph[i] |= data_[kFinals + final_set * 0x380 + final * 32 + i];
  }
  return glyph;
}

void ServiceFont::text(Gl2D& gl, TextureId white, int x, int y, std::string_view text) const {
  if (!valid()) return;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (c & 0x80) {
      // Two bytes (the second may be the terminator, as in the program).
      const int second = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
      ++i;
      const std::vector<std::uint8_t> glyph = syllable(c, second);
      if (!glyph.empty()) {
        for (int r = 0; r < 16; ++r) row(gl, white, x, y + 16 - r, glyph[2 * r] << 8 | glyph[2 * r + 1], 16);
      }
      x += 16;
    } else {
      for (int r = 0; r < 16; ++r) row(gl, white, x, y + 16 - r, data_[kAscii + c * 16 + r], 8);
      x += 8;
    }
  }
}

}  // namespace piu
