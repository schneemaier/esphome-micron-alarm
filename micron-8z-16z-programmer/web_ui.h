#pragma once

#ifdef ESP8266
#include <pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#endif

namespace micron8z {

static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Micron 8-Zone &amp; 16-Zone Settings Programmer</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--card2:#0b1220;--bd:#334155;--tx:#e2e8f0;--mut:#94a3b8;--acc:#38bdf8;--ok:#22c55e;--warn:#f59e0b;--err:#ef4444;--pur:#a78bfa}
*{box-sizing:border-box}
body{margin:0;font:14px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--tx)}
.wrap{max-width:1200px;margin:0 auto;padding:14px}
h1{margin:0 0 4px;font-size:20px;display:flex;align-items:center;gap:10px;flex-wrap:wrap}
h2{margin:0 0 10px;font-size:15px;color:#f8fafc;display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}
.sub{color:var(--mut);font-size:12px;margin-bottom:12px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:12px;margin-bottom:12px}
.card{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:14px;margin-bottom:12px}
.pill{display:inline-flex;align-items:center;gap:6px;padding:3px 10px;border-radius:999px;font-size:12px;font-weight:600;background:#334155;color:#cbd5e1}
.pill.ok{background:#14532d;color:#86efac}.pill.err{background:#7f1d1d;color:#fca5a5}.pill.warn{background:#78350f;color:#fde68a}.pill.info{background:#0c4a6e;color:#7dd3fc}
.dot{width:8px;height:8px;border-radius:50%;background:currentColor}
.busbar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;background:var(--card2);border:1px solid var(--bd);border-radius:8px;padding:10px 12px;margin-bottom:12px}
.leds{display:flex;gap:4px;align-items:center;flex-wrap:wrap}
.led{min-width:24px;height:24px;padding:0 4px;border-radius:5px;border:1px solid #475569;background:#1e293b;color:#64748b;display:flex;align-items:center;justify-content:center;font:700 11px monospace}
.led.on{background:#16a34a;border-color:#4ade80;color:#fff;box-shadow:0 0 8px rgba(74,222,128,.5)}
.led.blk{background:#d97706;border-color:#fbbf24;color:#fff;animation:bl 0.6s infinite}
.led.sys{padding:0 7px}
@keyframes bl{0%,100%{opacity:1}50%{opacity:.35}}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
label.chk{display:inline-flex;align-items:center;gap:6px;font-size:12.5px;color:#cbd5e1;cursor:pointer;user-select:none}
input[type=text],input[type=password],input[type=number],input[type=time]{background:#0f172a;color:#f8fafc;border:1px solid #475569;border-radius:6px;padding:7px 10px;font:14px monospace}
input:focus{outline:none;border-color:var(--acc)}
.pwbox{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.pwbox input{width:150px;font-size:16px;letter-spacing:3px;text-align:center}
button,.btn{appearance:none;border:1px solid #475569;background:#334155;color:#f8fafc;border-radius:7px;padding:8px 13px;font:600 13px system-ui,sans-serif;cursor:pointer;text-decoration:none;display:inline-flex;align-items:center;gap:6px;transition:background .12s,opacity .12s}
button:hover:not(:disabled),.btn:hover{background:#475569}
button:disabled{opacity:.42;cursor:not-allowed}
button.pri{background:#0284c7;border-color:#38bdf8}button.pri:hover:not(:disabled){background:#0369a1}
button.ok{background:#15803d;border-color:#22c55e}button.ok:hover:not(:disabled){background:#166534}
button.warn{background:#b45309;border-color:#f59e0b}button.warn:hover:not(:disabled){background:#92400e}
button.danger{background:#b91c1c;border-color:#ef4444}button.danger:hover:not(:disabled){background:#991b1b}
button.sm{padding:5px 9px;font-size:12px}
.pbar{height:10px;background:#0f172a;border:1px solid var(--bd);border-radius:999px;overflow:hidden;margin:8px 0}
.pfill{height:100%;width:0;background:linear-gradient(90deg,#0284c7,#38bdf8);transition:width .2s}
.stats{display:flex;flex-wrap:wrap;gap:12px;font-size:12px;color:var(--mut)}
.stats b{color:var(--tx)}
.drop{border:1.5px dashed #475569;border-radius:8px;padding:12px;background:#0f172a;text-align:center;margin-bottom:10px}
.drop.over{border-color:var(--acc);background:#0c4a6e33}
.tblwrap{max-height:520px;overflow:auto;border:1px solid var(--bd);border-radius:8px;background:#0b1220}
table{width:100%;border-collapse:collapse;font-size:12.5px}
th,td{padding:6px 8px;border-bottom:1px solid #1e293b;text-align:left;white-space:nowrap}
th{position:sticky;top:0;background:#1e293b;color:#cbd5e1;font-weight:600;z-index:2}
td.nm{white-space:normal;min-width:200px;color:#cbd5e1}
td.mono{font-family:monospace}
tr.cur{background:#0c4a6e55}
tr.diff td.up{color:#fbbf24;font-weight:700}
.st{padding:2px 6px;border-radius:4px;font:600 11px monospace}
.st0{color:#64748b}.st1{background:#0369a1;color:#e0f2fe}.st2{background:#14532d;color:#86efac}
.st3{background:#334155;color:#cbd5e1}.st4{background:#1d4ed8;color:#bfdbfe}.st5{background:#15803d;color:#dcfce7}
.st6{background:#78350f;color:#fde68a}.st7{background:#991b1b;color:#fecaca}
details summary{cursor:pointer;font-weight:600;color:#cbd5e1;user-select:none}
.kgrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px;margin-top:8px}
.kitem{background:#0f172a;border:1px solid var(--bd);border-radius:6px;padding:6px 8px;font-size:12px}
.kitem input{width:64px;padding:3px 6px;font-size:12px;margin-top:3px}
.msg{padding:8px 10px;border-radius:6px;background:#0f172a;border:1px solid var(--bd);font-family:monospace;font-size:12.5px;margin-top:8px;word-break:break-word}
.msg.err{border-color:#ef4444;color:#fca5a5}.msg.ok{border-color:#22c55e;color:#86efac}
.note{font-size:12px;color:var(--mut);margin-top:6px}
.sechdr{font-size:12px;font-weight:700;letter-spacing:.06em;text-transform:uppercase;color:var(--acc);margin:14px 0 8px;display:flex;align-items:center;gap:8px}
.sechdr::after{content:"";flex:1;height:1px;background:var(--bd)}
.histlist{max-height:175px;overflow:auto;border:1px solid var(--bd);border-radius:6px;background:#0b1220;padding:6px 8px;margin-top:8px;font:12px/1.55 monospace}
.hrow{display:flex;justify-content:space-between;gap:8px;padding:2px 0;border-bottom:1px solid #1e293b}
.hrow:last-child{border-bottom:none}
.fgrid{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}
.hr{border:none;border-top:1px solid var(--bd);margin:10px 0}
.qgrid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px}
.qgrid button{justify-content:center;width:100%}
.hide{display:none!important}
.dipbar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;background:#0b1220;border:1px solid var(--bd);border-radius:8px;padding:8px 12px;margin-bottom:12px}
</style>
</head>
<body>
<div class="wrap">
  <h1>
    Micron Alarm Settings Programmer
    <span id="busPill" class="pill err"><span class="dot"></span>Bus Disconnected</span>
    <span id="jobPill" class="pill">Idle</span>
    <span id="offlineSwitch" class="row" style="margin-left:auto">
      <span style="font-size:12px;color:var(--mut)">Offline preview:</span>
      <button type="button" id="btnPrev8" class="sm" onclick="setPreviewPanel(8)">8-Zone (Z8020C)</button>
      <button type="button" id="btnPrev16" class="sm" onclick="setPreviewPanel(16)">16-Zone (Z16040C)</button>
    </span>
  </h1>
  <div id="subHdr" class="sub">Auto-detecting standalone ESP8266 control, diagnostics, backup &amp; CSV programmer for Micron SCORPION 8-Zone (Z8020C, 24-bit) &amp; 16-Zone (Z16040C, 40-bit) panels on D1/D2/D5.</div>

  <div class="busbar">
    <div class="leds">
      <span style="font-size:11px;color:var(--mut);margin-right:2px">ZONES:</span>
      <div class="led" id="z1">1</div><div class="led" id="z2">2</div><div class="led" id="z3">3</div><div class="led" id="z4">4</div>
      <div class="led" id="z5">5</div><div class="led" id="z6">6</div><div class="led" id="z7">7</div><div class="led" id="z8">8</div>
      <div class="led only16 hide" id="z9">9</div><div class="led only16 hide" id="z10">10</div><div class="led only16 hide" id="z11">11</div><div class="led only16 hide" id="z12">12</div>
      <div class="led only16 hide" id="z13">13</div><div class="led only16 hide" id="z14">14</div><div class="led only16 hide" id="z15">15</div><div class="led only16 hide" id="z16">16</div>
      <!-- 8-zone status LEDs -->
      <div class="led sys only8" id="ls1">S1/A</div>
      <div class="led sys only8" id="lm">AC</div>
      <div class="led sys only8" id="ls2">S2/B</div>
      <div class="led sys only8" id="lbat">BAT</div>
      <!-- 16-zone status icons -->
      <div class="led sys only16 hide" id="l16a">A</div>
      <div class="led sys only16 hide" id="l16b">B</div>
      <div class="led sys only16 hide" id="l16c">C</div>
      <div class="led sys only16 hide" id="l16d">D</div>
      <div class="led sys only16 hide" id="l16ac">AC</div>
      <div class="led sys only16 hide" id="l16flt">FLT</div>
      <div class="led sys only16 hide" id="l16bell">BELL</div>
      <div class="led sys only16 hide" id="l16moon">NIGHT</div>
    </div>
    <div class="stats">
      <span>Raw: <b id="sRaw">0x0000</b></span>
      <span>Bits: <b id="sBits">-</b></span>
      <span>Pkts: <b id="sPkts">0</b></span>
      <span>Glitches: <b id="sGl">0</b></span>
      <span>Sniffed: <b id="sSniff">0x00</b></span>
    </div>
  </div>

  <!-- 16-Zone Virtual Keypad Partition Mask (DIP 1-4) -->
  <div id="dipBar" class="dipbar only16 hide">
    <span style="font-size:12.5px;font-weight:600;color:var(--acc)">16-Zone Keypad Partitions (MX-900 DIP 1–4):</span>
    <label class="chk"><input type="checkbox" id="dipA" checked onchange="saveCfg()"> Partition A (DIP 1)</label>
    <label class="chk"><input type="checkbox" id="dipB" checked onchange="saveCfg()"> Partition B (DIP 2)</label>
    <label class="chk"><input type="checkbox" id="dipC" checked onchange="saveCfg()"> Partition C (DIP 3)</label>
    <label class="chk"><input type="checkbox" id="dipD" checked onchange="saveCfg()"> Partition D (DIP 4)</label>
    <span id="dipHex" class="pill info" style="margin-left:auto">Mask: 0xF</span>
  </div>

  <!-- Live Progress -->
  <div class="card">
    <h2>
      <span>Operation Progress</span>
      <div class="row">
        <span id="progCount" style="font:600 13px monospace;color:var(--acc)">0 / 0</span>
        <button type="button" class="danger sm" onclick="abortJob()">STOP / Exit</button>
      </div>
    </h2>
    <div class="pbar"><div id="pFill" class="pfill"></div></div>
    <div class="stats">
      <span>Read: <b id="cRead">0</b></span>
      <span>Written: <b id="cWr">0</b></span>
      <span>Verified: <b id="cVer">0</b></span>
      <span>Unchanged: <b id="cUnch">0</b></span>
      <span>Skipped: <b id="cSkip">0</b></span>
      <span>Errors: <b id="cErr" style="color:#fca5a5">0</b></span>
    </div>
    <div id="statusMsg" class="msg">Idle — ready when 8-zone or 16-zone bus is connected.</div>
  </div>

  <!-- ===================== NON-PROGRAMMING MODE SECTION ===================== -->
  <div class="sechdr">Panel Utilities (No Programming Mode Required)</div>

  <div class="grid">
    <!-- Event History, Tamper & System Faults -->
    <div class="card" style="margin-bottom:0">
      <h2>
        <span id="histHdr">Alarm Event History &amp; Faults</span>
        <span id="histCount" class="pill">0 events</span>
      </h2>
      <div class="row">
        <label style="font-size:12px">Max: <input id="histMax" type="number" min="1" max="128" value="20" style="width:62px;padding:4px 6px;font-size:12px"></label>
        <label class="chk"><input type="checkbox" id="histStopEmpty" checked> Stop on empty</label>
      </div>
      <div class="row" style="margin-top:8px">
        <button id="btnReadHist" class="pri sm needbus" onclick="readHistory()">Read Event History (80#)</button>
        <a id="btnHistDl" class="btn sm" href="/history.csv" download="micron_8zone_history.csv" style="pointer-events:none;opacity:.42">Download History CSV</a>
      </div>
      <div id="histBox" class="histlist"><span style="color:var(--mut)">No history read yet. Panel stores up to 128 alarm events (newest first).</span></div>
      <hr class="hr">
      <div class="row">
        <button id="btnReadFlt" class="sm needbus" onclick="readFaults()">Check System Faults (89#)</button>
        <button id="btnReadTmp" class="sm needbus only16 hide" onclick="readTamper()">Zone Tamper Recall (*81)</button>
        <span id="faultMaskTxt" style="font:12px monospace;color:var(--mut)"></span>
      </div>
      <div id="faultBox" class="fgrid"><span style="font-size:12px;color:var(--mut)">Click Check System Faults to read fault LEDs.</span></div>
      <div id="tamperBox" class="fgrid only16 hide"></div>
    </div>

    <!-- Clock, Auto-Arm/Disarm & Master User Commands -->
    <div class="card" style="margin-bottom:0">
      <h2>
        <span>Clock, Auto-Arm &amp; Master Commands</span>
        <span id="upwStatus" class="pill warn">2–4 digit User Code</span>
      </h2>
      <div class="row" style="margin-bottom:8px">
        <label for="userPw" style="font-size:12.5px;font-weight:600">Master / User Code:</label>
        <input id="userPw" type="password" inputmode="numeric" maxlength="8" placeholder="••••" autocomplete="off" style="width:120px;text-align:center;letter-spacing:3px;padding:5px 8px">
        <button type="button" class="sm" onclick="toggleUpw()">Show</button>
      </div>
      <div class="row" style="margin-bottom:8px">
        <label style="font-size:12px">Clock (24h): <input id="clkTime" type="time" style="padding:4px 7px;font-size:13px"></label>
        <button type="button" class="sm" onclick="syncBrowserTime()">Now</button>
        <button id="btnSetClk" type="button" class="pri sm needuser" onclick="setClock()">Set Clock (Hold-6)</button>
      </div>
      <div class="row" style="margin-bottom:8px">
        <label style="font-size:12px">Auto-Arm: <input id="armTime" type="time" value="23:00" style="padding:4px 7px;font-size:13px"></label>
        <button id="btnSetArm" type="button" class="ok sm needuser" onclick="setAutoArm(false)">Set (Hold-7)</button>
        <button type="button" class="sm needuser" onclick="setAutoArm(true)">Disable</button>
      </div>
      <div class="row only16 hide" style="margin-bottom:8px">
        <label style="font-size:12px">Auto-Disarm: <input id="disarmTime" type="time" value="07:00" style="padding:4px 7px;font-size:13px"></label>
        <button type="button" class="ok sm needuser" onclick="setAutoDisarm(false)">Set (*52)</button>
        <button type="button" class="sm needuser" onclick="setAutoDisarm(true)">Disable</button>
      </div>
      <hr class="hr">
      <div class="row">
        <button id="btnAbortComms" type="button" class="warn sm needuser" onclick="abortComms()">Abort Dialer (Hold-0)</button>
        <button type="button" class="pri sm needuser" onclick="sendUserCmd('arm_disarm','Send Arm / Disarm with your User/Master Code?')">Arm / Disarm (Code #)</button>
      </div>
      <div id="userNote" class="note">Clock (<code>Hold-6</code>), Auto-Arm (<code>Hold-7</code>), and Abort Dialer (<code>Hold-0</code>) require the panel to be <b>disarmed</b> and use your <b>Master User Code</b>.</div>
    </div>

    <!-- Quick Standby Controls -->
    <div class="card" style="margin-bottom:0">
      <h2><span>Quick Standby Controls (No Code)</span></h2>
      <!-- 8-Zone Quick Controls -->
      <div class="qgrid only8">
        <button type="button" class="sm needbus" onclick="sendUserCmd('smoke_reset')">Smoke Reset (7#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('answer_call','Force panel to answer phone line (99#)?')">Force Answer (99#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_a')">Toggle Chime A (71#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_b')">Toggle Chime B (72#)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_a','Quick-Arm Area A (1#)?')">Quick Arm A (1#)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_b','Quick-Arm Area B (2#)?')">Quick Arm B (2#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_inst_a','Instant Night Arm Area A (81#)?')">Night Inst A (81#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_inst_b','Instant Night Arm Area B (82#)?')">Night Inst B (82#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_del_a','Delayed Night Arm Area A (91#)?')">Night Del A (91#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_del_b','Delayed Night Arm Area B (92#)?')">Night Del B (92#)</button>
      </div>
      <!-- 16-Zone Quick Controls -->
      <div class="qgrid only16 hide">
        <button type="button" class="sm needbus" onclick="sendUserCmd('smoke_reset')">Smoke Reset (*77)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('answer_call','Force panel to answer phone line (*00)?')">Force Answer (*00)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_a','Quick-Arm Area A (1#)?')">Quick Arm A (1#)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_b','Quick-Arm Area B (2#)?')">Quick Arm B (2#)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_c','Quick-Arm Area C (3#)?')">Quick Arm C (3#)</button>
        <button type="button" class="warn sm needbus" onclick="sendUserCmd('quick_arm_d','Quick-Arm Area D (4#)?')">Quick Arm D (4#)</button>
        <button type="button" class="warn sm needbus" style="grid-column:span 2" onclick="sendUserCmd('quick_arm_all','Quick-Arm ALL disarmed areas (9#)?')">Quick Arm All Disarmed Areas (9#)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_a')">Chime A (*71)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_b')">Chime B (*72)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_c')">Chime C (*73)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('chime_d')">Chime D (*74)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_del_a','Delayed Night Arm Area A (*91)?')">Night Del A (*91)</button>
        <button type="button" class="sm needbus" onclick="sendUserCmd('night_inst_a','Instant Night Arm Area A (*96)?')">Night Inst A (*96)</button>
      </div>
      <div id="quickNote" class="note">Standard standby shortcuts (availability depends on panel config). Panic/Fire/Medical keys are intentionally omitted.</div>
    </div>
  </div>

  <!-- ===================== INSTALLER PROGRAMMING SECTION ===================== -->
  <div class="sechdr">Installer Programming Mode (Settings Backup, Defaults &amp; CSV)</div>

  <!-- Administrator Password & Safety Controls -->
  <div class="card">
    <h2>
      <span>1. Administrator Password (Required for Settings Read / Write)</span>
      <span id="pwStatus" class="pill warn">Enter 4-digit Installer Code</span>
    </h2>
    <div class="pwbox">
      <label for="adminPw" style="font-weight:600">Installer / Admin Code:</label>
      <input id="adminPw" type="password" inputmode="numeric" maxlength="8" placeholder="••••" autocomplete="off">
      <button type="button" class="sm" onclick="togglePw()">Show/Hide</button>
      <label class="chk"><input type="checkbox" id="cKeep160" checked onchange="saveCfg()"> <span id="lblKeep">Preserve Installer Code (skip Loc 160 on write)</span></label>
      <label class="chk"><input type="checkbox" id="cVwr" checked onchange="saveCfg()"> Verify after write</label>
      <label class="chk only8"><input type="checkbox" id="cFast0" checked onchange="saveCfg()"> Fast Phone List (stop after 2 empty digits)</label>
      <button type="button" class="danger sm" style="margin-left:auto" onclick="abortJob()">STOP / Exit Prog (* * *)</button>
    </div>
    <div id="adminNote" class="note">Panel factory installer code is <code>0000</code> unless changed at Location 160. Ensure the alarm panel is <b>disarmed</b> before starting.</div>
  </div>

  <div class="grid">
    <!-- Read & Export CSV -->
    <div class="card" style="margin-bottom:0">
      <h2>2. Read Current Settings &amp; Export CSV</h2>
      <div class="row">
        <button id="btnRead" class="pri needpw" onclick="startRead()">Read All Settings from Panel</button>
        <a id="btnDl" class="btn" href="/export.csv" download="micron_8zone_settings.csv" style="pointer-events:none;opacity:.42">Download CSV</a>
      </div>
      <div id="readNote" class="note">Reads all 178 Z8020C addresses (<code>0</code>–<code>482</code>). Live values appear in the table below as each location is read; Download CSV unlocks automatically when complete.</div>
    </div>

    <!-- Write Factory Defaults -->
    <div class="card" style="margin-bottom:0">
      <h2>3. Write Factory Default Values</h2>
      <div class="row">
        <button id="btnDefBuiltin" class="warn needpw" onclick="writeDefaults(false)">Write Built-in Factory Defaults</button>
        <a id="btnDefDl" class="btn sm" href="/defaults.csv" download="micron_8zone_defaults.csv">Download Default CSV</a>
      </div>
      <div style="margin-top:8px">
        <label class="chk"><input type="checkbox" id="cNoDial" checked onchange="saveCfg()"> <span id="lblNoDial">Disable phone dialer (erase Loc 361 on defaults)</span></label>
      </div>
      <div id="defNote" class="note">Resets every setting to the manual's factory defaults while protecting the Installer Code and factory-reset lockout bit.</div>
    </div>

    <!-- Upload CSV & Write -->
    <div class="card" style="margin-bottom:0">
      <h2>4. Upload CSV &amp; Write Settings / Custom Defaults</h2>
      <div id="dropZone" class="drop">
        <input type="file" id="csvFile" accept=".csv,text/csv,text/plain" onchange="uploadCsvFile(this.files[0])">
        <div id="upInfo" class="note" style="margin-top:6px">No CSV uploaded yet. Upload an exported or custom default CSV file.</div>
      </div>
      <div class="row">
        <button id="btnWrCsvAll" class="ok needpw needcsv" onclick="writeCsv(true)">Write Defaults Based on CSV (All)</button>
        <button id="btnWrCsvOnly" class="pri needpw needcsv" onclick="writeCsv(false)">Write Only CSV Rows</button>
      </div>
      <div class="note"><b>Defaults Based on CSV</b> writes uploaded CSV values and sets any omitted addresses to built-in factory defaults. <b>Write Only CSV Rows</b> updates only addresses present in the file.</div>
    </div>
  </div>

  <!-- Live Settings Table -->
  <div class="card">
    <h2>
      <span id="tblTitle">Z8020C Settings Table (Live Read &amp; CSV Preview)</span>
      <div class="row">
        <input type="text" id="filterTxt" placeholder="Filter addr or name..." style="width:190px;padding:5px 8px;font-size:12px" oninput="renderTable()">
        <label class="chk"><input type="checkbox" id="fDiffOnly" onchange="renderTable()"> Differences only</label>
        <button class="sm" onclick="fetchRows()">Refresh</button>
      </div>
    </h2>
    <div class="tblwrap">
      <table>
        <thead>
          <tr><th>Addr</th><th>Type</th><th>Name</th><th>Current (Panel)</th><th>Default</th><th>Uploaded CSV</th><th>Raw LEDs</th><th>Status</th></tr>
        </thead>
        <tbody id="tb"><tr><td colspan="8" style="color:var(--mut);text-align:center;padding:18px">Loading location table...</td></tr></tbody>
      </table>
    </div>
  </div>

  <!-- Advanced / Single-Address Probe & Key Calibration -->
  <div class="card">
    <details>
      <summary>Advanced: Single-Address Probe, Timing &amp; Two-Key Combo Calibration</summary>
      <div style="margin-top:12px">
        <div class="row" style="margin-bottom:10px">
          <label>Addr:</label><input id="prAddr" type="number" min="0" max="661" value="348" style="width:85px">
          <button class="sm pri needpw" onclick="probeRead()">Probe Read</button>
          <label>Value:</label><input id="prVal" type="text" placeholder="e.g. 6 or 1234" style="width:140px">
          <button class="sm warn needpw" onclick="probeWrite()">Probe Write</button>
        </div>
        <div id="probeMsg" class="msg" style="display:none"></div>

        <div class="row" style="margin-top:10px">
          <label>Key gap (ms): <input id="cfgGap" type="number" min="140" max="800" value="260" style="width:74px"></label>
          <label>Settle (ms): <input id="cfgSettle" type="number" min="200" max="1200" value="380" style="width:74px"></label>
          <label>Hold frames: <input id="cfgHold" type="number" min="40" max="150" value="85" style="width:68px" title="Frames to hold key (8z Hold-6/7/0 ~2.7s; 16z Hold-0 erase ~2.1s)"></label>
          <label class="chk"><input type="checkbox" id="cVprog" checked> <span id="lblVprog">Verify Prog Mode LEDs</span></label>
          <label class="chk"><input type="checkbox" id="cAllow410"> <span id="lblAllowLock">Allow clearing Loc 410 LED 3 (lockout risk!)</span></label>
          <button class="sm ok" onclick="saveCfg()">Save Settings</button>
          <button class="sm" onclick="clearSniff()">Clear Sniffer</button>
        </div>

        <div class="note" style="margin-top:8px">Two-key combination scan codes (hex). Press any combo on a physical keypad and compare with <b>Sniffed</b> in the top bar:</div>
        <div class="kgrid">
          <div class="kitem">8z Erase (1+3)<br><input id="kEr" value="0x58"></div>
          <div class="kitem">8z Digit 0 / 10<br><input id="kA" value="0x21"></div>
          <div class="kitem">16z Hex A (*+0)<br><input id="k10" value="0x61"></div>
          <div class="kitem">Hex B / 11 (*+1)<br><input id="kB" value="0x49"></div>
          <div class="kitem">Hex C / 12 (*+2)<br><input id="kC" value="0x69"></div>
          <div class="kitem">Hex D / 13 (*+3)<br><input id="kD" value="0x59"></div>
          <div class="kitem">Hex E / 14 (*+4)<br><input id="kE" value="0x45"></div>
          <div class="kitem">Hex F / 15 (*+5)<br><input id="kF" value="0x65"></div>
        </div>
      </div>
    </details>
  </div>
</div>

<script>
const ST_TXT=['-','BUSY','READ','SAME','WRITTEN','VERIFIED','SKIPPED','ERROR'];
const FAULT_NAMES=[
  'LED 1: Panic / Fire / Med',
  'LED 2: Low / Faulty Battery',
  'LED 3: AC Mains Failure',
  'LED 4: Comms / Dialer Error',
  'LED 5: Phone Line Fault',
  'LED 6: Aux Power Overload',
  'LED 7: Siren Output Fault',
  'LED 8: Duress Alarm'
];
let rows=[], hist=[], lastRev=-1, lastHistRev=-1, cfgLoaded=false, isRunning=false, busReady=false, hasCsv=false;
let activePanel='8z', locCount=178;

function $(id){return document.getElementById(id);}
function is16(){return activePanel==='16z';}
function pw(){return $('adminPw').value.trim();}
function pwOk(){return is16() ? /^\d{2,8}$/.test(pw()) : /^\d{4}$/.test(pw());}
function togglePw(){const i=$('adminPw');i.type=i.type==='password'?'text':'password';}
function upw(){return $('userPw').value.trim();}
function upwOk(){return is16() ? /^\d{2,8}$/.test(upw()) : /^\d{2,4}$/.test(upw());}
function toggleUpw(){const i=$('userPw');i.type=i.type==='password'?'text':'password';}

function syncBrowserTime(){
  const d=new Date();
  $('clkTime').value=String(d.getHours()).padStart(2,'0')+':'+String(d.getMinutes()).padStart(2,'0');
}
syncBrowserTime();

function applyPanelUI(){
  const p16=is16();
  document.querySelectorAll('.only16').forEach(el=>el.classList.toggle('hide',!p16));
  document.querySelectorAll('.only8').forEach(el=>el.classList.toggle('hide',p16));
  $('btnPrev8').classList.toggle('pri',!p16);
  $('btnPrev16').classList.toggle('pri',p16);

  $('histHdr').textContent = p16 ? 'Alarm Event History (*80), Tamper (*81) & Faults (*83)' : 'Alarm Event History (80#) & Faults (89#)';
  $('btnReadHist').textContent = p16 ? 'Read Event History (*80)' : 'Read Event History (80#)';
  $('btnReadFlt').textContent = p16 ? 'Check System Faults (*83)' : 'Check System Faults (89#)';
  $('btnHistDl').download = p16 ? 'micron_16zone_history.csv' : 'micron_8zone_history.csv';
  $('btnSetClk').textContent = p16 ? 'Set Clock (*50)' : 'Set Clock (Hold-6)';
  $('btnSetArm').textContent = p16 ? 'Set (*51)' : 'Set (Hold-7)';
  $('btnAbortComms').textContent = p16 ? 'Abort Dialer (*59)' : 'Abort Dialer (Hold-0)';
  $('userNote').innerHTML = p16
    ? 'Clock (<code>*50</code>), Auto-Arm (<code>*51</code>), Auto-Disarm (<code>*52</code>), and Abort Dialer (<code>*59</code>) use your <b>Master User Code</b> (2–8 digits).'
    : 'Clock (<code>Hold-6</code>), Auto-Arm (<code>Hold-7</code>), and Abort Dialer (<code>Hold-0</code>) require the panel to be <b>disarmed</b> and use your <b>Master User Code</b> (2–4 digits).';

  $('adminPw').maxLength = p16 ? 8 : 4;
  $('userPw').maxLength = p16 ? 8 : 4;
  $('lblKeep').textContent = p16 ? 'Preserve Installer Code (skip Loc 300 on write)' : 'Preserve Installer Code (skip Loc 160 on write)';
  $('adminNote').innerHTML = p16
    ? '16-zone factory installer code is <code>0000</code> (2–8 digits, Location 300). Enters Address Mode via <code>&lt;code&gt; #</code> (AC=OFF, Fault=OFF). Ensure panel is <b>disarmed</b>.'
    : '8-zone factory installer code is <code>0000</code> (4 digits, Location 160). Enters Address Mode via <code>&lt;code&gt; # #</code> (S1 solid). Ensure panel is <b>disarmed</b>.';
  $('readNote').innerHTML = p16
    ? 'Reads all '+locCount+' Z16040C addresses (<code>1</code>–<code>661</code>). Live values appear below; Download CSV unlocks automatically when complete.'
    : 'Reads all '+locCount+' Z8020C addresses (<code>0</code>–<code>482</code>). Live values appear below; Download CSV unlocks automatically when complete.';
  $('btnDl').download = p16 ? 'micron_16zone_settings.csv' : 'micron_8zone_settings.csv';
  $('btnDefDl').download = p16 ? 'micron_16zone_defaults.csv' : 'micron_8zone_defaults.csv';
  $('lblNoDial').textContent = p16 ? 'Disable phone dialer (Loc 18=0 & erase Loc 40/46 on defaults)' : 'Disable phone dialer (erase Loc 361 on defaults)';
  $('btnWrCsvAll').textContent = 'Write Defaults Based on CSV (All '+locCount+')';
  $('tblTitle').textContent = (p16 ? 'Z16040C (16-Zone)' : 'Z8020C (8-Zone)') + ' Settings Table (Live Read & CSV Preview)';
  $('lblAllowLock').textContent = p16 ? 'Allow setting Loc 661 LED 4 (factory reset lockout risk!)' : 'Allow clearing Loc 410 LED 3 (lockout risk!)';
  $('prAddr').max = p16 ? 661 : 482;
  if(p16 && Number($('prAddr').value)===348) $('prAddr').value='400';
  if(!p16 && Number($('prAddr').value)>482) $('prAddr').value='348';
}

function updateButtons(){
  const ok=pwOk();
  const ps=$('pwStatus');
  if(ok){ps.className='pill ok';ps.textContent='Password Ready';}
  else{ps.className='pill warn';ps.textContent=is16()?'Enter 2–8 digit Installer Code':'Enter 4-digit Installer Code';}
  document.querySelectorAll('.needpw').forEach(b=>{
    let dis = !ok || isRunning || !busReady;
    if(b.classList.contains('needcsv') && !hasCsv) dis=true;
    b.disabled=dis;
  });

  const uok=upwOk();
  const ups=$('upwStatus');
  if(uok){ups.className='pill ok';ups.textContent='User Code Ready';}
  else{ups.className='pill warn';ups.textContent=is16()?'2–8 digit User Code':'2–4 digit User Code';}
  document.querySelectorAll('.needbus').forEach(b=>{b.disabled = isRunning || !busReady;});
  document.querySelectorAll('.needuser').forEach(b=>{b.disabled = !uok || isRunning || !busReady;});
}
$('adminPw').addEventListener('input', updateButtons);
$('userPw').addEventListener('input', updateButtons);

async function post(url, params){
  const body = new URLSearchParams(params);
  const r = await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
  return r.json();
}

async function setPreviewPanel(n){
  await post('/api/config',{panel:String(n)});
  lastRev=-1;
  poll();
}

async function startRead(){
  if(!pwOk()) return;
  const res = await post('/api/read_all',{admin:pw()});
  if(!res.ok) alert(res.error||'Failed to start read');
  poll();
}

async function writeDefaults(fromCsv){
  if(!pwOk()) return;
  const locStr = is16() ? 'Loc 300' : 'Loc 160';
  const keep = $('cKeep160').checked ? (locStr+' (Installer Code) will be PRESERVED.') : ('WARNING: '+locStr+' (Installer Code) WILL BE OVERWRITTEN!');
  if(!confirm('Write factory default settings to the '+(is16()?'16-zone Z16040C':'8-zone Z8020C')+' alarm panel?\n\n'+keep)) return;
  const res = await post('/api/write_defaults',{admin:pw(),mode:fromCsv?'csv':'builtin',fill_missing:'1'});
  if(!res.ok) alert(res.error||'Failed to start write');
  poll();
}

async function writeCsv(fillMissing){
  if(!pwOk() || !hasCsv) return;
  const desc = fillMissing
    ? 'Write ALL '+locCount+' settings using your uploaded CSV (omitted locations reset to factory defaults)?'
    : 'Write ONLY the rows present in your uploaded CSV to the panel?';
  if(!confirm(desc)) return;
  const res = await post('/api/write_csv',{admin:pw(),fill_missing:fillMissing?'1':'0'});
  if(!res.ok) alert(res.error||'Failed to start CSV write');
  poll();
}

async function abortJob(){await post('/api/abort',{});poll();}

async function readHistory(){
  const maxEv = $('histMax').value || '20';
  const stopE = $('histStopEmpty').checked ? '1' : '0';
  const res = await post('/api/read_history',{max:maxEv,stop_empty:stopE});
  if(!res.ok) alert(res.error||'Failed to start history read');
  poll();
}

async function readTamper(){
  const res = await post('/api/read_tamper',{});
  if(!res.ok) alert(res.error||'Failed to read tamper history');
  poll();
}

async function readFaults(){
  const res = await post('/api/read_faults',{});
  if(!res.ok) alert(res.error||'Failed to read system faults');
  poll();
}

async function setClock(){
  if(!upwOk()) return;
  const t = ($('clkTime').value || '').replace(':','');
  if(!/^\d{4}$/.test(t)){alert('Select a valid 24-hour time (HH:MM).');return;}
  const res = await post('/api/set_clock',{code:upw(),hhmm:t});
  if(!res.ok) alert(res.error||'Failed to set clock');
  poll();
}

async function setAutoArm(disable){
  if(!upwOk()) return;
  const t = disable ? '9999' : ($('armTime').value || '').replace(':','');
  if(!disable && !/^\d{4}$/.test(t)){alert('Select a valid 24-hour auto-arm time.');return;}
  const res = await post('/api/set_auto_arm',{code:upw(),hhmm:t});
  if(!res.ok) alert(res.error||'Failed to set auto-arm time');
  poll();
}

async function setAutoDisarm(disable){
  if(!upwOk()) return;
  const t = disable ? '9999' : ($('disarmTime').value || '').replace(':','');
  if(!disable && !/^\d{4}$/.test(t)){alert('Select a valid 24-hour auto-disarm time.');return;}
  const res = await post('/api/set_auto_disarm',{code:upw(),hhmm:t});
  if(!res.ok) alert(res.error||'Failed to set auto-disarm time');
  poll();
}

async function abortComms(){
  if(!upwOk()) return;
  const res = await post('/api/abort_comms',{code:upw()});
  if(!res.ok) alert(res.error||'Failed to abort comms');
  poll();
}

async function sendUserCmd(cmd, confirmMsg){
  if(confirmMsg && !confirm(confirmMsg)) return;
  const params = {cmd};
  if(cmd === 'arm_disarm'){
    if(!upwOk()) return;
    params.code = upw();
  }
  const res = await post('/api/user_cmd', params);
  if(!res.ok) alert(res.error||'Failed to send command');
  poll();
}

async function probeRead(){
  const res = await post('/api/probe_read',{admin:pw(),addr:$('prAddr').value});
  if(!res.ok) alert(res.error||'Probe failed');
  poll();
}

async function probeWrite(){
  const a=$('prAddr').value, v=$('prVal').value;
  if(!confirm('Write value "'+v+'" to address '+a+'?')) return;
  const res = await post('/api/probe_write',{admin:pw(),addr:a,val:v});
  if(!res.ok) alert(res.error||'Probe write failed');
  poll();
}

function getDipMask(){
  return ($('dipA').checked?1:0) | ($('dipB').checked?2:0) | ($('dipC').checked?4:0) | ($('dipD').checked?8:0);
}

async function saveCfg(){
  const pm = getDipMask();
  $('dipHex').textContent = 'Mask: 0x'+pm.toString(16).toUpperCase();
  await post('/api/config',{
    gap:$('cfgGap').value, settle:$('cfgSettle').value, hold:$('cfgHold').value,
    pmask:String(pm),
    vprog:$('cVprog').checked?'1':'0', vwr:$('cVwr').checked?'1':'0',
    keep160:$('cKeep160').checked?'1':'0', fast0:$('cFast0').checked?'1':'0',
    nodial:$('cNoDial').checked?'1':'0', allow410:$('cAllow410').checked?'1':'0',
    c_er:$('kEr').value, c_a:$('kA').value, c_10:$('k10').value, c_b:$('kB').value,
    c_c:$('kC').value, c_d:$('kD').value, c_e:$('kE').value, c_f:$('kF').value
  });
}

async function clearSniff(){await post('/api/send_key',{clear_sniff:'1'});poll();}

async function uploadCsvFile(file){
  if(!file) return;
  $('upInfo').textContent='Uploading '+file.name+'...';
  const fd = new FormData();
  fd.append('file', file);
  try{
    const r = await fetch('/api/upload_csv',{method:'POST',body:fd});
    const d = await r.json();
    if(d.ok){
      $('upInfo').innerHTML='<b style="color:#86efac">Loaded '+d.uploaded_count+' locations</b> ('+d.parsed+' parsed, '+d.skipped+' header/ignored, '+d.errors+' errors'+(d.errors?(' — first err line '+d.first_err_line):'')+') from '+file.name;
      hasCsv = d.uploaded_count > 0;
      updateButtons();
      fetchRows();
    } else {
      $('upInfo').innerHTML='<b style="color:#fca5a5">Upload error: '+(d.error||'failed')+'</b>';
    }
  }catch(e){
    $('upInfo').innerHTML='<b style="color:#fca5a5">Upload failed: '+e+'</b>';
  }
}

const dz=$('dropZone');
dz.addEventListener('dragover',e=>{e.preventDefault();dz.classList.add('over');});
dz.addEventListener('dragleave',()=>dz.classList.remove('over'));
dz.addEventListener('drop',e=>{e.preventDefault();dz.classList.remove('over');if(e.dataTransfer.files[0])uploadCsvFile(e.dataTransfer.files[0]);});

function setLed(id, solid, blk){
  const el=$(id);
  if(!el) return;
  el.classList.toggle('on', solid && !blk);
  el.classList.toggle('blk', blk);
}

function fmtZones(mask){
  const zs=[];
  const maxZ = is16() ? 16 : 8;
  for(let b=0;b<maxZ;b++) if(mask&(1<<b)) zs.push(String(b+1));
  return zs.length ? ('Zones '+zs.join(', ')) : '(empty)';
}

function renderHistory(){
  $('histCount').textContent = hist.length + ' event' + (hist.length===1?'':'s');
  const dl = $('btnHistDl');
  if(hist.length > 0){dl.style.pointerEvents='auto';dl.style.opacity='1';}
  else{dl.style.pointerEvents='none';dl.style.opacity='.42';}
  if(!hist.length){
    $('histBox').innerHTML='<span style="color:var(--mut)">No alarm events captured yet.</span>';
    return;
  }
  const pad = is16() ? 4 : 2;
  let h='';
  for(const e of hist){
    const idx=e[0], m=e[1];
    h += '<div class="hrow"><span><b>#'+idx+'</b>'+(idx===1?' (newest)':'')+': '+fmtZones(m)+'</span><span style="color:var(--mut)">0x'+m.toString(16).padStart(pad,'0')+'</span></div>';
  }
  $('histBox').innerHTML = h;
}

async function fetchHistory(){
  try{
    const r = await fetch('/api/history');
    hist = await r.json();
    renderHistory();
  }catch(e){}
}

function renderFaults(has, mask){
  const fb=$('faultBox');
  if(!has) return;
  $('faultMaskTxt').textContent='Mask: 0x'+mask.toString(16).padStart(2,'0');
  if(mask===0){
    fb.innerHTML='<span class="pill ok">All OK — No active system faults</span>';
    return;
  }
  let h='';
  const maxB = is16() ? 8 : 7;
  for(let b=0;b<maxB;b++){
    if(mask&(1<<b)) h+='<span class="pill err">'+FAULT_NAMES[b]+'</span>';
  }
  fb.innerHTML=h;
}

function renderTamper(has, mask){
  const tb=$('tamperBox');
  if(!has){tb.innerHTML='';return;}
  if(mask===0){
    tb.innerHTML='<span class="pill ok">Tamper (*81): All OK — No tampered zones</span>';
    return;
  }
  tb.innerHTML='<span class="pill warn">Tamper (*81): '+fmtZones(mask)+' (0x'+mask.toString(16).padStart(4,'0')+')</span>';
}

function renderTable(){
  const q=$('filterTxt').value.trim().toLowerCase();
  const diffOnly=$('fDiffOnly').checked;
  let html='';
  for(const r of rows){
    if(q && !String(r[0]).includes(q) && !r[3].toLowerCase().includes(q)) continue;
    const hasUp = r[6] !== null;
    const isDiff = (hasUp && r[4] !== '' && r[4] !== r[6]) || (r[4] !== '' && r[4] !== r[5]);
    if(diffOnly && !isDiff) continue;
    const cls = (r[8]===1?'cur ':'') + (hasUp && r[4]!==r[6]?'diff':'');
    html += '<tr class="'+cls+'">'
      +'<td class="mono"><b>'+r[0]+'</b></td>'
      +'<td class="mono">'+r[1]+(r[1]==='HEX'?'×'+r[2]:'')+'</td>'
      +'<td class="nm">'+r[3]+'</td>'
      +'<td class="mono">'+(r[4]===''?'<span style="color:#475569">-</span>':r[4])+'</td>'
      +'<td class="mono" style="color:#94a3b8">'+(r[5]===''?'-':r[5])+'</td>'
      +'<td class="mono up">'+(hasUp?(r[6]===''?'(erased)':r[6]):'<span style="color:#334155">-</span>')+'</td>'
      +'<td class="mono" style="color:#64748b">'+r[7]+'</td>'
      +'<td><span class="st st'+r[8]+'">'+ST_TXT[r[8]]+'</span></td>'
      +'</tr>';
  }
  $('tb').innerHTML = html || '<tr><td colspan="8" style="color:var(--mut);text-align:center;padding:14px">No matching rows</td></tr>';
}

async function fetchRows(){
  try{
    const r = await fetch('/api/rows');
    rows = await r.json();
    renderTable();
  }catch(e){}
}

async function poll(){
  try{
    const r = await fetch('/api/status');
    const d = await r.json();
    const b = d.bus, j = d.job, c = d.cfg;

    const panelChanged = (d.panel !== activePanel || d.loc_count !== locCount);
    activePanel = d.panel || '8z';
    locCount = d.loc_count || (is16() ? 396 : 178);
    if(panelChanged) applyPanelUI();

    const bp=$('busPill');
    busReady = b.conn && (b.bits===24 || b.bits===40);
    $('offlineSwitch').classList.toggle('hide', busReady);
    if(b.conn && b.bits===40){bp.className='pill ok';bp.innerHTML='<span class="dot"></span>16-Zone Z16040C Ready (40-bit)';}
    else if(b.conn && b.bits===24){bp.className='pill ok';bp.innerHTML='<span class="dot"></span>8-Zone Z8020C Ready (24-bit)';}
    else if(b.conn){bp.className='pill warn';bp.innerHTML='<span class="dot"></span>Syncing ('+b.bits+'-bit)...';}
    else{bp.className='pill err';bp.innerHTML='<span class="dot"></span>Bus Disconnected';}

    if(is16()){
      for(let i=0;i<16;i++){
        const m = (0x8000 >>> i);
        setLed('z'+(i+1), (b.solid & m)!==0, (b.blink & m)!==0);
      }
      setLed('l16a',    (b.pa & 1)!==0, (b.pb & 1)!==0);
      setLed('l16b',    (b.pa & 2)!==0, (b.pb & 2)!==0);
      setLed('l16c',    (b.pa & 4)!==0, (b.pb & 4)!==0);
      setLed('l16d',    (b.pa & 8)!==0, (b.pb & 8)!==0);
      setLed('l16ac',   (b.solid & 0x00200000)!==0, (b.blink & 0x00200000)!==0);
      setLed('l16flt',  (b.solid & 0x00080000)!==0, (b.blink & 0x00080000)!==0);
      setLed('l16bell', (b.solid & 0x00100000)!==0, (b.blink & 0x00100000)!==0);
      setLed('l16moon', (b.solid & 0x00010000)!==0, (b.blink & 0x00010000)!==0);
      $('sRaw').textContent='0x'+(b.raw>>>0).toString(16).padStart(8,'0');
      $('sSniff').textContent='0x'+b.sniff.toString(16).padStart(2,'0')+' (DIP 0x'+b.ext.toString(16).toUpperCase()+')';
    } else {
      const zMasks=[0x0001,0x0002,0x0004,0x0008,0x0010,0x0020,0x0100,0x0200];
      for(let i=0;i<8;i++) setLed('z'+(i+1), (b.solid&zMasks[i])!==0, (b.blink&zMasks[i])!==0);
      setLed('ls1', (b.solid&0x0040)!==0, (b.blink&0x0040)!==0);
      setLed('lm',  (b.solid&0x2000)!==0, (b.blink&0x2000)!==0);
      setLed('ls2', (b.solid&0x4000)!==0, (b.blink&0x4000)!==0);
      setLed('lbat',(b.solid&0x1000)!==0, (b.blink&0x1000)!==0);
      $('sRaw').textContent='0x'+(b.raw&0xFFFF).toString(16).padStart(4,'0');
      $('sSniff').textContent='0x'+b.sniff.toString(16).padStart(2,'0');
    }

    $('sBits').textContent=b.bits?b.bits:'-';
    $('sPkts').textContent=b.pkts;
    $('sGl').textContent=b.gl;

    isRunning = j.run;
    hasCsv = j.up_n > 0;
    const jp=$('jobPill');
    if(j.run){
      jp.className='pill info';
      if(j.type===6) jp.textContent='Reading History';
      else if(j.type===7) jp.textContent='Reading Faults';
      else if(j.type===9) jp.textContent='Reading Tamper';
      else if(j.type===8) jp.textContent='Sending Cmd';
      else jp.textContent='Running (Addr '+j.addr+')';
    }
    else if(j.err){jp.className='pill err';jp.textContent='Error';}
    else if(j.done){jp.className='pill ok';jp.textContent='Complete';}
    else{jp.className='pill';jp.textContent='Idle';}

    const pct = j.total>0 ? Math.round((j.done_n*100)/j.total) : 0;
    $('pFill').style.width = pct+'%';
    $('progCount').textContent = j.done_n+' / '+j.total + (j.run && j.digs>1 ? ('  [digit '+j.dig+'/'+j.digs+']') : '');
    $('cRead').textContent=j.read_n;
    $('cWr').textContent=j.wr_n;
    $('cVer').textContent=j.ver_n;
    $('cUnch').textContent=j.unch_n;
    $('cSkip').textContent=j.skip_n;
    $('cErr').textContent=j.err_n;

    const sm=$('statusMsg');
    sm.textContent=j.msg||'Idle';
    sm.className='msg'+(j.err?' err':(j.done&&!j.abort?' ok':''));

    if(j.probe){
      $('probeMsg').style.display='block';
      $('probeMsg').textContent=j.probe;
    }

    const dl=$('btnDl');
    if(j.has_read && !j.run){dl.style.pointerEvents='auto';dl.style.opacity='1';}
    else if(j.has_read){dl.style.pointerEvents='auto';dl.style.opacity='.75';}
    else{dl.style.pointerEvents='none';dl.style.opacity='.42';}

    if(d.flt) renderFaults(d.flt.has, d.flt.mask);
    if(d.tmp) renderTamper(d.tmp.has, d.tmp.mask);

    if(!cfgLoaded){
      cfgLoaded=true;
      $('cfgGap').value=c.gap; $('cfgSettle').value=c.settle; $('cfgHold').value=c.hold;
      $('cVprog').checked=c.vprog; $('cVwr').checked=c.vwr;
      $('cKeep160').checked=c.keep160; $('cFast0').checked=c.fast0;
      $('cNoDial').checked=c.nodial; $('cAllow410').checked=c.allow410;
      $('dipA').checked=(c.pmask&1)!==0;
      $('dipB').checked=(c.pmask&2)!==0;
      $('dipC').checked=(c.pmask&4)!==0;
      $('dipD').checked=(c.pmask&8)!==0;
      $('dipHex').textContent='Mask: 0x'+c.pmask.toString(16).toUpperCase();
      $('kEr').value='0x'+c.c_er.toString(16).padStart(2,'0');
      $('kA').value='0x'+c.c_a.toString(16).padStart(2,'0');
      $('k10').value='0x'+c.c_10.toString(16).padStart(2,'0');
      $('kB').value='0x'+c.c_b.toString(16).padStart(2,'0');
      $('kC').value='0x'+c.c_c.toString(16).padStart(2,'0');
      $('kD').value='0x'+c.c_d.toString(16).padStart(2,'0');
      $('kE').value='0x'+c.c_e.toString(16).padStart(2,'0');
      $('kF').value='0x'+c.c_f.toString(16).padStart(2,'0');
      applyPanelUI();
    }

    updateButtons();
    if(j.rev !== lastRev){
      lastRev = j.rev;
      fetchRows();
    }
    if(d.hist && d.hist.rev !== lastHistRev){
      lastHistRev = d.hist.rev;
      fetchHistory();
    }
  }catch(e){}
}

setInterval(poll, 450);
poll();
</script>
</body>
</html>
)rawliteral";

}  // namespace micron8z
