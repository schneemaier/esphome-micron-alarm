#pragma once

#include "z8020_map.h"

// ============================================================================
// Micron 16-Zone (Z16040C) Programming Location Map & Dual-Panel Helpers
// ============================================================================
// Complete map of all 396 Z16040C programming addresses (1..661) from the
// SCORPION Z16040C Installer Manual, stored in PROGMEM to preserve ESP8266 RAM.
//
// Internal HEX buffer encoding differences:
//   - 8-zone  (Z8020C):  0x00=erased, 0x01..0x09='1'..'9', 0x0A='0', 0x0B..0x0F='B'..'F'
//   - 16-zone (Z16040C): 0x00..0x09='0'..'9', 0x0A..0x0F='A'..'F', 0x10=VAL16_ERASED
//   - Both panels:       0xFF=VAL_UNREAD sentinel
// ============================================================================

namespace micron8z {

enum PanelType : uint8_t {
  PANEL_8ZONE  = 0,
  PANEL_16ZONE = 1
};

static const uint8_t  VAL16_ERASED         = 0x10; // Distinct from 0x00 ('0') on Z16040C!
static const uint16_t Z16040_INSTALLER_ADDR = 300;
static const uint16_t Z16040_LOCKOUT_ADDR   = 661; // LED 4 (0x08) disables *10 31 * # factory reset
static const uint8_t  Z16040_LOCKOUT_BIT    = 0x08;

// Additional PROGMEM factory default strings not already in z8020_map.h
static const char S16_DEF_0[]   PROGMEM = "0";
static const char S16_DEF_5[]   PROGMEM = "5";
static const char S16_DEF_03[]  PROGMEM = "03";
static const char S16_DEF_08[]  PROGMEM = "08";
static const char S16_DEF_09[]  PROGMEM = "09";
static const char S16_DEF_11[]  PROGMEM = "11";
static const char S16_DEF_16[]  PROGMEM = "16";
static const char S16_DEF_33[]  PROGMEM = "33";
static const char S16_DEF_37[]  PROGMEM = "37";
static const char S16_DEF_126[] PROGMEM = "126";
static const char S16_DEF_158[] PROGMEM = "158";

// Z16040C location names in PROGMEM (repetitive User/Zone ranges formatted dynamically)
static const char N16_1[] PROGMEM = "Phone 1 Number";
static const char N16_2[] PROGMEM = "Phone 2 Number";
static const char N16_3[] PROGMEM = "Phone 3 Number";
static const char N16_4[] PROGMEM = "Phone 4 Number";
static const char N16_5[] PROGMEM = "Phone 5 Number";
static const char N16_6[] PROGMEM = "Phone 6 Number";
static const char N16_7[] PROGMEM = "Phone 1 Format";
static const char N16_8[] PROGMEM = "Phone 2 Format";
static const char N16_9[] PROGMEM = "Phone 3 Format";
static const char N16_10[] PROGMEM = "Phone 4 Format";
static const char N16_11[] PROGMEM = "Phone 5 Format";
static const char N16_12[] PROGMEM = "Phone 6 Format";
static const char N16_13[] PROGMEM = "Area A Account Number";
static const char N16_14[] PROGMEM = "Area B Account Number";
static const char N16_15[] PROGMEM = "Area C Account Number";
static const char N16_16[] PROGMEM = "Area D Account Number";
static const char N16_17[] PROGMEM = "System Account Number";
static const char N16_18[] PROGMEM = "Last Phone # for Reporting (0=Off)";
static const char N16_19[] PROGMEM = "Pager Start Character";
static const char N16_20[] PROGMEM = "Pager Space Character";
static const char N16_21[] PROGMEM = "Pager End Character";
static const char N16_22[] PROGMEM = "Fax / Answering Machine Defeat";
static const char N16_40[] PROGMEM = "Phone 1 Call Attempts";
static const char N16_41[] PROGMEM = "Phone 2 Call Attempts";
static const char N16_42[] PROGMEM = "Phone 3 Call Attempts";
static const char N16_43[] PROGMEM = "Phone 4 Call Attempts";
static const char N16_44[] PROGMEM = "Phone 5 Call Attempts";
static const char N16_45[] PROGMEM = "Phone 6 Call Attempts";
static const char N16_46[] PROGMEM = "Dial Cycles Across Phone List";
static const char N16_47[] PROGMEM = "Call Answer Wait Time (x10s)";
static const char N16_48[] PROGMEM = "Rings Before Answer (0-9 = 1-10)";
static const char N16_49[] PROGMEM = "Dialing Mode (0=DTMF,1=Pulse,2=Rev)";
static const char N16_56[] PROGMEM = "Phone 1 Partitions (A-D)";
static const char N16_57[] PROGMEM = "Phone 2 Partitions (A-D)";
static const char N16_58[] PROGMEM = "Phone 3 Partitions (A-D)";
static const char N16_59[] PROGMEM = "Phone 4 Partitions (A-D)";
static const char N16_60[] PROGMEM = "Phone 5 Partitions (A-D)";
static const char N16_61[] PROGMEM = "Phone 6 Partitions (A-D)";
static const char N16_62[] PROGMEM = "Periodic Test Time (HHMM)";
static const char N16_63[] PROGMEM = "Periodic Test Interval";
static const char N16_65[] PROGMEM = "Comm Options (LED7=Open After Alarm)";
static const char N16_66[] PROGMEM = "MicroCom II Upload/Download Password";
static const char N16_67[] PROGMEM = "Phone Line Test Mode (0=Off,1=Arm,2=Cont)";
static const char N16_200[] PROGMEM = "CID Zone Alarm (1xx)";
static const char N16_201[] PROGMEM = "CID Fire Alarm (1xx)";
static const char N16_202[] PROGMEM = "CID Tamper Alarm (1xx)";
static const char N16_203[] PROGMEM = "CID Zone Bypass (5xx)";
static const char N16_204[] PROGMEM = "CID Duress Disarm (1xx)";
static const char N16_206[] PROGMEM = "CID Keypad Panic (1xx)";
static const char N16_207[] PROGMEM = "CID Keypad Fire (1xx)";
static const char N16_208[] PROGMEM = "CID Keypad Medical (1xx)";
static const char N16_209[] PROGMEM = "CID NiteWatch Panic (1xx)";
static const char N16_210[] PROGMEM = "CID Arming Failure (4xx)";
static const char N16_211[] PROGMEM = "CID Auto-Arm Time Changed (3xx)";
static const char N16_212[] PROGMEM = "CID User Code Changed (3xx)";
static const char N16_213[] PROGMEM = "CID User Comms Test (6xx)";
static const char N16_214[] PROGMEM = "CID Periodic Test Signal (6xx)";
static const char N16_215[] PROGMEM = "CID Phone Line Fault (3xx)";
static const char N16_216[] PROGMEM = "CID Comms Fail (3xx)";
static const char N16_217[] PROGMEM = "CID AC Power Fail (3xx)";
static const char N16_218[] PROGMEM = "CID Battery Fail (3xx)";
static const char N16_219[] PROGMEM = "CID Aux Power Overload (3xx)";
static const char N16_220[] PROGMEM = "CID Siren Output Fault (3xx)";
static const char N16_221[] PROGMEM = "CID Program Mode Accessed (6xx)";
static const char N16_222[] PROGMEM = "CID Clock Changed (6xx)";
static const char N16_223[] PROGMEM = "CID Open / Close (4xx)";
static const char N16_224[] PROGMEM = "CID Night Arm / Disarm (4xx)";
static const char N16_225[] PROGMEM = "CID Auto Zone Bypass (5xx)";
static const char N16_226[] PROGMEM = "CID 24-Hour Zone Alarm (1xx)";
static const char N16_227[] PROGMEM = "CID Quick Arm (4xx)";
static const char N16_228[] PROGMEM = "CID Auto Arm (4xx)";
static const char N16_229[] PROGMEM = "CID Keyswitch Arm (4xx)";
static const char N16_236[] PROGMEM = "4+2 Zone Alarm (1-digit)";
static const char N16_237[] PROGMEM = "4+2 Fire Alarm (1-digit)";
static const char N16_238[] PROGMEM = "4+2 Tamper Alarm (1-digit)";
static const char N16_239[] PROGMEM = "4+2 Zone Bypass (1-digit)";
static const char N16_240[] PROGMEM = "4+2 Duress Disarm (1-digit)";
static const char N16_241[] PROGMEM = "4+2 Auto Zone Bypass (1-digit)";
static const char N16_242[] PROGMEM = "4+2 24-Hour Zone Alarm (1-digit)";
static const char N16_244[] PROGMEM = "4+2 Keypad Panic";
static const char N16_245[] PROGMEM = "4+2 Keypad Fire";
static const char N16_246[] PROGMEM = "4+2 Keypad Medical";
static const char N16_247[] PROGMEM = "4+2 NiteWatch Panic";
static const char N16_248[] PROGMEM = "4+2 Arming Failure";
static const char N16_249[] PROGMEM = "4+2 Auto-Arm Time Changed";
static const char N16_250[] PROGMEM = "4+2 User Code Changed";
static const char N16_251[] PROGMEM = "4+2 User Comms Test";
static const char N16_252[] PROGMEM = "4+2 Periodic Test Signal";
static const char N16_253[] PROGMEM = "4+2 Phone Line Fault";
static const char N16_254[] PROGMEM = "4+2 Comms Fail";
static const char N16_255[] PROGMEM = "4+2 AC Power Fail";
static const char N16_256[] PROGMEM = "4+2 Battery Fail";
static const char N16_257[] PROGMEM = "4+2 Aux Power Overload";
static const char N16_258[] PROGMEM = "4+2 Siren Output Fault";
static const char N16_259[] PROGMEM = "4+2 Program Mode Accessed";
static const char N16_260[] PROGMEM = "4+2 Clock Changed";
static const char N16_261[] PROGMEM = "4+2 Disarm (1-digit)";
static const char N16_262[] PROGMEM = "4+2 Quick Arm";
static const char N16_263[] PROGMEM = "4+2 Auto Arm";
static const char N16_264[] PROGMEM = "4+2 Keyswitch Arm";
static const char N16_265[] PROGMEM = "4+2 Night Disarm (1-digit)";
static const char N16_266[] PROGMEM = "4+2 Zone Alarm Restore (1-digit)";
static const char N16_267[] PROGMEM = "4+2 Fire Alarm Restore (1-digit)";
static const char N16_268[] PROGMEM = "4+2 Tamper Restore (1-digit)";
static const char N16_269[] PROGMEM = "4+2 Zone Bypass Restore (1-digit)";
static const char N16_270[] PROGMEM = "4+2 Auto Bypass Restore (1-digit)";
static const char N16_271[] PROGMEM = "4+2 24-Hour Restore (1-digit)";
static const char N16_272[] PROGMEM = "4+2 Phone Line Restore";
static const char N16_273[] PROGMEM = "4+2 Comms Restore";
static const char N16_274[] PROGMEM = "4+2 AC Power Restore";
static const char N16_275[] PROGMEM = "4+2 Battery Restore";
static const char N16_276[] PROGMEM = "4+2 Aux Overload Restore";
static const char N16_277[] PROGMEM = "4+2 Siren Fault Restore";
static const char N16_278[] PROGMEM = "4+2 Arm (1-digit)";
static const char N16_279[] PROGMEM = "4+2 Night Arm (1-digit)";
static const char N16_280[] PROGMEM = "4+2 Auto Disarm";
static const char N16_281[] PROGMEM = "4+2 Keyswitch Disarm";
static const char N16_300[] PROGMEM = "Installer Code";
static const char N16_515[] PROGMEM = "Delayed Restore Time (min)";
static const char N16_521[] PROGMEM = "Siren Output Partitions & System";
static const char N16_522[] PROGMEM = "OUT 1 (PGM 1) Partitions & System";
static const char N16_523[] PROGMEM = "OUT 2 (PGM 2) Partitions & System";
static const char N16_524[] PROGMEM = "OUT 3 (PGM 3) Partitions & System";
static const char N16_525[] PROGMEM = "OUT 4 (PGM 4) Partitions & System";
static const char N16_526[] PROGMEM = "Siren Output Timer (min)";
static const char N16_527[] PROGMEM = "OUT 1 (PGM 1) Timer (min)";
static const char N16_528[] PROGMEM = "OUT 2 (PGM 2) Timer (min)";
static const char N16_529[] PROGMEM = "OUT 3 (PGM 3) Timer (min)";
static const char N16_530[] PROGMEM = "OUT 4 (PGM 4) Timer (min)";
static const char N16_536[] PROGMEM = "Siren Output Mode";
static const char N16_537[] PROGMEM = "OUT 1 (PGM 1) Mode";
static const char N16_538[] PROGMEM = "OUT 2 (PGM 2) Mode";
static const char N16_539[] PROGMEM = "OUT 3 (PGM 3) Mode";
static const char N16_540[] PROGMEM = "OUT 4 (PGM 4) Mode";
static const char N16_556[] PROGMEM = "Outputs on Zone Alarm";
static const char N16_557[] PROGMEM = "Outputs on Smoke Reset";
static const char N16_558[] PROGMEM = "Outputs on Tamper Alarm";
static const char N16_559[] PROGMEM = "Outputs on Zone Bypass";
static const char N16_560[] PROGMEM = "Outputs on Duress Disarm";
static const char N16_562[] PROGMEM = "Outputs on Keypad Panic";
static const char N16_563[] PROGMEM = "Outputs on Keypad Fire";
static const char N16_564[] PROGMEM = "Outputs on Keypad Medical";
static const char N16_565[] PROGMEM = "Outputs on NiteWatch Panic";
static const char N16_567[] PROGMEM = "Outputs on Arming Failure";
static const char N16_568[] PROGMEM = "Outputs on Auto-Arm Time Change";
static const char N16_569[] PROGMEM = "Outputs on User Code Change";
static const char N16_570[] PROGMEM = "Outputs on User Comms Test";
static const char N16_571[] PROGMEM = "Outputs on Periodic Test";
static const char N16_572[] PROGMEM = "Outputs on Phone Line Fault";
static const char N16_573[] PROGMEM = "Outputs on Comms Fail";
static const char N16_574[] PROGMEM = "Outputs on AC Power Fail";
static const char N16_575[] PROGMEM = "Outputs on Battery Fault";
static const char N16_576[] PROGMEM = "Outputs on Aux Overload";
static const char N16_577[] PROGMEM = "Outputs on Siren Fault";
static const char N16_578[] PROGMEM = "Outputs on Program Mode Entry";
static const char N16_579[] PROGMEM = "Outputs on Clock Change";
static const char N16_580[] PROGMEM = "Outputs While Armed";
static const char N16_581[] PROGMEM = "Outputs on Auto Zone Bypass";
static const char N16_582[] PROGMEM = "Outputs on 24-Hour Zone Alarm";
static const char N16_605[] PROGMEM = "Area A Exit Delay (x10s)";
static const char N16_606[] PROGMEM = "Area B Exit Delay (x10s)";
static const char N16_607[] PROGMEM = "Area C Exit Delay (x10s)";
static const char N16_608[] PROGMEM = "Area D Exit Delay (x10s)";
static const char N16_609[] PROGMEM = "Area A Entry Delay (x10s)";
static const char N16_610[] PROGMEM = "Area B Entry Delay (x10s)";
static const char N16_611[] PROGMEM = "Area C Entry Delay (x10s)";
static const char N16_612[] PROGMEM = "Area D Entry Delay (x10s)";
static const char N16_613[] PROGMEM = "Area A Alt Entry Delay (x10s)";
static const char N16_614[] PROGMEM = "Area B Alt Entry Delay (x10s)";
static const char N16_615[] PROGMEM = "Area C Alt Entry Delay (x10s)";
static const char N16_616[] PROGMEM = "Area D Alt Entry Delay (x10s)";
static const char N16_617[] PROGMEM = "Area A Night Entry Delay (x10s)";
static const char N16_618[] PROGMEM = "Area B Night Entry Delay (x10s)";
static const char N16_619[] PROGMEM = "Area C Night Entry Delay (x10s)";
static const char N16_620[] PROGMEM = "Area D Night Entry Delay (x10s)";
static const char N16_621[] PROGMEM = "Swinger Shutdown Count";
static const char N16_622[] PROGMEM = "Cross-Zone Mode (0-3)";
static const char N16_623[] PROGMEM = "Cross-Zone Timer ((v+1)x10s)";
static const char N16_624[] PROGMEM = "Keypad Custom Key F1";
static const char N16_625[] PROGMEM = "Keypad Custom Key F2";
static const char N16_626[] PROGMEM = "Keypad Custom Key F3";
static const char N16_627[] PROGMEM = "NiteWatch Panic Button";
static const char N16_628[] PROGMEM = "NiteWatch Arm Button";
static const char N16_651[] PROGMEM = "Auto-Arm/Disarm Partitions & Pre-Alert";
static const char N16_652[] PROGMEM = "Inactivity Auto-Arm Partitions & Pre-Alert";
static const char N16_653[] PROGMEM = "Inactivity Auto-Arm Time (HHMM)";
static const char N16_654[] PROGMEM = "Quick Arm Enable Partitions (A-D)";
static const char N16_661[] PROGMEM = "System Options (LED1=50Hz, LED4=Lockout)";

static const LocDef Z16040_LOCS[] PROGMEM = {
  {  1, LOC_HEX, 20, 0x0F,   0, N16_1     , S_DEF_EMPTY},
  {  2, LOC_HEX, 20, 0x0F,  20, N16_2     , S_DEF_EMPTY},
  {  3, LOC_HEX, 20, 0x0F,  40, N16_3     , S_DEF_EMPTY},
  {  4, LOC_HEX, 20, 0x0F,  60, N16_4     , S_DEF_EMPTY},
  {  5, LOC_HEX, 20, 0x0F,  80, N16_5     , S_DEF_EMPTY},
  {  6, LOC_HEX, 20, 0x0F, 100, N16_6     , S_DEF_EMPTY},
  {  7, LOC_HEX,  1, 0x0F, 120, N16_7     , S16_DEF_0},
  {  8, LOC_HEX,  1, 0x0F, 121, N16_8     , S_DEF_EMPTY},
  {  9, LOC_HEX,  1, 0x0F, 122, N16_9     , S_DEF_EMPTY},
  { 10, LOC_HEX,  1, 0x0F, 123, N16_10    , S_DEF_EMPTY},
  { 11, LOC_HEX,  1, 0x0F, 124, N16_11    , S_DEF_EMPTY},
  { 12, LOC_HEX,  1, 0x0F, 125, N16_12    , S_DEF_EMPTY},
  { 13, LOC_HEX,  4, 0x0F, 126, N16_13    , S_DEF_EMPTY},
  { 14, LOC_HEX,  4, 0x0F, 130, N16_14    , S_DEF_EMPTY},
  { 15, LOC_HEX,  4, 0x0F, 134, N16_15    , S_DEF_EMPTY},
  { 16, LOC_HEX,  4, 0x0F, 138, N16_16    , S_DEF_EMPTY},
  { 17, LOC_HEX,  4, 0x0F, 142, N16_17    , S_DEF_EMPTY},
  { 18, LOC_HEX,  1, 0x0F, 146, N16_18    , S16_DEF_0},
  { 19, LOC_HEX,  1, 0x0F, 147, N16_19    , S_DEF_EMPTY},
  { 20, LOC_HEX,  1, 0x0F, 148, N16_20    , S_DEF_EMPTY},
  { 21, LOC_HEX,  1, 0x0F, 149, N16_21    , S_DEF_EMPTY},
  { 22, LOC_HEX,  1, 0x0F, 150, N16_22    , S_DEF_1},
  { 40, LOC_HEX,  1, 0x0F, 151, N16_40    , S_DEF_4},
  { 41, LOC_HEX,  1, 0x0F, 152, N16_41    , S_DEF_EMPTY},
  { 42, LOC_HEX,  1, 0x0F, 153, N16_42    , S_DEF_EMPTY},
  { 43, LOC_HEX,  1, 0x0F, 154, N16_43    , S_DEF_EMPTY},
  { 44, LOC_HEX,  1, 0x0F, 155, N16_44    , S_DEF_EMPTY},
  { 45, LOC_HEX,  1, 0x0F, 156, N16_45    , S_DEF_EMPTY},
  { 46, LOC_HEX,  1, 0x0F, 157, N16_46    , S_DEF_4},
  { 47, LOC_HEX,  1, 0x0F, 158, N16_47    , S_DEF_4},
  { 48, LOC_HEX,  1, 0x0F, 159, N16_48    , S_DEF_EMPTY},
  { 49, LOC_HEX,  1, 0x0F, 160, N16_49    , S16_DEF_0},
  { 56, LOC_LED,  1, 0x0F, 161, N16_56    , S_DEF_1234},
  { 57, LOC_LED,  1, 0x0F, 162, N16_57    , S_DEF_1234},
  { 58, LOC_LED,  1, 0x0F, 163, N16_58    , S_DEF_EMPTY},
  { 59, LOC_LED,  1, 0x0F, 164, N16_59    , S_DEF_EMPTY},
  { 60, LOC_LED,  1, 0x0F, 165, N16_60    , S_DEF_EMPTY},
  { 61, LOC_LED,  1, 0x0F, 166, N16_61    , S_DEF_EMPTY},
  { 62, LOC_HEX,  4, 0x0F, 167, N16_62    , S_DEF_EMPTY},
  { 63, LOC_HEX,  1, 0x0F, 171, N16_63    , S_DEF_EMPTY},
  { 65, LOC_LED,  1, 0x40, 172, N16_65    , S_DEF_EMPTY},
  { 66, LOC_HEX,  4, 0x0F, 173, N16_66    , S_DEF_5555},
  { 67, LOC_HEX,  1, 0x0F, 177, N16_67    , S16_DEF_0},
  {200, LOC_HEX,  2, 0x0F, 178, N16_200   , S_DEF_30},
  {201, LOC_HEX,  2, 0x0F, 180, N16_201   , S16_DEF_11},
  {202, LOC_HEX,  2, 0x0F, 182, N16_202   , S16_DEF_37},
  {203, LOC_HEX,  2, 0x0F, 184, N16_203   , S_DEF_70},
  {204, LOC_HEX,  2, 0x0F, 186, N16_204   , S_DEF_21},
  {206, LOC_HEX,  2, 0x0F, 188, N16_206   , S_DEF_20},
  {207, LOC_HEX,  2, 0x0F, 190, N16_207   , S_DEF_10},
  {208, LOC_HEX,  2, 0x0F, 192, N16_208   , S_DEF_00},
  {209, LOC_HEX,  2, 0x0F, 194, N16_209   , S_DEF_20},
  {210, LOC_HEX,  2, 0x0F, 196, N16_210   , S_DEF_54},
  {211, LOC_HEX,  2, 0x0F, 198, N16_211   , S_DEF_06},
  {212, LOC_HEX,  2, 0x0F, 200, N16_212   , S_DEF_06},
  {213, LOC_HEX,  2, 0x0F, 202, N16_213   , S_DEF_01},
  {214, LOC_HEX,  2, 0x0F, 204, N16_214   , S_DEF_02},
  {215, LOC_HEX,  2, 0x0F, 206, N16_215   , S_DEF_51},
  {216, LOC_HEX,  2, 0x0F, 208, N16_216   , S_DEF_54},
  {217, LOC_HEX,  2, 0x0F, 210, N16_217   , S_DEF_01},
  {218, LOC_HEX,  2, 0x0F, 212, N16_218   , S_DEF_02},
  {219, LOC_HEX,  2, 0x0F, 214, N16_219   , S_DEF_12},
  {220, LOC_HEX,  2, 0x0F, 216, N16_220   , S_DEF_20},
  {221, LOC_HEX,  2, 0x0F, 218, N16_221   , S_DEF_27},
  {222, LOC_HEX,  2, 0x0F, 220, N16_222   , S_DEF_25},
  {223, LOC_HEX,  2, 0x0F, 222, N16_223   , S_DEF_01},
  {224, LOC_HEX,  2, 0x0F, 224, N16_224   , S_DEF_02},
  {225, LOC_HEX,  2, 0x0F, 226, N16_225   , S_DEF_70},
  {226, LOC_HEX,  2, 0x0F, 228, N16_226   , S16_DEF_33},
  {227, LOC_HEX,  2, 0x0F, 230, N16_227   , S16_DEF_08},
  {228, LOC_HEX,  2, 0x0F, 232, N16_228   , S16_DEF_03},
  {229, LOC_HEX,  2, 0x0F, 234, N16_229   , S16_DEF_09},
  {236, LOC_HEX,  1, 0x0F, 236, N16_236   , S_DEF_EMPTY},
  {237, LOC_HEX,  1, 0x0F, 237, N16_237   , S_DEF_EMPTY},
  {238, LOC_HEX,  1, 0x0F, 238, N16_238   , S_DEF_EMPTY},
  {239, LOC_HEX,  1, 0x0F, 239, N16_239   , S_DEF_EMPTY},
  {240, LOC_HEX,  1, 0x0F, 240, N16_240   , S_DEF_EMPTY},
  {241, LOC_HEX,  1, 0x0F, 241, N16_241   , S_DEF_EMPTY},
  {242, LOC_HEX,  1, 0x0F, 242, N16_242   , S_DEF_EMPTY},
  {244, LOC_HEX,  2, 0x0F, 243, N16_244   , S_DEF_EMPTY},
  {245, LOC_HEX,  2, 0x0F, 245, N16_245   , S_DEF_EMPTY},
  {246, LOC_HEX,  2, 0x0F, 247, N16_246   , S_DEF_EMPTY},
  {247, LOC_HEX,  2, 0x0F, 249, N16_247   , S_DEF_EMPTY},
  {248, LOC_HEX,  2, 0x0F, 251, N16_248   , S_DEF_EMPTY},
  {249, LOC_HEX,  2, 0x0F, 253, N16_249   , S_DEF_EMPTY},
  {250, LOC_HEX,  2, 0x0F, 255, N16_250   , S_DEF_EMPTY},
  {251, LOC_HEX,  2, 0x0F, 257, N16_251   , S_DEF_EMPTY},
  {252, LOC_HEX,  2, 0x0F, 259, N16_252   , S_DEF_EMPTY},
  {253, LOC_HEX,  2, 0x0F, 261, N16_253   , S_DEF_EMPTY},
  {254, LOC_HEX,  2, 0x0F, 263, N16_254   , S_DEF_EMPTY},
  {255, LOC_HEX,  2, 0x0F, 265, N16_255   , S_DEF_EMPTY},
  {256, LOC_HEX,  2, 0x0F, 267, N16_256   , S_DEF_EMPTY},
  {257, LOC_HEX,  2, 0x0F, 269, N16_257   , S_DEF_EMPTY},
  {258, LOC_HEX,  2, 0x0F, 271, N16_258   , S_DEF_EMPTY},
  {259, LOC_HEX,  2, 0x0F, 273, N16_259   , S_DEF_EMPTY},
  {260, LOC_HEX,  2, 0x0F, 275, N16_260   , S_DEF_EMPTY},
  {261, LOC_HEX,  1, 0x0F, 277, N16_261   , S_DEF_EMPTY},
  {262, LOC_HEX,  2, 0x0F, 278, N16_262   , S_DEF_EMPTY},
  {263, LOC_HEX,  2, 0x0F, 280, N16_263   , S_DEF_EMPTY},
  {264, LOC_HEX,  2, 0x0F, 282, N16_264   , S_DEF_EMPTY},
  {265, LOC_HEX,  1, 0x0F, 284, N16_265   , S_DEF_EMPTY},
  {266, LOC_HEX,  1, 0x0F, 285, N16_266   , S_DEF_EMPTY},
  {267, LOC_HEX,  1, 0x0F, 286, N16_267   , S_DEF_EMPTY},
  {268, LOC_HEX,  1, 0x0F, 287, N16_268   , S_DEF_EMPTY},
  {269, LOC_HEX,  1, 0x0F, 288, N16_269   , S_DEF_EMPTY},
  {270, LOC_HEX,  1, 0x0F, 289, N16_270   , S_DEF_EMPTY},
  {271, LOC_HEX,  1, 0x0F, 290, N16_271   , S_DEF_EMPTY},
  {272, LOC_HEX,  2, 0x0F, 291, N16_272   , S_DEF_EMPTY},
  {273, LOC_HEX,  2, 0x0F, 293, N16_273   , S_DEF_EMPTY},
  {274, LOC_HEX,  2, 0x0F, 295, N16_274   , S_DEF_EMPTY},
  {275, LOC_HEX,  2, 0x0F, 297, N16_275   , S_DEF_EMPTY},
  {276, LOC_HEX,  2, 0x0F, 299, N16_276   , S_DEF_EMPTY},
  {277, LOC_HEX,  2, 0x0F, 301, N16_277   , S_DEF_EMPTY},
  {278, LOC_HEX,  1, 0x0F, 303, N16_278   , S_DEF_EMPTY},
  {279, LOC_HEX,  1, 0x0F, 304, N16_279   , S_DEF_EMPTY},
  {280, LOC_HEX,  2, 0x0F, 305, N16_280   , S_DEF_EMPTY},
  {281, LOC_HEX,  2, 0x0F, 307, N16_281   , S_DEF_EMPTY},
  {300, LOC_HEX,  8, 0x0F, 309, N16_300   , S_DEF_0000},
  {301, LOC_HEX,  8, 0x0F, 317, nullptr   , S_DEF_1234},
  {302, LOC_HEX,  8, 0x0F, 325, nullptr   , S_DEF_EMPTY},
  {303, LOC_HEX,  8, 0x0F, 333, nullptr   , S_DEF_EMPTY},
  {304, LOC_HEX,  8, 0x0F, 341, nullptr   , S_DEF_EMPTY},
  {305, LOC_HEX,  8, 0x0F, 349, nullptr   , S_DEF_EMPTY},
  {306, LOC_HEX,  8, 0x0F, 357, nullptr   , S_DEF_EMPTY},
  {307, LOC_HEX,  8, 0x0F, 365, nullptr   , S_DEF_EMPTY},
  {308, LOC_HEX,  8, 0x0F, 373, nullptr   , S_DEF_EMPTY},
  {309, LOC_HEX,  8, 0x0F, 381, nullptr   , S_DEF_EMPTY},
  {310, LOC_HEX,  8, 0x0F, 389, nullptr   , S_DEF_EMPTY},
  {311, LOC_HEX,  8, 0x0F, 397, nullptr   , S_DEF_EMPTY},
  {312, LOC_HEX,  8, 0x0F, 405, nullptr   , S_DEF_EMPTY},
  {313, LOC_HEX,  8, 0x0F, 413, nullptr   , S_DEF_EMPTY},
  {314, LOC_HEX,  8, 0x0F, 421, nullptr   , S_DEF_EMPTY},
  {315, LOC_HEX,  8, 0x0F, 429, nullptr   , S_DEF_EMPTY},
  {316, LOC_HEX,  8, 0x0F, 437, nullptr   , S_DEF_EMPTY},
  {317, LOC_HEX,  8, 0x0F, 445, nullptr   , S_DEF_EMPTY},
  {318, LOC_HEX,  8, 0x0F, 453, nullptr   , S_DEF_EMPTY},
  {319, LOC_HEX,  8, 0x0F, 461, nullptr   , S_DEF_EMPTY},
  {320, LOC_HEX,  8, 0x0F, 469, nullptr   , S_DEF_EMPTY},
  {321, LOC_HEX,  8, 0x0F, 477, nullptr   , S_DEF_EMPTY},
  {322, LOC_HEX,  8, 0x0F, 485, nullptr   , S_DEF_EMPTY},
  {323, LOC_HEX,  8, 0x0F, 493, nullptr   , S_DEF_EMPTY},
  {324, LOC_HEX,  8, 0x0F, 501, nullptr   , S_DEF_EMPTY},
  {325, LOC_HEX,  8, 0x0F, 509, nullptr   , S_DEF_EMPTY},
  {326, LOC_HEX,  8, 0x0F, 517, nullptr   , S_DEF_EMPTY},
  {327, LOC_HEX,  8, 0x0F, 525, nullptr   , S_DEF_EMPTY},
  {328, LOC_HEX,  8, 0x0F, 533, nullptr   , S_DEF_EMPTY},
  {329, LOC_HEX,  8, 0x0F, 541, nullptr   , S_DEF_EMPTY},
  {330, LOC_HEX,  8, 0x0F, 549, nullptr   , S_DEF_EMPTY},
  {331, LOC_HEX,  8, 0x0F, 557, nullptr   , S_DEF_EMPTY},
  {332, LOC_HEX,  8, 0x0F, 565, nullptr   , S_DEF_EMPTY},
  {333, LOC_HEX,  8, 0x0F, 573, nullptr   , S_DEF_EMPTY},
  {334, LOC_HEX,  8, 0x0F, 581, nullptr   , S_DEF_EMPTY},
  {335, LOC_HEX,  8, 0x0F, 589, nullptr   , S_DEF_EMPTY},
  {336, LOC_HEX,  8, 0x0F, 597, nullptr   , S_DEF_EMPTY},
  {337, LOC_HEX,  8, 0x0F, 605, nullptr   , S_DEF_EMPTY},
  {338, LOC_HEX,  8, 0x0F, 613, nullptr   , S_DEF_EMPTY},
  {339, LOC_HEX,  8, 0x0F, 621, nullptr   , S_DEF_EMPTY},
  {340, LOC_HEX,  8, 0x0F, 629, nullptr   , S_DEF_EMPTY},
  {341, LOC_HEX,  8, 0x0F, 637, nullptr   , S_DEF_EMPTY},
  {342, LOC_HEX,  8, 0x0F, 645, nullptr   , S_DEF_EMPTY},
  {343, LOC_HEX,  8, 0x0F, 653, nullptr   , S_DEF_EMPTY},
  {344, LOC_HEX,  8, 0x0F, 661, nullptr   , S_DEF_EMPTY},
  {345, LOC_HEX,  8, 0x0F, 669, nullptr   , S_DEF_EMPTY},
  {346, LOC_HEX,  8, 0x0F, 677, nullptr   , S_DEF_EMPTY},
  {347, LOC_HEX,  8, 0x0F, 685, nullptr   , S_DEF_EMPTY},
  {348, LOC_HEX,  8, 0x0F, 693, nullptr   , S_DEF_EMPTY},
  {349, LOC_LED,  1, 0x7F, 701, nullptr   , S16_DEF_16},
  {350, LOC_LED,  1, 0x7F, 702, nullptr   , S_DEF_1},
  {351, LOC_LED,  1, 0x7F, 703, nullptr   , S_DEF_1},
  {352, LOC_LED,  1, 0x7F, 704, nullptr   , S_DEF_1},
  {353, LOC_LED,  1, 0x7F, 705, nullptr   , S_DEF_1},
  {354, LOC_LED,  1, 0x7F, 706, nullptr   , S_DEF_1},
  {355, LOC_LED,  1, 0x7F, 707, nullptr   , S_DEF_1},
  {356, LOC_LED,  1, 0x7F, 708, nullptr   , S_DEF_1},
  {357, LOC_LED,  1, 0x7F, 709, nullptr   , S_DEF_1},
  {358, LOC_LED,  1, 0x7F, 710, nullptr   , S_DEF_1},
  {359, LOC_LED,  1, 0x7F, 711, nullptr   , S_DEF_1},
  {360, LOC_LED,  1, 0x7F, 712, nullptr   , S_DEF_1},
  {361, LOC_LED,  1, 0x7F, 713, nullptr   , S_DEF_1},
  {362, LOC_LED,  1, 0x7F, 714, nullptr   , S_DEF_1},
  {363, LOC_LED,  1, 0x7F, 715, nullptr   , S_DEF_1},
  {364, LOC_LED,  1, 0x7F, 716, nullptr   , S_DEF_1},
  {365, LOC_LED,  1, 0x7F, 717, nullptr   , S_DEF_1},
  {366, LOC_LED,  1, 0x7F, 718, nullptr   , S_DEF_1},
  {367, LOC_LED,  1, 0x7F, 719, nullptr   , S_DEF_1},
  {368, LOC_LED,  1, 0x7F, 720, nullptr   , S_DEF_1},
  {369, LOC_LED,  1, 0x7F, 721, nullptr   , S_DEF_1},
  {370, LOC_LED,  1, 0x7F, 722, nullptr   , S_DEF_1},
  {371, LOC_LED,  1, 0x7F, 723, nullptr   , S_DEF_1},
  {372, LOC_LED,  1, 0x7F, 724, nullptr   , S_DEF_1},
  {373, LOC_LED,  1, 0x7F, 725, nullptr   , S_DEF_1},
  {374, LOC_LED,  1, 0x7F, 726, nullptr   , S_DEF_1},
  {375, LOC_LED,  1, 0x7F, 727, nullptr   , S_DEF_1},
  {376, LOC_LED,  1, 0x7F, 728, nullptr   , S_DEF_1},
  {377, LOC_LED,  1, 0x7F, 729, nullptr   , S_DEF_1},
  {378, LOC_LED,  1, 0x7F, 730, nullptr   , S_DEF_1},
  {379, LOC_LED,  1, 0x7F, 731, nullptr   , S_DEF_1},
  {380, LOC_LED,  1, 0x7F, 732, nullptr   , S_DEF_1},
  {381, LOC_LED,  1, 0x7F, 733, nullptr   , S_DEF_1},
  {382, LOC_LED,  1, 0x7F, 734, nullptr   , S_DEF_1},
  {383, LOC_LED,  1, 0x7F, 735, nullptr   , S_DEF_1},
  {384, LOC_LED,  1, 0x7F, 736, nullptr   , S_DEF_1},
  {385, LOC_LED,  1, 0x7F, 737, nullptr   , S_DEF_1},
  {386, LOC_LED,  1, 0x7F, 738, nullptr   , S_DEF_1},
  {387, LOC_LED,  1, 0x7F, 739, nullptr   , S_DEF_1},
  {388, LOC_LED,  1, 0x7F, 740, nullptr   , S_DEF_1},
  {389, LOC_LED,  1, 0x7F, 741, nullptr   , S_DEF_1},
  {390, LOC_LED,  1, 0x7F, 742, nullptr   , S_DEF_1},
  {391, LOC_LED,  1, 0x7F, 743, nullptr   , S_DEF_1},
  {392, LOC_LED,  1, 0x7F, 744, nullptr   , S_DEF_1},
  {393, LOC_LED,  1, 0x7F, 745, nullptr   , S_DEF_1},
  {394, LOC_LED,  1, 0x7F, 746, nullptr   , S_DEF_1},
  {395, LOC_LED,  1, 0x7F, 747, nullptr   , S_DEF_1},
  {396, LOC_LED,  1, 0x7F, 748, nullptr   , S_DEF_1},
  {400, LOC_LED,  1, 0x0F, 749, nullptr   , S_DEF_1},
  {401, LOC_LED,  1, 0x0F, 750, nullptr   , S_DEF_EMPTY},
  {402, LOC_LED,  1, 0x0F, 751, nullptr   , S_DEF_EMPTY},
  {403, LOC_LED,  1, 0x0F, 752, nullptr   , S_DEF_EMPTY},
  {404, LOC_LED,  1, 0x0F, 753, nullptr   , S_DEF_EMPTY},
  {405, LOC_LED,  1, 0x0F, 754, nullptr   , S_DEF_EMPTY},
  {406, LOC_LED,  1, 0x0F, 755, nullptr   , S_DEF_EMPTY},
  {407, LOC_LED,  1, 0x0F, 756, nullptr   , S_DEF_EMPTY},
  {408, LOC_LED,  1, 0x0F, 757, nullptr   , S_DEF_EMPTY},
  {409, LOC_LED,  1, 0x0F, 758, nullptr   , S_DEF_EMPTY},
  {410, LOC_LED,  1, 0x0F, 759, nullptr   , S_DEF_EMPTY},
  {411, LOC_LED,  1, 0x0F, 760, nullptr   , S_DEF_EMPTY},
  {412, LOC_LED,  1, 0x0F, 761, nullptr   , S_DEF_EMPTY},
  {413, LOC_LED,  1, 0x0F, 762, nullptr   , S_DEF_EMPTY},
  {414, LOC_LED,  1, 0x0F, 763, nullptr   , S_DEF_EMPTY},
  {415, LOC_LED,  1, 0x0F, 764, nullptr   , S_DEF_EMPTY},
  {416, LOC_LED,  1, 0x0F, 765, nullptr   , S_DEF_EMPTY},
  {417, LOC_LED,  1, 0x0F, 766, nullptr   , S_DEF_EMPTY},
  {418, LOC_LED,  1, 0x0F, 767, nullptr   , S_DEF_EMPTY},
  {419, LOC_LED,  1, 0x0F, 768, nullptr   , S_DEF_EMPTY},
  {420, LOC_LED,  1, 0x0F, 769, nullptr   , S_DEF_EMPTY},
  {421, LOC_LED,  1, 0x0F, 770, nullptr   , S_DEF_EMPTY},
  {422, LOC_LED,  1, 0x0F, 771, nullptr   , S_DEF_EMPTY},
  {423, LOC_LED,  1, 0x0F, 772, nullptr   , S_DEF_EMPTY},
  {424, LOC_LED,  1, 0x0F, 773, nullptr   , S_DEF_EMPTY},
  {425, LOC_LED,  1, 0x0F, 774, nullptr   , S_DEF_EMPTY},
  {426, LOC_LED,  1, 0x0F, 775, nullptr   , S_DEF_EMPTY},
  {427, LOC_LED,  1, 0x0F, 776, nullptr   , S_DEF_EMPTY},
  {428, LOC_LED,  1, 0x0F, 777, nullptr   , S_DEF_EMPTY},
  {429, LOC_LED,  1, 0x0F, 778, nullptr   , S_DEF_EMPTY},
  {430, LOC_LED,  1, 0x0F, 779, nullptr   , S_DEF_EMPTY},
  {431, LOC_LED,  1, 0x0F, 780, nullptr   , S_DEF_EMPTY},
  {432, LOC_LED,  1, 0x0F, 781, nullptr   , S_DEF_EMPTY},
  {433, LOC_LED,  1, 0x0F, 782, nullptr   , S_DEF_EMPTY},
  {434, LOC_LED,  1, 0x0F, 783, nullptr   , S_DEF_EMPTY},
  {435, LOC_LED,  1, 0x0F, 784, nullptr   , S_DEF_EMPTY},
  {436, LOC_LED,  1, 0x0F, 785, nullptr   , S_DEF_EMPTY},
  {437, LOC_LED,  1, 0x0F, 786, nullptr   , S_DEF_EMPTY},
  {438, LOC_LED,  1, 0x0F, 787, nullptr   , S_DEF_EMPTY},
  {439, LOC_LED,  1, 0x0F, 788, nullptr   , S_DEF_EMPTY},
  {440, LOC_LED,  1, 0x0F, 789, nullptr   , S_DEF_EMPTY},
  {441, LOC_LED,  1, 0x0F, 790, nullptr   , S_DEF_EMPTY},
  {442, LOC_LED,  1, 0x0F, 791, nullptr   , S_DEF_EMPTY},
  {443, LOC_LED,  1, 0x0F, 792, nullptr   , S_DEF_EMPTY},
  {444, LOC_LED,  1, 0x0F, 793, nullptr   , S_DEF_EMPTY},
  {445, LOC_LED,  1, 0x0F, 794, nullptr   , S_DEF_EMPTY},
  {446, LOC_LED,  1, 0x0F, 795, nullptr   , S_DEF_EMPTY},
  {447, LOC_LED,  1, 0x0F, 796, nullptr   , S_DEF_EMPTY},
  {451, LOC_LED,  1, 0x0F, 797, nullptr   , S_DEF_1},
  {452, LOC_LED,  1, 0x0F, 798, nullptr   , S_DEF_1},
  {453, LOC_LED,  1, 0x0F, 799, nullptr   , S_DEF_1},
  {454, LOC_LED,  1, 0x0F, 800, nullptr   , S_DEF_1},
  {455, LOC_LED,  1, 0x0F, 801, nullptr   , S_DEF_1},
  {456, LOC_LED,  1, 0x0F, 802, nullptr   , S_DEF_1},
  {457, LOC_LED,  1, 0x0F, 803, nullptr   , S_DEF_1},
  {458, LOC_LED,  1, 0x0F, 804, nullptr   , S_DEF_1},
  {459, LOC_LED,  1, 0x0F, 805, nullptr   , S_DEF_1},
  {460, LOC_LED,  1, 0x0F, 806, nullptr   , S_DEF_1},
  {461, LOC_LED,  1, 0x0F, 807, nullptr   , S_DEF_1},
  {462, LOC_LED,  1, 0x0F, 808, nullptr   , S_DEF_1},
  {463, LOC_LED,  1, 0x0F, 809, nullptr   , S_DEF_1},
  {464, LOC_LED,  1, 0x0F, 810, nullptr   , S_DEF_1},
  {465, LOC_LED,  1, 0x0F, 811, nullptr   , S_DEF_1},
  {466, LOC_LED,  1, 0x0F, 812, nullptr   , S_DEF_1},
  {467, LOC_LED,  1, 0xFF, 813, nullptr   , S16_DEF_126},
  {468, LOC_LED,  1, 0xFF, 814, nullptr   , S_DEF_1},
  {469, LOC_LED,  1, 0xFF, 815, nullptr   , S_DEF_1},
  {470, LOC_LED,  1, 0xFF, 816, nullptr   , S_DEF_1},
  {471, LOC_LED,  1, 0xFF, 817, nullptr   , S_DEF_1},
  {472, LOC_LED,  1, 0xFF, 818, nullptr   , S_DEF_1},
  {473, LOC_LED,  1, 0xFF, 819, nullptr   , S_DEF_1},
  {474, LOC_LED,  1, 0xFF, 820, nullptr   , S_DEF_1},
  {475, LOC_LED,  1, 0xFF, 821, nullptr   , S_DEF_1},
  {476, LOC_LED,  1, 0xFF, 822, nullptr   , S_DEF_1},
  {477, LOC_LED,  1, 0xFF, 823, nullptr   , S_DEF_1},
  {478, LOC_LED,  1, 0xFF, 824, nullptr   , S_DEF_1},
  {479, LOC_LED,  1, 0xFF, 825, nullptr   , S_DEF_1},
  {480, LOC_LED,  1, 0xFF, 826, nullptr   , S_DEF_1},
  {481, LOC_LED,  1, 0xFF, 827, nullptr   , S_DEF_1},
  {482, LOC_LED,  1, 0xFF, 828, nullptr   , S_DEF_1},
  {483, LOC_LED,  1, 0xFF, 829, nullptr   , S16_DEF_158},
  {484, LOC_LED,  1, 0xFF, 830, nullptr   , S16_DEF_158},
  {485, LOC_LED,  1, 0xFF, 831, nullptr   , S16_DEF_158},
  {486, LOC_LED,  1, 0xFF, 832, nullptr   , S16_DEF_158},
  {487, LOC_LED,  1, 0xFF, 833, nullptr   , S16_DEF_158},
  {488, LOC_LED,  1, 0xFF, 834, nullptr   , S16_DEF_158},
  {489, LOC_LED,  1, 0xFF, 835, nullptr   , S16_DEF_158},
  {490, LOC_LED,  1, 0xFF, 836, nullptr   , S16_DEF_158},
  {491, LOC_LED,  1, 0xFF, 837, nullptr   , S16_DEF_158},
  {492, LOC_LED,  1, 0xFF, 838, nullptr   , S16_DEF_158},
  {493, LOC_LED,  1, 0xFF, 839, nullptr   , S16_DEF_158},
  {494, LOC_LED,  1, 0xFF, 840, nullptr   , S16_DEF_158},
  {495, LOC_LED,  1, 0xFF, 841, nullptr   , S16_DEF_158},
  {496, LOC_LED,  1, 0xFF, 842, nullptr   , S16_DEF_158},
  {497, LOC_LED,  1, 0xFF, 843, nullptr   , S16_DEF_158},
  {498, LOC_LED,  1, 0xFF, 844, nullptr   , S16_DEF_158},
  {499, LOC_HEX,  1, 0x0F, 845, nullptr   , S_DEF_4},
  {500, LOC_HEX,  1, 0x0F, 846, nullptr   , S_DEF_4},
  {501, LOC_HEX,  1, 0x0F, 847, nullptr   , S_DEF_4},
  {502, LOC_HEX,  1, 0x0F, 848, nullptr   , S_DEF_4},
  {503, LOC_HEX,  1, 0x0F, 849, nullptr   , S_DEF_4},
  {504, LOC_HEX,  1, 0x0F, 850, nullptr   , S_DEF_4},
  {505, LOC_HEX,  1, 0x0F, 851, nullptr   , S_DEF_4},
  {506, LOC_HEX,  1, 0x0F, 852, nullptr   , S_DEF_4},
  {507, LOC_HEX,  1, 0x0F, 853, nullptr   , S_DEF_4},
  {508, LOC_HEX,  1, 0x0F, 854, nullptr   , S_DEF_4},
  {509, LOC_HEX,  1, 0x0F, 855, nullptr   , S_DEF_4},
  {510, LOC_HEX,  1, 0x0F, 856, nullptr   , S_DEF_4},
  {511, LOC_HEX,  1, 0x0F, 857, nullptr   , S_DEF_4},
  {512, LOC_HEX,  1, 0x0F, 858, nullptr   , S_DEF_4},
  {513, LOC_HEX,  1, 0x0F, 859, nullptr   , S_DEF_4},
  {514, LOC_HEX,  1, 0x0F, 860, nullptr   , S_DEF_4},
  {515, LOC_HEX,  1, 0x0F, 861, N16_515   , S16_DEF_5},
  {521, LOC_LED,  1, 0x3F, 862, N16_521   , S_DEF_1},
  {522, LOC_LED,  1, 0x3F, 863, N16_522   , S_DEF_EMPTY},
  {523, LOC_LED,  1, 0x3F, 864, N16_523   , S_DEF_EMPTY},
  {524, LOC_LED,  1, 0x3F, 865, N16_524   , S_DEF_EMPTY},
  {525, LOC_LED,  1, 0x3F, 866, N16_525   , S_DEF_EMPTY},
  {526, LOC_HEX,  1, 0x0F, 867, N16_526   , S16_DEF_5},
  {527, LOC_HEX,  1, 0x0F, 868, N16_527   , S16_DEF_5},
  {528, LOC_HEX,  1, 0x0F, 869, N16_528   , S16_DEF_5},
  {529, LOC_HEX,  1, 0x0F, 870, N16_529   , S16_DEF_5},
  {530, LOC_HEX,  1, 0x0F, 871, N16_530   , S16_DEF_5},
  {536, LOC_LED,  1, 0xCF, 872, N16_536   , S_DEF_EMPTY},
  {537, LOC_LED,  1, 0xCF, 873, N16_537   , S_DEF_EMPTY},
  {538, LOC_LED,  1, 0xCF, 874, N16_538   , S_DEF_EMPTY},
  {539, LOC_LED,  1, 0xCF, 875, N16_539   , S_DEF_EMPTY},
  {540, LOC_LED,  1, 0xCF, 876, N16_540   , S_DEF_EMPTY},
  {556, LOC_LED,  1, 0x1F, 877, N16_556   , S_DEF_1},
  {557, LOC_LED,  1, 0x1F, 878, N16_557   , S_DEF_EMPTY},
  {558, LOC_LED,  1, 0x1F, 879, N16_558   , S_DEF_EMPTY},
  {559, LOC_LED,  1, 0x1F, 880, N16_559   , S_DEF_EMPTY},
  {560, LOC_LED,  1, 0x1F, 881, N16_560   , S_DEF_EMPTY},
  {562, LOC_LED,  1, 0x1F, 882, N16_562   , S_DEF_EMPTY},
  {563, LOC_LED,  1, 0x1F, 883, N16_563   , S_DEF_EMPTY},
  {564, LOC_LED,  1, 0x1F, 884, N16_564   , S_DEF_EMPTY},
  {565, LOC_LED,  1, 0x1F, 885, N16_565   , S_DEF_EMPTY},
  {567, LOC_LED,  1, 0x1F, 886, N16_567   , S_DEF_EMPTY},
  {568, LOC_LED,  1, 0x1F, 887, N16_568   , S_DEF_EMPTY},
  {569, LOC_LED,  1, 0x1F, 888, N16_569   , S_DEF_EMPTY},
  {570, LOC_LED,  1, 0x1F, 889, N16_570   , S_DEF_EMPTY},
  {571, LOC_LED,  1, 0x1F, 890, N16_571   , S_DEF_EMPTY},
  {572, LOC_LED,  1, 0x1F, 891, N16_572   , S_DEF_EMPTY},
  {573, LOC_LED,  1, 0x1F, 892, N16_573   , S_DEF_EMPTY},
  {574, LOC_LED,  1, 0x1F, 893, N16_574   , S_DEF_EMPTY},
  {575, LOC_LED,  1, 0x1F, 894, N16_575   , S_DEF_EMPTY},
  {576, LOC_LED,  1, 0x1F, 895, N16_576   , S_DEF_EMPTY},
  {577, LOC_LED,  1, 0x1F, 896, N16_577   , S_DEF_EMPTY},
  {578, LOC_LED,  1, 0x1F, 897, N16_578   , S_DEF_EMPTY},
  {579, LOC_LED,  1, 0x1F, 898, N16_579   , S_DEF_EMPTY},
  {580, LOC_LED,  1, 0x1F, 899, N16_580   , S_DEF_EMPTY},
  {581, LOC_LED,  1, 0x1F, 900, N16_581   , S_DEF_EMPTY},
  {582, LOC_LED,  1, 0x1F, 901, N16_582   , S_DEF_EMPTY},
  {605, LOC_HEX,  1, 0x0F, 902, N16_605   , S_DEF_6},
  {606, LOC_HEX,  1, 0x0F, 903, N16_606   , S_DEF_EMPTY},
  {607, LOC_HEX,  1, 0x0F, 904, N16_607   , S_DEF_EMPTY},
  {608, LOC_HEX,  1, 0x0F, 905, N16_608   , S_DEF_EMPTY},
  {609, LOC_HEX,  1, 0x0F, 906, N16_609   , S_DEF_2},
  {610, LOC_HEX,  1, 0x0F, 907, N16_610   , S_DEF_EMPTY},
  {611, LOC_HEX,  1, 0x0F, 908, N16_611   , S_DEF_EMPTY},
  {612, LOC_HEX,  1, 0x0F, 909, N16_612   , S_DEF_EMPTY},
  {613, LOC_HEX,  1, 0x0F, 910, N16_613   , S_DEF_EMPTY},
  {614, LOC_HEX,  1, 0x0F, 911, N16_614   , S_DEF_EMPTY},
  {615, LOC_HEX,  1, 0x0F, 912, N16_615   , S_DEF_EMPTY},
  {616, LOC_HEX,  1, 0x0F, 913, N16_616   , S_DEF_EMPTY},
  {617, LOC_HEX,  1, 0x0F, 914, N16_617   , S_DEF_EMPTY},
  {618, LOC_HEX,  1, 0x0F, 915, N16_618   , S_DEF_EMPTY},
  {619, LOC_HEX,  1, 0x0F, 916, N16_619   , S_DEF_EMPTY},
  {620, LOC_HEX,  1, 0x0F, 917, N16_620   , S_DEF_EMPTY},
  {621, LOC_HEX,  1, 0x0F, 918, N16_621   , S_DEF_4},
  {622, LOC_HEX,  1, 0x0F, 919, N16_622   , S16_DEF_0},
  {623, LOC_HEX,  1, 0x0F, 920, N16_623   , S_DEF_EMPTY},
  {624, LOC_HEX,  1, 0x0F, 921, N16_624   , S_DEF_EMPTY},
  {625, LOC_HEX,  1, 0x0F, 922, N16_625   , S_DEF_EMPTY},
  {626, LOC_HEX,  1, 0x0F, 923, N16_626   , S_DEF_EMPTY},
  {627, LOC_HEX,  1, 0x0F, 924, N16_627   , S_DEF_EMPTY},
  {628, LOC_HEX,  1, 0x0F, 925, N16_628   , S_DEF_EMPTY},
  {651, LOC_LED,  1, 0x8F, 926, N16_651   , S_DEF_EMPTY},
  {652, LOC_LED,  1, 0x8F, 927, N16_652   , S_DEF_EMPTY},
  {653, LOC_HEX,  4, 0x0F, 928, N16_653   , S_DEF_EMPTY},
  {654, LOC_LED,  1, 0x0F, 932, N16_654   , S_DEF_1234},
  {661, LOC_LED,  1, 0xDF, 933, N16_661   , S_DEF_1},
};

static const uint16_t Z16040_LOC_COUNT = static_cast<uint16_t>(sizeof(Z16040_LOCS) / sizeof(Z16040_LOCS[0]));
static const uint16_t Z16040_BUF_SIZE  = 934;

static const uint16_t MAX_LOC_COUNT = (Z16040_LOC_COUNT > Z8020_LOC_COUNT) ? Z16040_LOC_COUNT : Z8020_LOC_COUNT;
static const uint16_t MAX_BUF_SIZE  = (Z16040_BUF_SIZE  > Z8020_BUF_SIZE)  ? Z16040_BUF_SIZE  : Z8020_BUF_SIZE;

inline uint16_t get_loc_count(PanelType pt) {
  return (pt == PANEL_16ZONE) ? Z16040_LOC_COUNT : Z8020_LOC_COUNT;
}

inline uint16_t get_buf_size(PanelType pt) {
  return (pt == PANEL_16ZONE) ? Z16040_BUF_SIZE : Z8020_BUF_SIZE;
}

inline uint16_t get_installer_addr(PanelType pt) {
  return (pt == PANEL_16ZONE) ? Z16040_INSTALLER_ADDR : Z8020_INSTALLER_ADDR;
}

inline LocDef get_loc_def_panel(PanelType pt, uint16_t idx) {
  if (pt == PANEL_8ZONE) return get_loc_def(idx);
  LocDef d{};
  const LocDef *src = &Z16040_LOCS[idx];
  d.addr       = pgm_read_word(&src->addr);
  d.type       = pgm_read_byte(&src->type);
  d.length     = pgm_read_byte(&src->length);
  d.valid_mask = pgm_read_byte(&src->valid_mask);
  d.offset     = pgm_read_word(&src->offset);
  d.name       = reinterpret_cast<const char *>(pgm_read_ptr(&src->name));
  d.def_val    = reinterpret_cast<const char *>(pgm_read_ptr(&src->def_val));
  return d;
}

inline int16_t find_loc_by_addr_panel(PanelType pt, uint16_t addr) {
  if (pt == PANEL_8ZONE) return find_loc_by_addr(addr);
  int16_t lo = 0;
  int16_t hi = static_cast<int16_t>(Z16040_LOC_COUNT) - 1;
  while (lo <= hi) {
    int16_t mid = static_cast<int16_t>((lo + hi) >> 1);
    uint16_t ma = pgm_read_word(&Z16040_LOCS[mid].addr);
    if (ma == addr) return mid;
    if (ma < addr) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

inline void format_loc_name_panel(PanelType pt, const LocDef &loc, char *out, size_t out_sz) {
  if (out_sz == 0) return;
  if (loc.name != nullptr) {
    strncpy_P(out, loc.name, out_sz - 1);
    out[out_sz - 1] = '\0';
    return;
  }
  if (pt == PANEL_16ZONE) {
    uint16_t a = loc.addr;
    if (a >= 301 && a <= 347) {
      snprintf(out, out_sz, "User %u Code", static_cast<unsigned>(a - 300));
    } else if (a == 348) {
      snprintf(out, out_sz, "User 48 Code (Temporary)");
    } else if (a >= 349 && a <= 395) {
      snprintf(out, out_sz, "User %u Options (LED 1-7)", static_cast<unsigned>(a - 348));
    } else if (a == 396) {
      snprintf(out, out_sz, "User 48 Options (Temporary)");
    } else if (a >= 400 && a <= 447) {
      snprintf(out, out_sz, "User %u Partitions (A-D)", static_cast<unsigned>(a - 399));
    } else if (a >= 451 && a <= 466) {
      snprintf(out, out_sz, "Zone %u Partitions (A-D)", static_cast<unsigned>(a - 450));
    } else if (a >= 467 && a <= 482) {
      snprintf(out, out_sz, "Zone %u Options A (LED 1-8)", static_cast<unsigned>(a - 466));
    } else if (a >= 483 && a <= 498) {
      snprintf(out, out_sz, "Zone %u Options B (LED 1-8)", static_cast<unsigned>(a - 482));
    } else if (a >= 499 && a <= 514) {
      snprintf(out, out_sz, "Zone %u Reaction Time (0-7)", static_cast<unsigned>(a - 498));
    } else {
      snprintf(out, out_sz, "Location %u", static_cast<unsigned>(a));
    }
    return;
  }
  out[0] = '\0';
}

inline char hex16_digit_to_char(uint8_t v) {
  if (v <= 9) return static_cast<char>('0' + v);
  if (v <= 15) return static_cast<char>('A' + (v - 10));
  return '_';
}

inline void format_loc_value_panel(PanelType pt, const LocDef &loc, const uint8_t *buf,
                                   char *out, size_t out_sz) {
  if (pt == PANEL_8ZONE || loc.type == LOC_LED) {
    format_loc_value(loc, buf, out, out_sz);
    return;
  }
  if (out_sz == 0) return;
  // 16-zone LOC_HEX: find last non-erased/non-unread digit
  int last_valid = -1;
  for (int i = 0; i < loc.length; i++) {
    uint8_t v = buf[loc.offset + i];
    if (v != VAL16_ERASED && v != VAL_UNREAD) {
      last_valid = i;
    }
  }
  if (last_valid < 0) {
    out[0] = '\0';
    return;
  }
  size_t pos = 0;
  for (int i = 0; i <= last_valid && pos + 1 < out_sz; i++) {
    uint8_t v = buf[loc.offset + i];
    out[pos++] = (v <= 15) ? hex16_digit_to_char(v) : '_';
  }
  out[pos] = '\0';
}

inline void format_raw_leds_panel(PanelType /*pt*/, const LocDef &loc, const uint8_t *raw_buf,
                                  bool unread, char *out, size_t out_sz) {
  if (out_sz == 0) return;
  if (unread) {
    snprintf(out, out_sz, "-");
    return;
  }
  if (loc.type == LOC_LED || loc.length == 1) {
    snprintf(out, out_sz, "0x%02x", raw_buf[loc.offset]);
    return;
  }
  uint8_t show = (loc.length <= 4) ? loc.length : 4;
  size_t pos = 0;
  for (uint8_t i = 0; i < show && pos + 6 < out_sz; i++) {
    pos += static_cast<size_t>(snprintf(out + pos, out_sz - pos, "%s0x%02x",
                                        (i > 0 ? ";" : ""), raw_buf[loc.offset + i]));
  }
  if (loc.length > 4 && pos + 4 < out_sz) {
    snprintf(out + pos, out_sz - pos, ";..");
  }
}

inline bool parse_loc_value_panel(PanelType pt, const LocDef &loc, const char *str, uint8_t *buf) {
  if (pt == PANEL_8ZONE || loc.type == LOC_LED) {
    return parse_loc_value(loc, str, buf);
  }
  // Trim leading/trailing spaces and quotes
  while (*str == ' ' || *str == '\t' || *str == '"') str++;
  size_t len = strlen(str);
  while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' || str[len - 1] == '\r' ||
                     str[len - 1] == '\n' || str[len - 1] == '"')) {
    len--;
  }

  // Initialize slice to VAL16_ERASED (0x10)
  memset(&buf[loc.offset], VAL16_ERASED, loc.length);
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
    if (c >= '0' && c <= '9') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(c - '0');
    } else if (c >= 'a' && c <= 'f') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(10 + (c - 'a'));
    } else if (c >= 'A' && c <= 'F') {
      buf[loc.offset + pos++] = static_cast<uint8_t>(10 + (c - 'A'));
    } else if (c == '_' || c == '-' || c == '.') {
      buf[loc.offset + pos++] = VAL16_ERASED;
    } else {
      return false;
    }
  }
  return true;
}

inline void load_factory_defaults_panel(PanelType pt, uint8_t *buf) {
  if (pt == PANEL_8ZONE) {
    load_factory_defaults(buf);
    return;
  }
  memset(buf, VAL16_ERASED, Z16040_BUF_SIZE);
  char def_tmp[16];
  for (uint16_t i = 0; i < Z16040_LOC_COUNT; i++) {
    LocDef loc = get_loc_def_panel(PANEL_16ZONE, i);
    strncpy_P(def_tmp, loc.def_val, sizeof(def_tmp) - 1);
    def_tmp[sizeof(def_tmp) - 1] = '\0';
    parse_loc_value_panel(PANEL_16ZONE, loc, def_tmp, buf);
  }
}

inline bool parse_csv_line_panel(PanelType pt, const char *line, uint8_t *target_buf,
                                 uint8_t *present_bitmap, bool &was_header_or_comment) {
  if (pt == PANEL_8ZONE) {
    return parse_csv_line(line, target_buf, present_bitmap, was_header_or_comment);
  }
  was_header_or_comment = false;
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0' || *line == '\r' || *line == '\n' || *line == '#') {
    was_header_or_comment = true;
    return true;
  }
  if (static_cast<uint8_t>(line[0]) == 0xEF &&
      static_cast<uint8_t>(line[1]) == 0xBB &&
      static_cast<uint8_t>(line[2]) == 0xBF) {
    line += 3;
  }
  if (!isdigit(static_cast<unsigned char>(*line))) {
    was_header_or_comment = true;
    return true;
  }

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

  uint32_t addr_u = 0;
  for (const char *a = fields[0]; *a != '\0'; a++) {
    if (*a == ' ' || *a == '\t') continue;
    if (!isdigit(static_cast<unsigned char>(*a))) return false;
    addr_u = addr_u * 10 + static_cast<uint32_t>(*a - '0');
  }
  if (addr_u > 999) return false;

  int16_t idx = find_loc_by_addr_panel(PANEL_16ZONE, static_cast<uint16_t>(addr_u));
  if (idx < 0) {
    was_header_or_comment = true;
    return true;
  }

  const char *val_str = (nf >= 5) ? fields[4] : ((nf >= 3) ? fields[2] : fields[1]);
  LocDef loc = get_loc_def_panel(PANEL_16ZONE, static_cast<uint16_t>(idx));
  if (!parse_loc_value_panel(PANEL_16ZONE, loc, val_str, target_buf)) {
    return false;
  }
  if (present_bitmap != nullptr) {
    present_bitmap[idx >> 3] |= static_cast<uint8_t>(1U << (idx & 7));
  }
  return true;
}

}  // namespace micron8z
