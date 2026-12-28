/*
 * Micron MX-900 Standalone Panel Emulator & Protocol Tester
 * Target: Wemos D1 Mini (ESP8266 / ESP8285, 1 MB Flash, 80 MHz)
 *
 * Drives a disconnected Micron MX-900 (or MX-1610 / MX-800 / MX-600) keypad on
 * the bench using hardware Timer1 (FRC1) in both:
 *   - 24-bit (8-zone Z8020C) mode: 1 keypad RX byte + 16 panel status bits
 *   - 40-bit (16-zone Z16040C) mode: 1 keypad RX byte + 32 panel status bits
 *     with 4-subframe (byte[2] & 0xC0: 10 -> 01 -> 11 -> 00) support
 *
 * Zero external libraries required (uses built-in ESP8266WiFi + ESP8266WebServer).
 * See README.md and schematic.svg in this folder for wiring & Debian Linux build steps.
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "bus_engine.h"

using namespace micron_tester;

static const char *const MX900_TESTER_VERSION = "0.5.0";

// ============================================================================
// USER CONFIGURATION
// ============================================================================

// Copy wifi_secrets.h.example -> wifi_secrets.h (git-ignored) to configure home Wi-Fi
// without modifying tracked files. Leave WIFI_STA_SSID empty to always start AP mode.
#if defined(__has_include)
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#endif
#endif

#ifndef WIFI_STA_SSID
#define WIFI_STA_SSID ""
#endif
#ifndef WIFI_STA_PASS
#define WIFI_STA_PASS ""
#endif
#ifndef WIFI_AP_SSID
#define WIFI_AP_SSID  "Micron-MX900-Tester"
#endif
#ifndef WIFI_AP_PASS
#define WIFI_AP_PASS  "micron1234"
#endif

// RX hardware default (also toggleable live in the Web UI and Serial console):
//   false = Option A (Active inverting RX via Q3 BC182 transistor)
//   true  = Option B (Passive 2-resistor voltage divider on D2)
static constexpr bool DEFAULT_DATA_IN_INVERTED = false;

// Wemos D1 Mini GPIOs (all safe non-boot-strapping pins)
static constexpr uint8_t PIN_CLK_OUT  = 5;   // D1 (GPIO5)  -> Q1 BC182 base via R1 (2.2k)
static constexpr uint8_t PIN_DATA_IN  = 4;   // D2 (GPIO4)  <- Q3 collector (Opt A) or divider (Opt B)
static constexpr uint8_t PIN_DATA_OUT = 14;  // D5 (GPIO14) -> Q2 BC182 base via R4 (2.2k)

// ============================================================================
// GLOBAL STATE & TIMER1 HARDWARE ENGINE
// ============================================================================

static BusEngine g_engine;
static ESP8266WebServer g_server(80);

// Keypad event history maintained in main loop for Web UI
struct UiKeyEntry {
  uint8_t code;
  uint8_t code_rise;
  uint8_t ext_fall;
  uint8_t ext_rise;
  uint8_t sf_idx;
  uint8_t sf_tag;
  uint8_t bits;
  uint32_t frame;
  uint32_t delta;
  uint32_t ms;
};
static constexpr uint8_t UI_LOG_SIZE = 20;
static UiKeyEntry g_ui_log[UI_LOG_SIZE];
static uint8_t g_ui_log_count = 0;
static bool g_has_last_rx_frame = false;
static uint32_t g_last_rx_frame = 0;

// Serial console line buffer
static char g_serial_buf[96];
static uint8_t g_serial_len = 0;

// Fast IRAM GPIO helpers (ESP8266 GPIO0..15)
static inline void IRAM_ATTR gpio_fast_write(uint8_t pin, bool high) {
  if (high) {
    GPOS = (1UL << pin);
  } else {
    GPOC = (1UL << pin);
  }
}

static inline bool IRAM_ATTR gpio_fast_read(uint8_t pin) {
  return ((GPI >> pin) & 1UL) != 0;
}

static void IRAM_ATTR bus_timer_isr() {
  const bool clk_inv = g_engine.cfg.clk_out_inv;
  const bool do_inv  = g_engine.cfg.data_out_inv;
  const bool di_inv  = g_engine.cfg.data_in_inv;

  BusStepResult res = g_engine.step(
      [clk_inv](bool pull_low) IRAM_ATTR {
        gpio_fast_write(PIN_CLK_OUT, pull_low ^ clk_inv);
      },
      [do_inv](bool bit_one) IRAM_ATTR {
        gpio_fast_write(PIN_DATA_OUT, bit_one ^ do_inv);
      },
      [di_inv]() IRAM_ATTR -> bool {
        return gpio_fast_read(PIN_DATA_IN) ^ di_inv;
      });

  // TIM_DIV16 at 80 MHz = 5 ticks per microsecond (max 23-bit = 8,388,607 ticks)
  uint32_t ticks = res.next_delay_us * 5UL;
  if (ticks < 250UL) ticks = 250UL;
  if (ticks > 8000000UL) ticks = 8000000UL;
  timer1_write(ticks);
}

// ============================================================================
// EMBEDDED WEB UI (PROGMEM — ZERO EXTERNAL DEPENDENCIES)
// ============================================================================

static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Micron MX-900 Panel Emulator</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--bd:#334155;--tx:#f1f5f9;--mut:#94a3b8;--acc:#38bdf8;--on:#22c55e;--blk:#f59e0b;--err:#ef4444}
*{box-sizing:border-box;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
body{margin:0;background:var(--bg);color:var(--tx);padding:12px;max-width:1060px;margin-inline:auto}
h1{font-size:1.25rem;margin:0 0 8px;display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:8px}
.badge{font-size:.78rem;padding:3px 9px;border-radius:99px;background:#1e3a5f;color:var(--acc);border:1px solid #0284c7}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:12px;margin-bottom:12px}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.sp{justify-content:space-between}
button{background:#334155;color:var(--tx);border:1px solid #475569;border-radius:7px;padding:7px 11px;cursor:pointer;font-size:.84rem;font-weight:600;touch-action:manipulation}
button:hover{filter:brightness(1.15)}
button.sm{padding:4px 8px;font-size:.76rem}
button.act{background:#0284c7;border-color:#38bdf8}
button.ok{background:#15803d;border-color:#22c55e}
button.warn{background:#b45309;border-color:#f59e0b}
button.danger{background:#991b1b;border-color:#ef4444}
input,select{background:#0f172a;color:var(--tx);border:1px solid #475569;border-radius:6px;padding:6px 8px;font-size:.84rem}
input.hex{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;width:112px}
.byte-grp{margin-top:10px}
.byte-hdr{font-size:.8rem;color:var(--mut);margin-bottom:5px;display:flex;justify-content:space-between;flex-wrap:wrap;gap:6px}
.bits{display:grid;grid-template-columns:repeat(8,1fr);gap:5px}
@media(max-width:680px){.bits{grid-template-columns:repeat(4,1fr)}}
.bit{display:flex;flex-direction:column;align-items:center;justify-content:center;padding:5px 4px;border-radius:7px;border:1px solid #475569;background:#0f172a;cursor:pointer;user-select:none;min-height:66px;text-align:center;touch-action:manipulation;transition:background .08s,border-color .08s}
.bit:hover:not(.locked){border-color:var(--acc)}
.bit:active:not(.locked){transform:scale(.97)}
.bit .bn{font-size:.66rem;color:var(--mut);font-family:monospace}
.bit .bl{font-size:.76rem;font-weight:700;margin-top:2px;line-height:1.15}
.bit .bs{font-size:.64rem;margin-top:2px;opacity:.9;font-weight:600}
.bit.st1{background:#14532d;border-color:var(--on);color:#dcfce7}
.bit.st2{background:#78350f;border-color:var(--blk);color:#fef3c7}
.bit.st3{background:#1e3a5f;border-color:#38bdf8;color:#e0f2fe}
.bit.locked{opacity:.42;border-style:dashed;cursor:not-allowed}
.sfdots{display:flex;gap:3px;margin-top:4px}
.sfd{width:15px;height:14px;border-radius:3px;font:700 9px/14px monospace;text-align:center;background:#1e293b;color:#64748b;border:1px solid #334155}
.sfd.on{background:#16a34a;border-color:#4ade80;color:#fff}
.sfd.blk{background:#d97706;border-color:#fbbf24;color:#fff}
.sfd.sel{outline:1px solid #38bdf8}
.sfgrid{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:8px}
@media(max-width:740px){.sfgrid{grid-template-columns:repeat(2,1fr)}}
.sfcard{background:#0f172a;border:1.5px solid #334155;border-radius:8px;padding:7px 8px;display:flex;flex-direction:column;gap:4px;cursor:pointer;user-select:none}
.sfcard.sel{border-color:#38bdf8;background:#0c243a}
.sfcard .sft{display:flex;align-items:center;justify-content:space-between;gap:4px;font-size:.78rem;font-weight:700}
.sfcard .sfh{font:11.5px monospace;color:var(--mut)}
.rx-box{display:flex;flex-wrap:wrap;gap:14px;align-items:center}
.rx-big{font-family:monospace;font-size:1.35rem;font-weight:700;color:var(--acc);background:#0f172a;padding:6px 12px;border-radius:8px;border:1px solid var(--bd);min-width:190px;text-align:center}
.log{font-family:monospace;font-size:.78rem;color:#cbd5e1;max-height:136px;overflow-y:auto;background:#0f172a;padding:6px 8px;border-radius:6px;border:1px solid var(--bd);flex:1;min-width:240px;line-height:1.4}
.rx-sf-hits{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px;font-family:monospace;font-size:.78rem}
.rx-sf-pill{background:#0f172a;border:1px solid var(--bd);border-radius:6px;padding:3px 8px;color:var(--mut)}
.rx-sf-pill.hit{border-color:var(--acc);color:#e2e8f0;background:#16263a}
.mut{color:var(--mut);font-size:.8rem}
details summary{cursor:pointer;font-weight:600;color:var(--acc);font-size:.9rem}
.grid2{display:grid;grid-template-columns:repeat(auto-fit,minmax(165px,1fr));gap:8px;margin-top:10px}
label.fld{display:flex;flex-direction:column;gap:3px;font-size:.78rem;color:var(--mut)}
</style>
</head>
<body>
<h1>
  <span>Micron MX-900 Panel Emulator</span>
  <span class="badge" id="hdrStat">Connecting...</span>
</h1>

<div class="card">
  <div class="row sp">
    <div class="row">
      <button id="m24" onclick="setMode(24)">24-bit (8-Zone Z8020C)</button>
      <button id="m40" onclick="setMode(40)">40-bit (16-Zone Z16040C)</button>
    </div>
    <div class="row">
      <button id="txBtn" onclick="toggleTx()">TX: ON</button>
      <span class="mut" id="frmCnt">Frames: 0</span>
    </div>
  </div>
</div>

<div class="card">
  <div class="row sp" style="margin-bottom:8px">
    <strong>Keypad RX Monitor (C0–C7 + 40b C8–C11)</strong>
    <div class="row">
      <button id="rxTraceBtn" onclick="toggleRxTrace()" title="Log every non-zero RX frame (All) vs deduplicate consecutive identical bytes">Trace: All Frames</button>
      <button id="rxQ3" onclick="setRxHw(false)" title="Option A: Q3 BC182 inverting RX">RX: Q3 BC182</button>
      <button id="rxDiv" onclick="setRxHw(true)" title="Option B: Passive 2-resistor divider">RX: Divider</button>
      <button onclick="clearRx()">Clear</button>
    </div>
  </div>
  <div class="rx-box">
    <div class="rx-big" id="rxBig">0x00 (None)</div>
    <div class="log" id="rxLog">Press any key on MX-900...</div>
  </div>
  <div class="rx-sf-hits" id="rxSfHits" style="display:none">
    <span class="rx-sf-pill" id="rxh0">SF0 B(0x80): 0</span>
    <span class="rx-sf-pill" id="rxh1">SF1 C(0x40): 0</span>
    <span class="rx-sf-pill" id="rxh2">SF2 D(0xC0): 0</span>
    <span class="rx-sf-pill" id="rxh3">SF3 A(0x00): 0</span>
  </div>
</div>

<div class="card">
  <div class="row sp">
    <strong>Panel Status Bits <span class="mut">(Click bit: OFF &rarr; ON &rarr; BLINK)</span></strong>
    <div class="row">
      <input id="hexSolid" class="hex" placeholder="Solid hex">
      <input id="hexBlink" class="hex" placeholder="Blink hex">
      <button class="sm" onclick="applyHex()">Apply Hex</button>
      <button class="sm" onclick="clearSelected()">Clear Sel</button>
      <button class="sm" id="btnClrAll" onclick="clearAll()">Clear All 4</button>
      <button class="sm" onclick="allOn()">All ON</button>
    </div>
  </div>

  <div id="sfBar" style="display:none;margin-top:10px;padding-top:8px;border-top:1px solid var(--bd)">
    <div class="row sp">
      <div class="row">
        <span class="mut">40-bit Subframe Mode:</span>
        <button class="sm" id="sfm1" onclick="setSfMode(1)">Auto 4-SF (Per-Subframe)</button>
        <button class="sm" id="sfm2" onclick="setSfMode(2)">Manual Raw 32b</button>
      </div>
      <div class="row" id="sfQuick">
        <button class="sm" onclick="selectSfs([0,1,2,3])">All 4</button>
        <button class="sm" onclick="selectSfs([0])">Only SF0</button>
        <button class="sm" onclick="selectSfs([1])">Only SF1</button>
        <button class="sm" onclick="selectSfs([2])">Only SF2</button>
        <button class="sm" onclick="selectSfs([3])">Only SF3</button>
        <button class="sm" onclick="copyToAll()" title="Copy first selected subframe to all 4 subframes">Copy &rarr; All 4</button>
      </div>
    </div>
    <div class="sfgrid" id="sfCards">
      <div class="sfcard sel" id="sfc0" onclick="toggleSfSel(0,event)">
        <div class="sft"><span><input type="checkbox" id="sfck0" checked onclick="event.stopPropagation();toggleSfSel(0)"> SF0: 10 (0x80) Part B</span><button class="sm" onclick="event.stopPropagation();selectSfs([0])">Solo</button></div>
        <div class="sfh" id="sfh0">S:00200000 B:00000000</div>
      </div>
      <div class="sfcard sel" id="sfc1" onclick="toggleSfSel(1,event)">
        <div class="sft"><span><input type="checkbox" id="sfck1" checked onclick="event.stopPropagation();toggleSfSel(1)"> SF1: 01 (0x40) Part C</span><button class="sm" onclick="event.stopPropagation();selectSfs([1])">Solo</button></div>
        <div class="sfh" id="sfh1">S:00200000 B:00000000</div>
      </div>
      <div class="sfcard sel" id="sfc2" onclick="toggleSfSel(2,event)">
        <div class="sft"><span><input type="checkbox" id="sfck2" checked onclick="event.stopPropagation();toggleSfSel(2)"> SF2: 11 (0xC0) Part D</span><button class="sm" onclick="event.stopPropagation();selectSfs([2])">Solo</button></div>
        <div class="sfh" id="sfh2">S:00200000 B:00000000</div>
      </div>
      <div class="sfcard sel" id="sfc3" onclick="toggleSfSel(3,event)">
        <div class="sft"><span><input type="checkbox" id="sfck3" checked onclick="event.stopPropagation();toggleSfSel(3)"> SF3: 00 (0x00) Part A</span><button class="sm" onclick="event.stopPropagation();selectSfs([3])">Solo</button></div>
        <div class="sfh" id="sfh3">S:00200000 B:00000000</div>
      </div>
    </div>
    <div class="mut" style="margin-top:6px" id="sfHint">Checked subframes receive bit clicks, Hex Apply, Clear &amp; Bit-Walker. Mini <b>0 1 2 3</b> dots on each bit show state per subframe.</div>
  </div>

  <div id="bitGrid"></div>
</div>

<div class="card">
  <div class="row sp">
    <strong>Bit-Walker (1-Bit Reverse-Engineering Stepper)</strong>
    <span class="mut" id="walkInfo">Idle</span>
  </div>
  <div class="row" style="margin-top:8px">
    <button onclick="walkStep(-1)">&larr; Prev Bit</button>
    <button onclick="walkStep(1)">Next Bit &rarr;</button>
    <button id="walkBtn" onclick="toggleWalk()">Auto-Walk (2s)</button>
    <label class="row mut" style="gap:4px">
      <input type="checkbox" id="keepBase" checked>
      Keep Base Hex:
      <input id="baseHex" class="hex" value="00200000" style="width:96px">
    </label>
  </div>
</div>

<div class="card">
  <strong style="display:block;margin-bottom:8px">Real Capture &amp; Test Presets</strong>
  <div class="row" id="presetBar"></div>
</div>

<div class="card">
  <details>
    <summary>Timing &amp; Hardware Polarity Settings</summary>
    <div class="grid2">
      <label class="fld">CLK Low (&mu;s)<input id="tLow" type="number" min="50" max="2000"></label>
      <label class="fld">CLK High (&mu;s)<input id="tHigh" type="number" min="50" max="2000"></label>
      <label class="fld">Frame Gap (&mu;s)<input id="tGap" type="number" min="1000" max="60000"></label>
      <label class="fld">Blink Half-Cycles<input id="tBlk" type="number" min="1" max="50"></label>
      <label class="fld">CLK_OUT Invert<select id="tClkInv"><option value="0">OFF (BC182 Q1)</option><option value="1">ON</option></select></label>
      <label class="fld">DATA_OUT Invert<select id="tDoInv"><option value="0">OFF (BC182 Q2)</option><option value="1">ON</option></select></label>
      <label class="fld">DATA_IN Invert<select id="tDiInv"><option value="0">OFF (Opt A: Q3)</option><option value="1">ON (Opt B: Divider)</option></select></label>
    </div>
    <div class="row" style="margin-top:10px">
      <button class="act" onclick="applyTiming()">Save Timing</button>
      <button onclick="resetTiming()">Reset Mode Defaults</button>
    </div>
  </details>
</div>

<script>
const L24 = [
  {name:'Byte 1 (bits 15..8)', shift:8, labels:['Beep B','Zone B','M (Mains)','Battery/AC','0x0800?','Night Arm','Zone 8','Zone 7']},
  {name:'Byte 2 (bits 7..0)',  shift:0, labels:['Beep A','Zone A','Zone 6','Zone 5','Zone 4','Zone 3','Zone 2','Zone 1']}
];
const L40 = [
  {name:'Byte 1 (bits 31..24 — Keypad DIP4..1 RX + Partition Beeps)', shift:24, labels:['DIP4 (Part D)','DIP3 (Part C)','DIP2 (Part B)','DIP1 (Part A)','Beep D','Beep C','Beep B','Beep A']},
  {name:'Byte 2 (bits 23..16 — Subframe + Icons)',         shift:16, labels:['SF1 (0x80)','SF0 (0x40)','AC / Bat','Bell/Alarm','Fault !','Arm/Lock','B2.1 (?)','Night/Moon']},
  {name:'Byte 3 (bits 15..8 — Zones 1..8 MSB-first)',      shift:8,  labels:['Zone 1','Zone 2','Zone 3','Zone 4','Zone 5','Zone 6','Zone 7','Zone 8']},
  {name:'Byte 4 (bits 7..0 — Zones 9..16 MSB-first)',      shift:0,  labels:['Zone 9','Zone 10','Zone 11','Zone 12','Zone 13','Zone 14','Zone 15','Zone 16']}
];

let st = null;
let selSf = [true, true, true, true];
let builtMode = -1;
let walkIdx = -1;
let walkTimer = null;
let timingLoaded = false;

// Serialized HTTP queue — prevents poll() and rapid clicks from ever colliding or dropping clicks
let cfgInFlight = false;
let pendingCfg = null;
let pollInFlight = false;
let pollTimer = null;
let localRev = 0;

function hexPad(v, n){ return ((v>>>0).toString(16).toUpperCase()).padStart(n,'0'); }
function activeSfs(){
  if(!st || st.bits!==40 || st.sf_mode===2) return [0];
  const out = [];
  for(let i=0;i<4;i++) if(selSf[i]) out.push(i);
  return out.length ? out : [0];
}

function schedulePoll(ms){
  if(pollTimer) clearTimeout(pollTimer);
  pollTimer = setTimeout(()=>poll(false), ms);
}

function postCfg(obj){
  localRev++;
  if(!pendingCfg) pendingCfg = Object.assign({}, obj);
  else Object.assign(pendingCfg, obj);
  if(!cfgInFlight) flushCfg();
}

async function flushCfg(){
  if(cfgInFlight || !pendingCfg) return;
  cfgInFlight = true;
  if(pollTimer){ clearTimeout(pollTimer); pollTimer = null; }
  try{
    while(pendingCfg){
      const batch = pendingCfg;
      pendingCfg = null;
      const revBefore = localRev;
      const body = new URLSearchParams(batch).toString();
      const r = await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
      const srv = await r.json();
      // Only overwrite local state if no newer optimistic click arrived while this POST was in flight
      if(!pendingCfg && revBefore === localRev){
        st = srv;
        render(true);
      }
    }
  }catch(e){
    document.getElementById('hdrStat').textContent='Offline';
  }finally{
    cfgInFlight = false;
    schedulePoll(650);
  }
}

async function poll(force){
  if(cfgInFlight || pendingCfg || pollInFlight){
    schedulePoll(400);
    return;
  }
  pollInFlight = true;
  const revBefore = localRev;
  try{
    const r = await fetch('/api/state');
    const srv = await r.json();
    if(!cfgInFlight && !pendingCfg && revBefore === localRev){
      st = srv;
      render(force);
    }
  }catch(e){
    document.getElementById('hdrStat').textContent='Offline';
  }finally{
    pollInFlight = false;
    schedulePoll(650);
  }
}

// Build bit-grid DOM ONCE per mode (24 vs 40) so clicks are NEVER lost to innerHTML rebuilds!
function ensureBitGrid(is40){
  const mode = is40 ? 40 : 24;
  if(builtMode === mode) return;
  builtMode = mode;
  const defs = is40 ? L40 : L24;
  let html = '';
  for(let gi=0; gi<defs.length; gi++){
    const g = defs[gi];
    html += '<div class="byte-grp"><div class="byte-hdr"><span>'+g.name+'</span><span id="bh_'+gi+'"></span></div><div class="bits">';
    for(let k=0;k<8;k++){
      const bitPos = g.shift + (7-k);
      html += '<div class="bit" id="bt_'+bitPos+'" onclick="toggleBit('+bitPos+')">'
            + '<div class="bn">b'+bitPos+' (0x'+hexPad(1<<(7-k),2)+')</div>'
            + '<div class="bl">'+g.labels[k]+'</div>'
            + '<div class="bs" id="bs_'+bitPos+'">OFF</div>';
      if(is40){
        html += '<div class="sfdots" id="sfd_'+bitPos+'">'
              + '<span class="sfd" id="d_'+bitPos+'_0">0</span>'
              + '<span class="sfd" id="d_'+bitPos+'_1">1</span>'
              + '<span class="sfd" id="d_'+bitPos+'_2">2</span>'
              + '<span class="sfd" id="d_'+bitPos+'_3">3</span>'
              + '</div>';
      }
      html += '</div>';
    }
    html += '</div></div>';
  }
  document.getElementById('bitGrid').innerHTML = html;
}

function render(force){
  if(!st) return;
  const is40 = st.bits===40;
  // Treat legacy sf_mode=0 (mirror) cleanly as 4-SF on UI display
  const sfMode = st.sf_mode;
  const isManual = is40 && sfMode===2;

  document.getElementById('hdrStat').textContent = (is40?'40-bit 16-Zone':'24-bit 8-Zone') + (st.tx?' • TX':' • PAUSED');
  document.getElementById('m24').className = !is40?'act':'';
  document.getElementById('m40').className = is40?'act':'';
  const txb = document.getElementById('txBtn');
  txb.textContent = st.tx ? 'TX: ON' : 'TX: PAUSED';
  txb.className = st.tx ? 'ok' : 'danger';
  document.getElementById('frmCnt').textContent = 'Frames: ' + st.frames;

  const trb = document.getElementById('rxTraceBtn');
  trb.textContent = st.rx_raw_trace ? 'Trace: All Frames' : 'Trace: Dedupe';
  trb.className = st.rx_raw_trace ? 'act' : '';
  document.getElementById('rxQ3').className = !st.di_inv ? 'act' : '';
  document.getElementById('rxDiv').className = st.di_inv ? 'act' : '';
  const extBadge = (is40 && st.rx_ext !== undefined) ? (' | C8..11=0x' + hexPad(st.rx_ext,1)) : '';
  document.getElementById('rxBig').textContent = '0x' + hexPad(st.rx_key,2) + ' (' + st.rx_label + ')' + extBadge;
  const sfNames = ['SF0:B','SF1:C','SF2:D','SF3:A'];
  const sfLbls  = ['SF0 B(0x80)','SF1 C(0x40)','SF2 D(0xC0)','SF3 A(0x00)'];
  const lg = st.rx_log || [];
  document.getElementById('rxLog').innerHTML = lg.length
    ? lg.map(e=>{
        const dStr = e.d ? ('+'+e.d) : '--';
        const sfStr = (e.b===40 && e.s<4) ? (sfNames[e.s]+'(0x'+hexPad(e.t,2)+')') : '24b';
        const extStr = (e.b===40) ? (' | C8..11 fall=0x'+hexPad(e.ef||0,1)+' rise=0x'+hexPad(e.er||0,1)) : '';
        return 'F#'+e.f+' ('+dStr+') '+sfStr+' &rarr; fall=0x'+hexPad(e.c,2)+' ['+e.l+'] rise=0x'+hexPad(e.r||0,2)+extStr;
      }).reverse().join('<br>')
    : 'Raw current byte: 0x'+hexPad(st.rx_raw,2)+' — press a key on MX-900';
  const hitsEl = document.getElementById('rxSfHits');
  hitsEl.style.display = is40 ? 'flex' : 'none';
  if(is40 && st.rx_sf_hits){
    for(let i=0;i<4;i++){
      const p = document.getElementById('rxh'+i);
      const v = st.rx_sf_hits[i] || 0;
      p.textContent = sfLbls[i] + ': ' + v;
      p.className = 'rx-sf-pill' + (v > 0 ? ' hit' : '');
    }
  }

  document.getElementById('sfBar').style.display = is40 ? 'block' : 'none';
  document.getElementById('btnClrAll').style.display = (is40 && !isManual) ? '' : 'none';
  document.getElementById('sfm1').className = 'sm' + (!isManual ? ' act' : '');
  document.getElementById('sfm2').className = 'sm' + (isManual ? ' act' : '');
  document.getElementById('sfCards').style.display = (is40 && !isManual) ? 'grid' : 'none';
  document.getElementById('sfQuick').style.display = (is40 && !isManual) ? 'flex' : 'none';
  document.getElementById('sfHint').style.display = (is40 && !isManual) ? 'block' : 'none';

  const sArr = [0,1,2,3].map(i=>parseInt(st.solid[sfMode===0?0:i],16)>>>0);
  const bArr = [0,1,2,3].map(i=>parseInt(st.blink[sfMode===0?0:i],16)>>>0);

  if(is40 && !isManual){
    for(let i=0;i<4;i++){
      document.getElementById('sfc'+i).className = 'sfcard' + (selSf[i] ? ' sel' : '');
      document.getElementById('sfck'+i).checked = selSf[i];
      document.getElementById('sfh'+i).textContent = 'S:'+hexPad(sArr[i],8)+' B:'+hexPad(bArr[i],8);
    }
  }

  const sfs = activeSfs();
  const refSf = sfs[0];
  const digits = is40 ? 8 : 4;
  if(force || document.activeElement.id!=='hexSolid') document.getElementById('hexSolid').value = hexPad(sArr[refSf],digits);
  if(force || document.activeElement.id!=='hexBlink') document.getElementById('hexBlink').value = hexPad(bArr[refSf],digits);

  ensureBitGrid(is40);

  const defs = is40 ? L40 : L24;
  for(let gi=0; gi<defs.length; gi++){
    const g = defs[gi];
    const bSolid = (sArr[refSf] >>> g.shift) & 0xFF;
    const bBlink = (bArr[refSf] >>> g.shift) & 0xFF;
    const hdrPrefix = (is40 && !isManual) ? ('SF'+refSf+' ') : '';
    document.getElementById('bh_'+gi).textContent = hdrPrefix+'Solid: 0x'+hexPad(bSolid,2)+' | Blink: 0x'+hexPad(bBlink,2);

    for(let k=0;k<8;k++){
      const bitPos = g.shift + (7-k);
      const mask = (1 << bitPos) >>> 0;
      const locked = is40 && !isManual && (bitPos===23 || bitPos===22);

      // Compute aggregate state across selected subframes
      let nOn = 0, nBlk = 0;
      for(const si of sfs){
        if((bArr[si] & mask) !== 0) nBlk++;
        else if((sArr[si] & mask) !== 0) nOn++;
      }
      let cls = 'bit';
      let stTxt = 'OFF';
      if(locked){
        cls += ' locked';
        stTxt = 'AUTO SF';
      } else if(nBlk === sfs.length){
        cls += ' st2';
        stTxt = 'BLINK';
      } else if(nOn === sfs.length){
        cls += ' st1';
        stTxt = 'ON';
      } else if(nOn > 0 || nBlk > 0){
        cls += ' st3';
        stTxt = 'MIXED';
      }

      const tile = document.getElementById('bt_'+bitPos);
      if(tile.className !== cls) tile.className = cls;
      const bs = document.getElementById('bs_'+bitPos);
      if(bs.textContent !== stTxt) bs.textContent = stTxt;

      if(is40){
        const dots = document.getElementById('sfd_'+bitPos);
        dots.style.display = isManual ? 'none' : 'flex';
        if(!isManual){
          for(let i=0;i<4;i++){
            const dEl = document.getElementById('d_'+bitPos+'_'+i);
            const isB = (bArr[i] & mask) !== 0;
            const isS = !isB && ((sArr[i] & mask) !== 0);
            const dc = 'sfd' + (isB ? ' blk' : (isS ? ' on' : '')) + (selSf[i] ? ' sel' : '');
            if(dEl.className !== dc) dEl.className = dc;
          }
        }
      }
    }
  }

  renderPresets(is40);

  if(!timingLoaded || force){
    document.getElementById('tLow').value = st.low_us;
    document.getElementById('tHigh').value = st.high_us;
    document.getElementById('tGap').value = st.gap_us;
    document.getElementById('tBlk').value = st.blink_half;
    document.getElementById('tClkInv').value = st.clk_inv?1:0;
    document.getElementById('tDoInv').value = st.do_inv?1:0;
    document.getElementById('tDiInv').value = st.di_inv?1:0;
    if(!timingLoaded) document.getElementById('baseHex').value = is40 ? '00200000' : '2000';
    timingLoaded = true;
  }
}

function renderPresets(is40){
  const el = document.getElementById('presetBar');
  if(el.dataset.mode === String(is40)) return;
  el.dataset.mode = String(is40);
  const list = is40 ? [
    ['Standby (.lac)',       ()=>postCfg({bits:40,sf_mode:1,s0:'00200000',s1:'00200000',s2:'00200000',s3:'00200000',b0:'0',b1:'0',b2:'0',b3:'0'})],
    ['Standby Z5+Z15 (.lac)',()=>postCfg({bits:40,sf_mode:1,s0:'00200000',s1:'00200000',s2:'00200000',s3:'00200802',b0:'0',b1:'0',b2:'0',b3:'0'})],
    ['Armed Part A Only',    ()=>postCfg({bits:40,sf_mode:1,s0:'00200000',s1:'00200000',s2:'00200000',s3:'00240000',b0:'0',b1:'0',b2:'0',b3:'0'})],
    ['Armed A+B+C+D',        ()=>postCfg({bits:40,sf_mode:1,s0:'00240000',s1:'00240000',s2:'00240000',s3:'00240000',b0:'0',b1:'0',b2:'0',b3:'0'})],
    ['Night Armed (Moon)',   ()=>postCfg({bits:40,sf_mode:1,s0:'00210000',s1:'00210000',s2:'00210000',s3:'00250000',b0:'0',b1:'0',b2:'0',b3:'0'})],
    ['Alarm Bell (b20)',     ()=>postCfg({bits:40,sf_mode:1,s0:'00300000',s1:'00300000',s2:'00300000',s3:'00340800',b0:'0',b1:'0',b2:'0',b3:'00000800'})],
    ['Alarming 4-SF (.lac)', ()=>postCfg({bits:40,sf_mode:1,s0:'0824F000',s1:'082401E0',s2:'0824001C',s3:'08240E03',b0:'07000000',b1:'07000000',b2:'07000000',b3:'07000000'})],
    ['All 16 Zones ON',      ()=>postCfg({bits:40,sf_mode:1,s0:'0020FFFF',s1:'0020FFFF',s2:'0020FFFF',s3:'0020FFFF',b0:'0',b1:'0',b2:'0',b3:'0'})]
  ] : [
    ['Standby (Mains M)',    ()=>postCfg({bits:24,s0:'2000',b0:'0000'})],
    ['Armed A + B',          ()=>postCfg({bits:24,s0:'6040',b0:'0000'})],
    ['Night Armed',          ()=>postCfg({bits:24,s0:'2400',b0:'0000'})],
    ['All Zones 1–8 ON',     ()=>postCfg({bits:24,s0:'233F',b0:'0000'})],
    ['Zones 1–8 Blink',      ()=>postCfg({bits:24,s0:'2000',b0:'033F'})],
    ['Battery + Beep 3',     ()=>postCfg({bits:24,s0:'3080',b0:'0000'})]
  ];
  el.innerHTML = '';
  for(const [lbl,fn] of list){
    const b = document.createElement('button');
    b.className = 'sm';
    b.textContent = lbl;
    b.onclick = fn;
    el.appendChild(b);
  }
}

function selectSfs(arr){
  selSf = [false,false,false,false];
  for(const i of arr) selSf[i] = true;
  render(true);
}
function toggleSfSel(i, ev){
  if(ev && ev.target && ev.target.tagName === 'BUTTON') return;
  const next = !selSf[i];
  // Prevent deselecting the last remaining subframe
  const cnt = selSf.filter(Boolean).length;
  if(!next && cnt <= 1){ render(true); return; }
  selSf[i] = next;
  render(true);
}
function copyToAll(){
  if(!st) return;
  const src = activeSfs()[0];
  const s = st.solid[src], b = st.blink[src];
  for(let i=0;i<4;i++){ st.solid[i]=s; st.blink[i]=b; }
  st.sf_mode = 1;
  render(true);
  postCfg({sf_mode:1,s0:s,s1:s,s2:s,s3:s,b0:b,b1:b,b2:b,b3:b});
}

function setMode(bits){
  stopWalk();
  document.getElementById('baseHex').value = (bits===40)?'00200000':'2000';
  const gap = (bits===40)?4460:20000;
  const bh = (bits===40)?4:2;
  postCfg({bits, sf_mode:1, gap_us: gap, blink_half: bh});
}
function toggleTx(){ if(!st) return; st.tx = st.tx?0:1; render(false); postCfg({tx: st.tx}); }
function toggleRxTrace(){ if(!st) return; st.rx_raw_trace = st.rx_raw_trace?0:1; render(false); postCfg({rx_raw: st.rx_raw_trace}); }
function setRxHw(div){ if(!st) return; st.di_inv = div?1:0; render(false); postCfg({di_inv: st.di_inv}); }
function clearRx(){ postCfg({clear_rx:1}); }
function setSfMode(m){
  if(!st) return;
  st.sf_mode = m;
  render(true);
  postCfg({sf_mode:m});
}

function toggleBit(pos){
  if(!st) return;
  const is40 = st.bits===40;
  const isManual = is40 && st.sf_mode===2;
  if(is40 && !isManual && (pos===23 || pos===22)) return;

  const sfs = activeSfs();
  const m = (1 << pos) >>> 0;

  // Determine next state from first selected subframe (OFF -> ON -> BLINK -> OFF)
  // (If mixed across selected SFs, unify them to ON on the first click)
  let nOn = 0, nBlk = 0;
  for(const si of sfs){
    const s = parseInt(st.solid[si],16)>>>0;
    const b = parseInt(st.blink[si],16)>>>0;
    if(b & m) nBlk++;
    else if(s & m) nOn++;
  }
  let targetState = 1; // ON
  if(nBlk === sfs.length) targetState = 0;      // BLINK -> OFF
  else if(nOn === sfs.length) targetState = 2;  // ON -> BLINK

  const p = {};
  if(is40 && st.sf_mode === 0){
    // Upgrade legacy mirror mode into independent 4-SF seamlessly
    const s0 = st.solid[0], b0 = st.blink[0];
    for(let i=0;i<4;i++){ st.solid[i]=s0; st.blink[i]=b0; p['s'+i]=s0; p['b'+i]=b0; }
    st.sf_mode = 1;
    p.sf_mode = 1;
  }

  for(const si of sfs){
    let s = parseInt(st.solid[si],16)>>>0;
    let b = parseInt(st.blink[si],16)>>>0;
    if(targetState === 0){ s &= ~m; b &= ~m; }
    else if(targetState === 1){ s |= m; b &= ~m; }
    else { s &= ~m; b |= m; }
    st.solid[si] = hexPad(s,8);
    st.blink[si] = hexPad(b,8);
    p['s'+si] = st.solid[si];
    p['b'+si] = st.blink[si];
  }

  // Optimistic instant paint!
  render(true);
  postCfg(p);
}

function applyHex(){
  if(!st) return;
  const s = hexPad(parseInt(document.getElementById('hexSolid').value.replace(/^0x/i,'')||'0',16)>>>0, 8);
  const b = hexPad(parseInt(document.getElementById('hexBlink').value.replace(/^0x/i,'')||'0',16)>>>0, 8);
  const p = {};
  for(const si of activeSfs()){
    st.solid[si] = s; st.blink[si] = b;
    p['s'+si] = s; p['b'+si] = b;
  }
  if(st.bits===40 && st.sf_mode===0){ st.sf_mode=1; p.sf_mode=1; }
  render(true);
  postCfg(p);
}
function clearSelected(){
  if(!st) return;
  stopWalk();
  const p = {};
  for(const si of activeSfs()){
    st.solid[si] = '00000000'; st.blink[si] = '00000000';
    p['s'+si] = '00000000'; p['b'+si] = '00000000';
  }
  if(st.bits===40 && st.sf_mode===0){ st.sf_mode=1; p.sf_mode=1; }
  render(true);
  postCfg(p);
}
function clearAll(){
  if(!st) return;
  stopWalk();
  const p = {s0:'0',s1:'0',s2:'0',s3:'0',b0:'0',b1:'0',b2:'0',b3:'0'};
  for(let i=0;i<4;i++){ st.solid[i]='00000000'; st.blink[i]='00000000'; }
  render(true);
  postCfg(p);
}
function allOn(){
  if(!st) return;
  stopWalk();
  const v = st.bits===40 ? 'FFFFFFFF' : '0000FFFF';
  const p = {};
  for(const si of activeSfs()){
    st.solid[si] = v; st.blink[si] = '00000000';
    p['s'+si] = v; p['b'+si] = '00000000';
  }
  if(st.bits===40 && st.sf_mode===0){ st.sf_mode=1; p.sf_mode=1; }
  render(true);
  postCfg(p);
}

function walkStep(dir){
  if(!st) return;
  const maxB = st.bits===40 ? 32 : 16;
  if(walkIdx < 0) walkIdx = (dir>0) ? 0 : (maxB-1);
  else walkIdx = (walkIdx + dir + maxB) % maxB;
  const keep = document.getElementById('keepBase').checked;
  const base = keep ? (parseInt(document.getElementById('baseHex').value.replace(/^0x/i,''),16)>>>0) : 0;
  const mask = (1 << walkIdx) >>> 0;
  const val = (base | mask) >>> 0;
  const byteNum = (st.bits===40 ? 4 : 2) - Math.floor(walkIdx/8);
  const bitInByte = walkIdx % 8;
  const sfs = activeSfs();
  const sfDesc = (st.bits===40 && st.sf_mode!==2) ? (' [SF '+sfs.join(',')+']') : '';
  document.getElementById('walkInfo').textContent =
    'Testing b'+walkIdx+' (Byte '+byteNum+' bit '+bitInByte+', 0x'+hexPad(mask, st.bits===40?8:4)+')'+sfDesc;
  const vHex = hexPad(val,8);
  const p = {};
  for(const si of sfs){
    st.solid[si] = vHex; st.blink[si] = '00000000';
    p['s'+si] = vHex; p['b'+si] = '00000000';
  }
  if(st.bits===40 && st.sf_mode===0){ st.sf_mode=1; p.sf_mode=1; }
  render(true);
  postCfg(p);
}
function stopWalk(){
  if(walkTimer){ clearInterval(walkTimer); walkTimer=null; }
  document.getElementById('walkBtn').className='';
  document.getElementById('walkBtn').textContent='Auto-Walk (2s)';
}
function toggleWalk(){
  if(walkTimer){ stopWalk(); return; }
  document.getElementById('walkBtn').className='warn';
  document.getElementById('walkBtn').textContent='Stop Walk';
  walkStep(1);
  walkTimer = setInterval(()=>walkStep(1), 2000);
}

function applyTiming(){
  postCfg({
    low_us: document.getElementById('tLow').value,
    high_us: document.getElementById('tHigh').value,
    gap_us: document.getElementById('tGap').value,
    blink_half: document.getElementById('tBlk').value,
    clk_inv: document.getElementById('tClkInv').value,
    do_inv: document.getElementById('tDoInv').value,
    di_inv: document.getElementById('tDiInv').value
  });
}
function resetTiming(){
  postCfg({
    low_us: 215,
    high_us: 305,
    gap_us: st.bits===40 ? 4460 : 20000,
    blink_half: st.bits===40 ? 4 : 2,
    clk_inv: 0,
    do_inv: 0
  });
}

poll(true);
</script>
</body>
</html>
)rawliteral";

// ============================================================================
// HTTP HANDLERS
// ============================================================================

static void handle_root() {
  g_server.send_P(200, "text/html", INDEX_HTML);
}

static void send_state_json() {
  BusConfig cfg;
  uint32_t frames;
  uint8_t rx_raw, rx_key, rx_ext;
  uint32_t rx_events;
  uint32_t sf_hits[4];

  noInterrupts();
  cfg = g_engine.cfg;
  frames = g_engine.frame_count;
  rx_raw = g_engine.last_rx_raw;
  rx_key = g_engine.last_rx_key;
  rx_ext = g_engine.last_rx_ext;
  rx_events = g_engine.rx_key_events;
  for (uint8_t i = 0; i < 4; i++) sf_hits[i] = g_engine.rx_sf_hits[i];
  interrupts();

  static char json[2560];
  const int cap = static_cast<int>(sizeof(json));
  int pos = snprintf(
      json, sizeof(json),
      "{\"bits\":%u,\"tx\":%u,\"sf_mode\":%u,\"blink_half\":%u,"
      "\"solid\":[\"%08x\",\"%08x\",\"%08x\",\"%08x\"],"
      "\"blink\":[\"%08x\",\"%08x\",\"%08x\",\"%08x\"],"
      "\"low_us\":%u,\"high_us\":%u,\"gap_us\":%u,"
      "\"clk_inv\":%u,\"do_inv\":%u,\"di_inv\":%u,\"rx_raw_trace\":%u,"
      "\"frames\":%lu,\"rx_raw\":%u,\"rx_key\":%u,\"rx_ext\":%u,\"rx_label\":\"%s\","
      "\"rx_events\":%lu,\"rx_sf_hits\":[%lu,%lu,%lu,%lu],\"rx_log\":[",
      cfg.frame_bits, cfg.tx_enabled ? 1 : 0, cfg.sf_mode, cfg.blink_half_cycles,
      static_cast<unsigned int>(cfg.sf_solid[0]), static_cast<unsigned int>(cfg.sf_solid[1]),
      static_cast<unsigned int>(cfg.sf_solid[2]), static_cast<unsigned int>(cfg.sf_solid[3]),
      static_cast<unsigned int>(cfg.sf_blink[0]), static_cast<unsigned int>(cfg.sf_blink[1]),
      static_cast<unsigned int>(cfg.sf_blink[2]), static_cast<unsigned int>(cfg.sf_blink[3]),
      cfg.low_us, cfg.high_us, cfg.gap_us,
      cfg.clk_out_inv ? 1 : 0, cfg.data_out_inv ? 1 : 0, cfg.data_in_inv ? 1 : 0,
      cfg.rx_raw_trace ? 1 : 0,
      static_cast<unsigned long>(frames), rx_raw, rx_key, rx_ext, decode_keypad_code(rx_key),
      static_cast<unsigned long>(rx_events),
      static_cast<unsigned long>(sf_hits[0]), static_cast<unsigned long>(sf_hits[1]),
      static_cast<unsigned long>(sf_hits[2]), static_cast<unsigned long>(sf_hits[3]));
  if (pos < 0) pos = 0;
  if (pos > cap - 4) pos = cap - 4;

  for (uint8_t i = 0; i < g_ui_log_count && pos < cap - 112; i++) {
    if (i > 0) json[pos++] = ',';
    int rem = cap - pos - 3;
    int w = snprintf(json + pos, static_cast<size_t>(rem),
                     "{\"f\":%lu,\"d\":%lu,\"s\":%u,\"t\":%u,\"b\":%u,\"c\":%u,\"r\":%u,\"ef\":%u,\"er\":%u,\"l\":\"%s\"}",
                     static_cast<unsigned long>(g_ui_log[i].frame),
                     static_cast<unsigned long>(g_ui_log[i].delta),
                     g_ui_log[i].sf_idx,
                     g_ui_log[i].sf_tag,
                     g_ui_log[i].bits,
                     g_ui_log[i].code,
                     g_ui_log[i].code_rise,
                     g_ui_log[i].ext_fall,
                     g_ui_log[i].ext_rise,
                     decode_keypad_code(g_ui_log[i].code));
    if (w <= 0 || w >= rem) break;
    pos += w;
  }
  snprintf(json + pos, static_cast<size_t>(cap - pos), "]}");
  g_server.send(200, "application/json", json);
}

static void handle_state() {
  send_state_json();
}

static uint32_t parse_hex32(const String &s) {
  return static_cast<uint32_t>(strtoul(s.c_str(), nullptr, 16));
}

static void handle_config() {
  BusConfig cfg;
  noInterrupts();
  cfg = g_engine.cfg;
  interrupts();

  if (g_server.hasArg("bits")) {
    int b = g_server.arg("bits").toInt();
    cfg.frame_bits = (b == 24) ? 24 : 40;
  }
  if (g_server.hasArg("tx")) {
    cfg.tx_enabled = g_server.arg("tx").toInt() != 0;
  }
  if (g_server.hasArg("sf_mode")) {
    int m = g_server.arg("sf_mode").toInt();
    if (m >= 0 && m <= 2) cfg.sf_mode = static_cast<uint8_t>(m);
  }
  if (g_server.hasArg("blink_half")) {
    int h = g_server.arg("blink_half").toInt();
    if (h < 1) h = 1;
    if (h > 50) h = 50;
    cfg.blink_half_cycles = static_cast<uint8_t>(h);
  }

  for (int i = 0; i < 4; i++) {
    String sk = String("s") + i;
    String bk = String("b") + i;
    if (g_server.hasArg(sk)) cfg.sf_solid[i] = parse_hex32(g_server.arg(sk));
    if (g_server.hasArg(bk)) cfg.sf_blink[i] = parse_hex32(g_server.arg(bk));
  }

  if (g_server.hasArg("low_us")) {
    int v = g_server.arg("low_us").toInt();
    if (v >= 50 && v <= 2000) cfg.low_us = static_cast<uint16_t>(v);
  }
  if (g_server.hasArg("high_us")) {
    int v = g_server.arg("high_us").toInt();
    if (v >= 50 && v <= 2000) cfg.high_us = static_cast<uint16_t>(v);
  }
  if (g_server.hasArg("gap_us")) {
    int v = g_server.arg("gap_us").toInt();
    if (v >= 1000 && v <= 60000) cfg.gap_us = static_cast<uint16_t>(v);
  }
  if (g_server.hasArg("clk_inv")) cfg.clk_out_inv = g_server.arg("clk_inv").toInt() != 0;
  if (g_server.hasArg("do_inv"))  cfg.data_out_inv = g_server.arg("do_inv").toInt() != 0;
  if (g_server.hasArg("di_inv"))  cfg.data_in_inv = g_server.arg("di_inv").toInt() != 0;
  if (g_server.hasArg("rx_raw"))  cfg.rx_raw_trace = g_server.arg("rx_raw").toInt() != 0;

  noInterrupts();
  g_engine.cfg = cfg;
  if (g_server.hasArg("clear_rx")) {
    g_engine.last_rx_key = 0;
    g_engine.last_rx_ext = 0;
    g_engine.rx_ring_tail = g_engine.rx_ring_head;
    for (uint8_t i = 0; i < 4; i++) g_engine.rx_sf_hits[i] = 0;
  }
  interrupts();

  if (g_server.hasArg("clear_rx")) {
    g_ui_log_count = 0;
    g_has_last_rx_frame = false;
    g_last_rx_frame = 0;
  }

  // Return updated state directly in one round-trip
  send_state_json();
}

// ============================================================================
// SERIAL CONSOLE (115200 BAUD FALLBACK)
// ============================================================================

static void print_status() {
  BusConfig cfg;
  uint32_t frames;
  uint8_t rx_key;
  noInterrupts();
  cfg = g_engine.cfg;
  frames = g_engine.frame_count;
  rx_key = g_engine.last_rx_key;
  interrupts();

  Serial.printf("Mode=%ubit TX=%s SF=%u Solid0=0x%08x Blink0=0x%08x RX=%s Trace=%s Frames=%lu LastKey=0x%02x(%s)\n",
                cfg.frame_bits, cfg.tx_enabled ? "ON" : "OFF", cfg.sf_mode,
                static_cast<unsigned int>(cfg.sf_solid[0]),
                static_cast<unsigned int>(cfg.sf_blink[0]),
                cfg.data_in_inv ? "Divider" : "Q3",
                cfg.rx_raw_trace ? "All" : "Dedupe",
                static_cast<unsigned long>(frames),
                rx_key, decode_keypad_code(rx_key));
}

static void handle_serial_line(char *line) {
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0') return;

  if (strcmp(line, "help") == 0) {
    Serial.println(F("Commands: status | mode 24|40 | tx on|off | hex <solid> [blink] | sf auto|4sf|manual | rx q3|div | rxtrace all|dedupe"));
    return;
  }
  if (strcmp(line, "status") == 0) {
    print_status();
    return;
  }
  if (strncmp(line, "mode ", 5) == 0) {
    int b = atoi(line + 5);
    noInterrupts();
    g_engine.cfg.frame_bits = (b == 24) ? 24 : 40;
    g_engine.cfg.gap_us = (b == 24) ? DEFAULT_GAP_24_US : DEFAULT_GAP_40_US;
    interrupts();
    print_status();
    return;
  }
  if (strncmp(line, "tx ", 3) == 0) {
    bool on = (strncmp(line + 3, "on", 2) == 0 || line[3] == '1');
    noInterrupts();
    g_engine.cfg.tx_enabled = on;
    interrupts();
    print_status();
    return;
  }
  if (strncmp(line, "rx ", 3) == 0) {
    bool div = (strncmp(line + 3, "div", 3) == 0);
    noInterrupts();
    g_engine.cfg.data_in_inv = div;
    interrupts();
    print_status();
    return;
  }
  if (strncmp(line, "rxtrace ", 8) == 0) {
    bool all = (strncmp(line + 8, "all", 3) == 0 || line[8] == '1');
    noInterrupts();
    g_engine.cfg.rx_raw_trace = all;
    interrupts();
    print_status();
    return;
  }
  if (strncmp(line, "sf ", 3) == 0) {
    uint8_t m = SF_AUTO_SHARED;
    if (strncmp(line + 3, "4sf", 3) == 0) m = SF_AUTO_4SF;
    else if (strncmp(line + 3, "manual", 6) == 0) m = SF_MANUAL;
    noInterrupts();
    g_engine.cfg.sf_mode = m;
    interrupts();
    print_status();
    return;
  }
  if (strncmp(line, "hex ", 4) == 0) {
    char *p = line + 4;
    char *endp = nullptr;
    uint32_t s = static_cast<uint32_t>(strtoul(p, &endp, 16));
    uint32_t b = 0;
    if (endp && *endp != '\0') b = static_cast<uint32_t>(strtoul(endp, nullptr, 16));
    noInterrupts();
    g_engine.cfg.sf_solid[0] = s;
    g_engine.cfg.sf_blink[0] = b;
    interrupts();
    print_status();
    return;
  }
  Serial.println(F("Unknown command. Type 'help'."));
}

static void poll_serial() {
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      g_serial_buf[g_serial_len] = '\0';
      handle_serial_line(g_serial_buf);
      g_serial_len = 0;
    } else if (g_serial_len < sizeof(g_serial_buf) - 1) {
      g_serial_buf[g_serial_len++] = c;
    }
  }
}

static void drain_rx_ring() {
  static const char *const SF_NAMES[4] = {"SF0:B", "SF1:C", "SF2:D", "SF3:A"};
  for (uint8_t budget = 0; budget < BusEngine::RX_RING_SIZE; budget++) {
    KeypadEvent ev;
    bool has = false;
    noInterrupts();
    if (g_engine.rx_ring_tail != g_engine.rx_ring_head) {
      ev = g_engine.rx_ring[g_engine.rx_ring_tail];
      g_engine.rx_ring_tail = static_cast<uint8_t>((g_engine.rx_ring_tail + 1) % BusEngine::RX_RING_SIZE);
      has = true;
    }
    interrupts();
    if (!has) break;

    uint32_t delta = g_has_last_rx_frame ? (ev.frame - g_last_rx_frame) : 0;
    g_has_last_rx_frame = true;
    g_last_rx_frame = ev.frame;

    UiKeyEntry entry{ev.code, ev.code_rise, ev.ext_fall, ev.ext_rise, ev.sf_idx, ev.sf_tag, ev.bits, ev.frame, delta, millis()};
    if (g_ui_log_count < UI_LOG_SIZE) {
      g_ui_log[g_ui_log_count++] = entry;
    } else {
      memmove(&g_ui_log[0], &g_ui_log[1], sizeof(UiKeyEntry) * (UI_LOG_SIZE - 1));
      g_ui_log[UI_LOG_SIZE - 1] = entry;
    }

    if (ev.bits == 40 && ev.sf_idx < 4) {
      Serial.printf("[KEYPAD RX] F#%lu (+%lu) %s(0x%02x): fall=0x%02x (%s) rise=0x%02x | C8..11 fall=0x%X rise=0x%X\n",
                    static_cast<unsigned long>(ev.frame),
                    static_cast<unsigned long>(delta),
                    SF_NAMES[ev.sf_idx], ev.sf_tag,
                    ev.code, decode_keypad_code(ev.code), ev.code_rise,
                    ev.ext_fall, ev.ext_rise);
    } else {
      Serial.printf("[KEYPAD RX] F#%lu (+%lu) 24b: fall=0x%02x (%s) rise=0x%02x\n",
                    static_cast<unsigned long>(ev.frame),
                    static_cast<unsigned long>(delta),
                    ev.code, decode_keypad_code(ev.code), ev.code_rise);
    }
  }
}

// ============================================================================
// SETUP & LOOP
// ============================================================================

void setup() {
  Serial.begin(115200);
  delay(150);
  Serial.print(F("\n=== Micron MX-900 Bench Emulator & Protocol Tester v"));
  Serial.print(MX900_TESTER_VERSION);
  Serial.println(F(" ==="));

  // Configure bus pins safely in idle state BEFORE starting Timer1
  pinMode(PIN_CLK_OUT, OUTPUT);
  pinMode(PIN_DATA_OUT, OUTPUT);
  pinMode(PIN_DATA_IN, INPUT);

  g_engine.cfg.data_in_inv = DEFAULT_DATA_IN_INVERTED;
  gpio_fast_write(PIN_CLK_OUT, false ^ g_engine.cfg.clk_out_inv);
  gpio_fast_write(PIN_DATA_OUT, false ^ g_engine.cfg.data_out_inv);

  // Connect Wi-Fi (STA if configured, otherwise standalone AP)
  bool connected_sta = false;
  if (WIFI_STA_SSID[0] != '\0') {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);
    Serial.printf("Connecting to Wi-Fi '%s'", WIFI_STA_SSID);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 10000UL) {
      delay(250);
      Serial.print('.');
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      connected_sta = true;
      Serial.print(F("Connected! Open http://"));
      Serial.println(WiFi.localIP());
    } else {
      Serial.println(F("STA connection timed out, falling back to AP mode."));
    }
  }

  if (!connected_sta) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("AP started: SSID='%s' PASS='%s'\n", WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.print(F("Open http://"));
    Serial.println(WiFi.softAPIP());
  }

  // Start HTTP server
  g_server.on("/", HTTP_GET, handle_root);
  g_server.on("/api/state", HTTP_GET, handle_state);
  g_server.on("/api/config", HTTP_POST, handle_config);
  g_server.begin();

  // Start hardware Timer1 bus emulator (TIM_DIV16 = 5 ticks/us at 80 MHz)
  timer1_isr_init();
  timer1_attachInterrupt(bus_timer_isr);
  timer1_enable(TIM_DIV16, TIM_EDGE, TIM_SINGLE);
  timer1_write(5000); // Start first frame in 1 ms

  print_status();
  Serial.println(F("Type 'help' for serial commands."));
}

void loop() {
  g_server.handleClient();
  drain_rx_ring();
  poll_serial();
}
