// Rebirth's selection: the stage's pictures (state 10), the mode carousel (11 to
// 14), the song list (15 to 17) and the start of a song (18).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/machine.h"

namespace piu {
namespace {

constexpr int kSelectTrack = 2;
constexpr int kSoundMove = 3, kChannelMove = 2;    
constexpr int kSoundRepeat = 16, kChannelRepeat = 4;
constexpr int kSoundGo = 4, kChannelGo = 3;
// The mode cards of 99.dat, by mode.
constexpr const char* kModeCards[7] = {"mm_ez", "mm_h", "mm_cz", "mm_hd", "mm_fd", "mm_bt", "mm_dv"};
// The stage pictures of the first stage, by mode.
constexpr const char* kModePictures[7] = {"0971", "0972", "0975", "0973", "0974", "0976", "0977"};
// The list's background, by mode.
constexpr const char* kListBgas[7] = {"099ehc", "099ehc", "099ehc", "099hd", "099fd", "099b", "099dv"};
// The list of stage.cfg, by mode (BATTLE: by stage).
constexpr int kModeList[7] = {kListNormal, kListHard, kListCrazy, kListHalfDouble, kListDouble, kListHard, kListDivision};
// The jackets of 90K.DAT (Rebirth's table at 0x141050, ten entries of 24 bytes: name, texture,
// four songs): four to a texture, top left, top right, bottom left, bottom right. The Premiere
// 2 had 37 in 90.DAT, the last ten of them these.
constexpr int kJackets = 10;
constexpr const char* kJacketNames[kJackets] = {"cd26", "cd27", "cd28", "cd29", "cd30", "cd31", "cd32", "cd33", "cd34", "cd35"};
constexpr int kJacketSongs[kJackets][4] = {
    {0, 0, 701, 702},     {703, 704, 705, 706}, {707, 708, 709, 710}, {711, 712, 713, 714}, {715, 716, 717, 718},
    {719, 720, 721, 722}, {723, 724, 725, 726}, {727, 728, 729, 730}, {731, 732, 733, 734}, {735, 736, 0, 0}};

int countdown(unsigned since_reset, int from) { return from - static_cast<int>(since_reset / 240); }

}  // namespace

StageCfg parse_stage_cfg(const std::string& text) {
  // strtok on " \n\r\t" for the first word of each line; a T line goes on with ":\n\r",
  // an S line with " \n\r\t". MODE keeps where each list starts (up to nine) and END closes them.
  StageCfg cfg;
  int modes = 0;
  int first[9] = {};
  std::size_t at = 0;
  const auto token = [](const std::string& line, std::size_t& i, const char* separators) {
    while (i < line.size() && std::strchr(separators, line[i]) != nullptr) ++i;
    std::size_t j = i;
    while (j < line.size() && std::strchr(separators, line[j]) == nullptr) ++j;
    std::string word = line.substr(i, j - i);
    i = j < line.size() ? j + 1 : j;
    return word;
  };
  while (at < text.size()) {
    std::size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    std::size_t i = 0;
    const std::string head = token(line, i, " \n\r\t");
    if (head == "S") {
      StageSong song;
      // 305a8: the level as written (DIVISION's 99 included), and a song only with a level.
      song.level = std::atoi(token(line, i, " \n\r\t").c_str()) & 0xff;
      if (song.level != 0) {
        song.flag = 1;
        song.id = std::atoi(token(line, i, " \n\r\t").c_str()) & 0xffff;
      }
      cfg.songs.push_back(song);
    } else if (head == "T") {
      StageTitle title;
      title.id = std::atoi(token(line, i, ":\n\r").c_str());
      title.bpm = static_cast<float>(std::atof(token(line, i, ":\n\r").c_str()));
      title.name = token(line, i, ":\n\r");
      cfg.titles.push_back(title);
    } else if (head == "MODE") {
      if (modes <= 8) first[modes++] = static_cast<int>(cfg.songs.size());
    }
  }
  for (int k = 0; k < kLists; ++k) {
    if (k + 1 < modes) {
      cfg.first[k] = first[k];
      cfg.count[k] = first[k + 1] - first[k];
    }
  }
  return cfg;
}


// ---- State 10: the stage's picture, 90 frames.

void Machine::stage_picture(Gl2D& gl) {
  draw_bga(gl, picture_, frame_count_++);
  if (frame_count_ < 90) return;
  frame_count_ = 0;
  state_ = 15;
}

// ---- The mode carousel.

int Machine::place_mode(int place) const {
  const int n = card_count();
  place = ((place % n) + n) % n;
  if ((players_ & 3) == 3) {
    if (place == 3) return kBattle;
    if (place == 4) return kDivision;
    return place;
  }
  return place == 5 ? kDivision : place;
}

void Machine::mode_load(Gl2D& gl) {
  // 32522: the music stops and the EEPROM is written (settings and counters), then the
  // pictures, the cards and the track; the first frame of the entry (32706) follows at once.
  host_.stop_track();
  eeprom_save();
  card_count_ = (players_ & 3) == 3 ? 5 : 6;
  static const char* const kMenus[4] = {"0991", "0991", "0992", "0993"};
  const int lang = config_.language >= 0 && config_.language < 4 ? config_.language : 0;
  load_bga(menu_, kMenus[lang]);
  load_bga(screen_, "099");
  load_bga(mode_bga_, "099a");
  static const char* const kDigits[4] = {"02", "02", "02_p", "02_s"};
  digits_ = host_.texture(std::string("png/099/") + kDigits[lang]);
  if (!digits_.valid()) digits_ = host_.texture(std::string("png/") + kMenus[lang] + "/" + kDigits[lang]);
  if (!digits_.valid()) digits_ = host_.texture("png/099/02");
  for (int m = 0; m < 7; ++m) mode_cards_[m] = host_.texture(std::string("png/99/") + kModeCards[m]);
  loaded_track_ = kSelectTrack;
  host_.play_track(kSelectTrack);
  select_t_ = 0;
  select_move_ = 0;
  select_dir_ = 0;
  select_place_ = 0;
  select_marked_ = false;
  since_reset_ = 0;
  std::memset(code5_, 0, sizeof code5_);
  std::memset(code3_, 0, sizeof code3_);
  std::memset(code6_, 0, sizeof code6_);
  state_ = 12;
  mode_in(gl);
}

void Machine::draw_mode_card(Gl2D& gl, int place) {
  const Texture& t = mode_cards_[place_mode(place)];
  const Texture& card = t.valid() ? t : white_;
  gl.tile(card.id, card.width, card.height, {-115, -88, 0.0390625f, 0.69140625f}, {115, -88, 0.9375f, 0.69140625f}, {115, 88, 0.9375f, 0},
          {-115, 88, 0.0390625f, 0});
}

void Machine::draw_jacket(Gl2D& gl, int place) {
  const int song = list_song(place);
  for (int e = 0; e < kJackets; ++e) {
    for (int j = 0; j < 4; ++j) {
      if (kJacketSongs[e][j] != song) continue;
      const Texture& jacket = jackets_[e].valid() ? jackets_[e] : white_;
      const float u0 = static_cast<float>(j % 2) * 0.5f, u1 = u0 + 0.5f;
      const float v0 = static_cast<float>(j / 2) * 0.375f, v1 = v0 + 0.375f;
      gl.tile(jacket.id, jacket.width, jacket.height, {-110, -81, u0, v1}, {110, -81, u1, v1}, {110, 81, u1, v0},
              {-110, 81, u0, v0});
      return;
    }
  }
}

void Machine::draw_carousel(Gl2D& gl, bool list, int dir, float alpha, int entry) {
  // Modes or list (3180a, 338ec): eight cards around the middle one, at y = 318 (the list's
  // at 313). d is the
  // move under way: +1 a frame after a step to the left, -1 after a step to the right.
  const int d = dir;
  const int s = d > 0 ? 1 : d < 0 ? -1 : 0;
  const double f = static_cast<double>(d) / 20.0;
  const auto card = [&](int place) {
    if (list) {
      draw_jacket(gl, place);
    } else {
      draw_mode_card(gl, place);
    }
  };
  const auto one = [&](int i, int x, double sc) {
    const double a = i > 0 ? alpha - (f + i) * 0.25 : alpha - (std::abs(i) - f) * 0.25;
    gl.color(1, 1, 1, static_cast<float>(a));
    gl.push();
    // On entry the cards spread out from the middle over 30 frames.
    if (entry >= 0) x = 320 + (x - 320) * std::min(entry, 30) / 30;
    gl.translate(static_cast<float>(x), list ? 313.0f : 318.0f);
    gl.scale(static_cast<float>(sc), static_cast<float>(sc));
    card(i + select_place_ + s);
    gl.pop();
  };
  for (int i = 4; i > 0; --i) {
    int x = 0;
    switch (i) {
      case 4: x = (s < 0 ? 2 * d : d) + 580; break;
      case 3: x = (s < 0 ? 2 * d : d) + 540; break;
      case 2: x = (s > 0 ? 2 * d : s < 0 ? 3 * d : d) + 500; break;
      default: x = (s > 0 ? 3 * d : s < 0 ? 6 * d : d) + 440; break;
    }
    one(i, x, 1.0 - (i + f) / 10.0);
  }
  for (int i = -4; i <= 0; ++i) {
    int x = 0;
    switch (i) {
      case -4: x = (s < 0 ? 2 * d : d) + 80; break;
      case -3: x = (s != 0 ? 2 * d : d) + 100; break;
      case -2: x = (s > 0 ? 3 * d : s < 0 ? 2 * d : d) + 140; break;
      case -1: x = (s > 0 ? 6 * d : s < 0 ? 3 * d : d) + 200; break;
      default: x = (s != 0 ? 6 * d : d) + 320; break;
    }
    double sc = 1.0 - (std::abs(i) - f) / 10.0;
    if (i == 0) {
      if (s > 0) sc = 1.0 - (i + f) / 10.0;
      if (s == 0 && select_marked_) sc = 1.1;
    }
    one(i, x, sc);
  }
  if (s == 0 && entry < 0) {
    draw_layer(gl, screen_, 0, 38);
    gl.color(1, 1, 1, alpha);
    gl.push();
    gl.translate(320, list ? 313.0f : 318.0f);
    if (select_marked_) gl.scale(1.1f, 1.1f);
    card(select_place_);
    gl.pop();
  }
  gl.color(1, 1, 1, 1);
}

void Machine::draw_countdown(Gl2D& gl, int seconds) {
  // (The caller sets the colour and the blend.)
  // Two digits of 02.TGA, the units at x = 590 and the tens 38 to their left.
  if (!digits_.valid() || seconds < 0) return;
  int value = seconds;
  int x = 590;
  for (int i = 0; i < 2; ++i) {
    const int dg = value % 10;
    const float u0 = static_cast<float>(dg % 5) * 0.1875f;
    const float v0 = static_cast<float>(dg / 5) * 0.15625f + 0.6328125f;
    const float u1 = u0 + 0.1875f, v1 = v0 + 0.15625f;
    const auto fx = static_cast<float>(x);
    gl.tile(digits_.id, digits_.width, digits_.height, {fx, 437 + 40, u0, v0}, {fx, 437, u0, v1}, {fx + 48, 437, u1, v1}, {fx + 48, 437 + 40, u1, v0});
    value /= 10;
    x -= 38;
  }
}

void Machine::select_join() {
  // 30e83: the other player joins with a credit, except in DOUBLE and HALFDOUBLE. On the mode
  // carousel the cursor goes back to the first card. In EVENT the players' word also takes
  // 0x1000 (nothing reads it).
  if (has_credit() && (players_ & play::kDoubles) == 0) {
    for (int p = 0; p < 2; ++p) {
      if ((players_ & (1u << p)) != 0) continue;
      if ((pressed_ & (input::kCenter << (p * input::kPlayer2Shift))) == 0) continue;
      if (state_ == 13) select_place_ = 0;
      host_.play_sound(kSoundMove, kChannelMove, false);
      spend_credit();
      players_ |= 1u << p;
      if (config_.game_mode == 1) players_ |= 0x1000;
    }
  }
  if ((players_ & 3) == 3) card_count_ = 5;
}

void Machine::select_codes() {
  // Each new panel goes into three buffers of each player (the last 5, 3 and 6
  // panels), then the codes are looked for. Any panel of a pad sounds 3/2, on top
  // of the carousel's own sounds.
  static constexpr std::uint8_t kCodes5[5][5] = {{16, 16, 8, 16, 8}, {8, 8, 16, 8, 1}, {8, 8, 16, 8, 16},
                                                 {8, 16, 8, 2, 1},   {16, 16, 8, 16, 2}};
  static constexpr std::uint8_t kCodes3[2][3] = {{8, 8, 8}, {16, 16, 16}};
  static constexpr std::uint8_t kCode6[6] = {8, 16, 8, 16, 8, 16};
  for (int p = 0; p < 2; ++p) {
    const std::uint32_t pad = pressed_ >> (p * input::kPlayer2Shift) & 0x1f;
    if ((players_ & (1u << p)) != 0) {
      for (const std::uint8_t bit : {1, 2, 4, 8, 16}) {
        if ((pad & bit) == 0) continue;
        std::memmove(&code5_[p][0], &code5_[p][1], 4);
        code5_[p][4] = bit;
        std::memmove(&code3_[p][0], &code3_[p][1], 2);
        code3_[p][2] = bit;
        std::memmove(&code6_[p][0], &code6_[p][1], 5);
        code6_[p][5] = bit;
      }
    }
    if (pad == 0) continue;
    const std::uint32_t was_players = players_, was_mods = mods_[p];
    std::uint32_t& m = mods_[p];
    const auto clear = [&] {
      std::memset(code5_[p], 0, sizeof code5_[p]);
      std::memset(code3_[p], 0, sizeof code3_[p]);
      std::memset(code6_[p], 0, sizeof code6_[p]);
    };
    for (int c = 0; c < 5; ++c) {
      if (std::memcmp(code5_[p], kCodes5[c], 5) != 0) continue;
      switch (c) {
        case 0: m &= ~0x100u; m ^= 0x10; break;  // VANISH
        case 1: m ^= 0x20; break;                  // MIRROR
        case 2:                                    // RANDOM, not in DIVISION
          if (mode_ != kDivision) {
            m &= ~0x100u;
            m ^= 0x40;
          }
          break;
        case 3: m ^= 0x80; break;                  // the arrows unseen
        default: m &= ~0x0eu; m ^= 0x200; break;   // RANDOM speed
      }
      clear();
      break;
    }
    for (int c = 0; c < 2; ++c) {
      if (std::memcmp(code3_[p], kCodes3[c], 3) != 0) continue;
      if (c == 0) {
        // The speed: x1, x2, x3, x4, x1... and RANDOM speed off.
        const std::uint32_t old = m;
        m &= 0xfffffdf1u;
        if ((old & 8) == 0) m ^= (old & 4) != 0 ? 8u : (old & 2) != 0 ? 4u : 2u;
      } else if (state_ == 17) {
        // In the list: NORMAL, HARD and CRAZY in turn, with their lists. The other modes
        // stay, but the code still sounds 2/1.
        if (mode_ <= kCrazy) {
          mode_ = mode_ == kNormal ? kHard : mode_ == kHard ? kCrazy : kNormal;
          list_ = mode_ == kNormal ? kListNormal : mode_ == kHard ? kListHard : kListCrazy;
          players_ = (players_ & 0xfffff80fu) | (mode_ == kNormal ? play::kNormal : mode_ == kHard ? play::kHard : play::kCrazy);
          preview_on_ = false;
          host_.stop_track();
          build_list();
          select_place_ = 0;
          select_t_ = 0;
        }
        host_.play_sound(2, 1, false);
      }
      clear();
    }
    if (std::memcmp(code6_[p], kCode6, 6) == 0) {
      players_ &= 0xfff;
      m = 0;
      clear();
    }
    if (was_players != players_ || was_mods != mods_[p]) host_.play_sound(2, 1, false);
    host_.play_sound(kSoundMove, kChannelMove, false);
  }
}

namespace {
// The layer of 099A (modes) or of the list's 099xx by mode.
int mode_layer(int mode) {
  switch (mode) {
    case kHard: return 33;
    case kCrazy: return 34;
    case kHalfDouble: return 35;
    case kDouble: return 36;
    case kDivision: return 39;
    case kBattle: return 40;
    default: return 32;
  }
}
}  // namespace

void Machine::draw_mode_frame(Gl2D& gl) {
  // 3212b: 099's layers 29 to 49 at frame 0, but 32-34 and 45; 38 only while the carousel
  // moves. Layer 46 is drawn at frame 420 and then, falling through the program's switch,
  // at frame 0 as well.
  for (int layer = 29; layer < 50; ++layer) {
    if (layer == 32 || layer == 33 || layer == 34 || layer == 45) continue;
    if (layer == 46) draw_layer(gl, screen_, 420, 46);
    if (layer == 38 && select_dir_ == 0) continue;
    draw_layer(gl, screen_, 0, layer);
  }
}

void Machine::draw_select_frame(Gl2D& gl) {
  // 099's layers 0-11 and 16-25, then the pads' arrows: lit (frame t % 30 + 300)
  // while held.
  for (int layer = 0; layer < 26; ++layer) {
    if (layer >= 12 && layer <= 15) continue;
    draw_layer(gl, screen_, 0, layer);
  }
  const int lit = select_move_ % 30 + 300;
  if (select_marked_) {
    draw_layer(gl, screen_, lit, 28);
    draw_layer(gl, screen_, lit, 15);
  } else {
    draw_layer(gl, screen_, 0, 28);
  }
  const std::uint32_t held = (held_ | held_ >> input::kPlayer2Shift) & 0x1f;
  if ((held & input::kUpLeft) != 0) draw_layer(gl, screen_, lit, 11);
  if ((held & input::kUpRight) != 0) draw_layer(gl, screen_, lit, 12);
  if ((held & input::kDownLeft) != 0) {
    draw_layer(gl, screen_, lit, 13);
    draw_layer(gl, screen_, lit, 26);
    draw_layer(gl, screen_, lit, 13);
  } else {
    draw_layer(gl, screen_, 0, 26);
  }
  if ((held & input::kDownRight) != 0) {
    draw_layer(gl, screen_, lit, 14);
    draw_layer(gl, screen_, lit, 27);
    draw_layer(gl, screen_, lit, 14);
  } else {
    draw_layer(gl, screen_, 0, 27);
  }
}

void Machine::draw_select_players(Gl2D& gl, bool list) {
  // Modes and list: each player's state from 0991-0993, frame t % 30.
  // Joined: 20/21 (list 23/24), marked 26/27; in DOUBLE the other side 29/30 (list);
  // waiting with a credit 17/18, without 14/15.
  const int t = select_move_ % 30;
  for (int p = 0; p < 2; ++p) {
    int layer = 0;
    if ((players_ & (1u << p)) != 0) {
      layer = select_marked_ ? 26 + p : (list ? 23 : 20) + p;
    } else if (list && doubles()) {
      layer = 29 + p;
    } else {
      layer = (has_credit() ? 17 : 14) + p;
    }
    draw_layer(gl, menu_, t, layer);
  }
}

void Machine::draw_echo(Gl2D& gl, bool list) {
  // 31df3 / 33ef9: three growing, fading copies of the middle card. The caller scales by 1.1.
  // Half the move counter (it goes up by 2 a frame): one frame of the echo a frame.
  const int f = (select_move_ / 2) % 50;
  gl.push();
  gl.translate(291, list ? 285.0f : 289.0f);
  struct Echo {
    int below;
    float grow, fade;
  };
  static constexpr Echo kEchoes[3] = {{60, 150, 30}, {40, 100, 20}, {20, 50, 10}};
  for (const Echo& e : kEchoes) {
    if (f >= e.below) continue;
    gl.push();
    const float sc = static_cast<float>(f) / e.grow + 1.0f;
    gl.scale(sc, sc);
    gl.color(1, 1, 1, 1.0f - static_cast<float>(f) / e.fade);
    if (list) {
      draw_jacket(gl, select_place_);
    } else {
      draw_mode_card(gl, select_place_);
    }
    gl.pop();
  }
  gl.pop();
  gl.color(1, 1, 1, 1);
}

void Machine::draw_list_entry(Gl2D& gl, int t) { draw_mode_entry(gl, t, true); }

void Machine::draw_mode_entry(Gl2D& gl, int t, bool list) {
  // 3141c: the cards spreading out over 30 frames. The right ones (4 to 1, drawn first) come
  // from near the middle to x = 560, 540, 500 and 440 at full alpha less 0.25 a step; the left
  // ones (-4 to 0) from 320 to 80, 100, 140, 200 and 320, their alpha rising with t (t / 30
  // less 0.25 a step). Each at y = 318, scaled 1 - |i| / 10, the mode of place i.
  if (t > 30) t = 30;
  const float rise = static_cast<float>(t) / 30.0f;
  const auto card = [&](int i, int x, float alpha) {
    gl.color(1, 1, 1, alpha);
    gl.push();
    gl.translate(static_cast<float>(x), list ? 313.0f : 318.0f);
    const float sc = 1.0f - static_cast<float>(std::abs(i)) / 10.0f;
    gl.scale(sc, sc);
    if (list) {
      draw_jacket(gl, select_place_ + i);
    } else {
      draw_mode_card(gl, i);
    }
    gl.pop();
  };
  gl.push();
  gl.color(1, 1, 1, 1);
  gl.push();
  static constexpr int kRight[5][2] = {{0, 0}, {440, 100}, {500, 160}, {540, 200}, {560, 240}};
  for (int i = 4; i > 0; --i) card(i, kRight[i][0] - (kRight[i][1] - t * kRight[i][1] / 30), 1.0f - static_cast<float>(i) * 0.25f);
  gl.pop();
  gl.push();
  static constexpr int kLeft[5][2] = {{240, 80}, {220, 100}, {180, 140}, {120, 200}, {0, 320}};
  for (int i = -4; i <= 0; ++i) {
    const int* k = kLeft[i + 4];
    card(i, k[0] - t * k[0] / 30 + k[1], rise - static_cast<float>(-i) * 0.25f);
  }
  gl.pop();
  gl.pop();
}

void Machine::mode_in(Gl2D& gl) {
  // 32706: 87 frames of entry: 099A's layer 32, 099's layers (t % 438 + 360) but 32-34
  // and 45 (38 only unmarked), the countdown from frame 14, the cards spreading out and,
  // from frame 20, the players.
  if ((pressed_ & input::kTest) != 0) {
    state_ = 22;
    return;
  }
  draw_layer(gl, mode_bga_, select_t_ % 230 + 13, 32);
  for (int layer = 0; layer < 50; ++layer) {
    if ((layer >= 32 && layer <= 34) || layer == 45 || (layer == 38 && select_marked_)) continue;
    draw_layer(gl, screen_, select_t_ % 438 + 360, layer);
  }
  if (select_t_ >= 14) {
    // Added to the screen, in the color the layers left.
    gl.set_additive(true);
    draw_countdown(gl, 20);
    gl.set_additive(false);
  }
  draw_mode_entry(gl, select_t_, false);
  gl.push();
  if (select_t_ >= 20) draw_select_players(gl, false);
  gl.pop();
  draw_mods(gl);
  draw_hud(gl);
  if (++select_t_ >= 87) {
    select_dir_ = 0;
    select_move_ = 0;
    since_reset_ = 0;
    state_ = 13;
  }
}

void Machine::mode_play(Gl2D& gl) {
  // 32868: the mode carousel, 20 seconds. It draws first, then reads the pads (from the 4th
  // unit of select_move_, which grows by 2 a frame).
  if ((pressed_ & input::kTest) != 0) {
    state_ = 22;
    return;
  }
  int left = countdown(since_reset_, 20);
  mode_ = place_mode(select_place_);
  draw_layer(gl, mode_bga_, select_t_ % 230, mode_layer(mode_));
  draw_mode_frame(gl);
  // glColor4f(1, 1, 0, 1), added to the screen.
  gl.color(1, 1, 0, 1);
  gl.set_additive(true);
  draw_countdown(gl, left);
  gl.set_additive(false);
  if (select_dir_ == 1 && select_move_ < 20) {
    draw_carousel(gl, false, select_move_, 1.0f);
  } else if (select_dir_ == 2 && select_move_ < 20) {
    draw_carousel(gl, false, -select_move_, 1.0f);
  } else {
    gl.push();
    draw_carousel(gl, false, 0, 1.0f);
    gl.pop();
  }
  if (select_marked_) {
    gl.push();
    gl.scale(1.1f, 1.1f);
    draw_echo(gl, false);
    gl.pop();
    draw_layer(gl, screen_, select_t_ % 30 + 300, 40);
    draw_layer(gl, screen_, select_t_ % 30 + 300, 39);
  }
  draw_select_players(gl, false);
  draw_select_frame(gl);
  draw_mods(gl);
  draw_hud(gl);
  if (select_move_ > 3) {
    const int n = card_count();
    const auto left_step = [&](bool repeat) {
      select_dir_ = 1;
      select_place_ = select_place_ == 0 ? n - 1 : select_place_ - 1;
      select_move_ = 0;
      if (repeat) host_.play_sound(kSoundRepeat, kChannelRepeat, false); else host_.play_sound(kSoundMove, kChannelMove, false);
    };
    const auto right_step = [&](bool repeat) {
      select_dir_ = 2;
      if (++select_place_ >= n) select_place_ = 0;
      select_move_ = 0;
      if (repeat) host_.play_sound(kSoundRepeat, kChannelRepeat, false); else host_.play_sound(kSoundMove, kChannelMove, false);
    };
    for (int p = 0; p < 2; ++p) {
      if ((players_ & (1u << p)) == 0) continue;
      const int sh = p * input::kPlayer2Shift;
      if ((pressed_ & (input::kCenter << sh)) != 0) {
        // P2's CENTER also restarts the move; P1's sounds twice on the first mark (sic).
        if (p == 1) select_move_ = 0;
        if (select_marked_) {
          left = 0;
        } else {
          host_.play_sound(kSoundMove, kChannelMove, false);
        }
        select_marked_ = true;
        select_dir_ = 0;
        if (p == 0) host_.play_sound(kSoundMove, kChannelMove, false);
      }
      if ((pressed_ & (input::kDownLeft << sh)) != 0) {
        select_marked_ = false;
        left_step(false);
      }
      if ((pressed_ & (input::kDownRight << sh)) != 0) {
        select_marked_ = false;
        right_step(false);
      }
      if (select_move_ > 22) {
        if ((held_ & (input::kDownLeft << sh)) != 0) left_step(true);
        if ((held_ & (input::kDownRight << sh)) != 0) right_step(true);
      }
    }
  }
  ++select_t_;
  select_move_ += 2;
  select_join();
  select_codes();
  if (left < 1) {
    // The mode's bit joins the players' word, its picture is loaded and 4/3 sounds.
    host_.stop_track();
    mode_ = place_mode(select_place_);
    static constexpr std::uint32_t kModeBits[7] = {play::kNormal, play::kHard,   play::kCrazy,   play::kHalfDouble,
                                                   play::kDouble, play::kBattle, play::kDivision};
    players_ |= kModeBits[mode_];
    load_bga(picture_, kModePictures[mode_]);
    host_.play_sound(kSoundGo, kChannelGo, false);
    frame_count_ = 0;
    state_ = 14;
  }
}

void Machine::mode_out(Gl2D& gl) {
  // The mode's picture, frames 0 to 55 (the list goes on from 55), then the list of the
  // first stage.
  if ((pressed_ & input::kTest) != 0) {
    state_ = 22;
    return;
  }
  draw_bga(gl, picture_, frame_count_);
  if (frame_count_++ < 55) return;
  frame_count_ = 0;
  stage_ = 0;
  select_place_ = 0;
  select_marked_ = false;
  host_.stop_track();
  state_ = 15;
}

// ---- The song list.

int Machine::list_wrap(int i) const {
  const int n = static_cast<int>(list_songs_.size());
  if (n == 0) return 0;
  if (i < 0) i += n;
  if (i >= n) i -= n;
  return ((i % n) + n) % n;
}

int Machine::list_song(int i) const {
  return list_songs_.empty() ? 0 : list_songs_[static_cast<std::size_t>(list_wrap(i))].id;
}

int Machine::list_level(int i) const {
  return list_songs_.empty() ? 0 : list_songs_[static_cast<std::size_t>(list_wrap(i))].level;
}

void Machine::build_list() {
  // The available songs of the list.
  list_songs_.clear();
  const int first = stage_cfg_.first[list_], count = stage_cfg_.count[list_];
  for (int i = 0; i < count; ++i) {
    const auto k = static_cast<std::size_t>(first + i);
    if (k < stage_cfg_.songs.size() && k < available_.size() && available_[k] != 0) {
      list_songs_.push_back(stage_cfg_.songs[k]);
    }
  }
}

void Machine::list_load(Gl2D& gl) {
  select_marked_ = false;
  select_place_ = 0;
  select_dir_ = 0;
  preview_on_ = false;
  select_move_ = 0;
  select_t_ = 0;
  since_reset_ = 0;
  host_.stop_track();
  if (stage_ == 0) available_.assign(stage_cfg_.songs.size(), 1);
  load_bga(screen_, "099");
  digits_ = host_.texture("png/099/02");
  if (stage_ >= 1 && stage_ <= 3) {
    load_bga(picture_, "lt0" + std::to_string(stage_));
  } else if (stage_ == 0) {
    load_bga(picture_, kModePictures[mode_ >= 0 && mode_ < 7 ? mode_ : 0]);
  }
  static const char* const kMenus[4] = {"0991", "0991", "0992", "0993"};
  const int lang = config_.language >= 0 && config_.language < 4 ? config_.language : 0;
  load_bga(menu_, kMenus[lang]);
  for (int e = 0; e < kJackets; ++e) jackets_[e] = host_.texture(std::string("png/90k/") + kJacketNames[e]);
  load_bga(list_bga_, kListBgas[mode_ >= 0 && mode_ < 7 ? mode_ : 0]);
  list_ = kModeList[mode_ >= 0 && mode_ < 7 ? mode_ : 0];
  if (mode_ == kBattle) list_ = stage_ <= 1 ? kListHard : stage_ <= 3 ? kListCrazy : kListNormal;
  if (mode_ == kDivision) {
    mods_[0] &= 0xbf;
    mods_[1] &= 0xbf;
  }
  build_list();
  state_ = 16;
  list_in(gl);
}

void Machine::draw_list_frame(Gl2D& gl) {
  // 342f0: 099's layers 29 to 44 at frame 0, then the mode's sign: 47-49 (NORMAL, HARD,
  // CRAZY) coming in over 12 frames from 510, else 45 at frame 400.
  for (int layer = 29; layer <= 44; ++layer) draw_layer(gl, screen_, 0, layer);
  if (mode_ <= kCrazy) {
    draw_layer(gl, screen_, select_t_ < 12 ? select_t_ + 510 : 522, 47 + mode_);
  } else {
    draw_layer(gl, screen_, 400, 45);
  }
}

void Machine::list_in(Gl2D& gl) {
  // 3468b. The picture goes on: the mode's from frame 55 in the first stage, the stage's
  // (TRY NEXT STAGE) from frame 120 in the next three. From the fifth stage (EVENT) the list
  // comes in as the modes do: its background, 099's layers, the countdown from frame 14, the
  // jackets spreading out, the players and the level from frame 25. 20, 30 or 87 frames.
  if ((pressed_ & input::kTest) != 0) {
    state_ = 22;
    return;
  }
  if (stage_ == 0) {
    draw_bga(gl, picture_, select_t_ + 55);
  } else if (stage_ <= 3) {
    draw_bga(gl, picture_, select_t_ + 120);
  } else {
    draw_layer(gl, list_bga_, select_t_ % 230 + 13, mode_layer(mode_));
    for (int layer = 0; layer < 46; ++layer) {
      if (layer == 45) {
        if (mode_ <= kCrazy) {
          draw_layer(gl, screen_, select_t_ < 30 ? select_t_ + 490 : 522, 47 + mode_);
        } else {
          draw_layer(gl, screen_, 400, layer);
        }
      } else {
        draw_layer(gl, screen_, select_t_ % 438 + 360, layer);
      }
    }
    if (select_t_ >= 14) {
      gl.set_additive(true);
      draw_countdown(gl, 40);
      gl.set_additive(false);
    }
    draw_list_entry(gl, select_t_);
    gl.color(1, 1, 1, 1);
    if (select_t_ >= 25) {
      draw_select_players(gl, true);
      draw_level(gl);
    }
    draw_mods(gl);
    draw_hud(gl);
  }
  ++select_t_;
  const int length = stage_ == 0 ? 20 : stage_ <= 3 ? 30 : 87;
  if (select_t_ >= length) {
    select_move_ = 0;
    select_dir_ = 0;
    since_reset_ = 0;
    state_ = 17;
  }
  select_move_ = 0;
}

void Machine::list_play(Gl2D& gl) {
  // 3496a: 40 seconds (The Premiere 2: 60). It draws first, then reads the pads (from the 4th
  // unit of select_move_, which grows by 2 a frame); a step stops the preview.
  int left = countdown(since_reset_, 40);
  if ((pressed_ & input::kTest) != 0) {
    state_ = 22;
    return;
  }
  draw_layer(gl, list_bga_, select_t_ % 230 + 13, mode_layer(mode_));
  draw_list_frame(gl);
  // glColor4f(1, 1, 0, 1), added to the screen.
  gl.color(1, 1, 0, 1);
  gl.set_additive(true);
  draw_countdown(gl, left);
  gl.set_additive(false);
  if (select_dir_ == 1 && select_move_ < 20) {
    draw_carousel(gl, true, select_move_, 1.0f);
  } else if (select_dir_ == 2 && select_move_ < 20) {
    draw_carousel(gl, true, -select_move_, 1.0f);
  } else {
    if (select_move_ > 60 && !preview_on_) {
      preview_on_ = true;
      host_.stop_track();
      host_.play_preview(list_song(select_place_));
    }
    draw_carousel(gl, true, 0, 1.0f);
  }
  draw_select_players(gl, true);
  draw_select_frame(gl);
  draw_mods(gl);
  draw_hud(gl);
  gl.color(1, 1, 1, 1);
  draw_level(gl);
  if (select_marked_) {
    if (select_move_ > 10 && !preview_on_) {
      preview_on_ = true;
      host_.stop_track();
      host_.play_preview(list_song(select_place_));
    }
    gl.push();
    gl.scale(1.1f, 1.1f);
    draw_echo(gl, true);
    gl.pop();
    draw_layer(gl, screen_, select_t_ % 30 + 300, 40);
    draw_layer(gl, screen_, select_t_ % 30 + 300, 39);
  }
  if (select_move_ > 3) {
    const int n = static_cast<int>(list_songs_.size());
    const auto left_step = [&](bool repeat) {
      preview_on_ = false;
      host_.stop_track();
      select_dir_ = 1;
      select_place_ = (select_place_ == 0 ? n : select_place_) - 1;
      select_move_ = 0;
      if (repeat) host_.play_sound(kSoundRepeat, kChannelRepeat, false); else host_.play_sound(kSoundMove, kChannelMove, false);
    };
    const auto right_step = [&](bool repeat) {
      preview_on_ = false;
      host_.stop_track();
      select_dir_ = 2;
      if (++select_place_ >= n) select_place_ = 0;
      select_move_ = 0;
      if (repeat) host_.play_sound(kSoundRepeat, kChannelRepeat, false); else host_.play_sound(kSoundMove, kChannelMove, false);
    };
    for (int p = 0; p < 2; ++p) {
      if ((players_ & (1u << p)) == 0) continue;
      const int sh = p * input::kPlayer2Shift;
      if ((pressed_ & (input::kCenter << sh)) != 0) {
        // P2's CENTER also restarts the move; P1's sounds twice on the first mark (sic).
        if (p == 1) select_move_ = 0;
        if (select_marked_) {
          left = 0;
        } else {
          host_.play_sound(kSoundMove, kChannelMove, false);
        }
        select_marked_ = true;
        select_dir_ = 0;
        if (p == 0) host_.play_sound(kSoundMove, kChannelMove, false);
      }
      if ((pressed_ & (input::kDownLeft << sh)) != 0) {
        select_marked_ = false;
        left_step(false);
      }
      if ((pressed_ & (input::kDownRight << sh)) != 0) {
        select_marked_ = false;
        right_step(false);
      }
      if (select_move_ > 18) {
        if ((held_ & (input::kDownLeft << sh)) != 0) left_step(true);
        if ((held_ & (input::kDownRight << sh)) != 0) right_step(true);
      }
    }
  }
  select_join();
  select_codes();
  if (left < 1) {
    since_reset_ = 0;
    select_t_ = 0;
    select_move_ = 0;
    host_.stop_track();
    host_.play_sound(kSoundGo, kChannelGo, false);
    state_ = 18;
  }
  ++select_t_;
  select_move_ += 2;
}

void Machine::run_start() {
  // 35050. TEST in this one frame sets the state to 0x10000 instead of the service's 0x16:
  // no state has that number, so the machine stops there (a bug of the original, kept).
  if ((pressed_ & input::kTest) != 0) {
    state_ = 0x10000;
    return;
  }
  // "run %d <mode>" with the marked song, and its title T%03d. The flag adds its bit to the
  // players' word (which keeps the mode's from the carousel). BATTLE takes -h in its first two
  // stages and -c in the next two; from the fifth (EVENT) the program builds no new command
  // and runs the last one again, song and all (a bug of the original, kept).
  int song = list_song(select_place_);
  std::uint32_t bit = play::kNormal;
  int kind = 1;
  switch (mode_) {
    case kHard: bit = play::kHard; kind = 2; break;
    case kCrazy: bit = play::kCrazy; kind = 4; break;
    case kHalfDouble: bit = play::kHalfDouble; kind = 6; break;
    case kDouble: bit = play::kDouble; kind = 5; break;
    case kBattle:
      if (stage_ <= 1) {
        bit = play::kHard;
        kind = 2;
      } else if (stage_ <= 3) {
        bit = play::kCrazy;
        kind = 4;
      } else {
        song = last_run_song_;
        bit = last_run_bit_;
        kind = last_run_kind_;
      }
      break;
    case kDivision: bit = play::kDivision; kind = 7; break;
    default: break;
  }
  last_run_song_ = song;
  last_run_bit_ = bit;
  last_run_kind_ = kind;
  if (trace_ != nullptr) {
    static constexpr std::pair<std::uint32_t, const char*> kFlags[] = {{play::kNormal, "-n"}, {play::kHard, "-h"}, {play::kCrazy, "-c"},
                                                                     {play::kHalfDouble, "-hd"}, {play::kDouble, "-d"}, {play::kDivision, "-dv"}};
    const char* flag = "-n";
    for (const auto& f : kFlags) if (f.first == bit) flag = f.second;
    trace_->push_back("RUN run " + std::to_string(song) + " " + flag);
    if (trace_layers_only_) return;
  }
  char name[16];
  std::snprintf(name, sizeof name, "t%03d", song);
  title_texture_ = host_.texture(std::string("png/title/") + name);
  title_ready_ = title_texture_.valid();
  if (!run(song, players_ | bit, false, kind)) state_ = 0;
}

void Machine::draw_level(Gl2D& gl) {
  // At (328, 154) scaled 0.7, the game draws the marked song's level with font.tga's
  // big digits (32x31 cells of 8 a row from v = 0.3047), two digits 22 pixels apart.
  // Level 99 (DIVISION) is a picture of its own (3316d): two cells at u 0.8633-0.9414, v 0.1836-0.2539, 41
  // pixels high (y - 5 to y + 36).
  if (!ui_.font.valid() || list_songs_.empty()) return;
  const int level = list_level(select_place_);
  gl.push();
  gl.translate(328, 154);
  gl.scale(0.7f, 0.7f);
  gl.color(1, 1, 1, 1);
  if (level == 99) {
    for (const int x : {5, -13}) {
      const auto fx = static_cast<float>(x);
      gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {fx, 36, 0.86328125f, 0.18359375f}, {fx, -5, 0.86328125f, 0.25390625f},
              {fx + 32, -5, 0.94140625f, 0.25390625f}, {fx + 32, 36, 0.94140625f, 0.18359375f});
    }
  } else {
    int value = level, x = 0;
    for (int i = 0; i < 2; ++i) {
      const int dg = value % 10;
      const float u0 = static_cast<float>(dg % 8) * 0.125f, v0 = static_cast<float>(dg / 8) * 0.12109375f + 0.3046875f;
      const float u1 = u0 + 0.125f, v1 = v0 + 0.12109375f;
      const auto fx = static_cast<float>(x);
      gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {fx, 31, u0, v0}, {fx, 0, u0, v1}, {fx + 32, 0, u1, v1}, {fx + 32, 31, u1, v0});
      value /= 10;
      x -= 22;
    }
  }
  gl.pop();
}

}  // namespace piu
