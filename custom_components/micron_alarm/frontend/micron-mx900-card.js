/**
 * Micron MX-900 Alarm Keypad — Home Assistant Custom Lovelace Card
 *
 * Authentic SVG recreation of the Micron MX-900 keypad (8-zone & 16-zone)
 * with live backlit LCD, 3-state zone tiles (off / on / blinking),
 * verified status icons (AC plug, fault, animated bell, night moon,
 * open/closed/alarm padlock, 2x2 A/B/C/D partition grid), interactive
 * backlit keypad buttons, and a visual Lovelace card editor.
 *
 * Works out-of-the-box with a single `alarm_control_panel` entity from the
 * `micron_alarm` Home Assistant integration, or with direct ESPHome entities.
 */

const CARD_VERSION = "0.5.0";

const THEMES = {
  classic_cyan: {
    label: "Classic Cyan LCD + Lime Keys",
    lcdBgTop: "#24d3f5",
    lcdBgMid: "#13bee6",
    lcdBgBot: "#0ca9d3",
    lcdInk: "#09212c",
    lcdGhost: "rgba(9, 33, 44, 0.08)",
    lcdGlow: "rgba(22, 198, 236, 0.45)",
    keyTop: "#9ef06c",
    keyMid: "#7dd94a",
    keyBot: "#64be36",
    keyStroke: "#4d9829",
    keyText: "#15260e",
    keyGlow: "rgba(130, 230, 76, 0.65)",
  },
  teal_soft: {
    label: "Soft Teal LCD + Pale Yellow-Green Keys",
    lcdBgTop: "#7bbdce",
    lcdBgMid: "#62a9bc",
    lcdBgBot: "#4f93a6",
    lcdInk: "#132c36",
    lcdGhost: "rgba(19, 44, 54, 0.09)",
    lcdGlow: "rgba(98, 169, 188, 0.35)",
    keyTop: "#eef9b8",
    keyMid: "#dff09a",
    keyBot: "#cbe07d",
    keyStroke: "#9db358",
    keyText: "#232a14",
    keyGlow: "rgba(226, 245, 146, 0.6)",
  },
};

const KEYPAD_ROWS = [
  { cy: 218, w: 52, h: 28, r: 14, fontSize: 16.5, keys: ["1", "2", "3"] },
  { cy: 269, w: 52, h: 28, r: 14, fontSize: 16.5, keys: ["4", "5", "6"] },
  { cy: 320, w: 52, h: 28, r: 14, fontSize: 16.5, keys: ["7", "8", "9"] },
  { cy: 371, w: 52, h: 28, r: 14, fontSize: 16.5, keys: ["*", "0", "#"] },
  { cy: 420, w: 38, h: 24, r: 12, fontSize: 13.5, keys: ["F1", "F2", "F3"] },
];

const COL_X = [72, 140, 208];

const STATE_LABELS = {
  disarmed: "Disarmed",
  armed_away: "Armed Away",
  armed_night: "Night Armed",
  armed_home: "Armed Home",
  triggered: "ALARM TRIGGERED",
  arming: "Arming",
  pending: "Entry Delay",
  unknown: "Unknown",
  unavailable: "Unavailable",
};

function escapeHtml(value) {
  return String(value ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function playKeyBeep(freq = 2400, durationMs = 42) {
  try {
    const AudioCtx = window.AudioContext || window.webkitAudioContext;
    if (!AudioCtx) return;
    if (!window.__micronAudioCtx) {
      window.__micronAudioCtx = new AudioCtx();
    }
    const ctx = window.__micronAudioCtx;
    if (ctx.state === "suspended") {
      ctx.resume();
    }
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.type = "square";
    osc.frequency.value = freq;
    gain.gain.setValueAtTime(0.035, ctx.currentTime);
    gain.gain.exponentialRampToValueAtTime(0.0001, ctx.currentTime + durationMs / 1000);
    osc.connect(gain);
    gain.connect(ctx.destination);
    osc.start();
    osc.stop(ctx.currentTime + durationMs / 1000);
  } catch (_err) {
    // Ignore audio errors if browser blocks autoplay
  }
}

class MicronMX900Card extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    this._config = {};
    this._hass = null;
    this._rendered = false;
    this._renderedZonesCount = 0;
    this._renderedTheme = "";
    this._buffer = "";
    this._txFlash = "";
    this._txTimer = null;
    this._lastBeepState = false;
    this._tooltipText = "";
  }

  static getConfigElement() {
    return document.createElement("micron-mx900-card-editor");
  }

  static getStubConfig(hass) {
    let defaultEntity = "alarm_control_panel.micron_alarm";
    if (hass && hass.states) {
      const found = Object.keys(hass.states).find(
        (eid) =>
          eid.startsWith("alarm_control_panel.") &&
          (eid.includes("micron") ||
            (hass.states[eid].attributes && hass.states[eid].attributes.panel_type))
      );
      if (found) defaultEntity = found;
    }
    return {
      entity: defaultEntity,
      panel_type: "auto",
      theme: "classic_cyan",
      input_mode: "direct",
      show_status_bar: true,
      show_keypad_history: true,
      key_sound: false,
    };
  }

  setConfig(config) {
    if (!config || (!config.entity && !config.entities)) {
      throw new Error("Please define an `entity` (alarm_control_panel) or `entities` map.");
    }
    this._config = {
      panel_type: "auto",
      theme: "classic_cyan",
      input_mode: "direct",
      show_status_bar: true,
      show_keypad_history: true,
      key_sound: false,
      max_width: 340,
      ...config,
    };
    this._rendered = false;
    this._update();
  }

  set hass(hass) {
    this._hass = hass;
    this._update();
  }

  getCardSize() {
    return 7;
  }

  getGridOptions() {
    return {
      columns: 6,
      min_columns: 4,
      rows: 7,
      min_rows: 6,
    };
  }

  _extractModel() {
    const cfg = this._config;
    const hass = this._hass;

    // 1. Primary mode: backed by micron_alarm AlarmControlPanelEntity
    if (cfg.entity && hass && hass.states && hass.states[cfg.entity]) {
      const st = hass.states[cfg.entity];
      const a = st.attributes || {};
      const attrZonesCount = Number(a.zones_count) || (a.panel_type === "16zone" ? 16 : 8);
      const zonesCount =
        cfg.panel_type === "16zone" || cfg.panel_type === 16
          ? 16
          : cfg.panel_type === "8zone" || cfg.panel_type === 8
            ? 8
            : attrZonesCount;

      return {
        available: st.state !== "unavailable",
        connected: a.connected !== undefined ? Boolean(a.connected) : st.state !== "unavailable",
        alarmState: st.state || "unknown",
        title: cfg.title || a.friendly_name || "Micron MX-900",
        zonesCount,
        zones: a.zones || {},
        zoneNames: a.zone_names || {},
        partitions: a.partitions || {},
        acMains: a.ac_mains || "off",
        battery: Boolean(a.battery),
        fault: a.fault || "off",
        alarm: Boolean(a.alarm) || st.state === "triggered",
        night: a.night || "off",
        siren: Boolean(a.siren),
        lock: a.lock || (st.state === "disarmed" ? "open" : st.state === "triggered" ? "alarm" : "closed"),
        beepActive: Boolean(a.beep_active),
        expanderConnected: a.expander_connected === undefined ? null : a.expander_connected,
        outputs: a.outputs && typeof a.outputs === "object" ? a.outputs : {},
        outputNames: a.output_names && typeof a.output_names === "object" ? a.output_names : {},
        keypadHistory: a.keypad_history || "",
        rawStatus: a.raw_status || "",
        entityMap: a.entity_map || {},
      };
    }

    // 2. Standalone fallback mode: direct ESPHome entity map
    const map = cfg.entities || {};
    const readBin = (key) => {
      const eid = map[key];
      if (!eid || !hass || !hass.states || !hass.states[eid]) return "off";
      return hass.states[eid].state === "on" ? "on" : "off";
    };
    const readTxt = (key) => {
      const eid = map[key];
      if (!eid || !hass || !hass.states || !hass.states[eid]) return "";
      const v = hass.states[eid].state;
      return v === "unknown" || v === "unavailable" ? "" : String(v);
    };

    const inferred16 =
      cfg.panel_type === "16zone" ||
      cfg.panel_type === 16 ||
      Boolean(map.zone9 || map.zoneC || map.zoneD);
    const zonesCount = cfg.panel_type === "8zone" || cfg.panel_type === 8 ? 8 : inferred16 ? 16 : 8;

    const zones = {};
    const zoneNames = {};
    for (let i = 1; i <= zonesCount; i += 1) {
      zones[String(i)] = readBin(`zone${i}`);
      const eid = map[`zone${i}`];
      if (eid && hass?.states?.[eid]?.attributes?.friendly_name) {
        zoneNames[String(i)] = hass.states[eid].attributes.friendly_name;
      }
    }

    const expanderConnected = map.expander_connected ? readBin("expander_connected") === "on" : null;
    const outputs = {};
    const outputNames = {};
    if (expanderConnected !== false) {
      for (let i = 1; i <= 8; i += 1) {
        const eid = map[`output${i}`];
        if (eid) {
          outputs[String(i)] = readBin(`output${i}`) === "on";
          if (hass?.states?.[eid]?.attributes?.friendly_name) {
            outputNames[String(i)] = hass.states[eid].attributes.friendly_name;
          }
        }
      }
    }

    const parts = zonesCount === 16 ? ["A", "B", "C", "D"] : ["A", "B"];
    const partitions = {};
    let anyArmed = false;
    for (const p of parts) {
      partitions[p] = readBin(`zone${p}`);
      if (partitions[p] !== "off") anyArmed = true;
    }

    const alarmOn = readBin("alarm") === "on" || readBin("siren") === "on";
    const night = readBin("night");
    const batteryOn = readBin("battery") === "on";
    const acMains = batteryOn ? "blinking" : readBin("m");
    const alarmState = alarmOn
      ? "triggered"
      : night !== "off"
        ? "armed_night"
        : anyArmed
          ? "armed_away"
          : "disarmed";

    return {
      available: true,
      connected: map.connected ? readBin("connected") === "on" : true,
      alarmState,
      title: cfg.title || "Micron MX-900",
      zonesCount,
      zones,
      zoneNames,
      partitions,
      acMains,
      battery: batteryOn,
      fault: readBin("fault"),
      alarm: alarmOn,
      night,
      siren: readBin("siren") === "on",
      lock: alarmOn ? "alarm" : anyArmed || night !== "off" ? "closed" : "open",
      beepActive:
        readBin("beepA") === "on" ||
        readBin("beepB") === "on" ||
        readBin("beepC") === "on" ||
        readBin("beepD") === "on",
      expanderConnected,
      outputs,
      outputNames,
      keypadHistory: readTxt("keypad"),
      rawStatus: readTxt("status"),
      entityMap: map,
    };
  }

  _buildZoneTilesSvg() {
    const tiles = [];
    const startX = 47;
    const tileW = 19;
    const gapX = 4.85;

    // Both 8-zone and 16-zone panels share the exact same MX-900 2x8 LCD glass;
    // on 8-zone panels, tiles 9-16 simply remain inactive.
    for (let i = 1; i <= 16; i += 1) {
      const row = i <= 8 ? 0 : 1;
      const col = (i - 1) % 8;
      const x = (startX + col * (tileW + gapX)).toFixed(2);
      const y = row === 0 ? "56.5" : "75.5";
      const cx = (startX + col * (tileW + gapX) + tileW / 2).toFixed(2);
      const cy = row === 0 ? "64.8" : "83.8";
      const cls = i >= 10 ? "zone-num z16 wide" : "zone-num z16";
      tiles.push(`
        <g class="lcd-seg zone-tile" data-zone="${i}" role="img" aria-label="Zone ${i}">
          <title>Zone ${i}</title>
          <rect class="zone-box" x="${x}" y="${y}" width="${tileW}" height="15.5" rx="2.2" />
          <text class="${cls}" x="${cx}" y="${cy}">${i}</text>
        </g>
      `);
    }
    return tiles.join("");
  }

  _buildKeypadSvg() {
    const out = [];
    for (const row of KEYPAD_ROWS) {
      row.keys.forEach((keyLabel, colIdx) => {
        const cx = COL_X[colIdx];
        const cy = row.cy;
        const x = cx - row.w / 2;
        const y = cy - row.h / 2;
        const keyAttr = escapeHtml(keyLabel);
        const textDy = keyLabel === "*" ? 3.5 : 1;
        const fontSize = keyLabel === "*" ? 22 : row.fontSize;
        out.push(`
          <g class="mx-key" data-key="${keyAttr}" role="button" tabindex="0" aria-label="Key ${keyAttr}">
            <rect class="key-well" x="${x - 2.2}" y="${y - 2}" width="${row.w + 4.4}" height="${row.h + 4.4}" rx="${row.r + 2}" />
            <rect class="key-cap" x="${x}" y="${y}" width="${row.w}" height="${row.h}" rx="${row.r}" />
            <rect class="key-shine" x="${x + 4}" y="${y + 2.2}" width="${row.w - 8}" height="${Math.max(6, row.h * 0.34)}" rx="${row.r * 0.6}" />
            <text class="key-label" x="${cx}" y="${cy + textDy}" font-size="${fontSize}">${keyAttr}</text>
          </g>
        `);
      });
    }
    return out.join("");
  }

  _renderShell(zonesCount) {
    const themeKey = this._config.theme in THEMES ? this._config.theme : "classic_cyan";
    const t = THEMES[themeKey];
    const maxWidth = Number(this._config.max_width) || 340;

    this.shadowRoot.innerHTML = `
      <style>
        :host {
          display: block;
          --lcd-top: ${t.lcdBgTop};
          --lcd-mid: ${t.lcdBgMid};
          --lcd-bot: ${t.lcdBgBot};
          --lcd-ink: ${t.lcdInk};
          --lcd-ghost: ${t.lcdGhost};
          --lcd-glow: ${t.lcdGlow};
          --key-top: ${t.keyTop};
          --key-mid: ${t.keyMid};
          --key-bot: ${t.keyBot};
          --key-stroke: ${t.keyStroke};
          --key-text: ${t.keyText};
          --key-glow: ${t.keyGlow};
        }
        ha-card {
          padding: 14px 12px 12px;
          display: flex;
          flex-direction: column;
          align-items: center;
          gap: 10px;
          background: var(--ha-card-background, var(--card-background-color, #fff));
          overflow: visible;
        }
        .mx-wrap {
          width: 100%;
          max-width: ${maxWidth}px;
          position: relative;
          user-select: none;
          -webkit-user-select: none;
        }
        svg.mx-svg {
          width: 100%;
          height: auto;
          display: block;
          filter: drop-shadow(0 8px 18px rgba(0, 0, 0, 0.22));
        }

        /* LCD segmented elements */
        .lcd-seg {
          transition: opacity 110ms ease;
        }
        .lcd-seg .zone-box {
          fill: var(--lcd-ghost);
        }
        .lcd-seg .zone-num {
          fill: var(--lcd-mid);
          font-family: "Roboto Condensed", "Arial Narrow", "Helvetica Neue", Arial, sans-serif;
          font-weight: 800;
          text-anchor: middle;
          dominant-baseline: central;
          pointer-events: none;
        }
        .lcd-seg .zone-num.z8 { font-size: 16.5px; }
        .lcd-seg .zone-num.z16 { font-size: 11.2px; }
        .lcd-seg .zone-num.z16.wide { font-size: 10px; letter-spacing: -0.5px; }
        .lcd-seg.state-on .zone-box {
          fill: var(--lcd-ink);
        }
        .lcd-seg.state-blinking .zone-box {
          fill: var(--lcd-ink);
          animation: mx-blink 0.55s steps(2, start) infinite;
        }

        .lcd-icon {
          color: var(--lcd-ghost);
          stroke: currentColor;
          fill: none;
          transition: color 120ms ease;
        }
        .lcd-icon .solid {
          fill: currentColor;
          stroke: none;
        }
        .lcd-icon.state-on {
          color: var(--lcd-ink);
        }
        .lcd-icon.state-blinking {
          color: var(--lcd-ink);
          animation: mx-blink 0.55s steps(2, start) infinite;
        }
        .lcd-icon.bell-ringing {
          color: var(--lcd-ink);
        }
        .bell-clapper-l,
        .bell-clapper-r {
          fill: currentColor;
          stroke: none;
          opacity: 0;
        }
        .lcd-icon:not(.bell-ringing) .bell-clapper-l {
          opacity: 1;
        }
        .lcd-icon.bell-ringing .bell-clapper-l {
          opacity: 1;
          animation: mx-lock-a 0.55s steps(2, start) infinite;
        }
        .lcd-icon.bell-ringing .bell-clapper-r {
          opacity: 1;
          animation: mx-lock-b 0.55s steps(2, start) infinite;
        }

        /* Padlock open / closed / alarm animation */
        .lock-shackle-open { opacity: 0; }
        .lock-shackle-closed { opacity: 0; }
        .lock-state-open .lock-shackle-open { opacity: 1; }
        .lock-state-closed .lock-shackle-closed { opacity: 1; }
        .lock-state-alarm .lock-shackle-closed {
          opacity: 1;
          animation: mx-lock-a 0.55s steps(2, start) infinite;
        }
        .lock-state-alarm .lock-shackle-open {
          opacity: 1;
          animation: mx-lock-b 0.55s steps(2, start) infinite;
        }

        /* 2x2 Partition grid */
        .part-grid-lines {
          stroke: var(--lcd-ink);
          stroke-opacity: 0.55;
          stroke-width: 1.05;
          fill: none;
        }
        .part-letter {
          font-family: "Roboto", "Helvetica Neue", Arial, sans-serif;
          font-weight: 800;
          font-size: 11.5px;
          text-anchor: middle;
          dominant-baseline: central;
          fill: var(--lcd-ghost);
        }
        .part-letter.state-on { fill: var(--lcd-ink); }
        .part-letter.state-blinking {
          fill: var(--lcd-ink);
          animation: mx-blink 0.55s steps(2, start) infinite;
        }

        .lcd-offline-banner {
          display: none;
        }
        .mx-wrap.offline .lcd-offline-banner {
          display: block;
        }
        .mx-wrap.offline .lcd-live-content {
          opacity: 0.25;
        }

        /* Backlit silicone keypad buttons */
        .mx-key {
          cursor: pointer;
          outline: none;
          transition: transform 65ms ease;
          transform-box: fill-box;
          transform-origin: center;
        }
        .mx-key .key-well {
          fill: rgba(100, 104, 108, 0.2);
          stroke: rgba(255, 255, 255, 0.72);
          stroke-width: 0.8;
        }
        .mx-key .key-cap {
          fill: url(#mxKeyGrad);
          stroke: var(--key-stroke);
          stroke-width: 1.1;
          filter: drop-shadow(0 1.4px 2px rgba(0, 0, 0, 0.22));
          transition: filter 100ms ease;
        }
        .mx-key .key-shine {
          fill: rgba(255, 255, 255, 0.36);
          pointer-events: none;
        }
        .mx-key .key-label {
          fill: var(--key-text);
          font-family: "Roboto", "Helvetica Neue", Arial, sans-serif;
          font-weight: 700;
          text-anchor: middle;
          dominant-baseline: central;
          pointer-events: none;
        }
        .mx-key:hover .key-cap,
        .mx-key:focus-visible .key-cap {
          filter: drop-shadow(0 0 5px var(--key-glow));
        }
        .mx-key:active,
        .mx-key.pressed {
          transform: translateY(1.2px) scale(0.975);
        }
        .mx-key.pressed .key-cap {
          filter: drop-shadow(0 0 8px var(--key-glow));
        }

        .zone-tile {
          cursor: pointer;
        }
        .zone-tile:hover .zone-box {
          stroke: var(--lcd-ink);
          stroke-width: 0.9;
        }

        @keyframes mx-blink {
          0%, 49% { opacity: 1; }
          50%, 100% { opacity: 0.14; }
        }
        @keyframes mx-lock-a {
          0%, 49% { opacity: 1; }
          50%, 100% { opacity: 0; }
        }
        @keyframes mx-lock-b {
          0%, 49% { opacity: 0; }
          50%, 100% { opacity: 1; }
        }

        /* Optional compact footer below keypad */
        .mx-footer {
          width: 100%;
          max-width: ${maxWidth}px;
          display: flex;
          flex-direction: column;
          gap: 6px;
          font-family: var(--paper-font-body1_-_font-family, Roboto, sans-serif);
        }
        .mx-status-row {
          display: flex;
          align-items: center;
          justify-content: space-between;
          gap: 8px;
          font-size: 12.5px;
        }
        .mx-pill {
          display: inline-flex;
          align-items: center;
          gap: 6px;
          padding: 3px 10px;
          border-radius: 999px;
          font-weight: 600;
          letter-spacing: 0.02em;
          background: rgba(127, 127, 127, 0.14);
          color: var(--primary-text-color, #222);
        }
        .mx-pill .dot {
          width: 8px;
          height: 8px;
          border-radius: 50%;
          background: #22c55e;
        }
        .mx-pill.armed .dot { background: #f59e0b; }
        .mx-pill.arming {
          background: rgba(14, 165, 233, 0.16);
          color: #0284c7;
        }
        .mx-pill.arming .dot {
          background: #0ea5e9;
          animation: mx-blink 0.65s steps(2, start) infinite;
        }
        .mx-pill.pending {
          background: rgba(249, 115, 22, 0.18);
          color: #ea580c;
        }
        .mx-pill.pending .dot {
          background: #f97316;
          animation: mx-blink 0.55s steps(2, start) infinite;
        }
        .mx-pill.night .dot { background: #6366f1; }
        .mx-pill.triggered {
          background: rgba(239, 68, 68, 0.18);
          color: #dc2626;
        }
        .mx-pill.triggered .dot {
          background: #ef4444;
          animation: mx-blink 0.5s steps(2, start) infinite;
        }
        .mx-pill.offline .dot { background: #9ca3af; }
        .mx-meta {
          font-size: 11.5px;
          color: var(--secondary-text-color, #666);
          display: flex;
          align-items: center;
          gap: 6px;
        }
        .mx-beep-badge {
          display: none;
          padding: 2px 6px;
          border-radius: 6px;
          font-size: 10.5px;
          font-weight: 700;
          background: rgba(245, 158, 11, 0.18);
          color: #d97706;
        }
        .mx-beep-badge.on { display: inline-block; }

        .mx-buffer-bar {
          display: none;
          align-items: center;
          justify-content: space-between;
          gap: 6px;
          padding: 5px 8px;
          border-radius: 8px;
          background: rgba(127, 127, 127, 0.1);
          font-family: ui-monospace, SFMono-Regular, Menlo, monospace;
          font-size: 13px;
        }
        .mx-buffer-bar.visible { display: flex; }
        .mx-buf-actions { display: flex; gap: 4px; }
        .mx-btn-mini {
          border: none;
          border-radius: 6px;
          padding: 3px 8px;
          font-size: 11.5px;
          font-weight: 600;
          cursor: pointer;
          background: var(--primary-color, #03a9f4);
          color: #fff;
        }
        .mx-btn-mini.secondary {
          background: rgba(127, 127, 127, 0.24);
          color: var(--primary-text-color, #222);
        }

        .mx-history {
          display: flex;
          align-items: center;
          justify-content: space-between;
          gap: 8px;
          padding: 5px 9px;
          border-radius: 8px;
          background: rgba(127, 127, 127, 0.08);
          font-size: 11.5px;
          color: var(--secondary-text-color, #666);
        }
        .mx-history-keys {
          font-family: ui-monospace, SFMono-Regular, Menlo, monospace;
          font-weight: 600;
          color: var(--primary-text-color, #222);
          overflow: hidden;
          text-overflow: ellipsis;
          white-space: nowrap;
        }
        .mx-outputs {
          display: none;
          flex-wrap: wrap;
          gap: 4px;
        }
        .mx-outputs.visible {
          display: flex;
        }
        .mx-out-pill {
          display: inline-flex;
          align-items: center;
          gap: 4px;
          padding: 2px 7px;
          border-radius: 6px;
          font-size: 10.5px;
          font-weight: 700;
          letter-spacing: 0.02em;
          background: rgba(127, 127, 127, 0.11);
          color: var(--secondary-text-color, #666);
        }
        .mx-out-pill.on {
          background: rgba(14, 165, 233, 0.18);
          color: #0284c7;
        }
        .mx-zone-hint {
          min-height: 15px;
          font-size: 11.5px;
          text-align: center;
          color: var(--secondary-text-color, #666);
        }
      </style>

      <ha-card>
        <div class="mx-wrap" id="mxWrap">
          <svg class="mx-svg" viewBox="0 0 280 486" xmlns="http://www.w3.org/2000/svg" role="group" aria-label="Micron MX-900 Keypad">
            <defs>
              <!-- Ivory/white matte housing body -->
              <linearGradient id="mxBodyGrad" x1="0" y1="0" x2="1" y2="1">
                <stop offset="0%" stop-color="#faf9f6" />
                <stop offset="55%" stop-color="#f1efe9" />
                <stop offset="100%" stop-color="#e3e0d8" />
              </linearGradient>

              <!-- Translucent silver upper hood bezel -->
              <linearGradient id="mxBezelGrad" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="#e6e9ed" />
                <stop offset="14%" stop-color="#f4f6f8" />
                <stop offset="52%" stop-color="#d5d9df" />
                <stop offset="92%" stop-color="#c4c9d0" />
                <stop offset="100%" stop-color="#d8dce2" />
              </linearGradient>

              <!-- Subtle top gloss on upper acrylic hood -->
              <linearGradient id="mxGlossGrad" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="#ffffff" stop-opacity="0.72" />
                <stop offset="100%" stop-color="#ffffff" stop-opacity="0" />
              </linearGradient>

              <!-- Recessed LCD outer rim -->
              <linearGradient id="mxLcdRim" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="#9ca3ab" />
                <stop offset="50%" stop-color="#b9bfc7" />
                <stop offset="100%" stop-color="#e4e7eb" />
              </linearGradient>

              <!-- Backlit cyan/teal LCD screen -->
              <linearGradient id="mxLcdBg" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="${t.lcdBgTop}" />
                <stop offset="52%" stop-color="${t.lcdBgMid}" />
                <stop offset="100%" stop-color="${t.lcdBgBot}" />
              </linearGradient>

              <!-- LCD glass diagonal sheen -->
              <linearGradient id="mxLcdSheen" x1="0" y1="0" x2="0.4" y2="1">
                <stop offset="0%" stop-color="#ffffff" stop-opacity="0.22" />
                <stop offset="45%" stop-color="#ffffff" stop-opacity="0.04" />
                <stop offset="100%" stop-color="#000000" stop-opacity="0.08" />
              </linearGradient>

              <!-- Backlit silicone button gradient -->
              <linearGradient id="mxKeyGrad" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="${t.keyTop}" />
                <stop offset="55%" stop-color="${t.keyMid}" />
                <stop offset="100%" stop-color="${t.keyBot}" />
              </linearGradient>

              <!-- Inset LCD drop shadow -->
              <filter id="mxLcdInset" x="-5%" y="-5%" width="110%" height="110%">
                <feDropShadow dx="0" dy="1" stdDeviation="1.6" flood-color="#042430" flood-opacity="0.35" />
              </filter>

              <clipPath id="mxBodyClip">
                <path d="M 18,28 Q 18,14 34,13 Q 140,7 246,13 Q 262,14 262,28 L 262,448 Q 262,458 250,458 L 241,458 L 240,464 Q 239,469 231,470 Q 140,478 49,470 Q 41,469 40,464 L 39,458 L 30,458 Q 18,458 18,448 Z" />
              </clipPath>
            </defs>

            <!-- Outer MX-900 chassis silhouette (faithful to MX-900 drawing) -->
            <path
              d="M 18,28 Q 18,14 34,13 Q 140,7 246,13 Q 262,14 262,28 L 262,448 Q 262,458 250,458 L 241,458 L 240,464 Q 239,469 231,470 Q 140,478 49,470 Q 41,469 40,464 L 39,458 L 30,458 Q 18,458 18,448 Z"
              fill="url(#mxBodyGrad)"
              stroke="#c9c7c0"
              stroke-width="1.5"
            />

            <!-- Upper translucent silver acrylic bezel + S-curve wave -->
            <g clip-path="url(#mxBodyClip)">
              <path
                d="M 16,8 L 264,8 L 264,158 C 204,158 168,166 124,174 C 82,181 48,182 16,182 Z"
                fill="url(#mxBezelGrad)"
              />
              <!-- Specular acrylic rim highlight at top -->
              <path
                d="M 22,15 Q 140,9 258,15 L 258,34 Q 140,28 22,34 Z"
                fill="url(#mxGlossGrad)"
              />
              <!-- Crisp S-curve seam line between upper bezel and ivory keypad body -->
              <path
                d="M 18,182 C 50,182 84,181 124,174 C 168,166 204,158 262,158"
                fill="none"
                stroke="#9ea4ac"
                stroke-width="1.25"
              />
              <path
                d="M 18,183.4 C 50,183.4 84,182.4 124,175.4 C 168,167.4 204,159.4 262,159.4"
                fill="none"
                stroke="#ffffff"
                stroke-opacity="0.78"
                stroke-width="1"
              />
            </g>

            <!-- Inner chassis bevel highlight -->
            <path
              d="M 20,29 Q 20,16 34,15 Q 140,9 246,15 Q 260,16 260,29 L 260,447 Q 260,456 249,456"
              fill="none"
              stroke="#ffffff"
              stroke-opacity="0.55"
              stroke-width="1"
            />

            <!-- "micron" wordmark top-right of upper bezel -->
            <text
              x="244"
              y="34"
              text-anchor="end"
              font-family="Roboto, 'Helvetica Neue', Arial, sans-serif"
              font-size="13.5"
              font-weight="600"
              letter-spacing="0.35"
              fill="#717780"
            >micron</text>

            <!-- LCD Recessed Outer Frame -->
            <rect x="33" y="43" width="214" height="100" rx="11" fill="url(#mxLcdRim)" stroke="#adb3bc" stroke-width="1" />
            <rect x="38" y="48" width="204" height="90" rx="7" fill="#5e6972" />
            <!-- Backlit LCD Glass -->
            <rect x="41.5" y="51.5" width="197" height="83" rx="5" fill="url(#mxLcdBg)" filter="url(#mxLcdInset)" />
            <rect x="41.5" y="51.5" width="197" height="83" rx="5" fill="url(#mxLcdSheen)" pointer-events="none" />

            <!-- LCD Active Segments -->
            <g class="lcd-live-content">
              <!-- Top Zone Tiles (unified 2x8 MX-900 glass: 1-8 row 1, 9-16 row 2) -->
              <g id="lcdZones">${this._buildZoneTilesSvg()}</g>

              <!-- Bottom Icon Row (left -> right: Plug, Fault !, Bell, Moon, Lock, 2x2 A/B/C/D) -->

              <!-- 1. Power Plug (horizontal prongs + tapered body + 2-shaped S-cord) -->
              <g id="iconPower" class="lcd-icon" stroke-width="2.0" stroke-linecap="butt" stroke-linejoin="round">
                <title>AC Mains / Battery Power</title>
                <!-- Horizontal prongs pointing left -->
                <line x1="46" y1="104.5" x2="50.5" y2="104.5" stroke-width="2.1" />
                <line x1="46" y1="110.5" x2="50.5" y2="110.5" stroke-width="2.1" />
                <!-- Trapezoid plug body -->
                <path class="solid" d="M 50.5,101.5 L 52.5,101.5 L 59.2,106.2 L 59.2,108.8 L 52.5,113.5 L 50.5,113.5 Z" />
                <!-- 2-shaped S-curve cord -->
                <path d="M 58.5,107.5 L 62,107.5 C 66.2,107.5 66.5,112.5 62.5,115.2 L 54.2,120.5 C 50.2,123.2 51.2,127.5 55.8,127.5 L 65.5,127.5" stroke-linecap="round" />
              </g>

              <!-- 2. System Fault Warning Triangle (!) -->
              <g id="iconFault" class="lcd-icon" stroke-width="2.15" stroke-linecap="round" stroke-linejoin="round">
                <title>System Fault</title>
                <path d="M 88,100.5 L 100,126.5 Q 101,128.5 98.5,128.5 L 77.5,128.5 Q 75,128.5 76,126.5 Z" />
                <line x1="88" y1="109.5" x2="88" y2="119.5" stroke-width="2.5" />
                <circle class="solid" cx="88" cy="124.2" r="1.6" />
              </g>

              <!-- 3. Alarm Bell (stationary body + alternating left/right clapper tongue) -->
              <g id="iconBell" class="lcd-icon" stroke-width="2.0" stroke-linecap="round" stroke-linejoin="round">
                <title>Alarm Bell</title>
                <!-- Top crown bump -->
                <circle class="solid" cx="118" cy="100.8" r="1.7" />
                <!-- Domed bell silhouette with flared skirt -->
                <path d="M 118,101.5 C 112.2,101.5 110.2,106.2 110,113 C 109.8,117.5 107.8,119.8 106.2,122.2" />
                <path d="M 118,101.5 C 123.8,101.5 125.8,106.2 126,113 C 126.2,117.5 128.2,119.8 129.8,122.2" />
                <!-- Upper curved rim of bell mouth -->
                <path d="M 106.2,122.2 Q 118,118.2 129.8,122.2" />
                <!-- Lower curved rim of bell mouth (segmented like real MX-900 LCD) -->
                <path d="M 106.2,122.2 Q 106.8,124.8 109.2,125.8" />
                <path d="M 112.2,126.8 Q 118,128.2 123.8,126.8" />
                <path d="M 129.8,122.2 Q 129.2,124.8 126.8,125.8" />
                <!-- Alternating clapper tongue segments (left vs right inside bell mouth) -->
                <path class="bell-clapper-l" d="M 110.8,122.4 L 116.8,122.4 C 116.5,125.2 112.4,125.6 110.8,122.4 Z" />
                <path class="bell-clapper-r" d="M 119.2,122.4 L 125.2,122.4 C 123.6,125.6 119.5,125.2 119.2,122.4 Z" />
              </g>

              <!-- 4. Night Armed Crescent Moon -->
              <g id="iconMoon" class="lcd-icon" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round">
                <title>Night / Stay Armed</title>
                <path d="M 151.5,103.5 C 142.5,101.5 136.5,108.5 137.5,116.5 C 138.5,124.5 146,129 153.5,126 C 146.5,124.5 143.5,119.5 143.8,114 C 144.1,108.5 147.2,105.2 151.5,103.5 Z" />
              </g>

              <!-- 5. Armed / Disarmed Padlock -->
              <g id="iconLock" class="lcd-icon lock-state-open" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round">
                <title>Armed Lock Status</title>
                <!-- Closed shackle (armed) -->
                <path class="lock-shackle-closed" d="M 169.5,113 L 169.5,106 A 5.5,5.5 0 0 1 180.5,106 L 180.5,113" />
                <!-- Open shackle (disarmed) -->
                <path class="lock-shackle-open" d="M 178.5,113 L 178.5,105.5 A 5.5,5.5 0 0 1 188.5,105.5 L 188.5,108.5" />
                <!-- Crisp rectangular lock body -->
                <rect x="166" y="113" width="18" height="15" rx="0.8" />
                <!-- Keyhole -->
                <circle class="solid" cx="175" cy="119" r="2.2" />
                <line x1="175" y1="120.5" x2="175" y2="124.8" stroke-width="2.3" />
              </g>

              <!-- 6. 2x2 Partition Grid (always present; C & D simply stay off on 8-zone panels) -->
              <g id="partGrid">
                <title>Armed Partitions</title>
                <rect class="part-grid-lines" x="196" y="99" width="37" height="29" rx="0.8" />
                <line class="part-grid-lines" x1="214.5" y1="99" x2="214.5" y2="128" />
                <line class="part-grid-lines" x1="196" y1="113.5" x2="233" y2="113.5" />
                <text id="partA" class="part-letter" x="205.25" y="106.6">A</text>
                <text id="partB" class="part-letter" x="223.75" y="106.6">B</text>
                <text id="partC" class="part-letter" x="205.25" y="121.1">C</text>
                <text id="partD" class="part-letter" x="223.75" y="121.1">D</text>
              </g>
            </g>

            <!-- Offline overlay on LCD if bus disconnected -->
            <g class="lcd-offline-banner">
              <rect x="54" y="80" width="172" height="26" rx="4" fill="rgba(9,33,44,0.82)" />
              <text x="140" y="93.5" text-anchor="middle" dominant-baseline="central" font-family="Roboto, sans-serif" font-size="11.5" font-weight="700" letter-spacing="0.8" fill="#e0f7ff">PANEL OFFLINE</text>
            </g>

            <!-- 15 Interactive Backlit Keypad Buttons (1-9, *, 0, #, F1-F3) -->
            <g id="keypadButtons">${this._buildKeypadSvg()}</g>
          </svg>
        </div>

        <div class="mx-footer" id="mxFooter">
          <div class="mx-status-row" id="mxStatusRow">
            <span class="mx-pill" id="mxStatePill">
              <span class="dot"></span>
              <span id="mxStateLabel">Disarmed</span>
            </span>
            <span class="mx-meta">
              <span class="mx-beep-badge" id="mxBeepBadge">BEEP</span>
              <span id="mxPanelTag">${zonesCount}-Zone</span>
            </span>
          </div>

          <div class="mx-buffer-bar" id="mxBufferBar">
            <span id="mxBufferText"></span>
            <div class="mx-buf-actions">
              <button type="button" class="mx-btn-mini secondary" id="mxBufClear">Clear</button>
              <button type="button" class="mx-btn-mini" id="mxBufSend">Send</button>
            </div>
          </div>

          <div class="mx-history" id="mxHistoryRow">
            <span>Keys</span>
            <span class="mx-history-keys" id="mxHistoryText">—</span>
          </div>

          <div class="mx-outputs" id="mxOutputsRow"></div>

          <div class="mx-zone-hint" id="mxZoneHint"></div>
        </div>
      </ha-card>
    `;

    this._bindEvents();
    this._rendered = true;
    this._renderedZonesCount = zonesCount;
    this._renderedTheme = themeKey;
  }

  _bindEvents() {
    const keys = this.shadowRoot.querySelectorAll(".mx-key");
    keys.forEach((el) => {
      const key = el.getAttribute("data-key");
      const trigger = (ev) => {
        ev.preventDefault();
        el.classList.add("pressed");
        setTimeout(() => el.classList.remove("pressed"), 140);
        this._handleKeyPress(key);
      };
      el.addEventListener("click", trigger);
      el.addEventListener("keydown", (ev) => {
        if (ev.key === "Enter" || ev.key === " ") {
          trigger(ev);
        }
      });
    });

    const zoneTiles = this.shadowRoot.querySelectorAll(".zone-tile");
    zoneTiles.forEach((tile) => {
      tile.addEventListener("click", () => {
        const z = tile.getAttribute("data-zone");
        this._showZoneHint(z);
      });
      tile.addEventListener("mouseenter", () => {
        const z = tile.getAttribute("data-zone");
        this._showZoneHint(z);
      });
      tile.addEventListener("mouseleave", () => {
        const hint = this.shadowRoot.getElementById("mxZoneHint");
        if (hint && !this._txFlash) hint.textContent = "";
      });
    });

    const clrBtn = this.shadowRoot.getElementById("mxBufClear");
    if (clrBtn) {
      clrBtn.addEventListener("click", () => {
        this._buffer = "";
        this._updateBufferUi();
      });
    }
    const sendBtn = this.shadowRoot.getElementById("mxBufSend");
    if (sendBtn) {
      sendBtn.addEventListener("click", () => {
        if (this._buffer) {
          const seq = this._buffer;
          this._buffer = "";
          this._updateBufferUi();
          this._transmitKeys(seq);
        }
      });
    }
  }

  _showZoneHint(zoneStr) {
    const model = this._extractModel();
    const hint = this.shadowRoot.getElementById("mxZoneHint");
    if (!hint) return;
    const state = model.zones[zoneStr] || "off";
    const name = model.zoneNames[zoneStr] || `Zone ${zoneStr}`;
    const stateLabel = state === "blinking" ? "Blinking / Alarm" : state === "on" ? "Active" : "Clear";
    hint.textContent = `${name}: ${stateLabel}`;
  }

  _flashMessage(msg) {
    this._txFlash = msg;
    const hint = this.shadowRoot.getElementById("mxZoneHint");
    if (hint) hint.textContent = msg;
    clearTimeout(this._txTimer);
    this._txTimer = setTimeout(() => {
      this._txFlash = "";
      if (hint) hint.textContent = "";
    }, 1800);
  }

  _handleKeyPress(key) {
    if (this._config.key_sound) {
      playKeyBeep(key.startsWith("F") ? 2800 : 2300, 42);
    }

    const buffered = this._config.input_mode === "buffered";
    if (buffered && !key.startsWith("F")) {
      this._buffer += key;
      if (key === "#") {
        const seq = this._buffer;
        this._buffer = "";
        this._updateBufferUi();
        this._transmitKeys(seq);
        return;
      }
      this._updateBufferUi();
      return;
    }

    this._transmitKeys(key);
  }

  _updateBufferUi() {
    const bar = this.shadowRoot?.getElementById("mxBufferBar");
    const txt = this.shadowRoot?.getElementById("mxBufferText");
    if (!bar || !txt) return;
    if (this._buffer.length > 0) {
      bar.classList.add("visible");
      txt.textContent = `Code: ${this._buffer.replace(/[0-9]/g, "•")}`;
    } else {
      bar.classList.remove("visible");
      txt.textContent = "";
    }
  }

  _transmitKeys(keys) {
    if (!this._hass) {
      this._flashMessage(`Sent: ${keys} (preview)`);
      return;
    }

    const cfg = this._config;
    const model = this._extractModel();

    // 1. Primary path: micron_alarm.send_keys service on our alarm_control_panel
    if (cfg.entity && cfg.entity.startsWith("alarm_control_panel.")) {
      this._hass.callService("micron_alarm", "send_keys", {
        entity_id: cfg.entity,
        keys,
      });
      this._flashMessage(`Sent: ${keys}`);
      return;
    }

    // 2. Standalone fallback: button.press or text.set_value
    const map = model.entityMap || {};
    const slotMap = {
      "*": "key_star",
      "#": "key_hash",
      F1: "key_f1",
      F2: "key_f2",
      F3: "key_f3",
    };
    const slot = slotMap[keys] || (/^[0-9]$/.test(keys) ? `key_${keys}` : null);
    if (slot && map[slot]) {
      this._hass.callService("button", "press", { entity_id: map[slot] });
      this._flashMessage(`Pressed: ${keys}`);
      return;
    }
    if (map.keypad_command && !keys.includes("F")) {
      this._hass.callService("text", "set_value", {
        entity_id: map.keypad_command,
        value: keys,
      });
      this._flashMessage(`Sent: ${keys}`);
      return;
    }

    this._flashMessage(`No control entity mapped for ${keys}`);
  }

  _setSegClass(el, mode) {
    if (!el) return;
    el.classList.remove("state-on", "state-blinking");
    if (mode === "blinking") {
      el.classList.add("state-blinking");
    } else if (mode === "on" || mode === true) {
      el.classList.add("state-on");
    }
  }

  _update() {
    if (!this._config) return;
    const model = this._extractModel();
    const themeKey = this._config.theme in THEMES ? this._config.theme : "classic_cyan";

    if (
      !this._rendered ||
      this._renderedZonesCount !== model.zonesCount ||
      this._renderedTheme !== themeKey
    ) {
      this._renderShell(model.zonesCount);
    }

    const root = this.shadowRoot;
    const wrap = root.getElementById("mxWrap");
    if (wrap) {
      wrap.classList.toggle("offline", !model.available || !model.connected);
    }

    // Update all 16 zone tiles on the unified MX-900 LCD (9-16 stay off in 8-zone mode)
    for (let i = 1; i <= 16; i += 1) {
      const tile = root.querySelector(`.zone-tile[data-zone="${i}"]`);
      if (!tile) continue;
      const zMode = i <= model.zonesCount ? model.zones[String(i)] || "off" : "off";
      this._setSegClass(tile, zMode);
      const titleEl = tile.querySelector("title");
      const name = model.zoneNames[String(i)] || `Zone ${i}`;
      if (titleEl) {
        titleEl.textContent = i <= model.zonesCount ? `${name}: ${zMode}` : `Zone ${i} (unused on 8-zone)`;
      }
    }

    // Update bottom icons
    this._setSegClass(root.getElementById("iconPower"), model.acMains);
    this._setSegClass(root.getElementById("iconFault"), model.fault);

    const bellEl = root.getElementById("iconBell");
    if (bellEl) {
      bellEl.classList.remove("state-on", "state-blinking", "bell-ringing");
      if (model.alarm) {
        bellEl.classList.add("bell-ringing");
      }
    }

    this._setSegClass(root.getElementById("iconMoon"), model.night);

    const lockEl = root.getElementById("iconLock");
    if (lockEl) {
      lockEl.classList.remove(
        "state-on",
        "state-blinking",
        "lock-state-open",
        "lock-state-closed",
        "lock-state-alarm"
      );
      if (model.lock === "alarm") {
        lockEl.classList.add("state-on", "lock-state-alarm");
      } else if (model.alarmState === "arming") {
        lockEl.classList.add("state-blinking", "lock-state-closed");
      } else if (model.lock === "closed") {
        lockEl.classList.add("state-on", "lock-state-closed");
      } else {
        // Open padlock shows softly ghosted or active-open when connected
        lockEl.classList.add("lock-state-open");
        if (model.connected) {
          lockEl.classList.add("state-on");
        }
      }
    }

    // Update all 2x2 partition letters A..D (C & D stay off in 8-zone mode)
    for (const p of ["A", "B", "C", "D"]) {
      const pMode =
        model.zonesCount === 8 && (p === "C" || p === "D")
          ? "off"
          : model.partitions[p] || "off";
      this._setSegClass(root.getElementById(`part${p}`), pMode);
    }

    // Optional footer controls
    const footer = root.getElementById("mxFooter");
    const statusRow = root.getElementById("mxStatusRow");
    const histRow = root.getElementById("mxHistoryRow");
    const outRow = root.getElementById("mxOutputsRow");
    const showStatus = this._config.show_status_bar !== false;
    const showHistory = this._config.show_keypad_history !== false;
    const outEntries =
      model.expanderConnected === false
        ? []
        : Object.entries(model.outputs || {}).sort((a, b) => Number(a[0]) - Number(b[0]));
    const hasOutputs = outEntries.length > 0;

    if (footer) {
      footer.style.display =
        showStatus || showHistory || hasOutputs || this._config.input_mode === "buffered"
          ? "flex"
          : "none";
    }
    if (statusRow) statusRow.style.display = showStatus ? "flex" : "none";
    if (histRow) histRow.style.display = showHistory ? "flex" : "none";

    if (outRow) {
      outRow.classList.toggle("visible", hasOutputs);
      outRow.textContent = "";
      if (hasOutputs) {
        const pgmMax = model.zonesCount === 16 ? 4 : 2;
        for (const [k, isOn] of outEntries) {
          const idx = Number(k);
          const pillEl = document.createElement("span");
          pillEl.className = "mx-out-pill" + (isOn ? " on" : "");
          const shortLbl = idx <= pgmMax ? `OUT${idx}` : `AUX${idx}`;
          const friendly = model.outputNames?.[k];
          pillEl.title = friendly
            ? `${friendly}: ${isOn ? "Active" : "Idle"}`
            : `${shortLbl}: ${isOn ? "Active" : "Idle"}`;
          pillEl.textContent = shortLbl;
          outRow.appendChild(pillEl);
        }
      }
    }

    const pill = root.getElementById("mxStatePill");
    const stateLabel = root.getElementById("mxStateLabel");
    if (pill && stateLabel) {
      pill.classList.remove("armed", "arming", "pending", "night", "triggered", "offline");
      if (!model.available || !model.connected) {
        pill.classList.add("offline");
        stateLabel.textContent = "Offline";
      } else {
        if (model.alarmState === "triggered") pill.classList.add("triggered");
        else if (model.alarmState === "arming") pill.classList.add("arming");
        else if (model.alarmState === "pending") pill.classList.add("pending");
        else if (model.alarmState === "armed_night") pill.classList.add("night");
        else if (model.alarmState.startsWith("armed")) pill.classList.add("armed");
        stateLabel.textContent = STATE_LABELS[model.alarmState] || model.alarmState;
      }
    }

    const panelTag = root.getElementById("mxPanelTag");
    if (panelTag) {
      const partList = Object.entries(model.partitions)
        .filter(([, m]) => m !== "off")
        .map(([k]) => k)
        .join("");
      panelTag.textContent = partList
        ? `${model.zonesCount}z · Part ${partList}`
        : `${model.zonesCount}-Zone`;
    }

    const beepBadge = root.getElementById("mxBeepBadge");
    if (beepBadge) {
      beepBadge.classList.toggle("on", model.beepActive);
    }
    if (this._config.key_sound && model.beepActive && !this._lastBeepState) {
      playKeyBeep(2600, 70);
    }
    this._lastBeepState = model.beepActive;

    const histText = root.getElementById("mxHistoryText");
    if (histText) {
      histText.textContent = model.keypadHistory || "—";
    }
  }
}

class MicronMX900CardEditor extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    this._config = {};
    this._hass = null;
  }

  setConfig(config) {
    this._config = { ...config };
    this._render();
  }

  set hass(hass) {
    this._hass = hass;
    this._render();
  }

  _emitChange() {
    this.dispatchEvent(
      new CustomEvent("config-changed", {
        detail: { config: { ...this._config } },
        bubbles: true,
        composed: true,
      })
    );
  }

  _render() {
    const cfg = this._config || {};
    const entities = this._hass
      ? Object.keys(this._hass.states)
          .filter((eid) => eid.startsWith("alarm_control_panel."))
          .sort()
      : [];

    const entityOptions = entities
      .map(
        (eid) =>
          `<option value="${escapeHtml(eid)}" ${cfg.entity === eid ? "selected" : ""}>${escapeHtml(eid)}</option>`
      )
      .join("");

    this.shadowRoot.innerHTML = `
      <style>
        .ed-grid {
          display: grid;
          gap: 12px;
          padding: 4px 0;
          font-family: var(--paper-font-body1_-_font-family, Roboto, sans-serif);
          font-size: 14px;
        }
        label {
          display: flex;
          flex-direction: column;
          gap: 4px;
          font-weight: 500;
        }
        label.row {
          flex-direction: row;
          align-items: center;
          justify-content: space-between;
        }
        select, input[type="text"], input[type="number"] {
          padding: 7px 9px;
          border-radius: 6px;
          border: 1px solid var(--divider-color, #ccc);
          background: var(--card-background-color, #fff);
          color: var(--primary-text-color, #222);
          font-size: 14px;
        }
      </style>
      <div class="ed-grid">
        <label>
          Alarm Control Panel Entity
          ${
            entities.length
              ? `<select data-field="entity">
                   <option value="">-- Select entity --</option>
                   ${entityOptions}
                 </select>`
              : `<input type="text" data-field="entity" value="${escapeHtml(cfg.entity || "")}" placeholder="alarm_control_panel.micron_alarm" />`
          }
        </label>

        <label>
          Panel Type
          <select data-field="panel_type">
            <option value="auto" ${(cfg.panel_type || "auto") === "auto" ? "selected" : ""}>Auto-detect (8-zone / 16-zone)</option>
            <option value="8zone" ${cfg.panel_type === "8zone" ? "selected" : ""}>8-Zone (Z8020C — zones 1–8, A/B)</option>
            <option value="16zone" ${cfg.panel_type === "16zone" ? "selected" : ""}>16-Zone (Z16040C — zones 1–16, A–D)</option>
          </select>
        </label>

        <label>
          LCD & Keypad Color Theme
          <select data-field="theme">
            <option value="classic_cyan" ${(cfg.theme || "classic_cyan") === "classic_cyan" ? "selected" : ""}>Classic Cyan LCD + Lime Keys</option>
            <option value="teal_soft" ${cfg.theme === "teal_soft" ? "selected" : ""}>Soft Teal LCD + Pale Yellow Keys</option>
          </select>
        </label>

        <label>
          Keypad Input Mode
          <select data-field="input_mode">
            <option value="direct" ${(cfg.input_mode || "direct") === "direct" ? "selected" : ""}>Direct (send each keypress immediately)</option>
            <option value="buffered" ${cfg.input_mode === "buffered" ? "selected" : ""}>Buffered (enter code, send on # or Send)</option>
          </select>
        </label>

        <label class="row">
          <span>Show status bar</span>
          <input type="checkbox" data-field="show_status_bar" ${cfg.show_status_bar !== false ? "checked" : ""} />
        </label>

        <label class="row">
          <span>Show recent keypad history</span>
          <input type="checkbox" data-field="show_keypad_history" ${cfg.show_keypad_history !== false ? "checked" : ""} />
        </label>

        <label class="row">
          <span>Audible piezo key click / beep</span>
          <input type="checkbox" data-field="key_sound" ${cfg.key_sound ? "checked" : ""} />
        </label>
      </div>
    `;

    this.shadowRoot.querySelectorAll("[data-field]").forEach((input) => {
      input.addEventListener("change", (ev) => {
        const field = input.getAttribute("data-field");
        const val = input.type === "checkbox" ? ev.target.checked : ev.target.value;
        this._config = { ...this._config, [field]: val };
        this._emitChange();
      });
    });
  }
}

if (!customElements.get("micron-mx900-card")) {
  customElements.define("micron-mx900-card", MicronMX900Card);
}
if (!customElements.get("micron-mx900-card-editor")) {
  customElements.define("micron-mx900-card-editor", MicronMX900CardEditor);
}

window.customCards = window.customCards || [];
if (!window.customCards.some((c) => c.type === "micron-mx900-card")) {
  window.customCards.push({
    type: "micron-mx900-card",
    name: "Micron MX-900 Alarm Keypad",
    description:
      "Interactive Micron MX-900 LCD keypad card supporting 8-zone and 16-zone SCORPION panels.",
    preview: true,
    documentationURL: "https://github.com/schneemaier/esphome-micron-alarm",
  });
}

console.info(
  `%c MICRON MX-900 CARD %c v${CARD_VERSION} `,
  "color: #09212c; background: #13bee6; font-weight: 700; padding: 2px 6px; border-radius: 4px 0 0 4px;",
  "color: #15260e; background: #8ae05a; font-weight: 700; padding: 2px 6px; border-radius: 0 4px 4px 0;"
);
