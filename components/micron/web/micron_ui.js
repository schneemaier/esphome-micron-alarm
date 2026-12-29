/* Micron Alarm MX-900 Embedded ESPHome Web UI
 * Source file for components/micron/micron_web_ui.h (generated via build_web_ui.py).
 * Zero external dependencies; designed to fit in <8 KB gzipped PROGMEM on ESP8266.
 */
(() => {
  "use strict";

  const KEYS = [
    [218, 52, 28, 14, 16.5, [["1", 0x48], ["2", 0x28], ["3", 0x18]]],
    [269, 52, 28, 14, 16.5, [["4", 0x44], ["5", 0x24], ["6", 0x14]]],
    [320, 52, 28, 14, 16.5, [["7", 0x42], ["8", 0x22], ["9", 0x12]]],
    [371, 52, 28, 14, 16.5, [["*", 0x41], ["0", 0x21], ["#", 0x11]]],
    [420, 38, 24, 12, 13.5, [["F1", 0x09], ["F2", 0x0a], ["F3", 0x0b]]],
  ];
  const COL_X = [72, 140, 208];
  const Z8_MASKS = [0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x0100, 0x0200];
  const THEMES = {
    cyan: ["#24d3f5", "#13bee6", "#0ca9d3", "#09212c", "rgba(9,33,44,.09)", "#9ef06c", "#7dd94a", "#64be36", "#4d9829", "#15260e"],
    teal: ["#7bbdce", "#62a9bc", "#4f93a6", "#132c36", "rgba(19,44,54,.10)", "#eef9b8", "#dff09a", "#cbe07d", "#9db358", "#232a14"],
  };

  let theme = localStorage.getItem("mx_theme") === "teal" ? "teal" : "cyan";
  let soundOn = localStorage.getItem("mx_sound") !== "0";
  let showHex = false;
  let paused = false;
  let autoScroll = true;
  let uploading = false;
  let pollTimer = null;
  let inflight = false;
  let es = null;
  let logLines = [];
  const MAX_LOGS = 500;
  const zoneNames = {};
  const outNames = {};
  let lastState = null;
  let otaEnabled = true;
  let audioCtx = null;
  let lastBeepCount = null;
  let panelOsc = null;
  let panelGain = null;
  let panelToneWatchdog = null;

  const $ = (id) => document.getElementById(id);
  const hex = (v, n) => "0x" + ((v >>> 0).toString(16).padStart(n, "0"));
  const tri = (st, bl, m) => ((bl & m) !== 0 ? 2 : (st & m) !== 0 ? 1 : 0);

  function fmtUptime(s) {
    s = Math.max(0, s | 0);
    const d = (s / 86400) | 0;
    const h = ((s % 86400) / 3600) | 0;
    const m = ((s % 3600) / 60) | 0;
    const sc = s % 60;
    return (d ? d + "d " : "") + (h || d ? h + "h " : "") + m + "m " + sc + "s";
  }

  function ensureAudio() {
    try {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return null;
      if (!audioCtx) audioCtx = new AC();
      if (audioCtx.state === "suspended") audioCtx.resume();
      return audioCtx;
    } catch (_) {
      return null;
    }
  }

  function beep(freq, durMs, vol) {
    if (!soundOn) return;
    try {
      const ctx = ensureAudio();
      if (!ctx) return;
      const o = ctx.createOscillator();
      const g = ctx.createGain();
      const t = ctx.currentTime;
      const d = (durMs || 24) / 1000;
      o.type = "square";
      o.frequency.value = freq || 1800;
      g.gain.setValueAtTime(vol || 0.018, t);
      g.gain.exponentialRampToValueAtTime(0.0001, t + d);
      o.connect(g);
      g.connect(ctx.destination);
      o.start(t);
      o.stop(t + d);
    } catch (_) {}
  }

  function stopPanelTone() {
    if (panelToneWatchdog) {
      clearTimeout(panelToneWatchdog);
      panelToneWatchdog = null;
    }
    if (panelOsc) {
      try {
        panelOsc.stop();
        panelOsc.disconnect();
      } catch (_) {}
      panelOsc = null;
    }
    if (panelGain) {
      try { panelGain.disconnect(); } catch (_) {}
      panelGain = null;
    }
  }

  function startPanelTone() {
    if (!soundOn) return;
    try {
      const ctx = ensureAudio();
      if (!ctx || ctx.state !== "running") return;
      if (!panelOsc) {
        panelOsc = ctx.createOscillator();
        panelGain = ctx.createGain();
        panelOsc.type = "square";
        panelOsc.frequency.value = 3000;
        panelGain.gain.setValueAtTime(0.042, ctx.currentTime);
        panelOsc.connect(panelGain);
        panelGain.connect(ctx.destination);
        panelOsc.start();
      }
      if (panelToneWatchdog) clearTimeout(panelToneWatchdog);
      panelToneWatchdog = setTimeout(stopPanelTone, 1800);
    } catch (_) {}
  }

  function playPanelPulses(count) {
    if (!soundOn || count <= 0) return;
    const n = Math.min(count, 4);
    try {
      const ctx = ensureAudio();
      if (!ctx || ctx.state !== "running") return;
      const t0 = ctx.currentTime;
      for (let i = 0; i < n; i++) {
        const s = t0 + i * 0.145;
        const o = ctx.createOscillator();
        const g = ctx.createGain();
        o.type = "square";
        o.frequency.value = 3000;
        g.gain.setValueAtTime(0.042, s);
        g.gain.setValueAtTime(0.042, s + 0.075);
        g.gain.exponentialRampToValueAtTime(0.0001, s + 0.09);
        o.connect(g);
        g.connect(ctx.destination);
        o.start(s);
        o.stop(s + 0.095);
      }
    } catch (_) {}
  }

  function syncPanelAudio(ok, bp, bc) {
    const prev = lastBeepCount;
    lastBeepCount = bc;
    if (!ok || !soundOn || document.hidden) {
      stopPanelTone();
      return;
    }
    const delta = prev === null ? 0 : ((bc - prev) >>> 0);
    if (bp !== 0) {
      startPanelTone();
    } else {
      stopPanelTone();
      if (delta > 0) playPanelPulses(delta);
    }
  }

  function buildZonesSvg() {
    let s = "";
    for (let i = 1; i <= 16; i++) {
      const r = i <= 8 ? 0 : 1;
      const c = (i - 1) % 8;
      const x = (46 + c * 23.85).toFixed(2);
      const y = r ? "75.5" : "56.5";
      const cx = (46 + c * 23.85 + 10.625).toFixed(2);
      const cy = r ? "83.8" : "64.8";
      s += `<g class="z" id="z${i}" data-z="${i}"><title>Zone ${i}</title><rect class="zb" x="${x}" y="${y}" width="21.25" height="15.5" rx="2.2"/><text class="zn${i > 9 ? " w" : ""}" x="${cx}" y="${cy}">${i}</text></g>`;
    }
    return s;
  }

  function buildKeysSvg() {
    let s = "";
    for (const [cy, w, h, r, fs, row] of KEYS) {
      row.forEach(([lbl, code], ci) => {
        const cx = COL_X[ci];
        const x = cx - w / 2;
        const y = cy - h / 2;
        const dy = lbl === "*" ? 3.5 : 1;
        const f = lbl === "*" ? 22 : fs;
        s += `<g class="mk" data-c="${code}" data-k="${lbl}" role="button" tabindex="0" aria-label="Key ${lbl}">` +
          `<rect class="kw" x="${x - 2.2}" y="${y - 2}" width="${w + 4.4}" height="${h + 4.4}" rx="${r + 2}"/>` +
          `<rect class="kc" x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}"/>` +
          `<rect class="ks" x="${x + 4}" y="${y + 2.2}" width="${w - 8}" height="${Math.max(6, h * 0.34).toFixed(1)}" rx="${(r * 0.6).toFixed(1)}"/>` +
          `<text class="kl" x="${cx}" y="${cy + dy}" font-size="${f}">${lbl}</text></g>`;
      });
    }
    return s;
  }

  function applyTheme() {
    const t = THEMES[theme];
    const r = document.documentElement.style;
    ["l0", "l1", "l2", "li", "lg", "k0", "k1", "k2", "ks", "kt"].forEach((k, i) => r.setProperty("--" + k, t[i]));
    if ($("gL0")) {
      $("gL0").setAttribute("stop-color", t[0]);
      $("gL1").setAttribute("stop-color", t[1]);
      $("gL2").setAttribute("stop-color", t[2]);
      $("gK0").setAttribute("stop-color", t[5]);
      $("gK1").setAttribute("stop-color", t[6]);
      $("gK2").setAttribute("stop-color", t[7]);
    }
    if ($("btnTheme")) $("btnTheme").textContent = theme === "cyan" ? "LCD: Cyan" : "LCD: Teal";
  }

  function setClass(el, base, st) {
    if (!el) return;
    el.setAttribute("class", base + (st === 1 ? " on" : st === 2 ? " bl" : ""));
  }

  function renderState(d) {
    lastState = d;
    if (d.nm) {
      $("devTitle").textContent = d.nm;
      document.title = d.nm + " — Micron MX-900";
    }
    if (d.v) $("verBadge").textContent = "v" + d.v;
    if (typeof d.ota !== "undefined") {
      otaEnabled = !!d.ota;
      updateOtaUi();
    }

    const ok = !!d.ok;
    const bt = d.bt | 0;
    const st = d.st >>> 0;
    const bl = d.bl >>> 0;
    const pa = (d.pa | 0) & 0x0f;
    const pb = (d.pb | 0) & 0x0f;

    $("mxWrap").classList.toggle("off", !ok);
    $("boardBadge").textContent = bt === 16 ? "16-Zone (Z16040C)" : bt === 8 ? "8-Zone (Z8020C)" : "Detecting…";
    $("busDot").className = "dot " + (ok ? "ok" : "err");
    $("busLabel").textContent = ok ? "Bus Online" : "Bus Offline";

    // Zones 1..16
    for (let i = 1; i <= 16; i++) {
      let zs = 0;
      if (ok) {
        if (bt === 16) zs = tri(st, bl, (1 << (16 - i)) >>> 0);
        else if (bt === 8 && i <= 8) zs = tri(st, bl, Z8_MASKS[i - 1]);
      }
      setClass($("z" + i), "z", zs);
    }

    // Status icons + Partitions A..D
    let pwr = 0, flt = 0, ring = false, moon = 0, armed = false, beepAct = false;
    let pSt = [0, 0, 0, 0];
    if (ok) {
      if (bt === 16) {
        pwr = tri(st, bl, 0x00200000);
        flt = tri(st, bl, 0x00080000);
        ring = ((st | bl) & 0x00100000) !== 0;
        moon = tri(st, bl, 0x00010000);
        for (let i = 0; i < 4; i++) pSt[i] = tri(pa, pb, 1 << i);
        armed = ((pa | pb) !== 0) || (((st | bl) & 0x00040000) !== 0);
        beepAct = ((st | bl) & 0x0f000000) !== 0;
      } else if (bt === 8) {
        pwr = ((st | bl) & 0x1000) !== 0 ? 2 : ((st | bl) & 0x2000) !== 0 ? 1 : 0;
        flt = (bl & 0x2000) !== 0 ? 2 : 0;
        ring = ((bl & 0x4040) !== 0) && ((bl & 0x033f) !== 0);
        moon = tri(st, bl, 0x0400);
        pSt[0] = tri(st, bl, 0x0040);
        pSt[1] = tri(st, bl, 0x4000);
        armed = ((st | bl) & 0x4040) !== 0;
        beepAct = ((st | bl) & 0x8080) !== 0;
      }
    }

    const am = ok ? (d.am | 0) : 0;
    const isArming = ok && !ring && d.sr !== 1 && (am === 1 || (bt === 16 && pb !== 0));
    const isPending = ok && !ring && d.sr !== 1 && !isArming && am === 2;

    setClass($("iPwr"), "ic", pwr);
    setClass($("iFlt"), "ic", flt);
    $("iBell").setAttribute("class", "ic" + (ring ? " ring" : ""));
    setClass($("iMoon"), "ic", moon);
    $("iLock").setAttribute("class", "ic " + (ring ? "on la" : isArming ? "bl lc" : armed ? "on lc" : "on lo"));
    ["pA", "pB", "pC", "pD"].forEach((id, i) => setClass($(id), "pl", pSt[i]));

    // Status pill
    const pill = $("stPill");
    const lbl = $("stLbl");
    let cls = "pill";
    let txt = "Disarmed";
    let dSt = "Disarmed";
    const act = ["A", "B", "C", "D"].filter((_, i) => pSt[i] > 0).join("");
    if (!ok) {
      cls += " off";
      txt = "Panel Offline";
      dSt = "Offline";
    } else if (ring || d.sr === 1) {
      cls += " alm";
      txt = "ALARM TRIGGERED";
      dSt = "ALARM TRIGGERED";
    } else if (isArming) {
      cls += " amg";
      txt = moon ? "Arming Night" : ("Arming" + (act ? " (" + act + ")" : ""));
      dSt = "Arming (Exit Delay)";
    } else if (isPending) {
      cls += " pnd";
      txt = "Entry Delay" + (act ? " (" + act + ")" : "");
      dSt = "Entry Delay";
    } else if (moon) {
      cls += " ngt";
      txt = "Night Armed";
      dSt = "Night Armed";
    } else if (armed) {
      cls += " arm";
      txt = "Armed" + (act ? " (" + act + ")" : "");
      dSt = txt;
    }
    pill.className = cls;
    lbl.textContent = txt;
    $("dState").textContent = dSt;
    $("dState").className = "dv" + (ring || d.sr === 1 ? " err" : "");

    // Live panel beeper badge + WebAudio piezo tone
    const bp = ok ? ((d.bp | 0) & 0x0f) : 0;
    const bc = (d.bc >>> 0);
    syncPanelAudio(ok, bp, bc);
    const beepShown = bp !== 0 || beepAct;
    const bpLetters = ["A", "B", "C", "D"].filter((_, i) => ((bp >> i) & 1) !== 0).join("");
    $("beepTag").textContent = bpLetters ? ("BEEP " + bpLetters) : "BEEP";
    $("beepTag").classList.toggle("show", beepShown);

    // Keypad history
    const hist = showHex ? (d.kh || "—") : (d.kp || "—");
    $("kpHist").textContent = hist;

    // 16-zone DIP partition toggles (hidden on 8-zone panels)
    const dipCard = $("dipCard");
    if (dipCard) dipCard.style.display = bt === 16 ? "" : "none";
    const pm = (d.pm | 0) & 0x0f;
    for (let i = 0; i < 4; i++) {
      const cb = $("dip" + i);
      if (cb) cb.checked = ((pm >> i) & 1) !== 0;
    }
    $("dipHint").textContent = "Mask: " + hex(pm, 1) + " (YAML default: " + hex((d.dpm | 0) & 0x0f, 1) + ") — saved to flash";

    // Optional 8-channel PCF8574 expander inputs (hidden when not installed)
    const expCard = $("expCard");
    const exOn = !!d.ex;
    if (expCard) {
      expCard.style.display = exOn ? "" : "none";
      if (exOn) {
        const ea = (d.ea | 0) || 0x20;
        const ov = (d.ov | 0) & 0xff;
        const chip = ea >= 0x38 && ea <= 0x3f ? "PCF8574A" : "PCF8574";
        $("expAddr").textContent = chip + " @ " + hex(ea, 2);
        const pgmMax = bt === 16 ? 4 : bt === 8 ? 2 : 0;
        for (let i = 0; i < 8; i++) {
          const el = $("exp" + i);
          if (!el) continue;
          const active = ((ov >> i) & 1) !== 0;
          el.classList.toggle("on", active);
          const defLbl = pgmMax ? (i < pgmMax ? "OUT" + (i + 1) : "AUX" + (i + 1)) : "IN" + (i + 1);
          const nm = outNames[i + 1];
          el.title = nm ? ("IN" + (i + 1) + ": " + nm + (active ? " (ACTIVE)" : " (Idle)")) : (defLbl + (active ? " (ACTIVE)" : " (Idle)"));
          const sp = el.querySelector(".en");
          if (sp) sp.textContent = defLbl;
          const stEl = el.querySelector(".es");
          if (stEl) stEl.textContent = active ? "ON" : "OFF";
        }
      }
    }

    // Diagnostics
    const br = d.br | 0;
    $("dHw").textContent = br === 2 ? "Rev 2.0 (Active)" : br === 3 ? "Rev 2.0 (Passive)" : "Rev 1.0 (Passive)";
    $("dExp").textContent = exOn ? (((d.ea | 0) >= 0x38 ? "PCF8574A @ " : "PCF8574 @ ") + hex((d.ea | 0) || 0x20, 2)) : "Not installed";
    $("dBoard").textContent = bt ? bt + "-Zone" : "Unknown";
    $("dSiren").textContent = d.sr < 0 ? "N/A" : d.sr ? "ACTIVE" : "Idle";
    $("dSiren").className = "dv" + (d.sr === 1 ? " err" : "");
    $("dRaw").textContent = bt === 16 && Array.isArray(d.sf)
      ? "A:" + (d.sf[0] >>> 0).toString(16).padStart(8, "0") +
        " B:" + (d.sf[1] >>> 0).toString(16).padStart(8, "0") +
        " C:" + (d.sf[2] >>> 0).toString(16).padStart(8, "0") +
        " D:" + (d.sf[3] >>> 0).toString(16).padStart(8, "0")
      : hex(st, bt === 16 ? 8 : 4);
    $("dBlink").textContent = hex(bl, bt === 16 ? 8 : 4);
    $("dPkts").textContent = (d.pk >>> 0) + " / " + (d.gl >>> 0) + " / " + (d.cs >>> 0);
    $("dHeap").textContent = d.hp ? ((d.hp / 1024).toFixed(1) + " KB") : "—";
    $("dUp").textContent = fmtUptime(d.up || 0);
  }

  function updateOtaUi() {
    $("otaWarn").style.display = otaEnabled ? "none" : "block";
    $("otaBtn").disabled = !otaEnabled || uploading || !$("otaFile").files.length;
  }

  async function fetchState() {
    if (inflight || uploading) return;
    inflight = true;
    try {
      const r = await fetch("/micron/state", { cache: "no-store" });
      if (r.ok) renderState(await r.json());
    } catch (_) {
    } finally {
      inflight = false;
    }
  }

  function startPolling() {
    stopPolling();
    const tick = () => {
      fetchState();
      pollTimer = setTimeout(tick, document.hidden ? 2000 : 750);
    };
    tick();
  }

  function stopPolling() {
    if (pollTimer) {
      clearTimeout(pollTimer);
      pollTimer = null;
    }
  }

  async function sendKey(code, el) {
    beep(1800, 22, 0.018);
    if (el) {
      el.classList.add("pr");
      setTimeout(() => el.classList.remove("pr"), 130);
    }
    try {
      await fetch("/micron/key?code=" + code, { method: "POST" });
      setTimeout(fetchState, 160);
    } catch (_) {}
  }

  async function sendPress(keys) {
    const clean = (keys || "").trim();
    if (!clean) return;
    beep(1800, 24, 0.018);
    try {
      const r = await fetch("/micron/press?keys=" + encodeURIComponent(clean), { method: "POST" });
      if (r.ok) {
        $("seqIn").value = "";
        setTimeout(fetchState, 220);
      }
    } catch (_) {}
  }

  async function savePartitions(reset) {
    let url = "/micron/partitions";
    if (reset) {
      url += "?reset=1";
    } else {
      let m = 0;
      for (let i = 0; i < 4; i++) if ($("dip" + i).checked) m |= (1 << i);
      url += "?mask=" + m;
    }
    try {
      await fetch(url, { method: "POST" });
      setTimeout(fetchState, 120);
    } catch (_) {}
  }

  // ANSI log line renderer (safe DOM nodes, zero innerHTML injection)
  const ANSI_MAP = { "31": "le", "33": "lw", "32": "li", "36": "ld", "35": "lc", "37": "lv" };
  function parseLogLevel(raw) {
    if (raw.includes("[E]")) return "le";
    if (raw.includes("[W]")) return "lw";
    if (raw.includes("[I]")) return "li";
    if (raw.includes("[C]")) return "lc";
    if (raw.includes("[D]")) return "ld";
    if (raw.includes("[V]")) return "lv";
    const m = raw.match(/\x1b\[[0-9;]*?(3[1-7])m/);
    return m ? (ANSI_MAP[m[1]] || "ld") : "";
  }

  function stripAnsi(s) {
    return s.replace(/\x1b\[[0-9;]*m/g, "");
  }

  function appendLog(raw) {
    const clean = stripAnsi(raw);
    const ts = new Date().toTimeString().slice(0, 8);
    const entry = { ts, text: clean, cls: parseLogLevel(raw) };
    logLines.push(entry);
    if (logLines.length > MAX_LOGS) logLines.shift();
    if (!paused) renderLogEntry(entry);
  }

  function matchesFilter(entry) {
    const q = ($("logFilter").value || "").trim().toLowerCase();
    return !q || entry.text.toLowerCase().includes(q);
  }

  function renderLogEntry(entry) {
    if (!matchesFilter(entry)) return;
    const box = $("logBox");
    const div = document.createElement("div");
    div.className = "ll " + entry.cls;
    const t = document.createElement("span");
    t.className = "lt";
    t.textContent = entry.ts + " ";
    div.appendChild(t);
    div.appendChild(document.createTextNode(entry.text));
    box.appendChild(div);
    while (box.childElementCount > MAX_LOGS) box.removeChild(box.firstChild);
    if (autoScroll) box.scrollTop = box.scrollHeight;
  }

  function rerenderLogs() {
    const box = $("logBox");
    box.textContent = "";
    for (const e of logLines) renderLogEntry(e);
  }

  let stateDebounce = null;
  function connectSse() {
    closeSse();
    if (uploading) return;
    es = new EventSource("/events");
    es.onopen = () => {
      $("sseDot").className = "dot ok";
      $("sseLbl").textContent = "Live";
    };
    es.onerror = () => {
      $("sseDot").className = "dot warn";
      $("sseLbl").textContent = "Reconnecting…";
    };
    es.addEventListener("ping", (ev) => {
      try {
        const p = JSON.parse(ev.data);
        if (p.title) {
          $("devTitle").textContent = p.title;
          document.title = p.title + " — Micron MX-900";
        }
        if (p.comment) $("devSub").textContent = p.comment;
        if (typeof p.ota === "boolean") {
          otaEnabled = p.ota;
          updateOtaUi();
        }
      } catch (_) {}
    });
    es.addEventListener("log", (ev) => appendLog(ev.data));
    es.addEventListener("state", (ev) => {
      let isBeepEv = false;
      try {
        const s = JSON.parse(ev.data);
        if (s && s.id && s.name && s.id.startsWith("binary_sensor-")) {
          if (/beep/i.test(s.id) || /beep/i.test(s.name)) isBeepEv = true;
          const m = s.name.match(/\bzone\s*(\d{1,2})\b/i) || s.id.match(/zone[_-]?(\d{1,2})\b/i);
          if (m) {
            const z = parseInt(m[1], 10);
            if (z >= 1 && z <= 16) {
              zoneNames[z] = s.name;
              const t = document.querySelector(`#z${z} title`);
              if (t) t.textContent = `Zone ${z}: ${s.name}`;
            }
          }
          const om = s.id.match(/(?:output|out|pgm|aux)[_-]?([1-8])\b/i) ||
                     s.name.match(/\b(?:output|out|pgm|aux)\s*([1-8])\b/i);
          if (om) {
            const oi = parseInt(om[1], 10);
            if (oi >= 1 && oi <= 8) outNames[oi] = s.name;
          }
        }
      } catch (_) {}
      if (isBeepEv && stateDebounce) {
        clearTimeout(stateDebounce);
        stateDebounce = null;
      }
      if (!stateDebounce) {
        stateDebounce = setTimeout(() => {
          stateDebounce = null;
          fetchState();
        }, isBeepEv ? 15 : 90);
      }
    });
  }

  function closeSse() {
    if (es) {
      es.close();
      es = null;
    }
  }

  function startOtaUpload() {
    const file = $("otaFile").files[0];
    if (!file || uploading) return;
    uploading = true;
    stopPanelTone();
    stopPolling();
    closeSse();
    updateOtaUi();

    const bar = $("otaBar");
    const st = $("otaSt");
    bar.style.width = "0%";
    bar.className = "pb-fill";
    st.className = "ota-st";
    st.textContent = "Uploading " + file.name + " (" + (file.size / 1024).toFixed(1) + " KB)…";

    const fd = new FormData();
    fd.append("update", file, file.name);
    const xhr = new XMLHttpRequest();
    xhr.open("POST", "/update", true);
    xhr.upload.onprogress = (e) => {
      if (e.lengthComputable) {
        const pct = Math.min(100, Math.round((e.loaded * 100) / e.total));
        bar.style.width = pct + "%";
        st.textContent = pct < 100 ? `Uploading… ${pct}% (${(e.loaded / 1024).toFixed(0)} / ${(e.total / 1024).toFixed(0)} KB)` : "Flashing firmware…";
      }
    };
    xhr.onload = () => {
      const txt = (xhr.responseText || "").trim();
      const ok = xhr.status >= 200 && xhr.status < 300 && !/fail/i.test(txt);
      if (ok) {
        bar.style.width = "100%";
        bar.classList.add("ok");
        st.className = "ota-st ok";
        st.textContent = (txt || "Update Successful!") + " Rebooting device…";
        waitReconnect();
      } else {
        bar.classList.add("err");
        st.className = "ota-st err";
        st.textContent = txt || ("OTA failed (HTTP " + xhr.status + ")");
        uploading = false;
        updateOtaUi();
        connectSse();
        startPolling();
      }
    };
    xhr.onerror = () => {
      bar.classList.add("err");
      st.className = "ota-st err";
      st.textContent = "Upload connection failed (check ota: platform: web_server)";
      uploading = false;
      updateOtaUi();
      connectSse();
      startPolling();
    };
    xhr.send(fd);
  }

  function waitReconnect() {
    let tries = 0;
    const probe = async () => {
      tries++;
      try {
        const r = await fetch("/micron/state", { cache: "no-store" });
        if (r.ok) {
          location.reload();
          return;
        }
      } catch (_) {}
      $("otaSt").textContent = "Device rebooting… waiting for reconnect (" + tries + "s)";
      if (tries < 60) setTimeout(probe, 1000);
      else {
        uploading = false;
        updateOtaUi();
        connectSse();
        startPolling();
      }
    };
    setTimeout(probe, 3000);
  }

  function mount() {
    if (!document.querySelector('meta[name="viewport"]')) {
      const m = document.createElement("meta");
      m.name = "viewport";
      m.content = "width=device-width,initial-scale=1";
      document.head.appendChild(m);
    }

    const style = document.createElement("style");
    style.textContent = `
*{box-sizing:border-box}
:root{--bg:#0f172a;--card:#1e293b;--bd:#334155;--tx:#f1f5f9;--mu:#94a3b8;--ac:#38bdf8;--ok:#22c55e;--wr:#f59e0b;--er:#ef4444}
body{margin:0;background:var(--bg);color:var(--tx);font:14px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
.app{max-width:1240px;margin:0 auto;padding:14px;display:flex;flex-direction:column;gap:14px}
.hdr{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:10px;background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:10px 14px}
.hdr-l{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.hdr h1{margin:0;font-size:17px;font-weight:700}
.sub{color:var(--mu);font-size:12px}
.hdr-r{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.badge{display:inline-flex;align-items:center;gap:6px;padding:3px 9px;border-radius:999px;background:#0f172a;border:1px solid var(--bd);font-size:12px;font-weight:600}
.dot{width:8px;height:8px;border-radius:50%;background:#64748b;display:inline-block}
.dot.ok{background:var(--ok)}.dot.warn{background:var(--wr)}.dot.err{background:var(--er)}
.top{display:grid;grid-template-columns:360px 1fr;gap:14px;align-items:start}
@media(max-width:860px){.top{grid-template-columns:1fr}}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:14px;display:flex;flex-direction:column;gap:10px}
.card h2{margin:0;font-size:14px;font-weight:700;letter-spacing:.02em;display:flex;align-items:center;justify-content:space-between;gap:8px}
.right-col{display:flex;flex-direction:column;gap:14px}
.mx-card{align-items:center}
.mx-wrap{width:100%;max-width:320px;position:relative;user-select:none;-webkit-user-select:none}
svg.mx{width:100%;height:auto;display:block;filter:drop-shadow(0 8px 18px rgba(0,0,0,.38))}
.z .zb{fill:var(--lg)}.z.on .zb{fill:var(--li)}.z.bl .zb{fill:var(--li);animation:bl .55s steps(2,start) infinite}
.z .zn{fill:var(--l1);font:800 11.2px/1 "Roboto Condensed","Arial Narrow",Arial,sans-serif;text-anchor:middle;dominant-baseline:central;pointer-events:none}
.z .zn.w{font-size:10px;letter-spacing:-.5px}
.z{cursor:pointer}.z:hover .zb{stroke:var(--li);stroke-width:.9}
.ic{color:var(--lg);stroke:currentColor;fill:none}.ic .so{fill:currentColor;stroke:none}
.ic.on{color:var(--li)}.ic.bl{color:var(--li);animation:bl .55s steps(2,start) infinite}.ic.ring{color:var(--li)}
.bcl,.bcr{fill:currentColor;stroke:none;opacity:0}.ic:not(.ring) .bcl{opacity:1}
.ic.ring .bcl{opacity:1;animation:la .55s steps(2,start) infinite}.ic.ring .bcr{opacity:1;animation:lb .55s steps(2,start) infinite}
.lso,.lsc{opacity:0}.lo .lso{opacity:1}.lc .lsc{opacity:1}
.la .lsc{opacity:1;animation:la .55s steps(2,start) infinite}.la .lso{opacity:1;animation:lb .55s steps(2,start) infinite}
.pg{stroke:var(--li);stroke-opacity:.55;stroke-width:1.05;fill:none}
.pl{font:800 11.5px/1 Roboto,Arial,sans-serif;text-anchor:middle;dominant-baseline:central;fill:var(--lg)}
.pl.on{fill:var(--li)}.pl.bl{fill:var(--li);animation:bl .55s steps(2,start) infinite}
.off-b{display:none}.mx-wrap.off .off-b{display:block}.mx-wrap.off .lcd-c{opacity:.22}
.mk{cursor:pointer;outline:none;transition:transform 65ms ease;transform-box:fill-box;transform-origin:center}
.mk .kw{fill:rgba(100,104,108,.22);stroke:rgba(255,255,255,.72);stroke-width:.8}
.mk .kc{fill:url(#gK);stroke:var(--ks);stroke-width:1.1;filter:drop-shadow(0 1.4px 2px rgba(0,0,0,.22))}
.mk .ks{fill:rgba(255,255,255,.36);pointer-events:none}
.mk .kl{fill:var(--kt);font:700 16px/1 Roboto,Arial,sans-serif;text-anchor:middle;dominant-baseline:central;pointer-events:none}
.mk:hover .kc,.mk:focus-visible .kc{filter:drop-shadow(0 0 6px rgba(130,230,76,.75))}
.mk:active,.mk.pr{transform:translateY(1.2px) scale(.97)}
@keyframes bl{0%,49%{opacity:1}50%,100%{opacity:.14}}
@keyframes la{0%,49%{opacity:1}50%,100%{opacity:0}}
@keyframes lb{0%,49%{opacity:0}50%,100%{opacity:1}}
.mx-foot{width:100%;max-width:320px;display:flex;flex-direction:column;gap:8px}
.row{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}
.pill{display:inline-flex;align-items:center;gap:6px;padding:3px 10px;border-radius:999px;font-size:12px;font-weight:700;background:rgba(34,197,94,.16);color:#86efac}
.pill .dot{background:var(--ok)}
.pill.arm{background:rgba(245,158,11,.18);color:#fcd34d}.pill.arm .dot{background:var(--wr)}
.pill.amg{background:rgba(56,189,248,.20);color:#7dd3fc}.pill.amg .dot{background:var(--ac);animation:bl .65s steps(2,start) infinite}
.pill.pnd{background:rgba(249,115,22,.22);color:#fdba74}.pill.pnd .dot{background:#f97316;animation:bl .55s steps(2,start) infinite}
.pill.ngt{background:rgba(99,102,241,.22);color:#c7d2fe}.pill.ngt .dot{background:#818cf8}
.pill.alm{background:rgba(239,68,68,.22);color:#fca5a5}.pill.alm .dot{background:var(--er);animation:bl .5s steps(2,start) infinite}
.pill.off{background:rgba(148,163,184,.16);color:#cbd5e1}.pill.off .dot{background:#94a3b8}
.btag{display:none;padding:2px 7px;border-radius:6px;font-size:11px;font-weight:700;background:rgba(245,158,11,.22);color:#fcd34d}
.btag.show{display:inline-block}
.hint{min-height:16px;font-size:12px;color:var(--mu);text-align:center}
.seq{display:flex;gap:6px}
input[type=text]{flex:1;min-width:0;background:#0f172a;color:var(--tx);border:1px solid var(--bd);border-radius:8px;padding:7px 10px;font:13px ui-monospace,SFMono-Regular,Menlo,monospace}
input[type=text]:focus{outline:none;border-color:var(--ac)}
button,.btn{background:#0ea5e9;color:#fff;border:0;border-radius:8px;padding:7px 12px;font-size:12.5px;font-weight:600;cursor:pointer}
button:hover:not(:disabled){filter:brightness(1.1)}
button:disabled{opacity:.45;cursor:not-allowed}
button.sec{background:#334155;color:var(--tx)}
button.sm{padding:4px 9px;font-size:11.5px}
.hist{display:flex;align-items:center;justify-content:space-between;gap:8px;background:#0f172a;border:1px solid var(--bd);border-radius:8px;padding:6px 9px;font-size:12px}
.hist code{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;color:#e2e8f0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.drop{border:1.5px dashed #475569;border-radius:10px;padding:14px;text-align:center;cursor:pointer;background:#0f172a;transition:border-color .15s}
.drop:hover,.drop.drag{border-color:var(--ac)}
.drop input{display:none}
.drop-fn{font-weight:600;font-size:13px;color:var(--tx)}.drop-sub{font-size:11.5px;color:var(--mu);margin-top:2px}
.pb{height:8px;background:#0f172a;border-radius:99px;overflow:hidden;border:1px solid var(--bd)}
.pb-fill{height:100%;width:0;background:var(--ac);transition:width .12s}.pb-fill.ok{background:var(--ok)}.pb-fill.err{background:var(--er)}
.ota-st{font-size:12px;color:var(--mu);min-height:17px}.ota-st.ok{color:#86efac}.ota-st.err{color:#fca5a5}
.warn-box{display:none;background:rgba(245,158,11,.13);border:1px solid rgba(245,158,11,.45);border-radius:8px;padding:8px 10px;font-size:12px;color:#fde68a}
.warn-box code{display:block;margin-top:4px;background:#0f172a;padding:5px 7px;border-radius:6px;color:#e2e8f0;white-space:pre}
.dips{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
.dip{display:flex;align-items:center;justify-content:center;gap:6px;background:#0f172a;border:1px solid var(--bd);border-radius:8px;padding:7px 6px;cursor:pointer;font-weight:700;font-size:12.5px}
.dip input{accent-color:var(--ac);width:15px;height:15px}
.exps{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px}
@media(max-width:480px){.exps{grid-template-columns:repeat(2,minmax(0,1fr))}}
.exp-ch{display:flex;align-items:center;justify-content:space-between;gap:6px;background:#0f172a;border:1px solid var(--bd);border-radius:8px;padding:6px 8px;font-size:12px;transition:border-color .15s,background .15s}
.exp-ch .en{font-weight:700;color:var(--mu)}.exp-ch .es{font:700 10.5px ui-monospace,SFMono-Regular,Menlo,monospace;color:#64748b}
.exp-ch.on{background:rgba(56,189,248,.16);border-color:var(--ac)}.exp-ch.on .en{color:#e0f2fe}.exp-ch.on .es{color:var(--ac)}
.dg{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px 12px;font-size:12px}
@media(max-width:520px){.dg{grid-template-columns:1fr}}
.di{display:flex;justify-content:space-between;gap:8px;padding:4px 0;border-bottom:1px solid rgba(51,65,85,.6)}
.dk{color:var(--mu)}.dv{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;color:var(--tx);text-align:right;word-break:break-all}.dv.err{color:#fca5a5;font-weight:700}
.log-bar{display:flex;flex-wrap:wrap;align-items:center;gap:8px}
.log-bar input[type=text]{max-width:220px;padding:5px 8px;font-size:12px}
.chk{display:inline-flex;align-items:center;gap:5px;font-size:12px;color:var(--mu);cursor:pointer}
.log-box{height:300px;min-height:140px;resize:vertical;overflow:auto;background:#090d16;border:1px solid var(--bd);border-radius:8px;padding:8px 10px;font:12px/1.45 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;white-space:pre-wrap;word-break:break-word}
.ll{color:#cbd5e1}.lt{color:#64748b}.le{color:#f87171}.lw{color:#fbbf24}.li{color:#4ade80}.ld{color:#38bdf8}.lc{color:#c084fc}.lv{color:#94a3b8}
`;
    document.head.appendChild(style);

    document.body.innerHTML = `<div class="app">
  <header class="hdr">
    <div class="hdr-l">
      <div><h1 id="devTitle">Micron Alarm</h1><div class="sub" id="devSub">MX-900 ESPHome Interface</div></div>
      <span class="badge" id="verBadge">v0.5.0</span>
      <span class="badge" id="boardBadge">Detecting…</span>
      <span class="badge"><span class="dot" id="busDot"></span><span id="busLabel">Connecting…</span></span>
    </div>
    <div class="hdr-r">
      <button type="button" class="sec sm" id="btnTheme">LCD: Cyan</button>
      <button type="button" class="sec sm" id="btnSound">Sound: ON</button>
    </div>
  </header>

  <section class="top">
    <div class="card mx-card">
      <div class="mx-wrap off" id="mxWrap">
        <svg class="mx" viewBox="0 0 280 486" xmlns="http://www.w3.org/2000/svg" role="group" aria-label="Micron MX-900 Keypad">
          <defs>
            <linearGradient id="gB" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#faf9f6"/><stop offset="55%" stop-color="#f1efe9"/><stop offset="100%" stop-color="#e3e0d8"/></linearGradient>
            <linearGradient id="gZ" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#e6e9ed"/><stop offset="14%" stop-color="#f4f6f8"/><stop offset="52%" stop-color="#d5d9df"/><stop offset="92%" stop-color="#c4c9d0"/><stop offset="100%" stop-color="#d8dce2"/></linearGradient>
            <linearGradient id="gG" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#fff" stop-opacity=".72"/><stop offset="100%" stop-color="#fff" stop-opacity="0"/></linearGradient>
            <linearGradient id="gR" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#9ca3ab"/><stop offset="50%" stop-color="#b9bfc7"/><stop offset="100%" stop-color="#e4e7eb"/></linearGradient>
            <linearGradient id="gL" x1="0" y1="0" x2="0" y2="1"><stop id="gL0" offset="0%" stop-color="#24d3f5"/><stop id="gL1" offset="52%" stop-color="#13bee6"/><stop id="gL2" offset="100%" stop-color="#0ca9d3"/></linearGradient>
            <linearGradient id="gS" x1="0" y1="0" x2=".4" y2="1"><stop offset="0%" stop-color="#fff" stop-opacity=".22"/><stop offset="45%" stop-color="#fff" stop-opacity=".04"/><stop offset="100%" stop-color="#000" stop-opacity=".08"/></linearGradient>
            <linearGradient id="gK" x1="0" y1="0" x2="0" y2="1"><stop id="gK0" offset="0%" stop-color="#9ef06c"/><stop id="gK1" offset="55%" stop-color="#7dd94a"/><stop id="gK2" offset="100%" stop-color="#64be36"/></linearGradient>
            <clipPath id="cB"><path d="M 18,28 Q 18,14 34,13 Q 140,7 246,13 Q 262,14 262,28 L 262,448 Q 262,458 250,458 L 241,458 L 240,464 Q 239,469 231,470 Q 140,478 49,470 Q 41,469 40,464 L 39,458 L 30,458 Q 18,458 18,448 Z"/></clipPath>
          </defs>
          <path d="M 18,28 Q 18,14 34,13 Q 140,7 246,13 Q 262,14 262,28 L 262,448 Q 262,458 250,458 L 241,458 L 240,464 Q 239,469 231,470 Q 140,478 49,470 Q 41,469 40,464 L 39,458 L 30,458 Q 18,458 18,448 Z" fill="url(#gB)" stroke="#c9c7c0" stroke-width="1.5"/>
          <g clip-path="url(#cB)">
            <path d="M 16,8 L 264,8 L 264,158 C 204,158 168,166 124,174 C 82,181 48,182 16,182 Z" fill="url(#gZ)"/>
            <path d="M 22,15 Q 140,9 258,15 L 258,34 Q 140,28 22,34 Z" fill="url(#gG)"/>
            <path d="M 18,182 C 50,182 84,181 124,174 C 168,166 204,158 262,158" fill="none" stroke="#9ea4ac" stroke-width="1.25"/>
            <path d="M 18,183.4 C 50,183.4 84,182.4 124,175.4 C 168,167.4 204,159.4 262,159.4" fill="none" stroke="#fff" stroke-opacity=".78" stroke-width="1"/>
          </g>
          <text x="244" y="34" text-anchor="end" font-family="Roboto,Arial,sans-serif" font-size="13.5" font-weight="600" letter-spacing=".35" fill="#717780">micron</text>
          <rect x="33" y="43" width="214" height="100" rx="11" fill="url(#gR)" stroke="#adb3bc"/>
          <rect x="38" y="48" width="204" height="90" rx="7" fill="#5e6972"/>
          <rect x="41.5" y="51.5" width="197" height="83" rx="5" fill="url(#gL)"/>
          <rect x="41.5" y="51.5" width="197" height="83" rx="5" fill="url(#gS)" pointer-events="none"/>
          <g class="lcd-c">
            <g id="lcdZ">${buildZonesSvg()}</g>
            <g id="iPwr" class="ic" stroke-width="2" stroke-linecap="butt" stroke-linejoin="round"><title>AC Mains / Battery</title><line x1="46" y1="104.5" x2="50.5" y2="104.5" stroke-width="2.1"/><line x1="46" y1="110.5" x2="50.5" y2="110.5" stroke-width="2.1"/><path class="so" d="M 50.5,101.5 L 52.5,101.5 L 59.2,106.2 L 59.2,108.8 L 52.5,113.5 L 50.5,113.5 Z"/><path d="M 58.5,107.5 L 62,107.5 C 66.2,107.5 66.5,112.5 62.5,115.2 L 54.2,120.5 C 50.2,123.2 51.2,127.5 55.8,127.5 L 65.5,127.5" stroke-linecap="round"/></g>
            <g id="iFlt" class="ic" stroke-width="2.15" stroke-linecap="round" stroke-linejoin="round"><title>System Fault</title><path d="M 88,100.5 L 100,126.5 Q 101,128.5 98.5,128.5 L 77.5,128.5 Q 75,128.5 76,126.5 Z"/><line x1="88" y1="109.5" x2="88" y2="119.5" stroke-width="2.5"/><circle class="so" cx="88" cy="124.2" r="1.6"/></g>
            <g id="iBell" class="ic" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><title>Alarm Bell</title><circle class="so" cx="118" cy="100.8" r="1.7"/><path d="M 118,101.5 C 112.2,101.5 110.2,106.2 110,113 C 109.8,117.5 107.8,119.8 106.2,122.2"/><path d="M 118,101.5 C 123.8,101.5 125.8,106.2 126,113 C 126.2,117.5 128.2,119.8 129.8,122.2"/><path d="M 106.2,122.2 Q 118,118.2 129.8,122.2"/><path d="M 106.2,122.2 Q 106.8,124.8 109.2,125.8"/><path d="M 112.2,126.8 Q 118,128.2 123.8,126.8"/><path d="M 129.8,122.2 Q 129.2,124.8 126.8,125.8"/><path class="bcl" d="M 110.8,122.4 L 116.8,122.4 C 116.5,125.2 112.4,125.6 110.8,122.4 Z"/><path class="bcr" d="M 119.2,122.4 L 125.2,122.4 C 123.6,125.6 119.5,125.2 119.2,122.4 Z"/></g>
            <g id="iMoon" class="ic" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round"><title>Night Armed</title><path d="M 151.5,103.5 C 142.5,101.5 136.5,108.5 137.5,116.5 C 138.5,124.5 146,129 153.5,126 C 146.5,124.5 143.5,119.5 143.8,114 C 144.1,108.5 147.2,105.2 151.5,103.5 Z"/></g>
            <g id="iLock" class="ic on lo" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round"><title>Armed Lock</title><path class="lsc" d="M 169.5,113 L 169.5,106 A 5.5,5.5 0 0 1 180.5,106 L 180.5,113"/><path class="lso" d="M 178.5,113 L 178.5,105.5 A 5.5,5.5 0 0 1 188.5,105.5 L 188.5,108.5"/><rect x="166" y="113" width="18" height="15" rx=".8"/><circle class="so" cx="175" cy="119" r="2.2"/><line x1="175" y1="120.5" x2="175" y2="124.8" stroke-width="2.3"/></g>
            <g><title>Armed Partitions</title><rect class="pg" x="196" y="99" width="37" height="29" rx=".8"/><line class="pg" x1="214.5" y1="99" x2="214.5" y2="128"/><line class="pg" x1="196" y1="113.5" x2="233" y2="113.5"/><text id="pA" class="pl" x="205.25" y="106.6">A</text><text id="pB" class="pl" x="223.75" y="106.6">B</text><text id="pC" class="pl" x="205.25" y="121.1">C</text><text id="pD" class="pl" x="223.75" y="121.1">D</text></g>
          </g>
          <g class="off-b"><rect x="54" y="80" width="172" height="26" rx="4" fill="rgba(9,33,44,.84)"/><text x="140" y="93.5" text-anchor="middle" dominant-baseline="central" font-family="Roboto,sans-serif" font-size="11.5" font-weight="700" letter-spacing=".8" fill="#e0f7ff">PANEL OFFLINE</text></g>
          <g id="kpBtns">${buildKeysSvg()}</g>
        </svg>
      </div>
      <div class="mx-foot">
        <div class="row">
          <span class="pill off" id="stPill"><span class="dot"></span><span id="stLbl">Connecting…</span></span>
          <span class="btag" id="beepTag">BEEP</span>
        </div>
        <div class="hint" id="zHint"></div>
        <form class="seq" id="seqForm">
          <input type="text" id="seqIn" placeholder="Type keys e.g. 1234# or F1" autocomplete="off" spellcheck="false"/>
          <button type="submit">Send</button>
        </form>
        <div class="hist">
          <span class="dk">Keys</span>
          <code id="kpHist">—</code>
          <button type="button" class="sec sm" id="btnHex">HEX</button>
        </div>
      </div>
    </div>

    <div class="right-col">
      <div class="card">
        <h2><span>OTA Firmware Update</span><span class="sub">POST /update</span></h2>
        <div class="warn-box" id="otaWarn">
          Web Server OTA is not enabled in firmware. Add to your ESPHome YAML:
          <code>ota:\n  - platform: esphome\n  - platform: web_server</code>
        </div>
        <label class="drop" id="otaDrop">
          <input type="file" id="otaFile" accept=".bin,.bin.gz"/>
          <div class="drop-fn" id="otaFn">Choose firmware (.bin) or drag &amp; drop here</div>
          <div class="drop-sub">ESPHome legacy / factory .bin image</div>
        </label>
        <div class="row">
          <button type="button" id="otaBtn" disabled>Upload &amp; Flash</button>
          <span class="ota-st" id="otaSt">Ready</span>
        </div>
        <div class="pb"><div class="pb-fill" id="otaBar"></div></div>
      </div>

      <div class="card" id="dipCard" style="display:none">
        <h2><span>16-Zone Keypad Partitions (DIP 1–4)</span><button type="button" class="sec sm" id="dipReset">Reset</button></h2>
        <div class="dips">
          <label class="dip"><input type="checkbox" id="dip0"/> A</label>
          <label class="dip"><input type="checkbox" id="dip1"/> B</label>
          <label class="dip"><input type="checkbox" id="dip2"/> C</label>
          <label class="dip"><input type="checkbox" id="dip3"/> D</label>
        </div>
        <div class="sub" id="dipHint">Mask saved to flash across reboots</div>
      </div>

      <div class="card" id="expCard" style="display:none">
        <h2><span>Expander Inputs (IN1–IN8)</span><span class="sub" id="expAddr">PCF8574 @ 0x20</span></h2>
        <div class="exps">
          <div class="exp-ch" id="exp0"><span class="en">IN1</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp1"><span class="en">IN2</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp2"><span class="en">IN3</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp3"><span class="en">IN4</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp4"><span class="en">IN5</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp5"><span class="en">IN6</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp6"><span class="en">IN7</span><span class="es">OFF</span></div>
          <div class="exp-ch" id="exp7"><span class="en">IN8</span><span class="es">OFF</span></div>
        </div>
      </div>

      <div class="card">
        <h2><span>Bus &amp; System Diagnostics</span><button type="button" class="sec sm" id="btnRef">Refresh</button></h2>
        <div class="dg">
          <div class="di"><span class="dk">State</span><span class="dv" id="dState">—</span></div>
          <div class="di"><span class="dk">Panel</span><span class="dv" id="dBoard">—</span></div>
          <div class="di"><span class="dk">Hardware</span><span class="dv" id="dHw">—</span></div>
          <div class="di"><span class="dk">Expander</span><span class="dv" id="dExp">—</span></div>
          <div class="di"><span class="dk">Siren</span><span class="dv" id="dSiren">—</span></div>
          <div class="di"><span class="dk">Status / Subframes</span><span class="dv" id="dRaw">—</span></div>
          <div class="di"><span class="dk">Blinking Mask</span><span class="dv" id="dBlink">—</span></div>
          <div class="di"><span class="dk">Pkts / Glitch / Sent</span><span class="dv" id="dPkts">—</span></div>
          <div class="di"><span class="dk">Free Heap</span><span class="dv" id="dHeap">—</span></div>
          <div class="di"><span class="dk">Uptime</span><span class="dv" id="dUp">—</span></div>
        </div>
      </div>
    </div>
  </section>

  <section class="card">
    <div class="row">
      <h2><span>Live ESPHome Logs</span><span class="badge"><span class="dot warn" id="sseDot"></span><span id="sseLbl">Connecting…</span></span></h2>
      <div class="log-bar">
        <input type="text" id="logFilter" placeholder="Filter logs…"/>
        <label class="chk"><input type="checkbox" id="logAuto" checked/> Auto-scroll</label>
        <button type="button" class="sec sm" id="logPause">Pause</button>
        <button type="button" class="sec sm" id="logClear">Clear</button>
        <button type="button" class="sec sm" id="logCopy">Copy</button>
        <button type="button" class="sec sm" id="logDl">Save</button>
      </div>
    </div>
    <div class="log-box" id="logBox"></div>
  </section>
</div>`;

    applyTheme();
    $("btnSound").textContent = soundOn ? "Sound: ON" : "Sound: OFF";

    $("btnTheme").onclick = () => {
      theme = theme === "cyan" ? "teal" : "cyan";
      localStorage.setItem("mx_theme", theme);
      applyTheme();
    };
    $("btnSound").onclick = () => {
      soundOn = !soundOn;
      localStorage.setItem("mx_sound", soundOn ? "1" : "0");
      $("btnSound").textContent = soundOn ? "Sound: ON" : "Sound: OFF";
      if (soundOn) beep(3000, 55, 0.04);
      else stopPanelTone();
    };
    document.addEventListener("pointerdown", ensureAudio, { passive: true });
    document.addEventListener("keydown", ensureAudio, { passive: true });
    document.addEventListener("visibilitychange", () => { if (document.hidden) stopPanelTone(); });
    $("btnHex").onclick = () => {
      showHex = !showHex;
      $("btnHex").textContent = showHex ? "TXT" : "HEX";
      if (lastState) renderState(lastState);
    };
    $("btnRef").onclick = () => fetchState();

    // Keypad click + keyboard activation
    $("kpBtns").addEventListener("click", (e) => {
      const g = e.target.closest(".mk");
      if (g) sendKey(parseInt(g.dataset.c, 10), g);
    });
    $("kpBtns").addEventListener("keydown", (e) => {
      if (e.key === "Enter" || e.key === " ") {
        const g = e.target.closest(".mk");
        if (g) {
          e.preventDefault();
          sendKey(parseInt(g.dataset.c, 10), g);
        }
      }
    });

    // Zone hover hint
    $("lcdZ").addEventListener("mouseover", (e) => {
      const g = e.target.closest(".z");
      if (g) {
        const z = g.dataset.z;
        $("zHint").textContent = zoneNames[z] ? `Zone ${z}: ${zoneNames[z]}` : `Zone ${z}`;
      }
    });
    $("lcdZ").addEventListener("mouseleave", () => { $("zHint").textContent = ""; });

    // Sequence form
    $("seqForm").onsubmit = (e) => {
      e.preventDefault();
      sendPress($("seqIn").value);
    };

    // DIP switches
    for (let i = 0; i < 4; i++) $("dip" + i).onchange = () => savePartitions(false);
    $("dipReset").onclick = () => savePartitions(true);

    // OTA drag-drop & file picker
    const drop = $("otaDrop");
    const fi = $("otaFile");
    const setFileLabel = () => {
      const f = fi.files[0];
      $("otaFn").textContent = f ? `${f.name} (${(f.size / 1024).toFixed(1)} KB)` : "Choose firmware (.bin) or drag & drop here";
      updateOtaUi();
    };
    fi.onchange = setFileLabel;
    ["dragenter", "dragover"].forEach((ev) => drop.addEventListener(ev, (e) => { e.preventDefault(); drop.classList.add("drag"); }));
    ["dragleave", "drop"].forEach((ev) => drop.addEventListener(ev, (e) => { e.preventDefault(); drop.classList.remove("drag"); }));
    drop.addEventListener("drop", (e) => {
      if (e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files.length) {
        fi.files = e.dataTransfer.files;
        setFileLabel();
      }
    });
    $("otaBtn").onclick = startOtaUpload;

    // Log controls
    $("logFilter").oninput = rerenderLogs;
    $("logAuto").onchange = () => { autoScroll = $("logAuto").checked; };
    $("logPause").onclick = () => {
      paused = !paused;
      $("logPause").textContent = paused ? "Resume" : "Pause";
      if (!paused) rerenderLogs();
    };
    $("logClear").onclick = () => { logLines = []; $("logBox").textContent = ""; };
    $("logCopy").onclick = () => {
      const txt = logLines.filter(matchesFilter).map((e) => e.ts + " " + e.text).join("\n");
      if (navigator.clipboard) navigator.clipboard.writeText(txt).catch(() => {});
    };
    $("logDl").onclick = () => {
      const txt = logLines.filter(matchesFilter).map((e) => e.ts + " " + e.text).join("\n");
      const a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([txt], { type: "text/plain" }));
      a.download = "micron-esphome.log";
      a.click();
    };

    connectSse();
    startPolling();
  }

  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", mount);
  else mount();
})();
