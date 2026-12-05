// Rebirth's game: "run", the play with its scroll, judging, scoring and auto play,
// the ends of a stage, the results and the next stage.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/machine.h"

namespace piu {
namespace {

// Judging windows by LEVEL, in 1/60 of a beat (distance = row - position).
constexpr int kWindows[3][4][2] = {{{-12, 7}, {-17, 12}, {-22, 17}, {-27, 22}},
                                   {{-10, 5}, {-15, 10}, {-20, 15}, {-25, 20}},
                                   {{-8, 3}, {-13, 8}, {-18, 13}, {-23, 18}}};
// The gain by LEVEL: minimum, maximum, first.
constexpr int kGain[3][3] = {{200, 1000, 500}, {100, 900, 300}, {0, 800, 100}};
constexpr int kGainLoss = -700;
constexpr int kLife = 500;
// The panels in the order the judge reads them: DL, DR, C, UL, UR, and their cells.
constexpr std::uint32_t kButtons[5] = {input::kDownLeft, input::kDownRight, input::kCenter, input::kUpLeft,
                                       input::kUpRight};
constexpr int kButtonCell[5] = {0, 4, 2, 1, 3};
// The cells' x (DL, UL, C, UR, DR) and their sprites (arrow542, 541, 545, 543, 544).
constexpr int kCellX[5] = {0, 48, 96, 144, 192};
constexpr int kCellSprite[5] = {2, 1, 5, 3, 4};
// The fields' x (single, then DOUBLE and HALFDOUBLE).
constexpr float kFieldX[2] = {28, 348};
constexpr float kDoubleFieldX[2] = {65, 312};
constexpr float kReceptorY = 376;
// Receptor flash and the judgment's scale over its 25 frames.
// The flash's last frame (count 16) reads one past the table, into the life bar's wave,
// whose first value is 1: the flash ends at full alpha for a frame (kept).
constexpr float kFlashAlpha[9] = {0.0f, 0.3f, 0.6f, 0.8f, 1.0f, 0.6f, 0.3f, 0.0f, 1.0f};
constexpr float kJudgeScale[23] = {1.52f, 1.43f, 1.35f, 1.28f, 1.21f, 1.15f, 1.1f, 1.06f, 1.03f, 1.01f, 0.99f, 0.98f,
                                   0.97f, 0.98f, 0.99f, 1.35f, 1.3f, 1.25f, 1.2f, 1.15f, 1.1f, 1.05f, 1.0f};
constexpr int kJudgeX[3] = {160, 480, 320};

const Sp2& arrow_sheet(const Ui& ui, int cell) {
  switch (kCellSprite[cell % 5]) {
    case 1: return ui.arrow541;
    case 2: return ui.arrow542;
    case 3: return ui.arrow543;
    case 4: return ui.arrow544;
    default: return ui.arrow545;
  }
}

void sp2_piece(Gl2D& gl, const Sp2& sp2, int index) {
  if (index >= 0 && index < static_cast<int>(sp2.pieces.size())) draw_piece(gl, sp2.pieces[static_cast<std::size_t>(index)]);
}

int kind_of(std::uint32_t bits) {
  // The STX kinds: 1 -n, 2 -h, 4 -c, 5 -d, 6 -hd, 7 -dv.
  if ((bits & play::kDivision) != 0) return 7;
  if ((bits & play::kHalfDouble) != 0) return 6;
  if ((bits & play::kDouble) != 0) return 5;
  if ((bits & play::kCrazy) != 0) return 4;
  if ((bits & play::kHard) != 0) return 2;
  return 1;
}

}  // namespace

int Machine::column_player(int base) const {
  if (!doubles()) return base == 0 ? 0 : 1;
  return (players_ & play::kP1) != 0 ? 0 : 1;
}

int Machine::chart_rows() const {
  int n = 0;
  for (const auto& section : chart_.sections) {
    for (const StxPart& part : section) {
      for (const auto& row : part.rows) {
        for (const std::uint8_t c : row) {
          if (c != 0) {
            ++n;
            break;
          }
        }
      }
      break;  // the first part of each section
    }
  }
  return n;
}

void Machine::apply_mods(StxPart& part, int base, std::uint32_t mods) {
  const int width = doubles() ? 10 : 5;
  for (std::size_t r = 0; r + 1 < part.rows.size(); ++r) {
    std::uint8_t* row = part.rows[r].data();
    if ((mods >> 8 & 0x10) != 0 && !doubles()) {
      // The other half copies this one.
      for (int c = 0; c < 5; ++c) row[5 - base + c] = row[base + c];
    }
    if ((mods & 0x20) != 0) {
      // Mirror.
      if (doubles()) {
        std::swap(row[0], row[8]);
        std::swap(row[1], row[9]);
        std::swap(row[2], row[7]);
        std::swap(row[3], row[5]);
        std::swap(row[4], row[6]);
      } else {
        std::swap(row[base + 0], row[base + 3]);
        std::swap(row[base + 1], row[base + 4]);
      }
    }
    if ((mods & 0x40) != 0 && (players_ & play::kDivision) == 0) {
      // As many 1s as the row had arrows, at random columns (two on one column
      // make one).
      const int from = doubles() ? 0 : base;
      int n = 0;
      for (int c = 0; c < width; ++c) {
        if (row[from + c] != 0) ++n;
        row[from + c] = 0;
      }
      for (int k = 0; k < n; ++k) {
        int c = 0;
        if ((players_ & play::kHalfDouble) != 0) {
          c = 2 + random_.next() % 6;
        } else {
          c = random_.next() % width;
        }
        row[from + c] = 1;
      }
    }
    if ((players_ & play::kHalfDouble) != 0) {
      row[0] = row[1] = row[8] = row[9] = 0;
    }
  }
}

bool Machine::run(int song, std::uint32_t bits, bool demo, int kind_override) {
  char name[16];
  std::snprintf(name, sizeof name, "%03d", song);
  const std::optional<std::string> json = host_.read_text(std::string("charts/") + name);
  if (!json) return false;
  players_ = bits;
  demo_ = demo;
  if (demo) players_ &= ~play::kDivision;
  std::optional<StxKind> kind = parse_stx(*json, kind_override > 0 ? kind_override : kind_of(players_));
  if (!kind) return false;
  chart_ = std::move(*kind);
  song_id_ = song;
  const int level = config_.level >= 0 && config_.level < 3 ? config_.level : 1;
  for (int w = 0; w < 4; ++w) {
    window_[w][0] = kWindows[level][w][0];
    window_[w][1] = kWindows[level][w][1];
  }
  gain_min_ = kGain[level][0];
  gain_max_ = kGain[level][1];
  gain_loss_ = kGainLoss;
  for (auto& section : chart_.sections) {
    for (StxPart& part : section) {
      if (doubles()) {
        apply_mods(part, 0, mods_[column_player(0)]);
      } else {
        if ((players_ & play::kP1) != 0) apply_mods(part, 0, mods_[0]);
        if ((players_ & play::kP2) != 0) apply_mods(part, 5, mods_[1]);
      }
    }
  }
  auto_section_[0] = auto_section_[1] = -1;
  for (int k = 0; k < 2; ++k) {
    PlayerState& p = p_[k];
    p = PlayerState{};
    // Only a player who plays starts with 500 of life; the other keeps 0.
    p.life = (players_ & (1u << k)) != 0 ? kLife : 0;
    p.gain = kGain[level][2];
    const StxPart* first = chart_.part(0, 0);
    p.factor = first != nullptr ? static_cast<double>(first->bpm()) * 60.0 / 14400.0 : 0.0;
    pos_[k] = 0;
    top_[k] = current_[k] = 0;
    found_section_[k] = 0;
    last_row48_[k] = -1;
    for (int& d : row_d_[k]) d = 1000;
    speed_shown_[k] = 500;
    // Each player's speed from his modifiers (in DOUBLE both from the
    // player who plays); RANDOM speed changes them every 48 rows.
    const std::uint32_t m = mods_[doubles() ? column_player(0) : k];
    speed_random_[k] = (m & 8) != 0 ? 4000 : (m & 4) != 0 ? 3000 : (m & 2) != 0 ? 2000 : 1000;
  }
  // Every column's counters start at 0 (HALFDOUBLE: 24 for its unused columns).
  std::memset(flash_, 0, sizeof flash_);
  if ((players_ & play::kHalfDouble) != 0) {
    for (const int c : {0, 1, 8, 9}) flash_[c] = press_[c] = 24;
  }
  for (int& c : press_) c = 16;
  press_new_ = 0;
  load_bga(screen_, name);
  game_t_ = -1200;  // the title for 1,200 ticks, then the music from 0
  game_frames_ = 0;
  music_on_ = false;
  clock_running_ = false;
  last_song_ms_ = 0;
  ended_ = false;
  host_.stop_track();
  state_ = 20;
  return true;
}


void Machine::choose_part(PlayerState& p) {
  // The part of the next section whose ranges (head 0x10 to 0x5C, pairs other than 0, 0)
  // hold the player's counts; the last one wins.
  const int next = p.section_index + 1;
  if (next >= 50) return;
  const int values[10] = {p.section[0], p.section[1], p.section[2], p.section[3], p.section[4],
                          p.special2,   p.special3,   p.extra[0],   p.extra[1],   p.extra[2]};
  const auto& parts = chart_.sections[static_cast<std::size_t>(next)];
  for (std::size_t k = 0; k < parts.size(); ++k) {
    bool ok = true;
    for (int i = 0; i < 10 && ok; ++i) {
      const int lo = parts[k].field(0x10 + 8 * i), hi = parts[k].field(0x14 + 8 * i);
      if (lo == 0 && hi == 0) continue;
      if (values[i] < lo || values[i] > hi) ok = false;
    }
    if (ok) p.next_part = static_cast<int>(k);
  }
}

namespace {
int judge_window(const int (&window)[4][2], int d) {
  for (int w = 0; w < 4; ++w) {
    if (d > window[w][0] && d < window[w][1]) return w + 1;  // Bounds excluded
  }
  return 0;
}
}  // namespace

void Machine::press(int cell) {
  // HALFDOUBLE's unused columns (P1's DL and UL, P2's UR and DR) never flash.
  const bool unused = (players_ & play::kHalfDouble) != 0 && (cell <= 1 || cell >= 8);
  // The press restarts the column's flash at the end of the frame (the program clears the
  // counters after drawing them), so the flash shows from the next frame.
  if (!unused) press_new_ |= 1u << cell;
}

void Machine::judge(int base, std::uint32_t pressed) {
  // The judge of a single player, for the columns from base.
  const int h = base / 5;
  PlayerState& p = p_[column_player(base)];
  p.judge = 0;
  StxPart* part = chart_.part(p.section_index, p.part);
  if (part == nullptr) return;
  const int count = part->count();
  const int top = top_[h];
  for (int b = 0; b < 5; ++b) {
    if ((pressed & kButtons[b]) == 0) continue;
    const int cell = base + kButtonCell[b];
    press(cell);
    // The first row of the next 20 with an arrow not judged in the column inside a window.
    for (int i = 0; i < 20; ++i) {
      const int r = top + i;
      if (r >= count) break;
      std::uint8_t& c = part->rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(cell)];
      if (c == 0 || c >= 128) continue;
      const int j = judge_window(window_, row_d_[h][i]);
      if (j == 0) continue;
      if (c == 2 || c == 3) {
        // DIVISION's special arrows: counted, the column's star restarted, and the part of
        // the next section chosen again from part 0.
        if (c == 2) ++p.special2;
        if (c == 3) ++p.special3;
        p.flag = 0;
        flash_[cell] = 0;
        p.next_part = 0;
        choose_part(p);
        c = 0;
      } else {
        c = static_cast<std::uint8_t>(c + 128);
      }
      // The row is complete when the player's five cells are 0, judged, 2, 3 or 4.
      std::uint8_t* row = part->rows[static_cast<std::size_t>(r)].data();
      bool complete = true;
      for (int k = base; k < base + 5; ++k) {
        const std::uint8_t v = row[k];
        if (!(v == 0 || v > 128 || v == 2 || v == 3 || v == 4)) complete = false;
      }
      if (complete) {
        // The judge, or the pending one if it is worse (which is then spent).
        p.judge = j;
        if (p.pending > j) {
          p.judge = p.pending;
          p.pending = 0;
        }
        if (p.judge == 1 || p.judge == 2) {
          for (int k = base; k < base + 5; ++k) {
            // Every judged cell of the row (over 128) restarts its star; the arrows
            // judged (129) go away.
            if (row[k] > 0x80) flash_[k] = 0;
            if (row[k] == 129) row[k] = 0;
          }
        }
      } else {
        p.pending = j;
      }
      break;
    }
  }
  // MISS: the first row of top..top+8 past the BAD window with an arrow not judged; none
  // while the row under the receptors is a section's first (current row 0).
  for (int i = 0; i < 9 && current_[h] != 0; ++i) {
    const int r = top + i;
    if (r >= count) break;
    if (row_d_[h][i] >= window_[3][0]) continue;
    std::uint8_t* row = part->rows[static_cast<std::size_t>(r)].data();
    bool open = false;
    for (int k = 0; k < 5; ++k) {
      if (row[base + k] == 1) open = true;
    }
    if (!open) continue;
    for (int k = 0; k < 5; ++k) {
      if (row[base + k] < 128) row[base + k] = static_cast<std::uint8_t>(row[base + k] + 128);
    }
    p.judge = 5;
    p.pending = 0;
    break;
  }
  score(p);
}

void Machine::judge_double(std::uint32_t pressed) {
  // The judge of DOUBLE and HALFDOUBLE, once for the player who plays: the left half's
  // panels (P1's pad), then the right half's (P2's). A panel marks its column's arrow (any
  // cell not 0 and not judged) in the first row of the next 20 inside a window, trying
  // PERFECT, GREAT, GOOD and BAD in turn; when that leaves the row's ten cells 0 or judged,
  // the row is judged (PERFECT and GREAT restart the stars of its judged cells and clear
  // it), else the panel goes on to the next row. There is no pending judge: a later panel's
  // judge replaces the earlier one.
  PlayerState& p = p_[column_player(0)];
  p.judge = 0;
  StxPart* part = chart_.part(p.section_index, p.part);
  if (part == nullptr) return;
  const int count = part->count();
  const int top = top_[0];
  for (int h = 0; h < 2; ++h) {
    const std::uint32_t pad = pressed >> (h * input::kPlayer2Shift);
    for (int b = 0; b < 5; ++b) {
      if ((pad & kButtons[b]) == 0) continue;
      const int cell = h * 5 + kButtonCell[b];
      press(cell);
      for (int i = 0; i < 20; ++i) {
        const int r = top + i;
        if (r >= count) break;
        const int j = judge_window(window_, row_d_[0][i]);
        if (j == 0) continue;
        std::uint8_t* row = part->rows[static_cast<std::size_t>(r)].data();
        std::uint8_t& c = row[cell];
        if (c == 0 || c >= 128) continue;
        c = static_cast<std::uint8_t>(c + 128);
        bool complete = true;
        for (int k = 0; k < 10; ++k) {
          if (!(row[k] == 0 || row[k] > 128)) complete = false;
        }
        if (!complete) continue;
        if (j == 1 || j == 2) {
          for (int k = 0; k < 10; ++k) {
            if (row[k] > 0x80) flash_[k] = 0;
            row[k] = 0;
          }
        }
        p.judge = j;
        break;
      }
    }
  }
  // MISS: the first row of top..top+9 past the BAD window with a cell not judged (even
  // under a section's first row); all ten cells are marked.
  for (int i = 0; i < 10; ++i) {
    const int r = top + i;
    if (r >= count) break;
    if (row_d_[0][i] >= window_[3][0]) continue;
    std::uint8_t* row = part->rows[static_cast<std::size_t>(r)].data();
    bool open = false;
    for (int k = 0; k < 10; ++k) {
      if (row[k] != 0 && row[k] < 128) open = true;
    }
    if (!open) continue;
    for (int k = 0; k < 10; ++k) {
      if (row[k] < 128) row[k] = static_cast<std::uint8_t>(row[k] + 128);
    }
    p.judge = 5;
    break;
  }
  score(p);
}

void Machine::score(PlayerState& p) {
  // A special arrow counted since the last judge shows its sign instead.
  if (p.seen2 != p.special2) p.judge = 6;
  if (p.seen3 != p.special3) p.judge = 7;
  p.seen2 = p.special2;
  p.seen3 = p.special3;
  switch (p.judge) {
    case 1:
    case 2: {
      const int k = p.judge - 1;
      ++p.counts[k];
      ++p.section[k];
      ++p.combo;
      p.miss_combo = 0;
      const int base = k == 0 ? 1000 : 500;
      if (p.combo >= 4) p.score += p.combo * 100 + base;
      p.score += base;
      p.life += p.gain * (k == 0 ? 12 : 10) / 1000;
      p.gain += k == 0 ? 20 : 16;
      break;
    }
    case 3:
      ++p.counts[2];
      ++p.section[2];
      p.combo = 0;
      p.miss_combo = 0;
      break;
    case 4:
      ++p.counts[3];
      ++p.section[3];
      p.combo = 0;
      p.miss_combo = 0;
      p.life -= 50;
      p.gain += gain_loss_ / 2;
      break;
    case 5:
      ++p.counts[4];
      ++p.section[4];
      p.combo = 0;
      ++p.miss_combo;
      p.life += -(p.life * 500 / 2000) - 20;
      p.gain += gain_loss_;  // The whole loss (BAD loses half)
      break;
    default:
      break;
  }
  if (p.judge >= 1 && p.judge <= 7) {
    p.shown = p.judge;
    p.shown_timer = p.judge >= 6 ? 40 : 25;
  }
  if (p.combo > p.max_combo) p.max_combo = p.combo;
  if (p.gain < gain_min_) {
    p.gain = gain_min_;
  } else if (p.gain > gain_max_) {
    p.gain = gain_max_;
  }
  const int total = p.counts[0] + p.counts[1] + p.counts[2] + p.counts[3] + p.counts[4];
  if (total == 0) return;
  double sum = p.counts[0] + p.counts[1] * static_cast<double>(0.9f) + p.counts[2] * static_cast<double>(0.6f) +
               p.counts[3] * -0.5 + p.counts[4] * -1.0;
  if (config_.game_mode != 1) sum += p.max_combo * static_cast<double>(0.03f);
  p.ratio = static_cast<float>(sum / total);
}

std::uint32_t Machine::auto_bits(int base) const {
  // AUTO PLAY: the panels of the cells 1 inside the PERFECT window, added to the pad's.
  const int h = doubles() ? 0 : base / 5;
  const PlayerState& p = p_[column_player(base)];
  const StxPart* part = chart_.part(p.section_index, p.part);
  if (part == nullptr) return 0;
  std::uint32_t bits = 0;
  for (int i = 0; i < 20; ++i) {
    const int r = top_[h] + i;
    if (r >= part->count()) break;
    const int d = row_d_[h][i];
    if (d <= window_[0][0] || d >= window_[0][1]) continue;
    for (int b = 0; b < 5; ++b) {
      if (part->rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(base + kButtonCell[b])] == 1) bits |= kButtons[b];
    }
  }
  return bits;
}

std::uint32_t Machine::auto_letter_bits(int base) {
  // DIVISION with the port's AUTO PLAY (the machine's own auto play never steps the letters):
  // each section it picks at random what to step, nothing, the G (cell 2), the W (cell 3) or
  // both, and steps a chosen letter inside a window once the rest of its row is judged, on a
  // frame with no arrow of its own, so that the letter's sign never takes an arrow's
  // judgment.
  const int h = base / 5;
  const PlayerState& p = p_[column_player(base)];
  if (auto_section_[h] != p.section_index) {
    auto_section_[h] = p.section_index;
    auto_letters_[h] = static_cast<int>(auto_random_() % 4);
  }
  const StxPart* part = chart_.part(p.section_index, p.part);
  if (part == nullptr || auto_letters_[h] == 0) return 0;
  std::uint32_t bits = 0;
  for (int i = 0; i < 20; ++i) {
    const int r = top_[h] + i;
    if (r >= part->count()) break;
    if (judge_window(window_, row_d_[h][i]) == 0) continue;
    const std::uint8_t* row = part->rows[static_cast<std::size_t>(r)].data();
    bool rest_judged = true;
    for (int k = base; k < base + 5; ++k) {
      if (row[k] != 0 && row[k] < 128 && row[k] != 2 && row[k] != 3 && row[k] != 4) rest_judged = false;
    }
    if (!rest_judged) continue;
    for (int b = 0; b < 5; ++b) {
      const std::uint8_t v = row[base + kButtonCell[b]];
      if ((v == 2 && (auto_letters_[h] & 1) != 0) || (v == 3 && (auto_letters_[h] & 2) != 0)) bits |= kButtons[b];
    }
  }
  return bits;
}

void Machine::draw_field(Gl2D& gl, int base) {
  // Moves the position, finds the row under the receptors, keeps the distances of
  // 20 rows for the judge and draws the arrows down to y = -60. The rows of the next
  // section follow the last one of this. DOUBLE and HALFDOUBLE draw it once for each half
  // with one set of rows, distances and position (the program's are global).
  const int half = base / 5;
  const int h = doubles() ? 0 : half;
  PlayerState& p = p_[column_player(base)];
  const std::uint32_t mods = mods_[column_player(base)];
  StxPart* part = chart_.part(p.section_index, p.part);
  if (part == nullptr) return;
  const double f = p.factor;
  {
    // How far the beat has to go, 60 to 1 (0 only on its exact start).
    const double at = pos_[h] - part->start() * 2.4 * f;
    int x = static_cast<int>(at);
    while (x < 0) x += 60;
    x %= 60;
    beat_ = at == 0.0 ? 0 : 60 - x;
  }
  int phase = static_cast<int>(pos_[h]) % 60 / 10;
  if (phase < 0) phase += 6;
  phase_ = phase;
  int idx = top_[h];
  int sec = p.section_index, at = p.part;
  StxPart* cur = part;
  int rpb = std::max(1, cur->rows_per_beat());
  // The rows above the top count in whole ticks (an integer division).
  float d = static_cast<float>(cur->start() * 2.4 * f - pos_[h] + static_cast<double>(static_cast<unsigned>(idx) * 60u / static_cast<unsigned>(rpb)));
  float found = 0;
  bool any = false;
  const float shown = static_cast<float>(speed_shown_[half]);
  gl.color(1, 1, 1, 1);
  gl.push();
  gl.translate(doubles() ? kDoubleFieldX[half] : kFieldX[half], 0);
  while (true) {
    if (d > -5.0f && d < 5.0f) {
      found = d - 4.0f;
      last_row48_[h] = current_[h];
      current_[h] = idx;
      found_section_[h] = sec;
      any = true;
    }
    if (cur->count() == 0 || (chart_.count(sec + 1, 0) == 0 && cur->count() <= idx)) break;
    top_[h] = current_[h] <= 10 ? 0 : current_[h] - 10;
    // (Rows of the next section are kept too when their number fits: the program does not
    // look at the section.)
    if (current_[h] + 10 > idx && idx - top_[h] < 20 && idx >= top_[h]) {
      row_d_[h][idx - top_[h]] = static_cast<int>(d);
    }
    const float y = kReceptorY - shown * d / 1000.0f;
    if (idx < cur->count()) {
      std::uint8_t* row = cur->rows[static_cast<std::size_t>(idx)].data();
      float alpha = 1.0f;
      if ((mods & 0x10) != 0 && y > 196.0f) alpha = (256.0f - y) / 60.0f;  // VANISH
      if ((mods & 0x80) != 0) alpha = 0.0f;
      gl.color(1, 1, 1, std::max(0.0f, std::min(1.0f, alpha)));
      if (idx == current_[h]) {  // (In any section drawn, as the program does)
        for (int k = 0; k < 5; ++k) {
          const std::uint8_t v = row[base + k];
          if (v == 2 || v == 130 || v == 3 || v == 131) p.flag = 0;
        }
      }
      for (int k = 0; k < 5; ++k) {
        std::uint8_t& v = row[base + k];
        if (v == 0) continue;
        gl.push();
        gl.translate(static_cast<float>(kCellX[k]), y);
        if (v == 1 || v == 129) sp2_piece(gl, arrow_sheet(ui_, k), phase);
        if (v == 2 || v == 130) sp2_piece(gl, arrow_etc_, phase + 6);
        if (v == 3 || v == 131) sp2_piece(gl, arrow_etc_, phase);
        gl.pop();
        if (v == 4) {
          p.flag = 1;
          v = 0;
        }
      }
    }
    ++idx;
    if (y <= -60.0f) break;
    if (chart_.count(sec, 0) <= idx && chart_.count(sec + 1, 0) != 0) {
      at = p.next_part;  // Every later section is drawn in the part chosen for the next
      ++sec;
      idx = 0;
      cur = chart_.part(sec, at);
      if (cur == nullptr) break;
      rpb = std::max(1, cur->rows_per_beat());
      d = static_cast<float>(cur->start() * 2.4 + d);
    } else {
      d += 60.0f / static_cast<float>(rpb);
    }
  }
  gl.pop();
  gl.color(1, 1, 1, 1);
  // Every 48 rows, RANDOM speed draws a new speed (both from the player who plays in
  // DOUBLE).
  if (current_[h] % 48 == 0 && current_[h] != last_row48_[h]) {
    const int r1 = mods_[0] >> 8 & 2, r2 = mods_[1] >> 8 & 2;
    if (doubles() && (r1 != 0 || r2 != 0)) {
      speed_random_[1] = (random_.next() % 4 + 1) * 1000;
      speed_random_[0] = speed_random_[1];
    } else {
      if (r1 != 0) speed_random_[0] = (random_.next() % 4 + 1) * 1000;
      if (r2 != 0) speed_random_[1] = (random_.next() % 4 + 1) * 1000;
    }
  }
  // The next section starts when its first row is under the receptors.
  if (any && current_[h] == 0 && found_section_[h] != p.section_index && (!doubles() || base == 0)) {
    ++p.section_index;
    p.part = p.next_part;
    if (const StxPart* np = chart_.part(p.section_index, p.part)) {
      p.factor = static_cast<double>(np->bpm()) * 60.0 / 14400.0;
    }
    // The position starts again 3 ticks behind the row found.
    pos_[h] = -3.0 - static_cast<double>(found);
    if (doubles()) pos_[0] = pos_[1] = pos_[h];
    p.lead = 0;
    if ((players_ & play::kDivision) != 0) {
      if (const StxPart* np = chart_.part(p.section_index, p.part)) {
        if (np->field(0x38) > np->field(0x40)) p.lead = 1;
        if (np->field(0x38) < np->field(0x40)) p.lead = 2;
      }
    }
    // A variable plus 200, but the variable is never written, so 200.
    for (int& v : row_d_[h]) v = 200;
    top_[h] = current_[h] = 0;
    // The section's counts start again: judges, special arrows (and the signs' copies of
    // them), the extra counters and the part chosen for the next section.
    std::memset(p.section, 0, sizeof p.section);
    p.special2 = p.special3 = 0;
    p.seen2 = p.seen3 = 0;
    p.extra[0] = p.extra[1] = p.extra[2] = 0;
    p.next_part = 0;
  }
}

void Machine::draw_receptors(Gl2D& gl, int base, bool additive) {
  // The receptors are part of the frame (GI01/GI14/HGI_01). The game only adds, for 16
  // frames after a press, the column's piece 6 with alpha kFlashAlpha[count / 2], nudged by
  // (1, 3), (2, 5), (2, 5), (2, 6) and (2, 4) for DL, UL, C, UR and DR.
  static constexpr int kNudge[5][2] = {{1, 3}, {2, 5}, {2, 5}, {2, 6}, {2, 4}};
  static constexpr int kCentre[5][2] = {{25, 25}, {22, 25}, {25, 25}, {25, 25}, {25, 30}};
  const int h = base / 5;
  const float fx = doubles() ? kDoubleFieldX[h] : kFieldX[h];
  // The presses first. Their blend is whatever the caller left: P2's life frame leaves
  // (SRC_ALPHA, ONE) on, so in single P2's flashes are added to the screen (a bug of the
  // original, kept).
  gl.set_additive(additive);
  for (int k = 0; k < 5; ++k) {
    if (press_[base + k] >= 16) continue;
    const int c = ++press_[base + k];
    gl.push();
    gl.translate(fx + static_cast<float>(kCellX[k] + kNudge[k][0]),
                 kReceptorY + static_cast<float>(kNudge[k][1]));
    // Grown from 0.8 by 0.01875 a frame about the column's centre.
    const float sc = static_cast<float>(c) * 0.01875f + 0.8f;
    gl.translate(static_cast<float>(kCentre[k][0]), static_cast<float>(kCentre[k][1]));
    gl.scale(sc, sc);
    gl.translate(-static_cast<float>(kCentre[k][0]), -static_cast<float>(kCentre[k][1]));
    gl.color(1, 1, 1, kFlashAlpha[std::min(c / 2, 8)]);
    sp2_piece(gl, arrow_sheet(ui_, k), 6);
    gl.pop();
  }
  gl.set_additive(false);
  // glColor3f(1, 1, 1) after the presses.
  gl.color(1, 1, 1, 1);
  // After a PERFECT or GREAT, 24 frames of arrow02.tga's star (240x240, u and v
  // 0.4039-0.9922) added at the column's centre (+35, +35): alpha 3 - n/8, scale
  // the star's table [n / 2], turned 2n degrees.
  static constexpr float kGlowScale[12] = {0.8f, 1.0f, 1.0f, 1.2f, 1.2f, 1.0f, 0.8f, 0.8f, 0.6f, 0.6f, 0.5f, 0.4f};
  if (glow_texture_.valid()) {
    gl.set_additive(true);
    for (int k = 0; k < 5; ++k) {
      // The count goes up first: the star shows its frames 1 to 23.
      if (flash_[base + k] < 24) ++flash_[base + k];
      const int n = flash_[base + k];
      if (n >= 24) continue;
      gl.push();
      gl.translate(fx + 35 + static_cast<float>(kCellX[k]), kReceptorY + 35);
      gl.color(1, 1, 1, std::min(1.0f, 3.0f - static_cast<float>(n) * 0.125f));
      gl.scale(kGlowScale[n / 2], kGlowScale[n / 2]);
      gl.rotate(static_cast<float>(n * 2));
      constexpr float a = 0.40392157f, b = 0.99215686f;
      gl.tile(glow_texture_.id, glow_texture_.width, glow_texture_.height, {-120, -120, a, a}, {-120, 120, a, b}, {120, 120, b, b}, {120, -120, b, a});
      gl.pop();
      gl.color(1, 1, 1, 1);
    }
    gl.set_additive(false);
  }
}

void Machine::draw_battle(Gl2D& gl) {
  // BATTLE's board under the fields. BT_MC01 (its first piece's size, w x h) at
  // (320 - w/2, -340), stretched 1.2 tall about its centre; then, with its texture
  // (BT_MC.tga), three numbers under it, bobbing with the beat: P1's max combo at
  // (256, 70 + beat % 60 / 10), the sign of who leads at (337, 70 + (60 - beat) % 60 / 10)
  // (0 behind, 1 even, 2 ahead) and P2's max combo at (408, 70 + beat % 60 / 10).
  // Digits: 40x48, 6 a row from v = 0.63672, three of them 34 apart to the left.
  const Spr& board = battle_[1];
  if (board.pieces.empty()) return;
  const SprPiece& first = board.pieces[0];
  const float w = std::floor(first.w / 2), h = std::floor(first.h / 2);
  gl.color(1, 1, 1, 1);
  gl.push();
  gl.translate(320 - w, -340);
  gl.translate(w, h);
  gl.scale(1, 1.2f);
  gl.translate(-w, -h);
  draw_spr(gl, board);
  gl.pop();
  const TextureId tex = first.texture.id;
  if (!first.texture.valid()) return;
  const auto cell = [&](float u0, float v0, float u1, float v1) {
    gl.tile(tex, first.texture.width, first.texture.height, {0, 48, u0, v0}, {0, 0, u0, v1}, {40, 0, u1, v1},
            {40, 48, u1, v0});
  };
  const auto number = [&](int value) {
    gl.push();
    for (int i = 0; i < 3; ++i) {
      const int d = value % 10;
      const float u0 = static_cast<float>(d % 6) * 0.15625f, v0 = static_cast<float>(d / 6) * 0.1875f + 0.63672f;
      cell(u0, v0, u0 + 0.15625f, v0 + 0.1875f);
      value /= 10;
      gl.translate(-34, 0);
    }
    gl.pop();
  };
  const int a = p_[0].max_combo, b = p_[1].max_combo;
  gl.push();
  gl.translate(256, 70.0f + static_cast<float>(beat_ % 60 / 10));
  number(a);
  gl.pop();
  gl.push();
  gl.translate(337, 70.0f + static_cast<float>((60 - beat_) % 60 / 10));
  gl.translate(-34, 0);
  const int sign = a < b ? 0 : a == b ? 1 : 2;
  const float u0 = sign == 0 ? 0.625f : 0.78125f;
  const float u1 = sign == 2 ? u0 - 0.15625f : u0 + 0.15625f;
  cell(u0, 0.82421875f, u1, 0.82421875f + 0.1875f);
  gl.pop();
  gl.push();
  gl.translate(408, 70.0f + static_cast<float>(beat_ % 60 / 10));
  number(b);
  gl.pop();
}

void Machine::draw_stage(Gl2D& gl) {
  // In the game: the stage's sign. 1st GI07, 2nd GI08, 3rd GI09 at (10, 5) (289
  // further left in DOUBLE); HALFDOUBLE HGI_06 / HGI_07 / HGI_08 where they are. In EVENT,
  // and on the 3rd stage, the final one: GI10 (HGI_10). The extra stage: HGI_09 at
  // (188, -2). In the demo, arrow542's DEMO PLAY at (120, 20) and (520, 20), blinking.
  gl.color(1, 1, 1, 1);
  const bool half = (players_ & play::kHalfDouble) != 0;
  const bool wide = (players_ & play::kDoubles) != 0;
  const Spr* sign = nullptr;
  float x = 10, y = 5;
  switch (stage_) {
    case 0:
      if (config_.game_mode == 1) {
        sign = half ? &hgi_[10] : &gi_[10];
      } else {
        sign = half ? &hgi_[6] : &gi_[7];
      }
      break;
    case 1: sign = half ? &hgi_[7] : &gi_[8]; break;
    case 2: sign = half ? &hgi_[10] : &gi_[10]; break;
    case 3:
      sign = &hgi_[9];
      x = 188;
      y = -2;
      break;
    default: break;
  }
  if (sign != nullptr) {
    gl.push();
    if (!half) {
      if (wide) gl.translate(-289, 0);
      gl.translate(x, y);
    }
    draw_spr(gl, *sign);
    gl.pop();
  }
  if (demo_ && 21 < static_cast<int>(ui_.arrow542.pieces.size())) {
    if (steady_hud_) {
      // Anti screen burn: blends like the two frames together (0.5 * yellow + 0.5 * half black).
      gl.color(0.6667f, 0.6667f, 0.1333f, 0.75f);
    } else if ((game_frames_ & 1) != 0) {
      gl.color(1, 1, 0.2f, 1);
    } else {
      gl.color(0, 0, 0, 0.5f);
    }
    for (const float dx : {120.0f, 520.0f}) {
      gl.push();
      gl.translate(dx, 20);
      draw_piece(gl, ui_.arrow542.pieces[21]);
      gl.pop();
    }
    gl.color(1, 1, 1, 1);
  }
}

void Machine::draw_frame(Gl2D& gl, int base) {
  // The frames start with glColor4f(1, 1, 1, 1): the BGA's last colour must not tint it.
  gl.color(1, 1, 1, 1);
  // The frame with the receptors (GI01; DOUBLE GI14; HALFDOUBLE HGI_01; P1 moved
  // 320 to the left), and its glow added on top (GI02, GI15, HGI_05) while the beat has
  // more than 40 of its 60 to go.
  gl.push();
  const Spr* frame = &gi_[1];
  const Spr* glow = &gi_[2];
  if ((players_ & play::kDouble) != 0) {
    frame = &gi_[14];
    glow = &gi_[15];
  } else if ((players_ & play::kHalfDouble) != 0) {
    frame = &hgi_[1];
    glow = &hgi_[5];
  } else if (base == 0) {
    gl.translate(-320, 0);
  }
  draw_spr(gl, *frame);
  if (beat_ > 40) draw_spr(gl, *glow, -1, true);
  gl.pop();
}

void Machine::draw_judgment(Gl2D& gl, int base) {
  // Arrow542's PERFECT ... MISS (pieces 7 to 11) at (160 | 480 | 320, 240), at 0.8. For
  // 25 frames (40 for the special arrows' 6 and 7) it shrinks in through kJudgeScale; from
  // 10 frames left it stands still, and in the last 8 it fades (alpha t / 8) added to the
  // screen and stretched by its own table (0 at 8: one frame unseen). COMBO (piece 12)
  // comes with a combo or a run of MISSes of 4 or more, then their numbers 70 pixels lower,
  // the MISSes in red. The numbers are drawn in the same matrix: they shrink in, stretch
  // and fade with the word.
  static constexpr float kStretch[9] = {1.35f, 1.3f, 1.25f, 1.2f, 1.15f, 1.1f, 1.05f, 1.0f, 0.0f};
  PlayerState& p = p_[column_player(base)];
  if (p.shown_timer <= 0) return;
  const int t = --p.shown_timer;
  const bool special = p.shown == 6 || p.shown == 7;
  const int x = doubles() ? kJudgeX[2] : kJudgeX[base / 5];
  gl.push();
  gl.translate(static_cast<float>(x), 240);
  float sc = 1.0f;
  if (t > 10) sc = special ? (t > 25 ? kJudgeScale[40 - t] : kJudgeScale[14]) : kJudgeScale[25 - t];
  gl.scale(sc, sc);
  // Above 8 the alpha (t / 8) is over 1: full.
  const float alpha = std::min(1.0f, static_cast<float>(t) * 0.125f);
  if (t <= 8) {
    gl.color(1, 1, 1, alpha);
    gl.scale(kStretch[t], 1);
    gl.set_additive(true);
  } else {
    gl.color(1, 1, 1, 1);
  }
  gl.push();
  gl.scale(0.8f, 0.8f);
  if (special) {
    // DIVISION's signs, brought from their place on the screen.
    gl.translate(-130, -440);
    draw_spr(gl, dvm_[p.shown == 6 ? 2 : 3], -1, t <= 8);
  } else {
    sp2_piece(gl, ui_.arrow542, 6 + p.shown);
    if (p.combo >= 4 || p.miss_combo >= 4) sp2_piece(gl, ui_.arrow542, 12);
  }
  gl.pop();
  if (!special && combo_texture_.valid()) {
    // Three digits of dec00.tga (44x45 cells, 5 a row from v = 0.65625), from (24, -70)
    // scaled 1.1, 40 pixels apart to the left.
    gl.translate(0, -70);
    const auto digits = [&](int value) {
      gl.translate(24, 0);
      gl.scale(1.1f, 1.1f);
      for (int i = 0; i < 3; ++i) {
        const int d = value % 10;
        const float u0 = static_cast<float>(d % 5) * 0.171875f, v0 = static_cast<float>(d / 5) * 0.17578125f + 0.65625f;
        const float u1 = u0 + 0.171875f, v1 = v0 + 0.17578125f;
        gl.tile(combo_texture_.id, combo_texture_.width, combo_texture_.height, {0, 45, u0, v0}, {0, 0, u0, v1}, {44, 0, u1, v1}, {44, 45, u1, v0});
        value /= 10;
        gl.translate(-40, 0);
      }
    };
    if (p.combo >= 4) {
      gl.color(1, 1, 1, alpha);
      digits(p.combo);
    }
    if (p.miss_combo >= 4) {
      gl.color(1, 0.2f, 0.2f, alpha);
      digits(p.miss_combo);
    }
  }
  gl.set_additive(false);
  gl.pop();
  gl.color(1, 1, 1, 1);
}

void Machine::draw_life(Gl2D& gl, int base) {
  // The life bar, 16 pixels tall at y = 451. Its length is the life plus a wave
  // that falls over each beat, snapped to 6 pixels; from 800 on it is full but
  // for the wave. Its brightness pulses with the beat.
  static constexpr float kWave[60] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f,
                                      0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f,
                                      0.3f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f};
  const PlayerState& p = p_[column_player(base)];
  const int k = 60 - beat_;
  const bool wide = doubles();
  const bool half = (players_ & play::kDouble) == 0 && (players_ & play::kHalfDouble) != 0;
  float f = 1.0f;
  if (k >= 0 && k < 60) {
    // Index 60 (on the beat's exact start) reads past the table: a NaN, which the bar
    // takes as full.
    const float w = wide ? kWave[k] * 0.25f : kWave[k] / 5.0f;
    f = p.life >= 800 ? w + 0.8f : w + static_cast<float>(p.life) / 1000.0f;
  }
  f = std::max(0.0f, std::min(1.0f, f));
  if (half) f *= 0.59f;  // HALFDOUBLE: a shorter bar, at (175, 445)
  const int s = static_cast<int>(f * 256.0f) / 6 * 6;
  const float u0 = static_cast<float>(253 - s) * 0.00390625f;
  const float bright = static_cast<float>(beat_) / 60.0f + 0.7f;
  // The danger sign (arrow542's piece 24, in red) blinks when STAGE BREAK could end the
  // game: below 180 of life (in DOUBLE, both players' lives).
  const int sb = config_.stage_break;
  // Anti screen burn: every frame at half alpha, what the eye sees of the blinking.
  const bool danger = sb != 0 && sb - 1 <= stage_ && (steady_hud_ || (game_frames_ & 1) == 0) &&
                      (wide ? p_[0].life < 180 && p_[1].life < 180 : p.life < 180);
  gl.color(1, 1, 1, 1);
  gl.push();
  if (danger) {
    const float ox = wide ? (half ? 175.0f + 42.0f : 75.0f + 142.0f) : (base == 0 ? 32.0f : 352.0f) + 42.0f;
    gl.push();
    gl.translate(ox, 448);
    gl.color(1, 0, 0, steady_hud_ ? 0.5f : 1.0f);
    sp2_piece(gl, ui_.arrow542, 24);
    gl.pop();
  }
  gl.color(bright, bright, bright, 1);
  if (wide) {
    // DOUBLE: font.tga's two strips, one after the other.
    const float u = (1.0f - u0) * 2.0f;
    const int width = (s + 2) * 2;
    gl.translate(half ? 175.0f : 75.0f, 445);
    if (ui_.font.valid()) {
      const auto x1 = static_cast<float>(std::min(width, 255));
      const float u1 = std::min(u, 1.0f);
      gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {-1, 22, 0, 0.84765625f}, {-1, 6, 0, 0.91796875f}, {x1, 6, u1, 0.91796875f},
              {x1, 22, u1, 0.84765625f});
      if (width > 255) {
        gl.translate(244, 0);
        const auto x2 = static_cast<float>(width - 255);
        gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {-1, 22, 0, 0.92578125f}, {-1, 6, 0, 0.99609375f}, {x2, 6, u - 1.0f, 0.99609375f},
                {x2, 22, u - 1.0f, 0.92578125f});
      }
    }
  } else if (life_texture_.valid()) {
    // GI03's texture (game-256.tga): P1's bar grows to the left, P2's to the right.
    if (base == 0) {
      gl.translate(32, 445);
      const auto x0 = static_cast<float>(253 - s);
      gl.tile(life_texture_.id, life_texture_.width, life_texture_.height, {x0, 22, u0, 0.92578125f}, {x0, 6, u0, 0.99609375f}, {256, 6, 1, 0.99609375f},
              {256, 22, 1, 0.92578125f});
    } else {
      gl.translate(352, 445);
      const auto x0 = static_cast<float>(s + 2);
      gl.tile(life_texture_.id, life_texture_.width, life_texture_.height, {x0, 22, u0, 0.92578125f}, {x0, 6, u0, 0.99609375f}, {-1, 6, 1, 0.99609375f},
              {-1, 22, 1, 0.92578125f});
    }
  }
  gl.pop();
  // The colour stays the bar's.
}

void Machine::game_play(Gl2D& gl) {
  // The presses of the last frame restart their flashes.
  for (int c = 0; c < 10; ++c) {
    if ((press_new_ & (1u << c)) != 0) press_[c] = 0;
  }
  press_new_ = 0;
  if ((pressed_ & input::kTest) != 0) {
    game_stop();
    state_ = 22;
    return;
  }
  // The ticks since the last frame (the 240 Hz clock): with a platform clock, a
  // fixed 240 Hz clock kept in step with the music; else 4 a frame.
  int dt = 4;
  if (music_on_ && timed_) {
    if (!clock_running_) {
      song_clock_.start(now_ms_, has_music_ ? song_ms_ : 0.0);
      clock_running_ = true;
    } else if (has_music_) {
      song_clock_.resync(now_ms_, song_ms_);
    }
    dt = song_clock_.advance(now_ms_, has_music_ ? FixedClock::kNoCatchUpLimit : FixedClock::kMaxCatchUp);
  }
  if (game_t_ < 0) {
    if (title_ready_ && !demo_) {
      gl.color(1, 1, 1, 1);
      gl.quad(title_texture_.id, {0, 480, 0, 0}, {640, 480, 1, 0}, {640, 0, 1, 1}, {0, 0, 0, 1});
    }
    game_t_ += 4;
    if (game_t_ >= 0) {
      game_t_ = 0;
      music_on_ = true;
      if (!demo_ || config_.demo_sound != 0) host_.play_track(song_id_);
    }
    return;
  }
  game_t_ += dt;
  ++game_frames_;
  // The positions move with the ticks.
  const bool both = !doubles();
  for (int h = 0; h < 2; ++h) {
    if (both || h == 0 || doubles()) pos_[h] += dt * p_[column_player(h * 5)].factor;
  }
  // The speeds shown move 50 a frame toward the player's speed times the part's (truncated).
  for (int h = 0; h < 2; ++h) {
    const int who = column_player(h * 5);
    const std::uint32_t m = mods_[who];
    (void)m;
    const int speed = speed_random_[h];
    const StxPart* part = chart_.part(p_[who].section_index, p_[who].part);
    const int goal = part != nullptr && part->speed() != 0 ? static_cast<int>(static_cast<double>(part->speed()) / 1000.0 * speed) : speed;
    const int diff = goal - speed_shown_[h];
    speed_shown_[h] += diff > 50 ? 50 : diff < -50 ? -50 : diff;
  }
  // Before anything is drawn, the ends of the play (with the rows of the last frame).
  const bool p1 = (players_ & play::kP1) != 0, p2 = (players_ & play::kP2) != 0;
  // The end of the song: a player's section is over and the next one is empty.
  const auto over = [&](bool joined, int h) {
    const PlayerState& p = p_[column_player(h * 5)];
    return joined && chart_.count(p.section_index, 0) <= current_[h] + 1 && chart_.count(p.section_index + 1, 0) == 0;
  };
  if (over(p1, 0) || over(p2, doubles() ? 0 : 1)) {
    frame_count_ = 0;
    const bool demo = demo_;
    game_stop();
    if (demo) return;
    const bool cleared = p_[0].ratio >= 0.6f || p_[1].ratio >= 0.6f || (mode_ == 0 && stage_ == 0);
    state_ = cleared ? 25 : 26;
    return;
  }
  // The demo ends with a coin (at once in FREE PLAY and EVENT) or after 8,400 ticks.
  if (demo_ && (coin_count() != 0 || game_t_ >= 8400)) {
    game_stop();
    return;
  }
  const auto give_up = [&]() {
    host_.stop_track();
    host_.play_sound(7, 7, false);
    frame_count_ = 0;
    state_ = 27;
  };
  // STAGE BREAK: in DOUBLE and HALFDOUBLE the life of the player who plays; else both
  // lives (a player who does not play has 0).
  const int sb = config_.stage_break;
  if (sb != 0 && stage_ >= sb - 1 && (mode_ != 0 || stage_ != 0)) {
    bool broken = false;
    if (doubles()) {
      broken = p_[p1 ? 0 : 1].life < 1;
    } else {
      broken = p_[0].life < 1 && p_[1].life < 1;
    }
    if (broken) {
      give_up();
      return;
    }
  }
  // More than 50 MISSes in a row (with two players, both).
  if (p1 && p2 ? p_[0].miss_combo > 50 && p_[1].miss_combo > 50 : p_[p1 ? 0 : 1].miss_combo > 50) {
    give_up();
    return;
  }
  // BGA, the battle's picture and both fields.
  draw_bga(gl, screen_, game_t_ / 4);
  gl.color(1, 1, 1, 1);
  if (mode_ == kBattle && !demo_) draw_battle(gl);
  const bool field[2] = {doubles() || p1, doubles() || p2};
  for (int h = 0; h < 2; ++h) {
    // DOUBLE and HALFDOUBLE draw their whole frame once for each half: twice, its glow
    // added twice (as the original does).
    if (!field[h]) continue;
    draw_frame(gl, h * 5);
  }
  for (int h = 0; h < 2; ++h) {
    if (field[h]) draw_field(gl, h * 5);
  }
  // Judging, once for each player who plays: the new panels of each pad, with the demo's
  // automatic panels added (as the program does). The port's AUTO PLAY judges only its own
  // panels; the player's still light the pads. DOUBLE and HALFDOUBLE take both pads (P2's
  // for the right half).
  const bool autop = auto_play_ || demo_;
  const auto pad = [&](int h) {
    const std::uint32_t bits = pressed_ >> (h * input::kPlayer2Shift) & 0x1f;
    if (!auto_play_) return bits;
    for (int b = 0; b < 5; ++b) {
      if ((bits & kButtons[b]) != 0) press(h * 5 + kButtonCell[b]);
    }
    return 0u;
  };
  if (doubles()) {
    std::uint32_t bits = pad(0) | pad(1) << input::kPlayer2Shift;
    if (autop) bits |= auto_bits(0) | auto_bits(5) << input::kPlayer2Shift;
    judge_double(bits);
  } else {
    for (int h = 0; h < 2; ++h) {
      if (!field[h]) continue;
      std::uint32_t bits = pad(h);
      if (autop) bits |= auto_bits(h * 5);
      if (auto_play_ && !demo_ && (players_ & play::kDivision) != 0 && bits == 0) bits = auto_letter_bits(h * 5);
      judge(h * 5, bits);
    }
  }
  for (int h = 0; h < 2; ++h) {
    if (!field[h] || (doubles() && h == 1)) continue;
    draw_judgment(gl, h * 5);
  }
  draw_mods(gl);
  draw_stage(gl);
  draw_hud(gl);
  // Each player in turn: the life bar in its frame, the receptors' flashes, then
  // DIVISION's sign. Single: GI03, the bar, then GI05 and GI06 added at half alpha (P1
  // moved 320 to the left). DOUBLE: GI13 and GI16 at 0.4, HALFDOUBLE HGI_02 and HGI_04
  // at 0.4, then the bar and both halves' flashes.
  gl.color(1, 1, 1, 1);
  if (doubles()) {
    const bool full = (players_ & play::kDouble) != 0;
    draw_spr(gl, full ? gi_[13] : hgi_[2]);
    gl.color(1, 1, 1, 0.4f);
    draw_spr(gl, full ? gi_[16] : hgi_[4]);
    gl.color(1, 1, 1, 1);
    draw_life(gl, 0);
    draw_receptors(gl, 0);
    draw_receptors(gl, 5);
    return;
  }
  // The flashes end with glColor3f(1, 1, 1): P2's GI03 and the DIVISION signs are drawn
  // in white.
  for (int h = 0; h < 2; ++h) {
    if (!field[h]) continue;
    gl.push();
    if (h == 0) gl.translate(-320, 0);
    draw_spr(gl, gi_[3]);
    gl.pop();
    draw_life(gl, h * 5);
    gl.push();
    if (h == 0) gl.translate(-320, 0);
    gl.color(1, 1, 1, 0.5f);
    draw_spr(gl, gi_[5], -1, true);
    draw_spr(gl, gi_[6], -1, true);
    gl.pop();
    // P2's frame leaves the blend added (the original sets it back only for P1).
    draw_receptors(gl, h * 5, h == 1);
    // DIVISION: DVM_01 blinking (half of every 60 frames) while the cell 4's flag is
    // up, else DVM_02 or DVM_03 by which way the section leans, or DVM_04; P1's at the
    // left, P2's at the right edge, 420 lower.
    if ((players_ & play::kDivision) == 0) continue;
    const PlayerState& p = p_[h];
    const Spr* sign = nullptr;
    if (p.flag == 1) {
      if (game_frames_ % 60 > 30) sign = &dvm_[1];
    } else {
      sign = &dvm_[p.lead == 1 ? 2 : p.lead == 2 ? 3 : 4];
    }
    if (sign == nullptr || sign->pieces.empty()) continue;
    gl.push();
    gl.translate(h == 0 ? 0.0f : 640.0f - sign->pieces[0].w, -420);
    draw_spr(gl, *sign);
    gl.pop();
  }
}

void Machine::game_stop() {
  // 2db51 frees the chart; it does not stop the music.
  demo_ = false;
  state_ = 0;
}

void Machine::end_play(Gl2D& gl) {
  const int t = frame_count_++;
  switch (state_) {
    case 25:  // Cleared, 83.dat from frame 180.
      draw_bga(gl, bga83_, t + 180);
      if (frame_count_ > 162) {
        frame_count_ = 0;
        state_ = 29;
      }
      break;
    case 26:  // Failed, 83.dat 0 to 118.
      draw_bga(gl, bga83_, t);
      if (frame_count_ > 118) {
        frame_count_ = 0;
        state_ = 28;
      }
      break;
    case 27:  // No life or 50 MISSes, 083.dat 0 to 206.
      draw_bga(gl, bga083_, t);
      if (frame_count_ > 206) {
        frame_count_ = 0;
        state_ = 28;
      }
      break;
    default:  // Game over, 083.dat from 210 for 165 frames (at once in EVENT).
      draw_bga(gl, bga083_, t + 210);
      if (frame_count_ <= 165 && config_.game_mode != 1) return;
      frame_count_ = 0;
      game_stop();
      game_reset();
      state_ = 0;
      break;
  }
}

void Machine::draw_big_number(Gl2D& gl, int x, int y, int value, int digits) {
  // Font.tga's big digits (32x31, 8 a row from v = 0.3047), a fixed count
  // of them from the right, 22 pixels apart.
  if (!ui_.font.valid()) return;
  for (int i = 0; i < digits; ++i) {
    const int d = value % 10;
    const float u0 = static_cast<float>(d % 8) * 0.125f, v0 = static_cast<float>(d / 8) * 0.12109375f + 0.3046875f;
    const float u1 = u0 + 0.125f, v1 = v0 + 0.12109375f;
    const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
    gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {fx, fy + 31, u0, v0}, {fx, fy, u0, v1}, {fx + 32, fy, u1, v1}, {fx + 32, fy + 31, u1, v0});
    value /= 10;
    x -= 22;
  }
}

void Machine::results_play(Gl2D& gl) {
  // 2f669 / 2f697. State 29 starts the count and draws the first frame at once.
  if (state_ == 29) {
    frame_count_ = 0;
    state_ = 30;
  }
  if ((pressed_ & input::kTest) != 0) {
    stage_end();
    state_ = 22;
    return;
  }
  // 83.dat from frame 342 (t % 158), its alpha fading out over the last 20 frames after
  // 500 (208ed's second value). The counter goes up before anything else is compared.
  const unsigned t0 = static_cast<unsigned>(frame_count_);
  const float fade = t0 > 500 ? static_cast<float>(static_cast<double>(520u - t0) / 20.0) : 1.0f;
  const int t = ++frame_count_;
  if (trace_ != nullptr) {
    trace_->push_back("B 83 " + std::to_string(342 + t0 % 158) + " @" + std::to_string(gl.list().vertices().size()));
  }
  if (bga83_.player && (trace_ == nullptr || !trace_layers_only_)) {
    if (const std::optional<Color> last =
            bga83_.player->draw(gl.list(), static_cast<float>(342 + t0 % 158), 1.0f, fade, list_matrix(gl))) {
      gl.color(*last);
    }
  }
  // Each player's counts appear one by one (from frame 31, every 5), added to the screen
  // in white at the fade's alpha: P1 at x = 176, P2 at 488; PERFECT ... MISS at y 343, 300,
  // 257, 214, 171, the max combo at 108 (3 digits each) and the score at (175 | 577, 61)
  // with 7.
  static constexpr int kRowsY[6] = {343, 300, 257, 214, 171, 108};
  for (int k = 0; k < 2; ++k) {
    if ((players_ & (1u << k)) == 0) continue;
    const PlayerState& p = p_[k];
    const int x = k == 0 ? 176 : 488;
    gl.color(1, 1, 1, fade);
    gl.set_additive(true);
    for (int i = 0; i < 6; ++i) {
      if (t > 30 + 5 * i) draw_big_number(gl, x, kRowsY[i], i < 5 ? p.counts[i] : p.max_combo, 3);
    }
    if (t > 60) draw_big_number(gl, k == 0 ? 175 : 577, 61, p.score, 7);
    gl.set_additive(false);
    // The grade from frame 76: two layers of 83.dat at frame 570 (P1) or 660 (P2) plus
    // up to 35, in white at half the fade. The ratio is compared as the float's bits.
    if (t > 75) {
      const int frame = (k == 0 ? 570 : 660) + std::min(t - 75, 35);
      int layer = 25;
      std::int32_t bits = 0;
      std::memcpy(&bits, &p.ratio, sizeof bits);
      if (mode_ == kBattle) {
        // The higher max combo wins; with the same, the score (P1 wins a tie).
        const PlayerState& o = p_[k ^ 1];
        const bool win = p.max_combo > o.max_combo ||
                         (p.max_combo == o.max_combo && (k == 0 ? p.score >= o.score : p.score > o.score));
        layer = win ? 35 : 37;
      } else if (bits >= 0x3f800000 && p.counts[4] == 0) {
        layer = 23;
      } else if (bits >= 0x3f666666) {
        layer = 33;
      } else if (bits >= 0x3f4ccccd) {
        layer = 31;
      } else if (bits >= 0x3f333333) {
        layer = 29;
      } else if (bits >= 0x3f19999a) {
        layer = 27;
      }
      gl.color(1, 1, 1, fade * 0.5f);
      draw_layer(gl, bga83_, frame, layer, fade * 0.5f);
      draw_layer(gl, bga83_, frame, layer + 1, fade * 0.5f);
    }
  }
  // (Up to frame 64 the cabinet's lamps blink.) Its sounds: 8 on channel 1 for each count
  // (frames 30 to 60, every 5), 9/2 at 80 and, at 90 (not in BATTLE), the voice of the best
  // ratio of both players: 23 (0.9), 24 (0.8), 25 (0.7), 26 (0.6) or 27, on channel 6.
  if (t >= 30 && t <= 60 && t % 5 == 0) host_.play_sound(8, 1, false);
  if (t == 80) host_.play_sound(9, 2, false);
  if (t == 90 && (players_ & play::kBattle) == 0) {
    std::int32_t a = 0, b = 0;
    std::memcpy(&a, &p_[0].ratio, sizeof a);
    std::memcpy(&b, &p_[1].ratio, sizeof b);
    const int voice = (a >= 0x3f666666 || b >= 0x3f666666) ? 23 : (a >= 0x3f4ccccd || b >= 0x3f4ccccd) ? 24
                    : (a >= 0x3f333333 || b >= 0x3f333333) ? 25 : (a >= 0x3f19999a || b >= 0x3f19999a) ? 26 : 27;
    host_.play_sound(voice, 6, false);
  }
  const bool center = (pressed_ & (input::kCenter | input::kCenter << input::kPlayer2Shift)) != 0;
  if (t > 520 || (t > 250 && center)) {
    // 2fe60 follows in the same frame.
    state_ = 31;
    stage_end();
  }
}

void Machine::stage_end() {
  // The stage's ratios are kept, then the next stage.
  if ((players_ & 1) != 0 && stage_ < 4) stage_ratio_[stage_][0] = p_[0].ratio;
  if ((players_ & 2) != 0 && stage_ < 4) stage_ratio_[stage_][1] = p_[1].ratio;
  host_.stop_track();
  frame_count_ = 0;
  state_ = 0;
  const auto next = [&](const char* picture) {
    load_bga(picture_, picture);
    state_ = 10;
    ++stage_;
  };
  switch (stage_) {
    case 0:
      if (config_.game_mode == 1) {
        state_ = 0;  // EVENT: one song a credit
      } else {
        next("lt01");
      }
      break;
    case 1: next("lt02"); break;
    case 2: {
      // The extra stage needs 0.9 in the three stages, from either player.
      const auto all = [&](int k) {
        // Compared as doubles with 0.9: a ratio of exactly 0.9f (0.89999998) is not enough.
        return static_cast<double>(stage_ratio_[0][k]) >= 0.9 && static_cast<double>(stage_ratio_[1][k]) >= 0.9 &&
               static_cast<double>(stage_ratio_[2][k]) >= 0.9;
      };
      if (all(0) || all(1)) {
        next("lt03");
      } else {
        state_ = 28;
      }
      break;
    }
    case 3: state_ = 28; break;
    default: break;
  }
}

}  // namespace piu
