#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#ifdef ESP8266
#include <pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef PSTR
#define PSTR(s) (s)
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(addr) (*(const uint8_t *)(addr))
#endif
#ifndef pgm_read_word
#define pgm_read_word(addr) (*(const uint16_t *)(addr))
#endif
#ifndef pgm_read_ptr
#define pgm_read_ptr(addr) (*(const void *const *)(addr))
#endif
#ifndef strncpy_P
#define strncpy_P strncpy
#endif
#ifndef strcpy_P
#define strcpy_P strcpy
#endif
#endif

namespace micron8z {

enum LocType : uint8_t {
  LOC_HEX = 0,  // 1, 2, 4, or 64 hexadecimal nibbles (0x0=erased, 0x1..0x9=1..9, 0xA=0, 0xB..0xF=*+1..*+5)
  LOC_LED = 1   // 8-bit LED toggle mask (bit 0=LED1 .. bit 7=LED8)
};

struct LocDef {
  uint16_t addr;         // Z8020C programming address (0..482)
  uint8_t type;          // LocType
  uint8_t length;        // Digit count for LOC_HEX (1,2,4,64); 1 byte for LOC_LED
  uint8_t valid_mask;    // Valid LED bitmask for LOC_LED (e.g. 0xFF, 0x3F, 0x07, 0x10); 0x0F for LOC_HEX
  uint16_t offset;       // Byte offset inside flat 373-byte value buffer
  const char *name;      // PROGMEM description
  const char *def_val;   // PROGMEM factory default string
};

static const uint8_t  VAL_UNREAD       = 0xFF; // Sentinel for unread HEX slot

// PROGMEM strings for names and defaults (reused where identical to save Flash)
static const char S_DEF_EMPTY[] PROGMEM = "";
static const char S_DEF_1234[]  PROGMEM = "1234";
static const char S_DEF_0000[]  PROGMEM = "0000";
static const char S_DEF_9999[]  PROGMEM = "9999";
static const char S_DEF_5555[]  PROGMEM = "5555";
static const char S_DEF_30[]    PROGMEM = "30";
static const char S_DEF_70[]    PROGMEM = "70";
static const char S_DEF_84[]    PROGMEM = "84";
static const char S_DEF_01[]    PROGMEM = "01";
static const char S_DEF_02[]    PROGMEM = "02";
static const char S_DEF_21[]    PROGMEM = "21";
static const char S_DEF_20[]    PROGMEM = "20";
static const char S_DEF_10[]    PROGMEM = "10";
static const char S_DEF_00[]    PROGMEM = "00";
static const char S_DEF_54[]    PROGMEM = "54";
static const char S_DEF_06[]    PROGMEM = "06";
static const char S_DEF_51[]    PROGMEM = "51";
static const char S_DEF_12[]    PROGMEM = "12";
static const char S_DEF_27[]    PROGMEM = "27";
static const char S_DEF_25[]    PROGMEM = "25";
static const char S_DEF_6[]     PROGMEM = "6";
static const char S_DEF_2[]     PROGMEM = "2";
static const char S_DEF_4[]     PROGMEM = "4";
static const char S_DEF_F[]     PROGMEM = "F";
static const char S_DEF_8[]     PROGMEM = "8";
static const char S_DEF_ALL8[]  PROGMEM = "12345678";
static const char S_DEF_1[]     PROGMEM = "1";
static const char S_DEF_235[]   PROGMEM = "235";
static const char S_DEF_246[]   PROGMEM = "246";

// Location names in PROGMEM
static const char N_0[]   PROGMEM = "Phone Number List & Formats";
static const char N_64[]  PROGMEM = "User 1 Code";
static const char N_68[]  PROGMEM = "User 2 Code";
static const char N_72[]  PROGMEM = "User 3 Code";
static const char N_76[]  PROGMEM = "User 4 Code";
static const char N_80[]  PROGMEM = "User 5 Code";
static const char N_84[]  PROGMEM = "User 6 Code";
static const char N_88[]  PROGMEM = "User 7 Code";
static const char N_92[]  PROGMEM = "User 8 Code";
static const char N_96[]  PROGMEM = "User 9 Code";
static const char N_100[] PROGMEM = "User 10 Code";
static const char N_104[] PROGMEM = "User 11 Code";
static const char N_108[] PROGMEM = "User 12 Code";
static const char N_112[] PROGMEM = "User 13 Code";
static const char N_116[] PROGMEM = "User 14 Code";
static const char N_120[] PROGMEM = "User 15 Code (Disarm All)";
static const char N_124[] PROGMEM = "User 16 Code";
static const char N_128[] PROGMEM = "User 17 Code";
static const char N_132[] PROGMEM = "User 18 Code";
static const char N_136[] PROGMEM = "User 19 Code";
static const char N_140[] PROGMEM = "User 20 Code";
static const char N_144[] PROGMEM = "User 21 Code";
static const char N_148[] PROGMEM = "User 22 Code";
static const char N_152[] PROGMEM = "User 23 Code";
static const char N_156[] PROGMEM = "User 24 Code";
static const char N_160[] PROGMEM = "Installer Code";
static const char N_164[] PROGMEM = "Area A Account Number";
static const char N_168[] PROGMEM = "Area B Account Number";
static const char N_172[] PROGMEM = "Auto-Arm Time (HHMM)";
static const char N_176[] PROGMEM = "MicroCom Upload/Download Password";
static const char N_180[] PROGMEM = "Test Signal Time (HHMM)";

static const char N_184[] PROGMEM = "CID Zone 1 Alarm/Restore (1xx)";
static const char N_186[] PROGMEM = "CID Zone 2 Alarm/Restore (1xx)";
static const char N_188[] PROGMEM = "CID Zone 3 Alarm/Restore (1xx)";
static const char N_190[] PROGMEM = "CID Zone 4 Alarm/Restore (1xx)";
static const char N_192[] PROGMEM = "CID Zone 5 Alarm/Restore (1xx)";
static const char N_194[] PROGMEM = "CID Zone 6 Alarm/Restore (1xx)";
static const char N_196[] PROGMEM = "CID Zone 7 Alarm/Restore (1xx)";
static const char N_198[] PROGMEM = "CID Zone 8 Alarm/Restore (1xx)";
static const char N_200[] PROGMEM = "CID Zone Bypass (5xx)";
static const char N_206[] PROGMEM = "CID Wireless Sensor Low Batt (3xx)";
static const char N_208[] PROGMEM = "CID Open/Close (4xx)";
static const char N_210[] PROGMEM = "CID Last Close/First Open (4xx)";
static const char N_212[] PROGMEM = "CID Pendant Low Batt (3xx)";
static const char N_214[] PROGMEM = "CID Duress (1xx)";
static const char N_216[] PROGMEM = "CID NiteWatch Panic (1xx)";
static const char N_218[] PROGMEM = "CID Two-Key Panic (1xx)";
static const char N_220[] PROGMEM = "CID Fire Panic (1xx)";
static const char N_222[] PROGMEM = "CID Medical Panic (1xx)";
static const char N_224[] PROGMEM = "CID Arming Failure (4xx)";
static const char N_228[] PROGMEM = "CID User Code Changed (3xx)";
static const char N_230[] PROGMEM = "CID User Initiated Test (6xx)";
static const char N_232[] PROGMEM = "CID Line Fault (3xx)";
static const char N_234[] PROGMEM = "CID Comms Fail (3xx)";
static const char N_236[] PROGMEM = "CID AC Power Fail (3xx)";
static const char N_238[] PROGMEM = "CID Battery Fail (3xx)";
static const char N_240[] PROGMEM = "CID Test Signal (6xx)";
static const char N_242[] PROGMEM = "CID Aux Power Overload (3xx)";
static const char N_244[] PROGMEM = "CID Siren Fault (3xx)";
static const char N_248[] PROGMEM = "CID Program Mode Accessed (6xx)";
static const char N_250[] PROGMEM = "CID Clock Changed (6xx)";

static const char N_256[] PROGMEM = "4+2 Zone 1 Alarm & ID";
static const char N_258[] PROGMEM = "4+2 Zone 2 Alarm & ID";
static const char N_260[] PROGMEM = "4+2 Zone 3 Alarm & ID";
static const char N_262[] PROGMEM = "4+2 Zone 4 Alarm & ID";
static const char N_264[] PROGMEM = "4+2 Zone 5 Alarm & ID";
static const char N_266[] PROGMEM = "4+2 Zone 6 Alarm & ID";
static const char N_268[] PROGMEM = "4+2 Zone 7 Alarm & ID";
static const char N_270[] PROGMEM = "4+2 Zone 8 Alarm & ID";
static const char N_272[] PROGMEM = "4+2 NiteWatch Panic";
static const char N_274[] PROGMEM = "4+2 Two-Key Panic";
static const char N_276[] PROGMEM = "4+2 Fire Panic";
static const char N_278[] PROGMEM = "4+2 Medical Panic";
static const char N_280[] PROGMEM = "4+2 Arming Failure";
static const char N_284[] PROGMEM = "4+2 User Code Changed";
static const char N_286[] PROGMEM = "4+2 User Initiated Test";
static const char N_288[] PROGMEM = "4+2 Line Fault";
static const char N_290[] PROGMEM = "4+2 Line Restore";
static const char N_292[] PROGMEM = "4+2 Comms Fail";
static const char N_294[] PROGMEM = "4+2 AC Power Fail";
static const char N_296[] PROGMEM = "4+2 AC Power Restore";
static const char N_298[] PROGMEM = "4+2 Battery Fail";
static const char N_300[] PROGMEM = "4+2 Battery Restore";
static const char N_302[] PROGMEM = "4+2 Test Signal";
static const char N_304[] PROGMEM = "4+2 Aux Power Overload";
static const char N_308[] PROGMEM = "4+2 Siren Fault";
static const char N_312[] PROGMEM = "4+2 Program Mode Accessed";
static const char N_314[] PROGMEM = "4+2 Clock Changed";

static const char N_316[] PROGMEM = "1-Digit Zone Bypass Code";
static const char N_317[] PROGMEM = "1-Digit Zone Restore Code";
static const char N_318[] PROGMEM = "1-Digit Wireless Sensor Low Batt";
static const char N_319[] PROGMEM = "1-Digit User Open Code";
static const char N_320[] PROGMEM = "1-Digit User Close Code";
static const char N_321[] PROGMEM = "1-Digit First Open Code";
static const char N_322[] PROGMEM = "1-Digit Last Close Code";
static const char N_323[] PROGMEM = "1-Digit Pendant Low Batt";
static const char N_324[] PROGMEM = "1-Digit Duress Code";

static const char N_335[] PROGMEM = "Days Between Test Reports (1-15)";
static const char N_344[] PROGMEM = "LCD Custom Key F1";
static const char N_345[] PROGMEM = "LCD Custom Key F2";
static const char N_346[] PROGMEM = "LCD Custom Key F3";
static const char N_347[] PROGMEM = "Auto-Arm Pre-Alert (min)";
static const char N_348[] PROGMEM = "Area A Exit Delay (x10s)";
static const char N_349[] PROGMEM = "Area B Exit Delay (x10s)";
static const char N_350[] PROGMEM = "Area A Entry Delay (x10s)";
static const char N_351[] PROGMEM = "Area B Entry Delay (x10s)";
static const char N_352[] PROGMEM = "Area A Alt Entry Delay (x10s)";
static const char N_353[] PROGMEM = "Area B Alt Entry Delay (x10s)";
static const char N_356[] PROGMEM = "Siren Output Timer (min)";
static const char N_357[] PROGMEM = "OUT1 (PGM1) Timer (min)";
static const char N_358[] PROGMEM = "OUT2 (PGM2) Timer (min)";
static const char N_359[] PROGMEM = "Swinger Shutdown Count (1-7)";
static const char N_360[] PROGMEM = "Rings Before Answer (1-15)";
static const char N_361[] PROGMEM = "Call Attempts (1-15)";
static const char N_362[] PROGMEM = "Call Attempt Wait Timer (x10s)";
static const char N_363[] PROGMEM = "Phone Line Test Mode (1-3)";
static const char N_364[] PROGMEM = "Cross/Smart Zone Mode (1-3)";
static const char N_365[] PROGMEM = "Cross/Smart Zone Timer (min)";
static const char N_366[] PROGMEM = "Zone 1 Filter (10ms-1.28s)";
static const char N_367[] PROGMEM = "Zone 2 Filter (10ms-1.28s)";
static const char N_368[] PROGMEM = "Zone 3 Filter (10ms-1.28s)";
static const char N_369[] PROGMEM = "Zone 4 Filter (10ms-1.28s)";
static const char N_370[] PROGMEM = "Zone 5 Filter (10ms-1.28s)";
static const char N_371[] PROGMEM = "Zone 6 Filter (10ms-1.28s)";
static const char N_372[] PROGMEM = "Zone 7 Filter (10ms-1.28s)";
static const char N_373[] PROGMEM = "Zone 8 Filter (10ms-1.28s)";

static const char N_374[] PROGMEM = "Area A Zones";
static const char N_376[] PROGMEM = "Area B Zones";
static const char N_382[] PROGMEM = "Key-Switch Zones";
static const char N_384[] PROGMEM = "24-Hour / Smoke Zones";
static const char N_386[] PROGMEM = "Night / Instant Zones";
static const char N_390[] PROGMEM = "Entry Delay Zones";
static const char N_392[] PROGMEM = "Alternate Entry Zones";
static const char N_394[] PROGMEM = "Follower Zones";
static const char N_396[] PROGMEM = "Swinger Shutdown Zones";
static const char N_398[] PROGMEM = "Cross/Smart Zones";
static const char N_400[] PROGMEM = "Entry Pre-Alert Beep Zones";
static const char N_402[] PROGMEM = "Chime Zones";
static const char N_404[] PROGMEM = "Outputs Mimic Keypad Beeps";
static const char N_406[] PROGMEM = "Outputs Mimic Area A Arm State";
static const char N_408[] PROGMEM = "Outputs Mimic Area B Arm State";
static const char N_410[] PROGMEM = "Misc System Settings";
static const char N_412[] PROGMEM = "More System Settings";
static const char N_414[] PROGMEM = "Zones Activating Siren";
static const char N_416[] PROGMEM = "Zones Activating OUT1 (PGM1)";
static const char N_418[] PROGMEM = "Zones Activating OUT2 (PGM2)";
static const char N_420[] PROGMEM = "System Events Activating Siren";
static const char N_422[] PROGMEM = "System Events Activating OUT1";
static const char N_424[] PROGMEM = "System Events Activating OUT2";
static const char N_426[] PROGMEM = "Output Options (Invert/Speaker/Smoke)";
static const char N_428[] PROGMEM = "User 1 Options";
static const char N_430[] PROGMEM = "User 2 Options";
static const char N_432[] PROGMEM = "User 3 Options";
static const char N_434[] PROGMEM = "User 4 Options";
static const char N_436[] PROGMEM = "User 5 Options";
static const char N_438[] PROGMEM = "User 6 Options";
static const char N_440[] PROGMEM = "User 7 Options";
static const char N_442[] PROGMEM = "User 8 Options";
static const char N_444[] PROGMEM = "User 9 Options";
static const char N_446[] PROGMEM = "User 10 Options";
static const char N_448[] PROGMEM = "User 11 Options";
static const char N_450[] PROGMEM = "User 12 Options";
static const char N_452[] PROGMEM = "User 13 Options";
static const char N_454[] PROGMEM = "User 14 Options";
static const char N_456[] PROGMEM = "User 15 Options (Disarm All)";
static const char N_458[] PROGMEM = "User 16 Options";
static const char N_460[] PROGMEM = "User 17 Options";
static const char N_462[] PROGMEM = "User 18 Options";
static const char N_464[] PROGMEM = "User 19 Options";
static const char N_466[] PROGMEM = "User 20 Options";
static const char N_468[] PROGMEM = "User 21 Options";
static const char N_470[] PROGMEM = "User 22 Options";
static const char N_472[] PROGMEM = "User 23 Options";
static const char N_474[] PROGMEM = "User 24 Options";
static const char N_476[] PROGMEM = "Quick Arm Reporting (LED5=NoRpt)";
static const char N_478[] PROGMEM = "Night Arm Reporting (LED5=NoRpt)";
static const char N_480[] PROGMEM = "Key-Switch Reporting (LED5=NoRpt)";
static const char N_482[] PROGMEM = "Auto-Arm Reporting (LED5=NoRpt)";

// Complete Z8020C 8-zone programmable location table (167 locations, offsets 0..372)
static const LocDef Z8020_LOCS[] PROGMEM = {
  // Phone list (64 digits): offset 0..63
  {   0, LOC_HEX, 64, 0x0F,   0, N_0,   S_DEF_EMPTY },

  // 24 User codes (4 digits each): offset 64..159
  {  64, LOC_HEX,  4, 0x0F,  64, N_64,  S_DEF_1234  },
  {  68, LOC_HEX,  4, 0x0F,  68, N_68,  S_DEF_EMPTY },
  {  72, LOC_HEX,  4, 0x0F,  72, N_72,  S_DEF_EMPTY },
  {  76, LOC_HEX,  4, 0x0F,  76, N_76,  S_DEF_EMPTY },
  {  80, LOC_HEX,  4, 0x0F,  80, N_80,  S_DEF_EMPTY },
  {  84, LOC_HEX,  4, 0x0F,  84, N_84,  S_DEF_EMPTY },
  {  88, LOC_HEX,  4, 0x0F,  88, N_88,  S_DEF_EMPTY },
  {  92, LOC_HEX,  4, 0x0F,  92, N_92,  S_DEF_EMPTY },
  {  96, LOC_HEX,  4, 0x0F,  96, N_96,  S_DEF_EMPTY },
  { 100, LOC_HEX,  4, 0x0F, 100, N_100, S_DEF_EMPTY },
  { 104, LOC_HEX,  4, 0x0F, 104, N_104, S_DEF_EMPTY },
  { 108, LOC_HEX,  4, 0x0F, 108, N_108, S_DEF_EMPTY },
  { 112, LOC_HEX,  4, 0x0F, 112, N_112, S_DEF_EMPTY },
  { 116, LOC_HEX,  4, 0x0F, 116, N_116, S_DEF_EMPTY },
  { 120, LOC_HEX,  4, 0x0F, 120, N_120, S_DEF_EMPTY },
  { 124, LOC_HEX,  4, 0x0F, 124, N_124, S_DEF_EMPTY },
  { 128, LOC_HEX,  4, 0x0F, 128, N_128, S_DEF_EMPTY },
  { 132, LOC_HEX,  4, 0x0F, 132, N_132, S_DEF_EMPTY },
  { 136, LOC_HEX,  4, 0x0F, 136, N_136, S_DEF_EMPTY },
  { 140, LOC_HEX,  4, 0x0F, 140, N_140, S_DEF_EMPTY },
  { 144, LOC_HEX,  4, 0x0F, 144, N_144, S_DEF_EMPTY },
  { 148, LOC_HEX,  4, 0x0F, 148, N_148, S_DEF_EMPTY },
  { 152, LOC_HEX,  4, 0x0F, 152, N_152, S_DEF_EMPTY },
  { 156, LOC_HEX,  4, 0x0F, 156, N_156, S_DEF_EMPTY },

  // System 4-digit codes & times: offset 160..183
  { 160, LOC_HEX,  4, 0x0F, 160, N_160, S_DEF_0000  },
  { 164, LOC_HEX,  4, 0x0F, 164, N_164, S_DEF_EMPTY },
  { 168, LOC_HEX,  4, 0x0F, 168, N_168, S_DEF_EMPTY },
  { 172, LOC_HEX,  4, 0x0F, 172, N_172, S_DEF_9999  },
  { 176, LOC_HEX,  4, 0x0F, 176, N_176, S_DEF_5555  },
  { 180, LOC_HEX,  4, 0x0F, 180, N_180, S_DEF_9999  },

  // Contact-ID 2-digit reporting codes (30 entries = 60 bytes): offset 184..243
  { 184, LOC_HEX,  2, 0x0F, 184, N_184, S_DEF_30    },
  { 186, LOC_HEX,  2, 0x0F, 186, N_186, S_DEF_30    },
  { 188, LOC_HEX,  2, 0x0F, 188, N_188, S_DEF_30    },
  { 190, LOC_HEX,  2, 0x0F, 190, N_190, S_DEF_30    },
  { 192, LOC_HEX,  2, 0x0F, 192, N_192, S_DEF_30    },
  { 194, LOC_HEX,  2, 0x0F, 194, N_194, S_DEF_30    },
  { 196, LOC_HEX,  2, 0x0F, 196, N_196, S_DEF_30    },
  { 198, LOC_HEX,  2, 0x0F, 198, N_198, S_DEF_30    },
  { 200, LOC_HEX,  2, 0x0F, 200, N_200, S_DEF_70    },
  { 206, LOC_HEX,  2, 0x0F, 202, N_206, S_DEF_84    },
  { 208, LOC_HEX,  2, 0x0F, 204, N_208, S_DEF_01    },
  { 210, LOC_HEX,  2, 0x0F, 206, N_210, S_DEF_02    },
  { 212, LOC_HEX,  2, 0x0F, 208, N_212, S_DEF_84    },
  { 214, LOC_HEX,  2, 0x0F, 210, N_214, S_DEF_21    },
  { 216, LOC_HEX,  2, 0x0F, 212, N_216, S_DEF_20    },
  { 218, LOC_HEX,  2, 0x0F, 214, N_218, S_DEF_20    },
  { 220, LOC_HEX,  2, 0x0F, 216, N_220, S_DEF_10    },
  { 222, LOC_HEX,  2, 0x0F, 218, N_222, S_DEF_00    },
  { 224, LOC_HEX,  2, 0x0F, 220, N_224, S_DEF_54    },
  { 228, LOC_HEX,  2, 0x0F, 222, N_228, S_DEF_06    },
  { 230, LOC_HEX,  2, 0x0F, 224, N_230, S_DEF_01    },
  { 232, LOC_HEX,  2, 0x0F, 226, N_232, S_DEF_51    },
  { 234, LOC_HEX,  2, 0x0F, 228, N_234, S_DEF_54    },
  { 236, LOC_HEX,  2, 0x0F, 230, N_236, S_DEF_01    },
  { 238, LOC_HEX,  2, 0x0F, 232, N_238, S_DEF_02    },
  { 240, LOC_HEX,  2, 0x0F, 234, N_240, S_DEF_02    },
  { 242, LOC_HEX,  2, 0x0F, 236, N_242, S_DEF_12    },
  { 244, LOC_HEX,  2, 0x0F, 238, N_244, S_DEF_20    },
  { 248, LOC_HEX,  2, 0x0F, 240, N_248, S_DEF_27    },
  { 250, LOC_HEX,  2, 0x0F, 242, N_250, S_DEF_25    },

  // Non-Contact-ID 2-digit reporting codes (27 entries = 54 bytes): offset 244..297
  { 256, LOC_HEX,  2, 0x0F, 244, N_256, S_DEF_EMPTY },
  { 258, LOC_HEX,  2, 0x0F, 246, N_258, S_DEF_EMPTY },
  { 260, LOC_HEX,  2, 0x0F, 248, N_260, S_DEF_EMPTY },
  { 262, LOC_HEX,  2, 0x0F, 250, N_262, S_DEF_EMPTY },
  { 264, LOC_HEX,  2, 0x0F, 252, N_264, S_DEF_EMPTY },
  { 266, LOC_HEX,  2, 0x0F, 254, N_266, S_DEF_EMPTY },
  { 268, LOC_HEX,  2, 0x0F, 256, N_268, S_DEF_EMPTY },
  { 270, LOC_HEX,  2, 0x0F, 258, N_270, S_DEF_EMPTY },
  { 272, LOC_HEX,  2, 0x0F, 260, N_272, S_DEF_EMPTY },
  { 274, LOC_HEX,  2, 0x0F, 262, N_274, S_DEF_EMPTY },
  { 276, LOC_HEX,  2, 0x0F, 264, N_276, S_DEF_EMPTY },
  { 278, LOC_HEX,  2, 0x0F, 266, N_278, S_DEF_EMPTY },
  { 280, LOC_HEX,  2, 0x0F, 268, N_280, S_DEF_EMPTY },
  { 284, LOC_HEX,  2, 0x0F, 270, N_284, S_DEF_EMPTY },
  { 286, LOC_HEX,  2, 0x0F, 272, N_286, S_DEF_EMPTY },
  { 288, LOC_HEX,  2, 0x0F, 274, N_288, S_DEF_EMPTY },
  { 290, LOC_HEX,  2, 0x0F, 276, N_290, S_DEF_EMPTY },
  { 292, LOC_HEX,  2, 0x0F, 278, N_292, S_DEF_EMPTY },
  { 294, LOC_HEX,  2, 0x0F, 280, N_294, S_DEF_EMPTY },
  { 296, LOC_HEX,  2, 0x0F, 282, N_296, S_DEF_EMPTY },
  { 298, LOC_HEX,  2, 0x0F, 284, N_298, S_DEF_EMPTY },
  { 300, LOC_HEX,  2, 0x0F, 286, N_300, S_DEF_EMPTY },
  { 302, LOC_HEX,  2, 0x0F, 288, N_302, S_DEF_EMPTY },
  { 304, LOC_HEX,  2, 0x0F, 290, N_304, S_DEF_EMPTY },
  { 308, LOC_HEX,  2, 0x0F, 292, N_308, S_DEF_EMPTY },
  { 312, LOC_HEX,  2, 0x0F, 294, N_312, S_DEF_EMPTY },
  { 314, LOC_HEX,  2, 0x0F, 296, N_314, S_DEF_EMPTY },

  // 1-digit Non-CID reporting codes (9 entries): offset 298..306
  { 316, LOC_HEX,  1, 0x0F, 298, N_316, S_DEF_EMPTY },
  { 317, LOC_HEX,  1, 0x0F, 299, N_317, S_DEF_EMPTY },
  { 318, LOC_HEX,  1, 0x0F, 300, N_318, S_DEF_EMPTY },
  { 319, LOC_HEX,  1, 0x0F, 301, N_319, S_DEF_EMPTY },
  { 320, LOC_HEX,  1, 0x0F, 302, N_320, S_DEF_EMPTY },
  { 321, LOC_HEX,  1, 0x0F, 303, N_321, S_DEF_EMPTY },
  { 322, LOC_HEX,  1, 0x0F, 304, N_322, S_DEF_EMPTY },
  { 323, LOC_HEX,  1, 0x0F, 305, N_323, S_DEF_EMPTY },
  { 324, LOC_HEX,  1, 0x0F, 306, N_324, S_DEF_EMPTY },

  // Timers, function keys, comms & zone filters (29 entries): offset 307..335
  { 335, LOC_HEX,  1, 0x0F, 307, N_335, S_DEF_EMPTY },
  { 344, LOC_HEX,  1, 0x0F, 308, N_344, S_DEF_EMPTY },
  { 345, LOC_HEX,  1, 0x0F, 309, N_345, S_DEF_EMPTY },
  { 346, LOC_HEX,  1, 0x0F, 310, N_346, S_DEF_EMPTY },
  { 347, LOC_HEX,  1, 0x0F, 311, N_347, S_DEF_EMPTY },
  { 348, LOC_HEX,  1, 0x0F, 312, N_348, S_DEF_6     },
  { 349, LOC_HEX,  1, 0x0F, 313, N_349, S_DEF_EMPTY },
  { 350, LOC_HEX,  1, 0x0F, 314, N_350, S_DEF_2     },
  { 351, LOC_HEX,  1, 0x0F, 315, N_351, S_DEF_EMPTY },
  { 352, LOC_HEX,  1, 0x0F, 316, N_352, S_DEF_EMPTY },
  { 353, LOC_HEX,  1, 0x0F, 317, N_353, S_DEF_EMPTY },
  { 356, LOC_HEX,  1, 0x0F, 318, N_356, S_DEF_4     },
  { 357, LOC_HEX,  1, 0x0F, 319, N_357, S_DEF_EMPTY },
  { 358, LOC_HEX,  1, 0x0F, 320, N_358, S_DEF_EMPTY },
  { 359, LOC_HEX,  1, 0x0F, 321, N_359, S_DEF_4     },
  { 360, LOC_HEX,  1, 0x0F, 322, N_360, S_DEF_F     },
  { 361, LOC_HEX,  1, 0x0F, 323, N_361, S_DEF_8     },
  { 362, LOC_HEX,  1, 0x0F, 324, N_362, S_DEF_4     },
  { 363, LOC_HEX,  1, 0x0F, 325, N_363, S_DEF_EMPTY },
  { 364, LOC_HEX,  1, 0x0F, 326, N_364, S_DEF_EMPTY },
  { 365, LOC_HEX,  1, 0x0F, 327, N_365, S_DEF_EMPTY },
  { 366, LOC_HEX,  1, 0x0F, 328, N_366, S_DEF_4     },
  { 367, LOC_HEX,  1, 0x0F, 329, N_367, S_DEF_4     },
  { 368, LOC_HEX,  1, 0x0F, 330, N_368, S_DEF_4     },
  { 369, LOC_HEX,  1, 0x0F, 331, N_369, S_DEF_4     },
  { 370, LOC_HEX,  1, 0x0F, 332, N_370, S_DEF_4     },
  { 371, LOC_HEX,  1, 0x0F, 333, N_371, S_DEF_4     },
  { 372, LOC_HEX,  1, 0x0F, 334, N_372, S_DEF_4     },
  { 373, LOC_HEX,  1, 0x0F, 335, N_373, S_DEF_4     },

  // LED-toggle zone, system, output & user options (51 entries): offset 336..386
  { 374, LOC_LED,  1, 0xFF, 336, N_374, S_DEF_ALL8  },
  { 376, LOC_LED,  1, 0xFF, 337, N_376, S_DEF_EMPTY },
  { 382, LOC_LED,  1, 0xFF, 338, N_382, S_DEF_EMPTY },
  { 384, LOC_LED,  1, 0xFF, 339, N_384, S_DEF_EMPTY },
  { 386, LOC_LED,  1, 0xFF, 340, N_386, S_DEF_EMPTY },
  { 390, LOC_LED,  1, 0xFF, 341, N_390, S_DEF_1     },
  { 392, LOC_LED,  1, 0xFF, 342, N_392, S_DEF_EMPTY },
  { 394, LOC_LED,  1, 0xFF, 343, N_394, S_DEF_EMPTY },
  { 396, LOC_LED,  1, 0xFF, 344, N_396, S_DEF_EMPTY },
  { 398, LOC_LED,  1, 0xFF, 345, N_398, S_DEF_EMPTY },
  { 400, LOC_LED,  1, 0xFF, 346, N_400, S_DEF_1     },
  { 402, LOC_LED,  1, 0xFF, 347, N_402, S_DEF_EMPTY },
  { 404, LOC_LED,  1, 0x07, 348, N_404, S_DEF_EMPTY },
  { 406, LOC_LED,  1, 0x07, 349, N_406, S_DEF_EMPTY },
  { 408, LOC_LED,  1, 0x07, 350, N_408, S_DEF_EMPTY },
  { 410, LOC_LED,  1, 0x3F, 351, N_410, S_DEF_235   },
  { 412, LOC_LED,  1, 0x3F, 352, N_412, S_DEF_EMPTY },
  { 414, LOC_LED,  1, 0xFF, 353, N_414, S_DEF_ALL8  },
  { 416, LOC_LED,  1, 0xFF, 354, N_416, S_DEF_ALL8  },
  { 418, LOC_LED,  1, 0xFF, 355, N_418, S_DEF_ALL8  },
  { 420, LOC_LED,  1, 0x3F, 356, N_420, S_DEF_12    },
  { 422, LOC_LED,  1, 0x3F, 357, N_422, S_DEF_12    },
  { 424, LOC_LED,  1, 0x3F, 358, N_424, S_DEF_12    },
  { 426, LOC_LED,  1, 0x3F, 359, N_426, S_DEF_EMPTY },
  { 428, LOC_LED,  1, 0x3F, 360, N_428, S_DEF_246   },
  { 430, LOC_LED,  1, 0x3F, 361, N_430, S_DEF_246   },
  { 432, LOC_LED,  1, 0x3F, 362, N_432, S_DEF_246   },
  { 434, LOC_LED,  1, 0x3F, 363, N_434, S_DEF_246   },
  { 436, LOC_LED,  1, 0x3F, 364, N_436, S_DEF_246   },
  { 438, LOC_LED,  1, 0x3F, 365, N_438, S_DEF_246   },
  { 440, LOC_LED,  1, 0x3F, 366, N_440, S_DEF_246   },
  { 442, LOC_LED,  1, 0x3F, 367, N_442, S_DEF_246   },
  { 444, LOC_LED,  1, 0x3F, 368, N_444, S_DEF_246   },
  { 446, LOC_LED,  1, 0x3F, 369, N_446, S_DEF_246   },
  { 448, LOC_LED,  1, 0x3F, 370, N_448, S_DEF_246   },
  { 450, LOC_LED,  1, 0x3F, 371, N_450, S_DEF_246   },
  { 452, LOC_LED,  1, 0x3F, 372, N_452, S_DEF_246   },
  { 454, LOC_LED,  1, 0x3F, 373, N_454, S_DEF_246   },
  { 456, LOC_LED,  1, 0x3F, 374, N_456, S_DEF_246   },
  { 458, LOC_LED,  1, 0x3F, 375, N_458, S_DEF_246   },
  { 460, LOC_LED,  1, 0x3F, 376, N_460, S_DEF_246   },
  { 462, LOC_LED,  1, 0x3F, 377, N_462, S_DEF_246   },
  { 464, LOC_LED,  1, 0x3F, 378, N_464, S_DEF_246   },
  { 466, LOC_LED,  1, 0x3F, 379, N_466, S_DEF_246   },
  { 468, LOC_LED,  1, 0x3F, 380, N_468, S_DEF_246   },
  { 470, LOC_LED,  1, 0x3F, 381, N_470, S_DEF_246   },
  { 472, LOC_LED,  1, 0x3F, 382, N_472, S_DEF_246   },
  { 474, LOC_LED,  1, 0x3F, 383, N_474, S_DEF_246   },
  { 476, LOC_LED,  1, 0x10, 384, N_476, S_DEF_EMPTY },
  { 478, LOC_LED,  1, 0x10, 385, N_478, S_DEF_EMPTY },
  { 480, LOC_LED,  1, 0x10, 386, N_480, S_DEF_EMPTY },
  { 482, LOC_LED,  1, 0x10, 387, N_482, S_DEF_EMPTY }
};

static const uint16_t Z8020_LOC_COUNT   = sizeof(Z8020_LOCS) / sizeof(Z8020_LOCS[0]);
static const uint16_t Z8020_BUF_SIZE    = 388; // Exact total byte span (offsets 0..387)
static const uint16_t Z8020_INSTALLER_ADDR = 160;

inline LocDef get_loc_def(uint16_t idx) {
  LocDef d{};
  if (idx >= Z8020_LOC_COUNT) return d;
  d.addr       = pgm_read_word(&Z8020_LOCS[idx].addr);
  d.type       = pgm_read_byte(&Z8020_LOCS[idx].type);
  d.length     = pgm_read_byte(&Z8020_LOCS[idx].length);
  d.valid_mask = pgm_read_byte(&Z8020_LOCS[idx].valid_mask);
  d.offset     = pgm_read_word(&Z8020_LOCS[idx].offset);
  d.name       = reinterpret_cast<const char *>(pgm_read_ptr(&Z8020_LOCS[idx].name));
  d.def_val    = reinterpret_cast<const char *>(pgm_read_ptr(&Z8020_LOCS[idx].def_val));
  return d;
}

inline int16_t find_loc_by_addr(uint16_t addr) {
  // Binary search over sorted Z8020_LOCS
  int16_t lo = 0;
  int16_t hi = static_cast<int16_t>(Z8020_LOC_COUNT) - 1;
  while (lo <= hi) {
    int16_t mid = static_cast<int16_t>((lo + hi) / 2);
    uint16_t a = pgm_read_word(&Z8020_LOCS[mid].addr);
    if (a == addr) return mid;
    if (a < addr) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

inline char nibble_to_char(uint8_t nib) {
  switch (nib & 0x0FU) {
    case 0x0: return '_';
    case 0x1: return '1';
    case 0x2: return '2';
    case 0x3: return '3';
    case 0x4: return '4';
    case 0x5: return '5';
    case 0x6: return '6';
    case 0x7: return '7';
    case 0x8: return '8';
    case 0x9: return '9';
    case 0xA: return '0'; // On Z8020C, digit '0' is stored as 10 (0xA)
    case 0xB: return 'B'; // 11 (*+1)
    case 0xC: return 'C'; // 12 (*+2)
    case 0xD: return 'D'; // 13 (*+3)
    case 0xE: return 'E'; // 14 (*+4)
    case 0xF: return 'F'; // 15 (*+5)
    default:  return '?';
  }
}

// Format a location's binary value(s) into a human-readable CSV value string
inline void format_loc_value(const LocDef &loc, const uint8_t *buf, char *out, size_t out_sz) {
  if (out_sz == 0) return;
  out[0] = '\0';
  if (loc.type == LOC_LED) {
    uint8_t mask = buf[loc.offset];
    size_t pos = 0;
    for (uint8_t b = 0; b < 8 && pos + 1 < out_sz; b++) {
      if ((mask & (1U << b)) != 0) {
        out[pos++] = static_cast<char>('1' + b);
      }
    }
    out[pos] = '\0';
  } else {
    // Strip trailing 0x00 (erased) nibbles; keep interior 0x00 as '_'
    int last_nonempty = -1;
    for (int i = 0; i < loc.length; i++) {
      uint8_t v = buf[loc.offset + i];
      if (v != 0x00 && v != VAL_UNREAD) {
        last_nonempty = i;
      }
    }
    size_t pos = 0;
    for (int i = 0; i <= last_nonempty && pos + 1 < out_sz; i++) {
      uint8_t v = buf[loc.offset + i];
      out[pos++] = (v == VAL_UNREAD) ? '_' : nibble_to_char(v);
    }
    out[pos] = '\0';
  }
}

// Parse a CSV value string into the binary working buffer for `loc`.
// Returns true on valid syntax, false if invalid characters/overflow.
inline bool parse_loc_value(const LocDef &loc, const char *str, uint8_t *buf) {
  // Trim leading/trailing spaces and quotes
  while (*str == ' ' || *str == '\t' || *str == '"') str++;
  size_t len = strlen(str);
  while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\r' ||
                     str[len - 1] == '\n' || str[len - 1] == '"')) {
    len--;
  }

  if (loc.type == LOC_LED) {
    uint8_t mask = 0;
    if (len == 0 || (len == 1 && (str[0] == '-' || str[0] == '0')) ||
        (len == 4 && strncasecmp(str, "none", 4) == 0)) {
      buf[loc.offset] = 0;
      return true;
    }
    // Support 0xNN hex mask notation too
    if (len >= 3 && str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) {
      unsigned int v = 0;
      for (size_t i = 2; i < len; i++) {
        char c = str[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= static_cast<unsigned int>(c - '0');
        else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned int>(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned int>(10 + c - 'A');
        else return false;
      }
      buf[loc.offset] = static_cast<uint8_t>(v & loc.valid_mask);
      return true;
    }
    for (size_t i = 0; i < len; i++) {
      char c = str[i];
      if (c == ' ' || c == ';' || c == '|' || c == '-' || c == '_') continue;
      if (c >= '1' && c <= '8') {
        mask |= static_cast<uint8_t>(1U << (c - '1'));
      } else {
        return false;
      }
    }
    buf[loc.offset] = static_cast<uint8_t>(mask & loc.valid_mask);
    return true;
  }

  // LOC_HEX: clear target slice to 0x00 (erased) first
  memset(&buf[loc.offset], 0x00, loc.length);
  if (len == 0 || (len == 1 && (str[0] == '-' || str[0] == '_')) ||
      (len == 6 && strncasecmp(str, "erased", 6) == 0)) {
    return true;
  }

  // Convenience for 1-digit fields: accept decimal "10".."15" as 0xA..0xF
  if (loc.length == 1 && len == 2 && str[0] == '1' && str[1] >= '0' && str[1] <= '5') {
    buf[loc.offset] = static_cast<uint8_t>(10 + (str[1] - '0'));
    return true;
  }

  uint8_t pos = 0;
  for (size_t i = 0; i < len; i++) {
    char c = str[i];
    if (c == ' ') continue;
    if (pos >= loc.length) return false;
    if (c >= '1' && c <= '9') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(c - '0');
    } else if (c == '0' || c == 'a' || c == 'A') {
      buf[loc.offset + pos++] = 0x0A;
    } else if (c >= 'b' && c <= 'f') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(11 + (c - 'b'));
    } else if (c >= 'B' && c <= 'F') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(11 + (c - 'B'));
    } else if (c == '_' || c == '-' || c == '.') {
      buf[loc.offset + pos++] = 0x00;
    } else {
      return false;
    }
  }
  return true;
}

// Fill buffer with built-in Z8020C factory defaults from PROGMEM
inline void load_factory_defaults(uint8_t *buf) {
  memset(buf, 0x00, Z8020_BUF_SIZE);
  char def_tmp[16];
  for (uint16_t i = 0; i < Z8020_LOC_COUNT; i++) {
    LocDef loc = get_loc_def(i);
    strncpy_P(def_tmp, loc.def_val, sizeof(def_tmp) - 1);
    def_tmp[sizeof(def_tmp) - 1] = '\0';
    parse_loc_value(loc, def_tmp, buf);
  }
}

struct CsvParseResult {
  uint16_t parsed_rows = 0;
  uint16_t skipped_rows = 0;
  uint16_t error_rows = 0;
  uint16_t first_error_line = 0;
};

// Parse a single CSV line into `target_buf` and mark `present_bitmap[idx/8]` bit.
// Supported CSV formats:
//   address,type,length,name,value[,default_value[,raw_leds]]   (standard exported format - value = col 4)
//   address,value                                               (minimal 2-column format - value = col 1)
//   address,name,value                                          (3-column format - value = col 2)
inline bool parse_csv_line(const char *line, uint8_t *target_buf, uint8_t *present_bitmap,
                           bool &was_header_or_comment) {
  was_header_or_comment = false;
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0' || *line == '\r' || *line == '\n' || *line == '#') {
    was_header_or_comment = true;
    return true;
  }
  // Skip UTF-8 BOM if present
  if (static_cast<uint8_t>(line[0]) == 0xEF &&
      static_cast<uint8_t>(line[1]) == 0xBB &&
      static_cast<uint8_t>(line[2]) == 0xBF) {
    line += 3;
  }
  if (!isdigit(static_cast<unsigned char>(*line))) {
    // Header line such as "address,type,length,name,value,..."
    was_header_or_comment = true;
    return true;
  }

  // Split up to 6 CSV fields (respecting optional double-quotes)
  char fields[6][80];
  uint8_t nf = 0;
  const char *p = line;
  while (nf < 6) {
    size_t k = 0;
    bool in_q = false;
    if (*p == '"') {
      in_q = true;
      p++;
    }
    while (*p != '\0' && *p != '\r' && *p != '\n') {
      if (in_q) {
        if (*p == '"') {
          if (*(p + 1) == '"') {
            if (k + 1 < sizeof(fields[0])) fields[nf][k++] = '"';
            p += 2;
            continue;
          }
          in_q = false;
          p++;
          continue;
        }
      } else if (*p == ',' || *p == ';') {
        break;
      }
      if (k + 1 < sizeof(fields[0])) fields[nf][k++] = *p;
      p++;
    }
    fields[nf][k] = '\0';
    nf++;
    if (*p == ',' || *p == ';') {
      p++;
    } else {
      break;
    }
  }

  if (nf < 2) return false;

  // Parse address (field 0)
  uint32_t addr_u = 0;
  for (const char *a = fields[0]; *a != '\0'; a++) {
    if (*a == ' ' || *a == '\t') continue;
    if (!isdigit(static_cast<unsigned char>(*a))) return false;
    addr_u = addr_u * 10 + static_cast<uint32_t>(*a - '0');
  }
  if (addr_u > 511) return false;

  int16_t idx = find_loc_by_addr(static_cast<uint16_t>(addr_u));
  if (idx < 0) {
    // Reserved/unknown address in user CSV: ignore safely
    was_header_or_comment = true;
    return true;
  }

  // Determine which column holds `value`:
  //   nf >= 5 -> standard export: address,type,length,name,value,...
  //   nf == 3 or 4 -> address,name,value
  //   nf == 2 -> address,value
  const char *val_str = (nf >= 5) ? fields[4] : ((nf >= 3) ? fields[2] : fields[1]);
  LocDef loc = get_loc_def(static_cast<uint16_t>(idx));
  if (!parse_loc_value(loc, val_str, target_buf)) {
    return false;
  }
  if (present_bitmap != nullptr) {
    present_bitmap[idx >> 3] |= static_cast<uint8_t>(1U << (idx & 7));
  }
  return true;
}

}  // namespace micron8z
