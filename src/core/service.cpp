// Rebirth's service menu (states 22 and 23) and its EEPROM, read in its own program (357b7,
// 35828 and the pages it calls): SETUP MENU (I/O TEST, EEPROM TEST, SCREEN TEST, GAME OPTION,
// COIN OPTION, SOUND TEST, BOOKEEPING, EXIT), the "PUMP IT UP (REBIRTH / %d)" and copyright
// footer and the "Lock OK = %d Err = %d" line of the sound board's check.
//
// Each page keeps its texts in Korean and in English and picks them with a flag
// ([0xa76990]). The Premiere 2 sets it to 1 (English); Rebirth, sold only in Korea, sets it
// to 0 on entering and on every frame, so its menus are Korean. It also hides COIN2 SETTING
// and the COIN 2 counter, and keeps LANGUAGE at KOREAN. The texts are drawn with the
// program's own 8x16 and Hangul bitmap font (service_font.h), as the program draws them.
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "core/machine.h"

namespace piu {
namespace {

constexpr int kStateService = 23;

constexpr std::uint32_t kSignature = 0x52554950;  // "PIUR"

// glColor3fv tables, three floats apiece.
constexpr Color kRed{1, 0, 0, 1};      // The item under the cursor, a held button.
constexpr Color kYellow{1, 1, 0, 1};
constexpr Color kGreen{0, 1, 0, 1};    // A value at its factory setting.
constexpr Color kCyan{0, 1, 1, 1};
constexpr Color kBlue{0, 0, 1, 1};
constexpr Color kMagenta{1, 0, 1, 1};
constexpr Color kWhite{1, 1, 1, 1};
constexpr Color kBlack{0, 0, 0, 1};

// Text positions of the pages, in OpenGL's y-up pixels. The PREX draws its titles at 0x1b0
// (SOUND TEST's stays at 0x1c2) and the items of GAME OPTION and COIN OPTION at 0xc4.
constexpr int kTitleX = 0x114, kTitleY = 0x1b0, kSoundTitleY = 0x1c2;
constexpr int kListY = 0x160, kListStep = 0x14;
constexpr int kItemX = 0xb4, kOptionX = 0xc4, kValueX = 0x194, kCoinValueX = 0x174;

// Every text of the menus in Korean (CP949, as the program keeps it) and in English.
struct Text {
  const char* korean;
  const char* english;
};
constexpr Text kSetupMenu = {"\xc8\xaf\xb0\xe6 \xbc\xb3\xc1\xa4", "SETUP MENU"};  // 환경 설정
constexpr int kMainItemCount = 8;
constexpr Text kMainItems[kMainItemCount] = {
    {"I/O \xc5\xd7\xbd\xba\xc6\xae", "I/O TEST"},                                    // I/O 테스트
    {"EEPROM \xc5\xd7\xbd\xba\xc6\xae", "EEPROM TEST"},                              // EEPROM 테스트
    {"\xbd\xba\xc5\xa9\xb8\xb0 \xc5\xd7\xbd\xba\xc6\xae", "SCREEN TEST"},          // 스크린 테스트
    {"\xb0\xd4\xc0\xd3 \xbc\xb3\xc1\xa4", "GAME OPTION"},                            // 게임 설정
    {"\xc4\xda\xc0\xce \xbc\xb3\xc1\xa4", "COIN OPTION"},                            // 코인 설정
    {"\xbb\xe7\xbf\xee\xb5\xe5 \xc5\xd7\xbd\xba\xc6\xae", "SOUND TEST"},           // 사운드 테스트
    {"\xc5\xeb\xb0\xe8", "BOOKEEPING"},                                              // 통계 (sic)
    {"\xb3\xaa\xb0\xa1\xb1\xe2", "EXIT"}};                                          // 나가기
constexpr Text kExit = kMainItems[7];
constexpr Text kGameOption = kMainItems[3];
constexpr Text kSoundTest = kMainItems[5];
constexpr Text kBookkeeping = {"\xc5\xeb\xb0\xe8", "BOOKKEEPING MENU"};                                       // 통계
constexpr Text kClearTitle = {"\xc5\xeb\xb0\xe8 \xc0\xda\xb7\xe1 \xc3\xca\xb1\xe2\xc8\xad", "BOOKKEEPING MENU"};  // 통계 자료 초기화
constexpr Text kClearQuestion = {"\xc5\xeb\xb0\xe8\xc0\xda\xb7\xe1\xb8\xa6 \xc3\xca\xb1\xe2\xc8\xad \xc7\xd2\xb1\xee\xbf\xe4?",
                                 "CLEAR BOOKKEEPING DATA ?"};  // 통계자료를 초기화 할까요?
constexpr Text kReset = {"\xc3\xca\xb1\xe2\xc8\xad", "RESET"};  // 초기화
constexpr Text kYesNo[2] = {{"\xbf\xb9", "YES"}, {"\xbe\xc6\xb4\xcf\xbf\xc0", "NO"}};  // 예, 아니오
// SCREEN TEST's two lines over a black box, only in Korean: "Set the thick lines of the border at
// the edges of the monitor." and "Set the screen so that the colors come out right."
constexpr const char* kScreenHints[2] = {
    "\xc5\xd7\xb5\xce\xb8\xae\xc0\xc7 \xb1\xbd\xc0\xba \xbc\xb1\xc0\xbb \xb8\xf0\xb4\xcf\xc5\xcd\xc0\xc7 "
    "\xb0\xa1\xc0\xe5\xc0\xda\xb8\xae\xbf\xa1 \xb8\xc2\xc3\xdf\xbe\xee \xbc\xb3\xc1\xa4\xc7\xcf\xbf\xa9 "
    "\xc1\xd6\xbd\xca\xbd\xc3\xbf\xc0.",
    "\xbb\xf6\xbb\xf3\xc0\xcc \xbf\xc3\xb9\xd9\xb8\xa3\xb0\xd4 \xb3\xaa\xbf\xc0\xb5\xb5\xb7\xcf "
    "\xc8\xad\xb8\xe9\xc0\xbb \xbc\xb3\xc1\xa4\xc7\xd8 \xc1\xd6\xbd\xc3\xb1\xe2 \xb9\xd9\xb6\xf8\xb4\xcf\xb4\xd9."};
// The service pages, as the main list numbers them (EXIT and the question of RESET after).
constexpr int kPageBookkeeping = 7, kPageExit = 8, kPageClear = 9;
// The bookkeeping's counters after the settings: COIN 1, COIN 2 and SERVICE, u32 each.
constexpr std::size_t kEepromCounters = 0x74;
constexpr Text kDefault = {"\xb1\xe2\xba\xbb \xbc\xb3\xc1\xa4", "DEFAULT SETTING"};                        // 기본 설정
constexpr Text kSaveExit = {"\xc0\xfa\xc0\xe5 \xc8\xc4 \xb3\xaa\xb0\xa1\xb1\xe2", "SAVE AND EXIT"};          // 저장 후 나가기
constexpr int kGameItemCount = 9;
constexpr Text kGameItems[kGameItemCount] = {
    {"\xb0\xd4\xc0\xd3 \xb8\xf0\xb5\xe5", "GAME MODE"},                      // 게임 모드
    {"\xb7\xb9\xba\xa7", "LEVEL"},                                              // 레벨
    {"\xb0\xd4\xc0\xd3 \xbf\xc0\xb9\xf6", "STAGE BREAK"},                    // 게임 오버
    {"\xbe\xf0\xbe\xee", "LANGUAGE"},                                           // 언어
    {"\xb5\xa5\xb8\xf0 \xbb\xe7\xbf\xee\xb5\xe5", "DEMO SOUND"},              // 데모 사운드
    {"\xb0\xd4\xc0\xd3\xb9\xe6\xb9\xfd \xc7\xa5\xbd\xc3", "SHOW HELP"},        // 게임방법 표시
    kDefault, kSaveExit, kExit};
// COIN OPTION's items keep COIN1 and COIN2 in English; its title is English only.
constexpr Text kCoinItems[5] = {{"COIN1 SETTING", "COIN1 SETTING"}, {"COIN2 SETTING", "COIN2 SETTING"}, kDefault, kSaveExit, kExit};
constexpr Text kSoundItems[3] = {{"\xc0\xbd\xbe\xc7", "AUDIO"}, {"\xc8\xbf\xb0\xfa\xc0\xbd", "EFFECT SOUND"}, kExit};  // 음악, 효과음
constexpr Text kLevels[3] = {{"1. \xbd\xac\xbf\xf2", "1. EASY"}, {"2. \xba\xb8\xc5\xeb", "2. NORMAL"},
                             {"3. \xbe\xee\xb7\xc1\xbf\xf2", "3. HARD"}};  // 쉬움, 보통, 어려움
constexpr Text kLanguages[4] = {{"\xc7\xd1\xb1\xdb", "KOREAN"}, {"\xbf\xb5\xbe\xee", "ENGLISH"},
                                {"\xc6\xf7\xb8\xa3\xc5\xf5\xb0\xa5\xbe\xee", "PORTUGUESE"},
                                {"\xbd\xba\xc6\xe4\xc0\xce\xbe\xee", "SPANISH"}};  // 한글, 영어, 포르투갈어, 스페인어
constexpr Text kSwitch[2] = {{"\xb2\xa8\xc1\xfc", "OFF"}, {"\xc4\xd1\xc1\xfc", "ON"}};  // 꺼짐, 켜짐

// What the EEPROM TEST writes, with its terminator and the byte after it.
constexpr char kEepromPattern[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
constexpr std::size_t kEepromPatternBytes = sizeof(kEepromPattern) + 1;

constexpr int kEffects = 0x23;  // SOUND TEST: effects 0 to 34.

void put_u32(std::uint8_t* at, std::uint32_t value) {
  for (int i = 0; i < 4; ++i) at[i] = static_cast<std::uint8_t>(value >> (8 * i));
}

std::uint32_t get_u32(const std::uint8_t* at) {
  std::uint32_t value = 0;
  for (int i = 3; i >= 0; --i) value = value << 8 | at[i];
  return value;
}

void write_settings(std::uint8_t* at, const MachineConfig& c) {
  const int values[8] = {c.game_mode, c.level,      c.stage_break,      c.language,
                         c.demo_sound, c.show_help, c.coins_per_credit, c.coin2};
  for (int i = 0; i < 8; ++i) at[i] = static_cast<std::uint8_t>(values[i]);
}

MachineConfig read_settings(const std::uint8_t* at) {
  MachineConfig c;
  c.game_mode = at[0];
  c.level = at[1];
  c.stage_break = at[2];
  c.language = at[3];
  c.demo_sound = at[4];
  c.show_help = at[5];
  c.coins_per_credit = at[6];
  c.coin2 = at[7];
  return c;
}

}  // namespace

std::uint32_t settings_checksum(const std::uint8_t* bytes, std::size_t size) {
  // Adler-32, with a start of 1.
  std::uint32_t a = 1, b = 0;
  for (std::size_t i = 0; i < size; ++i) {
    a = (bytes[i] + a) % 0xfff1;
    b = (b + a) % 0xfff1;
  }
  return b * 0x10000 + a;
}

void Machine::factory_game() {
  // Everything but the coins.
  const int coin1 = config_.coins_per_credit, coin2 = config_.coin2;
  config_ = MachineConfig{};
  config_.coins_per_credit = coin1;
  config_.coin2 = coin2;
}

void Machine::factory_coin() {
  config_.coins_per_credit = MachineConfig{}.coins_per_credit;
  config_.coin2 = MachineConfig{}.coin2;
}

void Machine::eeprom_save() {
  // Signature, checksum and the 0x80 bytes from address 0.
  std::uint8_t* at = eeprom_ + kEepromSettings;
  put_u32(at, kSignature);
  write_settings(at + 8, config_);
  put_u32(at + 4, settings_checksum(at + 8, 8));
  // The counters follow the settings; the checksum leaves them out.
  put_u32(eeprom_ + kEepromCounters, static_cast<std::uint32_t>(coin1_count_));
  put_u32(eeprom_ + kEepromCounters + 4, static_cast<std::uint32_t>(coin2_count_));
  put_u32(eeprom_ + kEepromCounters + 8, static_cast<std::uint32_t>(service_count_));
  host_.write_eeprom(std::vector<std::uint8_t>(eeprom_, eeprom_ + kEepromSize));
}

void Machine::eeprom_load() {
  // A part that was never written reads as 0xFF.
  std::memset(eeprom_, 0xff, kEepromSize);
  if (const std::optional<std::vector<std::uint8_t>> bytes = host_.read_eeprom()) {
    std::memcpy(eeprom_, bytes->data(), bytes->size() < kEepromSize ? bytes->size() : kEepromSize);
  }
  // Blank, factory settings and counters at 0.
  const auto clear = [this] {
    std::memset(eeprom_, 0xff, kEepromSize);
    config_ = MachineConfig{};
    coin1_count_ = coin2_count_ = service_count_ = 0;
    put_u32(eeprom_ + kEepromSettings, kSignature);
    write_settings(eeprom_ + kEepromSettings + 8, config_);
    put_u32(eeprom_ + kEepromSettings + 4, settings_checksum(eeprom_ + kEepromSettings + 8, 8));
    for (int i = 0; i < 3; ++i) put_u32(eeprom_ + kEepromCounters + 4 * i, 0);
  };
  const std::uint8_t* at = eeprom_ + kEepromSettings;
  config_ = read_settings(at + 8);
  coin1_count_ = static_cast<int>(get_u32(eeprom_ + kEepromCounters));
  coin2_count_ = static_cast<int>(get_u32(eeprom_ + kEepromCounters + 4));
  service_count_ = static_cast<int>(get_u32(eeprom_ + kEepromCounters + 8));
  if (get_u32(at) != kSignature) {
    // "Warning - ident mismatch": cleared and written back.
    clear();
    eeprom_save();
  }
  if (settings_checksum(at + 8, 8) != get_u32(at + 4)) {
    // "Warning - EEPROM chksum err": cleared, not written.
    clear();
  }
}

void Machine::service_enter() {
  // 357b7: the music stops; page, language flag, cursor, item and the question's answer go to 0.
  host_.stop_track();
  state_ = kStateService;
  service_choice_ = 0;
  service_item_ = 0;
  clear_item_ = 0;
  service_page_ = 0;
  service_english_ = false;
  // The lock's counts go on from the last visit (only the SE cleared them).
}

void Machine::service_text(Gl2D& gl, int x, int y, std::string_view text) {
  if (ui_.text_hook) {
    ui_.text_hook(gl, x, y, text);
  } else if (service_font_.valid()) {
    service_font_.text(gl, white_.id, x, y, text);
  } else {
    ui_.text(gl, x, y, text);  // A library without piu.fnt: font.tga, English only.
  }
}

const char* Machine::pick(const char* korean, const char* english) const { return service_english_ ? english : korean; }

void Machine::service_play(Gl2D& gl) {
  // 35828: white, the flag back to Korean, the page, then the footer.
  gl.color(kWhite);
  service_english_ = false;
  switch (service_page_) {
    case 0: service_main(gl); break;
    case 1: service_io(gl); break;
    case 2: service_eeprom(gl); break;
    case 3: service_screen(gl); break;
    case 4: service_game(gl); break;
    case 5: service_coin(gl); break;
    case 6: service_sound(gl); break;
    case kPageBookkeeping: service_bookkeeping(gl); break;
    case kPageExit:
      // Straight to the logo (state 1); the attract loop then goes on from its turn.
      state_ = 1;
      break;
    case kPageClear: service_clear(gl); break;
    default: break;
  }
  service_footer(gl);
}

void Machine::service_footer(Gl2D& gl) {
  // 35a1a, in white: "PUMP IT UP (REBIRTH / %d)" with 38ce8's 2002, the copyright under it, and
  // the hints: none on EEPROM TEST (and EXIT), EXIT on I/O TEST and SCREEN TEST.
  gl.color(kWhite);
  service_text(gl, 0, 16, "PUMP IT UP (REBIRTH / 2002)");
  service_text(gl, 0, 0, "1999-2002 ANDAMIRO CO., LTD.");
  if (service_page_ == 2 || service_page_ == kPageExit) {
  } else if (service_page_ == 1 || service_page_ == 3) {
    service_text(gl, 0xec, 0x10, "EXIT   - SERVICE BUTTON");
  } else {
    service_text(gl, 0xec, 0x24, "MOVE   - TEST    BUTTON");
    service_text(gl, 0xec, 0x10, "SELECT - SERVICE BUTTON");
  }
}

void Machine::service_main(Gl2D& gl) {
  gl.color(kWhite);
  service_text(gl, kTitleX, kTitleY, pick(kSetupMenu.korean, kSetupMenu.english));
  for (int i = 0; i < kMainItemCount; ++i) {
    gl.color(i == service_choice_ ? kRed : kWhite);
    service_text(gl, kTitleX, kListY - kListStep * i, pick(kMainItems[i].korean, kMainItems[i].english));
  }
  // TEST and SERVICE count while they are pressed, whatever else is.
  if ((pressed_ & input::kTest) != 0 && ++service_choice_ >= kMainItemCount) service_choice_ = 0;
  if ((pressed_ & input::kService) != 0) {
    eeprom_tested_ = false;
    service_item_ = 0;
    service_page_ = service_choice_ + 1;
  }
  // Every pass asks the sound board for its lock and counts the answers. The port has no
  // board: every answer is right.
  ++lock_ok_;
  gl.color(kWhite);
  char lock[40];
  std::snprintf(lock, sizeof lock, "Lock OK = %d Err = %d", lock_ok_, lock_err_);
  service_text(gl, kTitleX, 0x98, lock);
}

void Machine::draw_pad(Gl2D& gl, int x, int y, std::uint32_t sensors) {
  // A grey square and the five panels, each with its four sensors as bars.
  gl.push();
  gl.translate(static_cast<float>(x), static_cast<float>(y));
  gl.color(0.4f, 0.4f, 0.5f, 1);
  gl.fill(white_.id, -10, -10, 260, 260);
  // Nibble 0 is up-left, 1 up-right, 2 center, 3 down-left, 4 down-right.
  struct Panel {
    int x, y, shift;
  };
  constexpr Panel kPanels[5] = {{0, 0, 12}, {0xa0, 0, 16}, {0x50, 0x50, 8}, {0, 0xa0, 0}, {0xa0, 0xa0, 4}};
  for (const Panel& panel : kPanels) {
    const std::uint32_t bits = sensors >> panel.shift & 0xf;
    gl.push();
    gl.translate(static_cast<float>(panel.x), static_cast<float>(panel.y));
    gl.color((bits & 1) != 0 ? kYellow : kBlack);
    gl.fill(white_.id, 10, 0x46, 0x3c, 10);
    gl.color((bits & 2) != 0 ? kYellow : kBlack);
    gl.fill(white_.id, 0x46, 10, 10, 0x3c);
    gl.color((bits & 4) != 0 ? kYellow : kBlack);
    gl.fill(white_.id, 0, 10, 10, 0x3c);
    gl.color((bits & 8) != 0 ? kYellow : kBlack);
    gl.fill(white_.id, 10, 0, 0x3c, 10);
    gl.pop();
  }
  gl.pop();
}

void Machine::service_io(Gl2D& gl) {
  service_text(gl, kTitleX, kTitleY, "I/O TEST MENU");
  // Each button ON (red) while held or just pressed, else OFF (white). The PREX has two coin
  // slots; the port's coin is COIN1 (COIN2 has no key).
  const std::uint32_t buttons = (held_ | pressed_) >> 16;
  const auto line = [&](std::uint32_t bit, int y, const char* format) {
    const bool on = (buttons & bit) != 0;
    gl.color(on ? kRed : kWhite);
    char text[40];
    std::snprintf(text, sizeof text, format, on ? "ON" : "OFF");
    service_text(gl, 0x104, y, text);
  };
  line(1, 0x190, "1. TEST BUTTON : %s");
  line(2, 0x180, "2. SERVICE BUTTON : %s");
  line(4, 0x170, "3. CLEAR BUTTON : %s");
  line(0x10, 0x160, "4. COIN1  : %s");
  line(0x20, 0x150, "5. COIN2  : %s");
  // The lamps of the cabinet go round every 250 passes; there are none here.
  ++lamp_count_;
  // A key is one switch: each held panel shows its four sensors on.
  const auto sensors = [&](int shift) {
    constexpr int kNibble[5] = {12, 16, 8, 0, 4};  // bits 1 DL, 2 DR, 4 C, 8 UL, 0x10 UR.
    std::uint32_t out = 0;
    for (int panel = 0; panel < 5; ++panel) {
      if ((held_ >> shift & (1u << panel)) != 0) out |= 0xfu << kNibble[panel];
    }
    return out;
  };
  draw_pad(gl, 0x3c, 0x50, sensors(0));
  draw_pad(gl, 0x154, 0x50, sensors(input::kPlayer2Shift));
  if ((pressed_ & input::kService) != 0) {
    // Waits 100 ms and turns the lamps off.
    service_page_ = 0;
  }
}

void Machine::service_eeprom(Gl2D& gl) {
  service_text(gl, kTitleX, kTitleY, "EEPROM TEST");
  if (!eeprom_tested_) {
    // Writes the pattern at address 0 of the part and reads it back; the copy at
    // stays as it was, so a later SAVE puts the old bytes back.
    std::vector<std::uint8_t> part(kEepromSize, 0xff);
    if (const std::optional<std::vector<std::uint8_t>> bytes = host_.read_eeprom()) {
      std::memcpy(part.data(), bytes->data(), bytes->size() < kEepromSize ? bytes->size() : kEepromSize);
    }
    std::memcpy(part.data(), kEepromPattern, kEepromPatternBytes - 1);
    part[kEepromPatternBytes - 1] = 0;
    host_.write_eeprom(part);
    const std::optional<std::vector<std::uint8_t>> back = host_.read_eeprom();
    eeprom_ok_ = back && back->size() >= kEepromPatternBytes &&
                 std::memcmp(back->data(), kEepromPattern, kEepromPatternBytes - 1) == 0 &&
                 (*back)[kEepromPatternBytes - 1] == 0;
    eeprom_read_.clear();
    if (back) {
      for (std::size_t i = 0; i < back->size() && i < kEepromPatternBytes && (*back)[i] != 0; ++i) {
        eeprom_read_.push_back(static_cast<char>((*back)[i]));
      }
    }
    eeprom_tested_ = true;
  }
  service_text(gl, 0x78, 0x154, "WRITE  ...");
  service_text(gl, 0x78, 0x12c, "READ   ...");
  service_text(gl, 0x78, 0x104, "RESULT ...");
  gl.color(kYellow);
  service_text(gl, 0xdc, 0x154, kEepromPattern);
  service_text(gl, 0xdc, 0x12c, eeprom_read_);
  gl.color(eeprom_ok_ ? kGreen : kRed);
  service_text(gl, 0xdc, 0x104, eeprom_ok_ ? "SUCCESS" : "FAIL");
  if ((pressed_ & input::kService) != 0) service_page_ = 0;
}

void Machine::service_screen(Gl2D& gl) {
  // First a white grid of GL_LINES every 16 pixels, with a border two pixels thick, then
  // the title over it.
  gl.color(kWhite);
  for (int x = 0; x < 0x280; x += 0x10) gl.line(white_.id, static_cast<float>(x), 0, static_cast<float>(x), 0x1e0);
  for (int y = 0; y < 0x1e0; y += 0x10) gl.line(white_.id, 0, static_cast<float>(y), 0x280, static_cast<float>(y));
  gl.line(white_.id, 0, 0, 639, 0);
  gl.line(white_.id, 0, 1, 639, 1);
  gl.line(white_.id, 0, 478, 640, 478);
  gl.line(white_.id, 0, 479, 640, 479);
  gl.line(white_.id, 0, 0, 0, 479);
  gl.line(white_.id, 1, 0, 1, 479);
  gl.line(white_.id, 638, 0, 638, 479);
  gl.line(white_.id, 639, 0, 639, 479);
  service_text(gl, kTitleX, kTitleY, "SCREEN TEST");
  // Seven bars from black to a color, smooth shading.
  constexpr Color kBars[7] = {kRed, kYellow, kGreen, kCyan, kBlue, kMagenta, kWhite};
  gl.push();
  gl.translate(64, 384);
  for (const Color& color : kBars) {
    gl.shaded(white_.id, {0, 0, kBlack}, {0, 0x20, kBlack}, {0x100, 0x20, color}, {0x100, 0, color});
    gl.translate(0, -32);
  }
  gl.pop();
  // A GL_TRIANGLE_FAN around white, red at the top, smooth shading.
  gl.push();
  gl.translate(480, 304);
  const Gl2D::Point center{0, 0, kWhite};
  const Gl2D::Point ring[7] = {{0, 0x70, kRed},    {0x60, 0x30, kYellow},  {0x60, -0x30, kGreen}, {0, -0x70, kCyan},
                               {-0x60, -0x30, kBlue}, {-0x60, 0x30, kMagenta}, {0, 0x70, kRed}};
  for (int i = 0; i < 6; ++i) gl.shaded(white_.id, center, ring[i], ring[i + 1], ring[i + 1]);
  gl.pop();
  // In Korean only: a black box from (49, 81) to (592, 144) and two lines of advice in white.
  if (!service_english_) {
    gl.color(kBlack);
    gl.fill(white_.id, 49, 81, 592 - 49, 144 - 81);
    gl.color(kWhite);
    service_text(gl, 0x40, 0x70, kScreenHints[0]);
    service_text(gl, 0x40, 0x60, kScreenHints[1]);
  }
  if ((pressed_ & input::kService) != 0) service_page_ = 0;
}

void Machine::service_game(Gl2D& gl) {
  // 36418. The values are green at their factory setting, else in their item's color.
  service_text(gl, kTitleX, kTitleY, pick(kGameOption.korean, kGameOption.english));
  char line[32];
  for (int i = 0; i < kGameItemCount; ++i) {
    const int y = kListY - kListStep * i;
    gl.color(i == service_item_ ? kRed : kWhite);
    service_text(gl, kOptionX, y, pick(kGameItems[i].korean, kGameItems[i].english));
    const auto value = [&](bool factory_value, const char* text) {
      if (factory_value) gl.color(kGreen);
      service_text(gl, kValueX, y, text);
    };
    switch (i) {
      case 0: value(config_.game_mode == 0, config_.game_mode == 0 ? "NORMAL" : "EVENT"); break;
      case 1: {
        const Text& level = kLevels[config_.level % 3];
        value(config_.level == 1, pick(level.korean, level.english));
        break;
      }
      case 2:
        if (config_.stage_break == 0) {
          service_text(gl, kValueX, y, pick(kSwitch[0].korean, kSwitch[0].english));
        } else {
          std::snprintf(line, sizeof line, "%d STAGE", config_.stage_break);
          value(config_.stage_break == 2, line);
        }
        break;
      case 3: {
        // KOREAN is Rebirth's factory setting (The Premiere 2: ENGLISH).
        const Text& language = kLanguages[config_.language % 4];
        value(config_.language == 0, pick(language.korean, language.english));
        break;
      }
      case 4: value(config_.demo_sound == 0, pick(kSwitch[config_.demo_sound & 1].korean, kSwitch[config_.demo_sound & 1].english)); break;
      case 5: value(config_.show_help == 0, pick(kSwitch[config_.show_help & 1].korean, kSwitch[config_.show_help & 1].english)); break;
      default: break;
    }
  }
  if ((pressed_ & input::kTest) != 0 && ++service_item_ >= kGameItemCount) service_item_ = 0;
  if ((pressed_ & input::kService) != 0) {
    switch (service_item_) {
      case 0: config_.game_mode = config_.game_mode == 0 ? 1 : 0; break;
      case 1: if (++config_.level > 2) config_.level = 0; break;
      case 2: if (++config_.stage_break > 4) config_.stage_break = 0; break;
      case 3: if (++config_.language > 3) config_.language = 0; break;
      case 4: config_.demo_sound = config_.demo_sound == 0 ? 1 : 0; break;
      case 5: config_.show_help = config_.show_help == 0 ? 1 : 0; break;
      case 6: factory_game(); break;
      case 7:
        eeprom_save();
        service_page_ = 0;
        break;
      case 8:
        // EXIT keeps the changes until the power goes off, without writing them.
        service_page_ = 0;
        break;
      default: break;
    }
  }
  // Rebirth then puts LANGUAGE back to KOREAN on every frame of this page (367ad), whatever
  // was chosen: it is shown changing only for the frame of the press.
  config_.language = 0;
}

void Machine::service_coin(Gl2D& gl) {
  // 368a4: COIN1: coins a credit (0 FREE PLAY to 10). COIN2 SETTING is neither drawn nor
  // reachable: the cursor jumps from 0 to 2. The value takes its item's color.
  service_text(gl, kTitleX, kTitleY, "COIN OPTION");
  char line[32];
  for (int i = 0; i < 5; ++i) {
    if (i == 1) continue;
    const int y = kListY - kListStep * i;
    gl.color(i == service_item_ ? kRed : kWhite);
    service_text(gl, kOptionX, y, pick(kCoinItems[i].korean, kCoinItems[i].english));
    if (i == 0) {
      if (config_.coins_per_credit == 0) {
        service_text(gl, kValueX, y, "FREE PLAY");
      } else {
        std::snprintf(line, sizeof line, "1 CREDITS / %d COIN", config_.coins_per_credit);
        service_text(gl, kValueX, y, line);
      }
    }
  }
  if ((pressed_ & input::kTest) != 0) {
    if (++service_item_ == 1) service_item_ = 2;
    if (service_item_ >= 5) service_item_ = 0;
  }
  if ((pressed_ & input::kService) == 0) return;
  switch (service_item_) {
    case 0: if (++config_.coins_per_credit > 10) config_.coins_per_credit = 0; break;
    case 1: if (++config_.coin2 > 9) config_.coin2 = 1; break;
    case 2: factory_coin(); break;
    case 3:
      eeprom_save();
      service_page_ = 0;
      break;
    case 4: service_page_ = 0; break;
    default: break;
  }
}

void Machine::service_bookkeeping(Gl2D& gl) {
  // 36ddc: the counters, then RESET (asks first) and EXIT. These two pages compare the whole
  // input: TEST or SERVICE alone. Rebirth leaves out COIN 2.
  service_text(gl, kTitleX, kTitleY, pick(kBookkeeping.korean, kBookkeeping.english));
  char line[32];
  std::snprintf(line, sizeof line, "SERVICE : %d", service_count_);
  service_text(gl, kItemX, kListY, line);
  std::snprintf(line, sizeof line, "COIN 1  : %d", coin1_count_);
  service_text(gl, kItemX, kListY - kListStep, line);
  const Text* items[2] = {&kReset, &kExit};
  for (int i = 0; i < 2; ++i) {
    gl.color(i == service_item_ ? kRed : kWhite);
    service_text(gl, kItemX, 0x120 - kListStep * i, pick(items[i]->korean, items[i]->english));
  }
  if (pressed_ == input::kTest && ++service_item_ >= 2) service_item_ = 0;
  if (pressed_ != input::kService) return;
  if (service_item_ == 0) {
    service_page_ = kPageClear;
    clear_item_ = 1;  // NO
  } else {
    service_page_ = 0;
  }
}

void Machine::service_clear(Gl2D& gl) {
  // 36c78: YES empties the counters (in memory: they are written with the next save, at the
  // first stage's selection or SAVE AND EXIT); either goes back.
  service_text(gl, kTitleX, kTitleY, pick(kClearTitle.korean, kClearTitle.english));
  service_text(gl, 0xc4, kListY, pick(kClearQuestion.korean, kClearQuestion.english));
  for (int i = 0; i < 2; ++i) {
    gl.color(i == clear_item_ ? kRed : kWhite);
    service_text(gl, 0xe4 + 0x60 * i, 0x138, pick(kYesNo[i].korean, kYesNo[i].english));
  }
  if (pressed_ == input::kTest && ++clear_item_ >= 2) clear_item_ = 0;
  if (pressed_ != input::kService) return;
  if (clear_item_ == 0) coin1_count_ = coin2_count_ = service_count_ = 0;
  service_page_ = kPageBookkeeping;
}

void Machine::service_sound(Gl2D& gl) {
  // 36adb.
  service_text(gl, kTitleX, kSoundTitleY, pick(kSoundTest.korean, kSoundTest.english));
  char line[32];
  for (int i = 0; i < 3; ++i) {
    const int y = kListY - kListStep * i;
    gl.color(i == service_item_ ? kRed : kWhite);
    service_text(gl, kItemX, y, pick(kSoundItems[i].korean, kSoundItems[i].english));
    if (i == 0) {
      std::snprintf(line, sizeof line, "#%02d", sound_track_);
      service_text(gl, kCoinValueX, y, line);
    } else if (i == 1) {
      std::snprintf(line, sizeof line, "#%02d", sound_effect_);
      service_text(gl, kCoinValueX, y, line);
    }
  }
  if (pressed_ == input::kTest) {
    host_.stop_track();
    host_.stop_sounds();
    if (++service_item_ >= 3) service_item_ = 0;
  }
  if (pressed_ != input::kService) return;
  if (service_item_ == 0) {
    // AUDIO does nothing in Rebirth: its number is never written and stays #00.
  } else if (service_item_ == 1) {
    if (++sound_effect_ >= kEffects) sound_effect_ = 0;
    host_.play_sound(sound_effect_, 0, true);
  } else {
    host_.stop_sounds();
    service_page_ = 0;
  }
}

}  // namespace piu
