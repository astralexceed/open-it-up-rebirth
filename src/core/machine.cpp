// Rebirth's power on, attract loop, logo, title and help (as PIU.EXE
// does them).

#include "core/machine.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "core/gl2d.h"

namespace piu {
namespace {

constexpr int kSoundStart = 3, kChannelStart = 2;
constexpr int kSoundCredit = 0x15, kSoundCoin = 0, kChannelCoin = 0;
constexpr int kTitleTrack = 4, kHelpTrack = 3;
// arrow541.sp2 and arrow542.sp2 pieces of the counters.
constexpr int kPieceCredit = 18, kPieceLeft = 20, kPieceRight = 21, kPieceSlash = 22, kPieceWait = 17;
constexpr int kPieceEvent = 22, kPieceFreePlay = 23;  // arrow542

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

}  // namespace

Machine::Machine(Host& host) : host_(host) {}

bool Machine::power_on() {
  eeprom_load();
  return start();
}

bool Machine::power_on(const MachineConfig& config) {
  config_ = config;
  return start();
}

bool Machine::start() {
  white_ = host_.upload(0, Pixels{1, 1, 4, {255, 255, 255, 255}});
  // The service menu's font, which the extractor took from PIU.EXE.
  if (const std::optional<std::string> font = host_.read_text("piu.fnt")) service_font_.load(*font);
  if (!ui_.load(host_)) {
    error_ = "missing-ui";
    return false;
  }
  // What is loaded now stays for good, and the program's texture manager finds a texture
  // by its file name alone: any later BGA that names one of these (the help's
  // game-256.tga, say) gets this copy, not its own.
  loading_resident_ = true;
  load_bga(bga00_, "00");
  // The objects of 00.dat.
  if (const std::optional<std::string> text = host_.read_text("spr/00/arrowetc")) {
    arrow_etc_ = load_sp2(host_, "00", *text);
  }
  // The arrows' .SP2 are loaded at power on too (arrow01, arrow02 and arrow03.tga): a later
  // BGA that names one of them gets these, not its own (the help's 03.dat has older ones).
  for (const Sp2* sp2 : {&ui_.arrow541, &ui_.arrow542, &ui_.arrow543, &ui_.arrow544, &ui_.arrow545, &arrow_etc_}) {
    for (const Sp2Piece& piece : sp2->pieces) {
      if (piece.texture.valid()) resident_textures_.emplace(piece.texture_name, piece.texture);
    }
  }
  char name[32];
  for (int i = 1; i <= 17; ++i) {
    std::snprintf(name, sizeof name, "gi%02d", i);
    load_spr(gi_[i], name);
  }
  load_spr(hgi_[0], "hgi_all");
  for (int i = 1; i <= 10; ++i) {
    std::snprintf(name, sizeof name, "hgi_%02d", i);
    load_spr(hgi_[i], name);
  }
  for (int i = 1; i <= 4; ++i) {
    std::snprintf(name, sizeof name, "dvm_%02d", i);
    load_spr(dvm_[i], name);
  }
  if (!gi_[3].pieces.empty()) life_texture_ = gi_[3].pieces[0].texture;
  combo_texture_ = host_.texture("png/00/dec00");
  glow_texture_ = host_.texture("png/00/arrow02");
  if (combo_texture_.valid()) resident_textures_.emplace("dec00", combo_texture_);
  if (glow_texture_.valid()) resident_textures_.emplace("arrow02", glow_texture_);
  load_spr(battle_[1], "bt_mc01");
  load_spr(battle_[2], "bt_mc02");
  load_bga(bga083_, "083");
  if (!load_bga(bga83_, "83")) {
    error_ = "missing-83";
    return false;
  }
  loading_resident_ = false;
  random_.seed(static_cast<std::uint32_t>(std::time(nullptr)));
  if (const std::optional<std::string> cfg = host_.read_text("stage.cfg")) stage_cfg_ = parse_stage_cfg(*cfg);
  // Every song of the table is available.
  available_.assign(stage_cfg_.songs.size(), 1);
  state_ = 0;
  return true;
}

Matrix list_matrix(const Gl2D& gl) {
  const std::array<float, 6> m = gl.list_matrix();
  return {m[0], m[1], m[2], m[3], m[4], m[5]};
}

bool Machine::load_bga(LoadedBga& into, const std::string& res) {
  into = LoadedBga{};
  const std::optional<std::string> json = host_.read_text("bga/" + res);
  if (!json) return false;
  std::optional<Bga> bga = parse_bga(*json);
  if (!bga) return false;
  bga->container = asset_key(res);
  into.bga = std::make_unique<Bga>(std::move(*bga));
  request_bga_assets(*into.bga, into.assets);
  while (const std::optional<std::string> request = into.assets.next_request()) {
    const std::string key = request->substr(4);
    if (request->compare(0, 4, "tex:") == 0) {
      const std::string stem = key.substr(key.rfind('/') + 1);
      const auto resident = resident_textures_.find(stem);
      const Texture texture = resident != resident_textures_.end() ? resident->second : host_.texture("png/" + key);
      if (texture.valid() && loading_resident_) resident_textures_.emplace(stem, texture);
      if (texture.valid()) {
        into.assets.set_texture(key, texture);
      } else {
        into.assets.mark_texture_missing(key);
      }
    } else if (const std::optional<std::string> text = host_.read_text("spr/" + key)) {
      into.assets.set_sprite(key, *text);
    } else {
      into.assets.mark_sprite_missing(key);
    }
  }
  std::vector<std::string> missing;
  into.player = std::make_unique<BgaPlayer>(*into.bga, into.assets, missing);
  return true;
}

void Machine::draw_bga(Gl2D& gl, const LoadedBga& bga, int t) {
  // The whole BGA at frame t.
  if (trace_ != nullptr) {
    trace_->push_back(std::string("B ") + bga_name(bga) + " " + std::to_string(t < 0 ? 0 : t) + " @" + std::to_string(gl.list().vertices().size()));
    if (trace_layers_only_) return;
  }
  if (!bga.player) return;
  if (const std::optional<Color> last =
          bga.player->draw(gl.list(), static_cast<float>(t < 0 ? 0 : t), 1.0f, 1.0f, list_matrix(gl))) {
    gl.color(*last);
  }
}

void Machine::draw_layer(Gl2D& gl, const LoadedBga& bga, int t, int layer, float alpha) {
  // One layer of a BGA at frame t.
  if (trace_ != nullptr) {
    trace_->push_back(std::string("L ") + bga_name(bga) + " " + std::to_string(t < 0 ? 0 : t) + " " + std::to_string(layer) + " @" +
                      std::to_string(gl.list().vertices().size()));
    if (trace_layers_only_) return;
  }
  if (!bga.player) return;
  if (const std::optional<Color> last =
          bga.player->draw_layer(gl.list(), layer, static_cast<float>(t < 0 ? 0 : t), 1.0f, 0, 0, alpha, list_matrix(gl))) {
    gl.color(*last);
  }
}

bool Machine::load_spr(Spr& into, const std::string& name) {
  into = Spr{};
  const std::optional<std::string> text = host_.read_text("spr/00/" + name);
  if (!text) return false;
  std::size_t at = 0;
  while (at < text->size()) {
    std::size_t end = text->find('\n', at);
    if (end == std::string::npos) end = text->size();
    const std::string line = text->substr(at, end - at);
    at = end + 1;
    char tex[64] = {};
    SprPiece p;
    if (std::sscanf(line.c_str(), " T %63s %f %f %f %f %f %f %f %f", tex, &p.x, &p.y, &p.w, &p.h, &p.u0, &p.v0, &p.u1,
                    &p.v1) != 9) {
      continue;
    }
    std::string stem = lower(tex);
    if (const std::size_t dot = stem.rfind('.'); dot != std::string::npos) stem.resize(dot);
    const auto resident = resident_textures_.find(stem);
    p.texture = resident != resident_textures_.end() ? resident->second : host_.texture("png/00/" + stem);
    if (p.texture.valid() && loading_resident_) resident_textures_.emplace(stem, p.texture);
    into.pieces.push_back(p);
  }
  return true;
}

void Machine::draw_spr(Gl2D& gl, const Spr& spr, int piece, bool additive) {
  // One piece, or the whole tile: screen pixels with y down, texture pixels
  // of 256.
  // A tile is drawn from its last piece to its first (where they overlap, the first is on top).
  gl.set_additive(additive);
  for (std::size_t n = spr.pieces.size(); n-- > 0;) {
    const std::size_t i = n;
    if (piece >= 0 && static_cast<int>(i) != piece) continue;
    const SprPiece& p = spr.pieces[i];
    if (!p.texture.valid()) continue;
    const float x0 = p.x, x1 = p.x + p.w, y0 = 480.0f - p.y, y1 = 480.0f - (p.y + p.h);
    const float u0 = p.u0 / 256.0f, u1 = p.u1 / 256.0f, v0 = p.v0 / 256.0f, v1 = p.v1 / 256.0f;
    gl.tile(p.texture.id, p.texture.width, p.texture.height, {x0, y0, u0, v0}, {x1, y0, u1, v0}, {x1, y1, u1, v1},
            {x0, y1, u0, v1});
  }
  gl.set_additive(false);
}

// ---- Coins: credits, coins and spending them.

int Machine::credits() const {
  if (config_.coins_per_credit == 0 || config_.game_mode == 1) return 99;
  return coins_ / config_.coins_per_credit;
}

bool Machine::has_credit() const { return credits() != 0; }

int Machine::coin_count() const {
  if (config_.coins_per_credit == 0 || config_.game_mode == 1) return 99;
  return coins_;
}

void Machine::spend_credit() {
  if (config_.game_mode == 1 || config_.coins_per_credit == 0) return;
  coins_ -= config_.coins_per_credit;
  if (coins_ < 0) coins_ = 0;
}

void Machine::coin() {
  if (config_.coins_per_credit == 0) return;
  coin_slot(1);
}

void Machine::coin_slot(int slot) {
  if (config_.game_mode == 1) return;
  const int price = config_.coins_per_credit;
  if (price == 0) {
    host_.play_sound(kSoundCredit, kChannelCoin, false);
    return;
  }
  if (slot == 1) {
    ++coin1_count_;
    ++coins_;
  } else if (slot == 2) {
    ++coin2_count_;
    coins_ += price * config_.coin2;
  } else if (slot == 3) {
    ++service_count_;
    ++coins_;
  }
  // Rebirth keeps every coin (21f88); The Premiere 2 stopped at 9 credits.
  host_.play_sound(coins_ % price == 0 ? kSoundCredit : kSoundCoin, kChannelCoin, false);
}

// ---- The main loop.

void Machine::frame(DrawList& out) {
  out.clear();
  ticks_ += 4;
  since_reset_ += 4;
  pressed_ = held_ & ~previous_;
  previous_ = held_;
  // The arrows held 22 frames repeat every frame after.
  repeat_ = 0;
  for (int p = 0; p < 2; ++p) {
    for (int b = 0; b < 5; ++b) {
      const std::uint32_t bit = 1u << (b + p * input::kPlayer2Shift);
      held_frames_[p][b] = (held_ & bit) != 0 ? held_frames_[p][b] + 1 : 0;
      if (held_frames_[p][b] > 22) repeat_ |= bit;
    }
  }
  if (state_ != 23 && (pressed_ & input::kService) != 0) coin_slot(3);
  if ((pressed_ & input::kClear) != 0) coins_ = 0;

  Gl2D gl(out);
  gl.color(gl_color_);
  dispatch(gl);
}

const char* Machine::bga_name(const LoadedBga& bga) const {
  return &bga == &screen_ ? "screen" : &bga == &picture_ ? "picture" : &bga == &menu_ ? "menu" : &bga == &list_bga_ ? "list"
       : &bga == &mode_bga_ ? "list" : &bga == &bga83_ ? "83" : &bga == &bga083_ ? "083" : &bga == &bga00_ ? "00" : "other";
}

void Machine::dispatch(Gl2D& gl) {
  switch (state_) {
    case 0: attract(); break;
    case 1: logo_load(); break;
    case 2: logo_play(gl); break;
    case 3: logo_exit(); break;
    case 4: help_load(); break;
    case 5: help_play(gl); break;
    case 6: help_exit(gl); break;
    case 7: title_load(); break;
    case 8: title_play(gl); break;
    case 9:
      // The title gave up waiting.
      frame_count_ = 0;
      host_.stop_track();
      state_ = 0;
      break;
    case 10: stage_picture(gl); break;
    case 11: mode_load(gl); break;
    case 12: mode_in(gl); break;
    case 13: mode_play(gl); break;
    case 14: mode_out(gl); break;
    case 15: list_load(gl); break;
    case 16: list_in(gl); break;
    case 17: list_play(gl); break;
    case 18: run_start(); break;
    case 20: game_play(gl); break;
    case 21: game_stop(); break;
    case 22: service_enter(); break;
    case 23: service_play(gl); break;
    case 24: state_ = 1; break;
    case 25:
    case 26:
    case 27:
    case 28: end_play(gl); break;
    case 29:
    case 30: results_play(gl); break;
    case 31: stage_end(); break;
    default: break;  // A state the table does not have does nothing (see run_start).
  }
  gl_color_ = gl.color();
}

void Machine::attract() {
  // Seven turns.
  const int turn = attract_turn_ % 7;
  ++attract_turn_;
  switch (turn) {
    case 0:
    case 4: state_ = 1; break;
    case 1:
    case 5: state_ = 7; break;
    case 3:
      // The help only with a LANGUAGE other than the first; else a demo.
      if (config_.language != 0) {
        state_ = 4;
      } else {
        demo_start();
      }
      break;
    case 6: demo_start(); break;
    default: break;
  }
}

void Machine::logo_load() {
  // 2354e: the music stops (after the service menu's EXIT, say).
  host_.stop_track();
  frame_count_ = 0;
  load_bga(screen_, "81");
  state_ = 2;
}

void Machine::logo_play(Gl2D& gl) {
  if ((pressed_ & input::kTest) != 0) {
    logo_exit();
    state_ = 22;
    return;
  }
  // Over at 286 or with a coin (at once in FREE PLAY and EVENT).
  if (frame_count_ >= 286 || coin_count() != 0) {
    logo_exit();
    return;
  }
  // Each frame draws 81.dat twice: its frame t, then t + 1.
  draw_bga(gl, screen_, frame_count_++);
  draw_bga(gl, screen_, frame_count_);
}

void Machine::logo_exit() {
  state_ = 0;
}

void Machine::help_load() {
  // 239f6: the music stops; 03K.DAT; the help's track with a player in or DEMO SOUND.
  host_.stop_track();
  load_bga(screen_, "03k");  // BGA\03K.DAT (The Premiere 2: 03.DAT)
  if ((players_ & 3) != 0 || config_.demo_sound != 0) {
    loaded_track_ = kHelpTrack;
    host_.play_track(kHelpTrack);
  }
  state_ = 5;
  frame_count_ = 0;
}

void Machine::help_play(Gl2D& gl) {
  // 23a76. After the 1,620th frame, or a press, help_exit (23b03); it goes on with the checks
  // after the first call, as the program does (a second call loads the modes again).
  if ((pressed_ & input::kTest) != 0) {
    help_exit(gl);
    state_ = 22;
    return;
  }
  if (frame_count_ < 1620) {
    draw_bga(gl, screen_, frame_count_++);
  } else {
    help_exit(gl);
  }
  if ((players_ & 3) != 0) {
    if ((pressed_ & (input::kCenter | input::kCenter << input::kPlayer2Shift)) == 0) return;
    host_.play_sound(kSoundStart, kChannelStart, false);
  } else if (coin_count() == 0) {
    return;
  }
  help_exit(gl);
}

void Machine::help_exit(Gl2D& gl) {
  host_.stop_track();
  if ((players_ & 3) == 0) {
    state_ = 0;
  } else {
    mode_load(gl);
  }
}

void Machine::game_reset() {
  mods_[0] = mods_[1] = 0;
  players_ = 0;
  stage_ = 0;
  speed_shown_[0] = speed_shown_[1] = 1000;
  speed_random_[0] = speed_random_[1] = 1000;
}

void Machine::title_load() {
  // 2364c: 82K.dat and the title's track; the modifiers and the players are cleared.
  title_music_ = false;
  host_.stop_track();
  loaded_track_ = kTitleTrack;
  select_t_ = 0;
  frame_count_ = 0;
  load_bga(screen_, "82k");  // bga\82K.dat (The Premiere 2: 82.dat)
  game_reset();
  hud_frame_ = 0;
  preview_on_ = false;
  state_ = 8;
}

void Machine::title_join(int player) {
  spend_credit();
  attract_turn_ = 0;
  players_ |= 1u << player;
  host_.play_sound(kSoundStart, kChannelStart, false);
}

void Machine::title_play(Gl2D& gl) {
  // 236d4.
  if ((pressed_ & input::kTest) != 0) {
    // 239c8: the title gives up (the music stops, the frame count goes to 0), then the service.
    frame_count_ = 0;
    host_.stop_track();
    state_ = 22;
    return;
  }
  // The frames since a player joined: after 60, or with both in, the help (SHOW HELP,
  // not in EVENT) or the modes. The title goes on drawing this frame.
  if ((players_ & 3) != 0) ++select_t_;
  if (select_t_ > 60 || (players_ & 3) == 3) {
    if (config_.show_help != 0 && config_.game_mode != 1) {
      help_load();
    } else {
      mode_load(gl);
    }
  }
  // (Every 20 frames the cabinet's lamps change.)
  const int t = frame_count_ % 616;  // 82K.DAT loops every 616 frames (The Premiere 2: 676)
  ++frame_count_;
  draw_bga(gl, screen_, t);
  draw_hud(gl);
  // The track loaded last (the title's, or the modes' if they were loaded just now) starts
  // with the first coin.
  if (coin_count() != 0 && !title_music_) {
    host_.play_track(loaded_track_);
    title_music_ = true;
  }
  draw_title_joins(gl);
  // The program's number, 38ce8's 2002, at (601, 458) in black and at (600, 459) in white.
  gl.color(0, 0, 0, 1);
  service_text(gl, 601, 458, "2002");
  gl.color(1, 1, 1, 1);
  service_text(gl, 600, 459, "2002");
  if (frame_count_ >= 1800 && coin_count() == 0 && (players_ & 3) == 0) state_ = 9;
  if (has_credit()) {
    if ((players_ & 1) == 0 && (pressed_ & input::kCenter) != 0) {
      title_join(0);
    } else if ((players_ & 2) == 0 && (pressed_ & (input::kCenter << input::kPlayer2Shift)) != 0) {
      title_join(1);
    }
  }
}

void Machine::draw_number(Gl2D& gl, int value, int x, int y) {
  // Font.tga's small digits (14x14, u = 0.3047 + d x 0.0547, v = 0.1797),
  // from the right, 12 pixels apart.
  if (!ui_.font.valid()) return;
  if (value > 99999999) value = 9;
  do {
    const int d = value % 10;
    const float u0 = static_cast<float>(d) * 0.0546875f + 0.3046875f, v0 = 0.1796875f;
    const float u1 = u0 + 0.0546875f, v1 = v0 + 0.0546875f;
    const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
    gl.tile(ui_.font.id, ui_.font.width, ui_.font.height, {fx, fy + 14, u0, v0}, {fx, fy, u0, v1}, {fx + 14, fy, u1, v1}, {fx + 14, fy + 14, u1, v0});
    value /= 10;
    x -= 12;
  } while (value != 0);
}

void Machine::draw_hud(Gl2D& gl) {
  // FREE PLAY (arrow542's piece 23) at (320, -16) in the carousels, else (320, 16);
  // EVENT (piece 22) at (320, 5) (21 on the title); else "CREDIT(S) n [coins / price]" with arrow541's
  // pieces, 27 pixels higher on the title.
  gl.color(1, 1, 1, 1);
  const int price = config_.coins_per_credit;
  const auto big = [&](int piece, float x, float y) {
    if (piece >= static_cast<int>(ui_.arrow542.pieces.size())) return;
    gl.push();
    gl.translate(x, y);
    draw_piece(gl, ui_.arrow542.pieces[static_cast<std::size_t>(piece)]);
    gl.pop();
  };
  if (price == 0) {
    const bool carousel = state_ == 12 || state_ == 13 || state_ == 16 || state_ == 17;
    big(kPieceFreePlay, 320, carousel ? -16.0f : 16.0f);
  } else if (config_.game_mode == 1) {
    big(kPieceEvent, 320, state_ == 8 ? 21.0f : 5.0f);
  } else {
    const int up = state_ == 8 ? 27 : 0;
    // CREDIT moves 10 pixels left for each digit of the credits after the first (21ae9: the
    // digits of "%d" less one, 9 past 99,999,999), so a count of 10 or more does not cover it.
    const int credits = coins_ / price;
    int digits = 0;
    if (credits > 99999999) digits = 9;
    else for (int c = credits; c >= 10; c /= 10) ++digits;
    ui_.piece(gl, 0xeb - 10 * digits, 3 + up, kPieceCredit);
    draw_number(gl, coins_ / price, 0x146, 5 + up);
    ui_.piece(gl, 0x156, 5 + up, kPieceLeft);
    draw_number(gl, coins_ % price, 0x160, 5 + up);
    ui_.piece(gl, 0x16c, 5 + up, kPieceSlash);
    draw_number(gl, price, price < 10 ? 0x17c : 0x187, 5 + up);
    ui_.piece(gl, price < 10 ? 0x188 : 0x192, 5 + up, kPieceRight);
  }
  draw_join_texts(gl);
}

void Machine::draw_mods(Gl2D& gl) {
  // 23bd0. Each player in has the dim icons of arrow541 down the side (P1 at x = 0, P2 at 608):
  // 36 speed, 34 random (red in DIVISION, where RANDOM is off), 35 mirror, 37 vanish, 38
  // unseen, then the mode (31-33 for NORMAL, HARD and CRAZY, not on the mode screens). Then the
  // lit ones (7-9 speed, 12 random speed, 10, 11, 13, 14): a player's only when the other is
  // not in, in DOUBLE and HALFDOUBLE.
  gl.color(1, 1, 1, 1);
  for (int p = 0; p < 2; ++p) {
    if ((players_ & (1u << p)) == 0) continue;
    const int x = p == 0 ? 0 : 0x260;
    ui_.piece(gl, x, 0x114, 36);
    if (mode_ == kDivision) gl.color(1, 0, 0, 1);
    ui_.piece(gl, x, 0xf4, 34);
    gl.color(1, 1, 1, 1);
    ui_.piece(gl, x, 0xd4, 35);
    ui_.piece(gl, x, 0xb4, 37);
    ui_.piece(gl, x, 0x94, 38);
    if (state_ != 12 && state_ != 13 && state_ != 14 && mode_ >= kNormal && mode_ <= kCrazy) ui_.piece(gl, x, 0x134, 31 + mode_);
  }
  for (int p = 0; p < 2; ++p) {
    if ((players_ & play::kDoubles) != 0 && (players_ & (2u >> p)) != 0) continue;
    const int x = p == 0 ? 0 : 0x260;
    const std::uint32_t m = mods_[p];
    if ((m & 2) != 0) ui_.piece(gl, x, 0x114, 7);
    if ((m & 4) != 0) ui_.piece(gl, x, 0x114, 8);
    if ((m & 8) != 0) ui_.piece(gl, x, 0x114, 9);
    if ((m & 0x200) != 0) ui_.piece(gl, x, 0x114, 12);
    if ((m & 0x40) != 0) ui_.piece(gl, x, 0xf4, 10);
    if ((m & 0x20) != 0) ui_.piece(gl, x, 0xd4, 11);
    if ((m & 0x10) != 0) ui_.piece(gl, x, 0xb4, 13);
    if ((m & 0x80) != 0) ui_.piece(gl, x, 0x94, 14);
  }
}

void Machine::draw_join_texts(Gl2D& gl) {
  if (state_ == 20) {
    // PLEASE WAIT (arrow541's 17; Portuguese 29, Spanish 30) over the side of each
    // player who is not in, blinking with the 240 Hz clock: alpha |(t % 200 - 100) / 100| + 0.2.
    if (demo_) return;
    const int piece = config_.language == 2 ? 29 : config_.language == 3 ? 30 : kPieceWait;
    const float blink = std::fabs(static_cast<float>(static_cast<int>(ticks_ % 200) - 100) * 0.01f) + 0.2f;
    gl.color(1, 1, 1, blink);
    if ((players_ & 1) == 0) ui_.piece(gl, 0x30, 0x16, piece);
    if ((players_ & 2) == 0) ui_.piece(gl, 0x1a8, 0x16, piece);
    gl.color(1, 1, 1, 1);
    return;
  }
}

void Machine::draw_title_joins(Gl2D& gl) {
  // Frames of 82.dat itself, by language: with a credit PRESS START (P1 or
  // P2, t % 30); without, INSERT COIN (20 frames in, then a
  // loop of 30 from the 19th).
  static constexpr int kStart1[4] = {1410, 1410, 1650, 1890}, kStart2[4] = {1470, 1470, 1710, 1950};
  static constexpr int kCoin1[4] = {1290, 1290, 1530, 1770}, kCoin2[4] = {1350, 1350, 1590, 1830};
  const int lang = config_.language >= 0 && config_.language < 4 ? config_.language : 0;
  const int t = frame_count_;
  for (int p = 0; p < 2; ++p) {
    if ((players_ & (1u << p)) != 0) continue;
    int frame = 0;
    if (has_credit()) {
      frame = t % 30 + (p == 0 ? kStart1 : kStart2)[lang];
    } else {
      const int base = (p == 0 ? kCoin1 : kCoin2)[lang];
      frame = t < 20 ? base + t : base + 19 + (t - 20) % 30;
    }
    draw_bga(gl, screen_, frame);
  }
}

void Machine::demo_start() {
  // NORMAL and HARD in turn; the song is the turn's entry of the table, counted in
  // the list's size but from the table's first entry (the HARD demo plays NORMAL songs).
  const int list = demo_kind_ == 1 ? kListHard : kListNormal;
  mode_ = demo_kind_ == 1 ? kHard : kNormal;
  demo_kind_ = demo_kind_ == 0 ? 1 : 0;
  const int count = stage_cfg_.count[list];
  const int turn = demo_turn_++;
  if (count <= 0 || stage_cfg_.songs.empty()) return;
  const int song = stage_cfg_.songs[static_cast<std::size_t>(turn % count)].id;
  // "run %d -n|-h -demo": the players' word becomes 0x100533 (DIVISION taken off).
  if (!run(song, 0x100433u, true, mode_ == kHard ? 2 : 1)) {
    state_ = 0;
  }
}

}  // namespace piu
