#include "web/ServiceServer.h"

#include "AppConfig.h"
#include "time/WorldMarkets.h"

#include <Arduino.h>

namespace wc {

namespace {

// Page head up to the market <select>; options are generated from kMarkets.
const char* kPageHead = R"html(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>esp32_worldclock - service</title>
<style>
  :root { color-scheme: dark; }
  body { font-family: system-ui, sans-serif; background: #111418; color: #e6e6e6;
         margin: 0; padding: 1rem; max-width: 900px; margin-inline: auto; }
  h1 { font-size: 1.2rem; margin: 0 0 .2rem; }
  .sub { color: #8a93a0; font-size: .85rem; margin-bottom: 1rem; }
  .card { background: #1a1f26; border: 1px solid #2a313c; border-radius: 10px;
          padding: .8rem 1rem; margin-bottom: 1rem; }
  .card h2 { font-size: .9rem; margin: 0 0 .6rem; color: #9fb3cc;
             text-transform: uppercase; letter-spacing: .05em; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr));
          gap: .5rem .8rem; }
  .item .k { color: #8a93a0; font-size: .75rem; }
  .item .v { font-size: 1.05rem; font-variant-numeric: tabular-nums; }
  .keys { display: flex; gap: .5rem; flex-wrap: wrap; }
  .key { width: 54px; height: 40px; border-radius: 8px; background: #232a33;
         border: 1px solid #333d4a; display: flex; align-items: center;
         justify-content: center; font-size: .85rem; color: #8a93a0; }
  .key.on { background: #1f7a3d; border-color: #2ea55a; color: #fff; }
  button { background: #232a33; color: #e6e6e6; border: 1px solid #333d4a;
           border-radius: 8px; padding: .5rem .9rem; font-size: .9rem;
           cursor: pointer; margin: 0 .4rem .4rem 0; }
  button:hover { background: #2c3542; }
  button.danger { border-color: #7a3030; color: #ff9c9c; }
  select, input[type=range] { background: #232a33; color: #e6e6e6;
           border: 1px solid #333d4a; border-radius: 8px; padding: .4rem; }
  label { display: block; font-size: .8rem; color: #8a93a0; margin: .6rem 0 .2rem; }
  #msg { min-height: 1.2em; font-size: .85rem; color: #7fc9a0; margin-top: .5rem; }
  .row { display: flex; align-items: center; gap: .6rem; flex-wrap: wrap; }
</style>
</head>
<body>
<h1>esp32_worldclock &mdash; service page</h1>
<div class="sub" id="fw">device administration</div>

<div class="card">
  <h2>Status</h2>
  <div class="grid">
    <div class="item"><div class="k">Uptime</div><div class="v" id="uptime">&ndash;</div></div>
    <div class="item"><div class="k">Free heap</div><div class="v" id="heap">&ndash;</div></div>
    <div class="item"><div class="k">Chip temp</div><div class="v" id="temp">&ndash;</div></div>
    <div class="item"><div class="k">Reset reason</div><div class="v" id="reset">&ndash;</div></div>
    <div class="item"><div class="k">Wi-Fi</div><div class="v" id="wifi">&ndash;</div></div>
    <div class="item"><div class="k">Signal</div><div class="v" id="rssi">&ndash;</div></div>
    <div class="item"><div class="k">IP</div><div class="v" id="ip">&ndash;</div></div>
    <div class="item"><div class="k">MAC</div><div class="v" id="mac">&ndash;</div></div>
    <div class="item"><div class="k">NTP</div><div class="v" id="ntp">&ndash;</div></div>
    <div class="item"><div class="k">Sync age</div><div class="v" id="age">&ndash;</div></div>
    <div class="item"><div class="k">IST (left digits)</div><div class="v" id="ist">&ndash;</div></div>
    <div class="item"><div class="k" id="mkname">Market (right digits)</div><div class="v" id="mkt">&ndash;</div></div>
  </div>
</div>

<div class="card">
  <h2>Buttons &mdash; module 1 (live)</h2>
  <div class="keys" id="m1keys"></div>
</div>

<div class="card">
  <h2>Buttons &mdash; module 2 (live)</h2>
  <div class="keys" id="m2keys"></div>
</div>

<div class="card">
  <h2>Module 1 controls &mdash; world clock</h2>
  <label for="market">Market (right digits)</label>
  <select id="market">
)html";

const char* kPageTail = R"html(  </select>
</div>

<div class="card">
  <h2>Module 2 controls &mdash; timers &amp; date</h2>
  <div class="row" id="m2status">
    <div class="item"><div class="k">Mode</div><div class="v" id="m2mode">&ndash;</div></div>
    <div class="item"><div class="k">State</div><div class="v" id="m2state">&ndash;</div></div>
    <div class="item"><div class="k">Pomodoro phase</div><div class="v" id="m2phase">&ndash;</div></div>
  </div>
  <div class="row" style="margin-top:.6rem">
    <button onclick="act('/api/m2?op=stopwatch')">Stopwatch</button>
    <button onclick="act('/api/m2?op=countdown')">Countdown</button>
    <button onclick="act('/api/m2?op=pomodoro')">Pomodoro</button>
    <button onclick="act('/api/m2?op=cycle')">Cycle preset</button>
    <button onclick="act('/api/m2?op=toggle')">Start / pause</button>
    <button onclick="act('/api/m2?op=cancel')">Cancel &rarr; date</button>
  </div>
  <div class="row" style="margin-top:.4rem">
    <label for="cdpreset" style="margin:0">Countdown preset</label>
    <select id="cdpreset">
      <option value="0">1 min</option><option value="1">5 min</option>
      <option value="2">10 min</option><option value="3">15 min</option>
      <option value="4">25 min</option><option value="5">30 min</option>
      <option value="6">45 min</option><option value="7">60 min</option>
    </select>
    <label for="pompreset" style="margin:0">Pomodoro preset</label>
    <select id="pompreset">
      <option value="0">25 / 5</option><option value="1">50 / 10</option>
      <option value="2">90 / 20</option>
    </select>
  </div>
</div>

<div class="card">
  <h2>Device</h2>
  <label for="bright">Brightness (0&ndash;3, both modules)</label>
  <div class="row">
    <input type="range" id="bright" min="0" max="3" step="1" value="2">
    <span id="bval">2</span>
  </div>
  <div style="margin-top:.8rem">
    <button onclick="act('/api/selftest')">Module 1 self-test</button>
    <button onclick="act('/api/selftest2')">Module 2 self-test</button>
    <button onclick="act('/api/resync')">Force NTP resync</button>
    <button onclick="act('/api/reboot')">Reboot</button>
    <button class="danger" onclick="act('/api/factory-reset', 'Factory reset: wipe settings back to defaults?')">Factory reset</button>
  </div>
  <div id="msg"></div>
</div>

<script>
function makeKeys(elId, prefix) {
  const el = document.getElementById(elId);
  for (let i = 1; i <= 8; i++) {
    const d = document.createElement('div');
    d.className = 'key'; d.id = prefix + i; d.textContent = 'S' + i;
    el.appendChild(d);
  }
}
// NOTE: ids must not collide across modules (an earlier 'keys'+'keys2' naming
// nested module 2's boxes inside module 1's S2 box).
makeKeys('m1keys', 'm1k');
makeKeys('m2keys', 'm2k');
function fmtDur(s) {
  const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), ss = s % 60;
  return (h ? h + 'h ' : '') + m + 'm ' + ss + 's';
}
async function refreshStatus() {
  try {
    const s = await (await fetch('/api/status')).json();
    document.getElementById('fw').textContent = s.fw + ' \u00b7 device administration';
    document.getElementById('uptime').textContent = fmtDur(s.uptimeSec);
    document.getElementById('heap').textContent = Math.round(s.freeHeap / 1024) + ' KB';
    document.getElementById('temp').textContent = s.tempC.toFixed(1) + ' \u00b0C';
    document.getElementById('reset').textContent = s.resetReason;
    document.getElementById('wifi').textContent = s.wifi.connected ? 'connected' : 'down';
    document.getElementById('rssi').textContent = s.wifi.rssi + ' dBm';
    document.getElementById('ip').textContent = s.wifi.ip;
    document.getElementById('mac').textContent = s.wifi.mac;
    document.getElementById('ntp').textContent = s.ntp.state;
    document.getElementById('age').textContent =
      s.ntp.ageSec != null ? fmtDur(s.ntp.ageSec) : '\u2013';
    document.getElementById('ist').textContent = s.clock.ist;
    document.getElementById('mkname').textContent = s.clock.marketName + ' (right digits)';
    document.getElementById('mkt').textContent = s.clock.marketTime;
    document.getElementById('market').value = String(s.market.index);
    document.getElementById('bright').value = String(s.brightness);
    document.getElementById('bval').textContent = String(s.brightness);
    if (s.m2) {
      document.getElementById('m2mode').textContent = s.m2.mode;
      document.getElementById('m2state').textContent = s.m2.running ? 'running' : 'idle';
      document.getElementById('m2phase').textContent =
        s.m2.mode === 'pomodoro' ? s.m2.phase : '\u2013';
    }
  } catch (e) { /* device busy; retry next tick */ }
}
async function refreshKeys() {
  try {
    const k = await (await fetch('/api/keys')).json();
    for (let i = 0; i < 8; i++) {
      document.getElementById('m1k' + (i + 1)).classList.toggle('on', !!k.pressed[i]);
    }
  } catch (e) {}
  try {
    const k = await (await fetch('/api/keys2')).json();
    for (let i = 0; i < 8; i++) {
      document.getElementById('m2k' + (i + 1)).classList.toggle('on', !!k.pressed[i]);
    }
  } catch (e) {}
}
async function act(url, confirmMsg) {
  if (confirmMsg && !confirm(confirmMsg)) return;
  try {
    const r = await fetch(url, { method: 'POST' });
    document.getElementById('msg').textContent = await r.text();
  } catch (e) {
    document.getElementById('msg').textContent = 'request failed: ' + e;
  }
  setTimeout(refreshStatus, 400);
}
document.getElementById('market').onchange = e => act('/api/market?index=' + e.target.value);
document.getElementById('cdpreset').onchange =
  e => act('/api/m2?op=countdown&preset=' + e.target.value);
document.getElementById('pompreset').onchange =
  e => act('/api/m2?op=pomodoro&preset=' + e.target.value);
document.getElementById('bright').oninput =
  e => { document.getElementById('bval').textContent = e.target.value; };
document.getElementById('bright').onchange =
  e => act('/api/brightness?level=' + e.target.value);
setInterval(refreshStatus, 2000);
setInterval(refreshKeys, 300);
refreshStatus();
refreshKeys();
</script>
</body>
</html>
)html";

}  // namespace

void ServiceServer::begin(const Actions& actions) {
    actions_ = actions;

    server_.on("/", HTTP_GET, [this]() {
        String page = kPageHead;
        for (int i = 0; i < kMarketCount; ++i) {
            page += "<option value=\"";
            page += String(i);
            page += "\">S";
            page += String(i + 1);
            page += " &middot; ";
            page += kMarkets[i].name;
            page += "</option>";
        }
        page += kPageTail;
        server_.send(200, "text/html", page);
    });

    server_.on("/api/status", HTTP_GET, [this]() {
        server_.send(200, "application/json", actions_.statusJson());
    });

    server_.on("/api/keys", HTTP_GET, [this]() { handleKeys(actions_.readKeys); });
    server_.on("/api/keys2", HTTP_GET, [this]() { handleKeys(actions_.readKeys2); });

    server_.on("/api/selftest", HTTP_POST, [this]() {
        actions_.startSelfTest();
        server_.send(200, "text/plain", "module 1 self-test running (3 s)");
    });

    server_.on("/api/selftest2", HTTP_POST, [this]() {
        actions_.startSelfTest2();
        server_.send(200, "text/plain", "module 2 self-test running (3 s)");
    });

    // Module-2 timer controls, mirroring physical keys S1-S6:
    //   op=stopwatch|countdown|pomodoro|cycle|toggle|cancel
    //   optional preset=N (countdown 0-7 = 1/5/10/15/25/30/45/60 min;
    //   pomodoro 0-2 = 25/5, 50/10, 90/20); omitted keeps the current preset.
    server_.on("/api/m2", HTTP_POST, [this]() {
        const String op = server_.arg("op");
        int code = -1;
        if (op == "stopwatch") {
            code = kM2Stopwatch;
        } else if (op == "countdown") {
            code = kM2Countdown;
        } else if (op == "pomodoro") {
            code = kM2Pomodoro;
        } else if (op == "cycle") {
            code = kM2CyclePreset;
        } else if (op == "toggle") {
            code = kM2Toggle;
        } else if (op == "cancel") {
            code = kM2Cancel;
        }
        if (code < 0) {
            server_.send(400, "text/plain",
                         "bad op (expected stopwatch|countdown|pomodoro|cycle|"
                         "toggle|cancel)");
            return;
        }
        const int preset = server_.hasArg("preset") ? server_.arg("preset").toInt() : -1;
        actions_.m2Action(code, preset);
        server_.send(200, "text/plain", "module 2: " + op + " applied");
    });

    server_.on("/api/resync", HTTP_POST, [this]() {
        actions_.forceResync();
        server_.send(200, "text/plain", "NTP resync queued");
    });

    server_.on("/api/factory-reset", HTTP_POST, [this]() {
        actions_.factoryReset();
        server_.send(200, "text/plain", "factory reset done: defaults restored");
    });

    server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });

    server_.on("/api/brightness", HTTP_POST, [this]() {
        const int level = server_.arg("level").toInt();
        if (level < 0 || level > app::MAX_BRIGHTNESS) {
            server_.send(400, "text/plain", "bad level (expected 0-3)");
            return;
        }
        actions_.setBrightness(level);
        server_.send(200, "text/plain", "brightness set to " + String(level));
    });

    server_.on("/api/market", HTTP_POST, [this]() {
        const int index = server_.arg("index").toInt();
        if (index < 0 || index >= kMarketCount) {
            server_.send(400, "text/plain", "bad index (expected 0-7)");
            return;
        }
        actions_.setMarket(index);
        server_.send(200, "text/plain",
                       "market set to " + String(kMarkets[index].name));
    });

    server_.begin();
}

void ServiceServer::handleClient() {
    server_.handleClient();
}

void ServiceServer::handleKeys(const std::function<std::uint8_t()>& readKeys) {
    const std::uint8_t keys = readKeys();
    String j = F("{\"keys\":");
    j += String(keys);
    j += F(",\"pressed\":[");
    for (int i = 0; i < 8; ++i) {
        j += ((keys >> i) & 0x01u) ? "true" : "false";
        if (i < 7) {
            j += ',';
        }
    }
    j += F("]}");
    server_.send(200, "application/json", j);
}

void ServiceServer::handleReboot() {
    server_.send(200, "text/plain", "rebooting...");
    delay(150);  // let the response flush before the reset
    ESP.restart();
}

}  // namespace wc