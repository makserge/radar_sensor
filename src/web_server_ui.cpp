#include "web_server_ui.h"
#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_wifi.h>
#include "constants.h"
#include "ld2454_sensor.h"
#include "ld24xx_sensor.h"
#include "radar_history.h"
#include "ota_image.h"
#include "ota_trial.h"
#include "task_registry.h"
#include "node_log.h"

WebUi webUi;

// Server-side OTA state, polled by the web UI so it can confirm the flash
// actually succeeded (and show a real error) rather than just assuming
// success once the upload finishes.
static volatile bool otaActive = false;
static volatile size_t otaWrittenBytes = 0;
static String otaLastError = "";
static bool otaLastSuccess = false;
static unsigned long otaStartMs = 0;
static OtaMarkerScanner otaMarker;   // has the uploaded file this board's marker?

// Minimal, dependency-free HTML/JS UI: firmware flash panel with
// upload/flash progress, running-firmware fingerprint and WiFi reset.
static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Radar Node</title>
<style>
/* Dark palette (night). The light palette below is switched in by
   applyTheme() from the browser's local time of day. */
:root{color-scheme:dark;
  --bg:#111;--fg:#eee;--card:#1c1c1c;--line:#333;--accent:#4ea3ff;--ok:#9a9;--muted:#888;
  --ctl-bg:#2a2a2a;--ctl-border:#444;--danger:#e05a5a;--danger-border:#6a3030}
:root[data-theme=light]{color-scheme:light;
  --bg:#f1f2f4;--fg:#1c1c1c;--card:#fff;--line:#dcdcdc;--accent:#1f6fd1;--ok:#3d7a3d;--muted:#777;
  --ctl-bg:#f7f7f7;--ctl-border:#bbb;--danger:#c43c3c;--danger-border:#e3a3a3}
body{font-family:system-ui,sans-serif;margin:0;padding:1rem;background:var(--bg);color:var(--fg)}
h1{font-size:1.2rem} .card{background:var(--card);border-radius:8px;padding:1rem;margin-bottom:.75rem}
.section-title{font-weight:600;margin-bottom:.6rem}
.status{font-size:.85rem;color:var(--ok)} .muted{color:var(--muted)}
button{background:var(--ctl-bg);color:var(--fg);border:1px solid var(--ctl-border);border-radius:6px;padding:.5rem .8rem}
button:disabled{opacity:.5}
button.btn-danger{color:var(--danger);border-color:var(--danger-border)}
input[type=file]{color:var(--fg);font-size:.85rem}
.progress-track{background:var(--ctl-bg);border-radius:4px;height:10px;overflow:hidden;margin-top:.6rem}
.progress-bar{background:var(--accent);height:100%;width:0%;transition:width .2s}
.progress-bar.error{background:var(--danger)}
</style>
<script>
// Light theme by day, dark by night - decided from the viewing browser's
// local clock, re-checked every minute. Runs before the body renders so
// the page never flashes the wrong theme on load.
function applyTheme(){
  const h = new Date().getHours();
  const light = h >= 7 && h < 19;
  document.documentElement.setAttribute('data-theme', light ? 'light' : 'dark');
}
applyTheme(); setInterval(applyTheme, 60000);
</script>
</head><body>
<h1>Radar Node</h1>
<div class="card">
  <div class="section-title">Radars now</div>
  <div id="r54">LD2454: loading...</div>
  <div id="r24">Second radar: loading...</div>
  <div class="status muted" id="rInfo" style="margin-top:.6rem"></div>
</div>
<div class="card">
  <div class="section-title">Log</div>
  <pre id="log" style="max-height:16rem;overflow:auto;font-size:.8rem;white-space:pre-wrap;margin:0 0 .6rem"></pre>
  <a href="/api/history" download="radar_history.csv">Radar history, last 10 minutes (CSV)</a>
</div>
<div class="card" id="cfg" style="display:none">
  <div class="section-title">LD2412 settings</div>
  <div class="status" id="cfgNow" style="margin-bottom:.6rem"></div>
  <label>Farthest distance <select id="cfgGate"></select></label>
  <button class="cfgBtn" onclick="cfgPost('max-gate?gate=' + document.getElementById('cfgGate').value)">Save</button>
  <button class="cfgBtn" onclick="cfgPost('read')">Read again</button>
  <div class="status muted" style="margin:.8rem 0 .4rem">Calibration learns the empty room: leave it first, nothing may move there. The radar reports nobody until it is done.</div>
  <button class="cfgBtn" onclick="if (confirm('Is the room empty? The radar learns it as background.')) cfgPost('calibrate')">Calibrate empty room</button>
</div>
<div class="card">
  <div class="section-title">Firmware update (OTA)</div>
  <div class="status" id="fwCurrent" style="margin-bottom:.6rem">loading...</div>
  <input type="file" id="otaFile" accept=".bin">
  <button id="otaBtn" onclick="flashFirmware()">Flash</button>
  <div class="progress-track"><div class="progress-bar" id="otaBar"></div></div>
  <div class="status" id="otaLabel">Select a firmware.bin file to flash over WiFi.</div>
</div>
<div class="card">
  <div class="section-title">WiFi</div>
  <div class="status muted" style="margin-bottom:.6rem">Erases the saved WiFi network and reboots into the setup access point.</div>
  <button id="resetWifiBtn" class="btn-danger" onclick="resetWifi()">Reset WiFi</button>
</div>
<script>
async function loadStatus(){
  try {
    const r = await fetch('/api/ota/status'); const s = await r.json();
    document.getElementById('fwCurrent').innerText =
      `Running firmware: MD5 ${s.fwMd5} (${s.fwSize} bytes) | IP ${s.ip} | up ${Math.floor(s.uptimeSec / 60)} min`;
  } catch (e) { /* device rebooting or offline - keep the last text */ }
}
async function resetWifi(){
  if (!confirm('This erases the saved WiFi network and reboots the device into setup mode. Continue?')) return;
  const btn = document.getElementById('resetWifiBtn');
  btn.innerText = 'Resetting...'; btn.disabled = true;
  let r = null;
  try {
    r = await fetch('/api/reset-wifi', {method:'POST'});
  } catch (e) { /* device is rebooting, connection may drop mid-response */ }
  if (r && !r.ok) {
    alert('WiFi reset refused: ' + await r.text());
    btn.innerText = 'Reset WiFi'; btn.disabled = false;
    return;
  }
  alert('WiFi reset - the device is rebooting into setup mode. Connect to its "Radar Node" WiFi network to reconfigure it.');
}

function flashFirmware(){
  const fileInput = document.getElementById('otaFile');
  const btn = document.getElementById('otaBtn');
  const bar = document.getElementById('otaBar');
  const label = document.getElementById('otaLabel');
  if (!fileInput.files.length) { alert('Choose a firmware .bin file first'); return; }

  btn.disabled = true;
  bar.classList.remove('error');
  bar.style.width = '0%';
  label.innerText = 'Uploading...';

  const xhr = new XMLHttpRequest();
  xhr.upload.onprogress = (e) => {
    if (e.lengthComputable) {
      const pct = Math.round((e.loaded / e.total) * 100);
      bar.style.width = pct + '%';
      label.innerText = `Uploading & flashing: ${pct}%`;
    }
  };
  xhr.onload = async () => {
    if (xhr.status === 200) {
      bar.style.width = '100%';
      label.innerText = 'Verifying flash...';
      // Confirm the device-side write actually succeeded before promising a reboot.
      try {
        const r = await fetch('/api/ota/status');
        const s = await r.json();
        if (s.error) {
          bar.classList.add('error');
          label.innerText = 'Flash failed: ' + s.error;
          btn.disabled = false;
          return;
        }
      } catch (e) { /* device may already be rebooting; fall through */ }
      label.innerText = 'Flash complete - device rebooting...';
      let secs = 8;
      const iv = setInterval(() => {
        secs--;
        label.innerText = `Rebooting... reconnecting in ${secs}s`;
        if (secs <= 0) { clearInterval(iv); location.reload(); }
      }, 1000);
    } else {
      bar.classList.add('error');
      label.innerText = 'Flash failed: ' + xhr.responseText;
      btn.disabled = false;
    }
  };
  xhr.onerror = () => {
    bar.classList.add('error');
    label.innerText = 'Upload error - check connection and try again.';
    btn.disabled = false;
  };
  const formData = new FormData();
  formData.append('firmware', fileInput.files[0]);
  xhr.open('POST', '/update');
  xhr.send(formData);
}

let cfgShown = '';
function showConfig(c){
  document.getElementById('cfg').style.display = c ? '' : 'none';
  if (!c) return;
  const known = c.result === 'ok' || c.result === 'refused';
  let text = {none: 'Reading...', no_answer: 'The radar does not answer: is its RX on GPIO6?'}[c.result] || '';
  if (known) text = `Now: ${(c.minGate * c.gateCm / 100).toFixed(2)} to ${(c.maxGate * c.gateCm / 100).toFixed(2)} m, "nobody" after ${c.holdSec} s`
    + (c.calibrating ? ' | calibrating...' : '') + (c.result === 'refused' ? ' | the radar refused the last change' : '');
  document.getElementById('cfgNow').innerText = c.busy ? 'Working...' : text;
  document.querySelectorAll('.cfgBtn').forEach((b, i) => b.disabled = c.busy || c.calibrating || (!known && i !== 1));
  const key = known ? c.gateCm + '/' + c.maxGate : '';
  if (known && key !== cfgShown) {     // only on a change, or a choice being made would jump back
    cfgShown = key;
    const sel = document.getElementById('cfgGate');
    sel.innerHTML = '';
    for (let g = Math.max(1, c.minGate); g <= 13; g++) sel.add(new Option((g * c.gateCm / 100).toFixed(2) + ' m', g, false, g === c.maxGate));
  }
}
async function cfgPost(what){
  try {
    const r = await fetch('/api/ld2412/' + what, {method: 'POST'});
    if (!r.ok) alert(await r.text());
  } catch (e) { alert('No connection'); }
}
const STATES = ['nobody', 'moving', 'still', 'moving + still'];
async function loadRadar(){
  try {
    const s = await (await fetch('/api/radar')).json();
    document.getElementById('r54').innerText = 'LD2454: ' + (s.targets.length
      ? s.targets.map(t => `x ${(t.x / 1000).toFixed(2)} m, y ${(t.y / 1000).toFixed(2)} m, ${t.v} cm/s`).join(' | ') : 'nobody')
      + (s.linked ? '' : ' (no answer from the radar)');
    const p = s.second;
    document.getElementById('r24').innerText = s.secondName + ': ' + (p
      ? `${STATES[p.state]} | moving ${p.movingCm} cm, energy ${p.movingEnergy} | still ${p.stillCm} cm, energy ${p.stillEnergy}` : 'sends nothing');
    showConfig(s.config);
    document.getElementById('rInfo').innerText = `Wi-Fi ${s.rssi} dBm | up ${s.uptimeSec} s`;
  } catch (e) { document.getElementById('rInfo').innerText = 'no connection'; }
  setTimeout(loadRadar, 1000);
}
async function loadLog(){
  try {
    const el = document.getElementById('log');
    const end = el.scrollTop + el.clientHeight >= el.scrollHeight - 5;
    el.innerText = await (await fetch('/api/log')).text();
    if (end) el.scrollTop = el.scrollHeight;
  } catch (e) { /* offline - keep the last text */ }
  setTimeout(loadLog, 5000);
}
loadRadar(); loadLog();
loadStatus(); setInterval(loadStatus, 10000);
</script></body></html>
)HTML";


// Hostname part of a Host header or an Origin/Referer URL: no scheme, path
// or port, lowercased.
static String hostOnly(String s) {
    int scheme = s.indexOf("://");
    if (scheme >= 0) s = s.substring(scheme + 3);
    int slash = s.indexOf('/');
    if (slash >= 0) s = s.substring(0, slash);
    if (s.startsWith("[")) { // IPv6 literal
        int rb = s.indexOf(']');
        if (rb > 0) s = s.substring(0, rb + 1);
    } else {
        int colon = s.lastIndexOf(':');
        if (colon >= 0) s = s.substring(0, colon);
    }
    s.toLowerCase();
    if (s.endsWith(".")) s.remove(s.length() - 1); // FQDN form "name.lan."
    return s;
}

// Names this device can legitimately be reached by on a LAN: an IP
// literal, a single-label router-DNS name, or a local-only suffix. Anything
// else in Host means DNS rebinding (an attacker's domain re-pointed at the
// device so a web page can read its API).
static bool isLocalHostName(const String &h) {
    // No Host at all: not a browser (browsers always send it) - and the
    // WebServer keeps the previous request's value then anyway.
    if (h.length() == 0) return true;
    IPAddress ip;
    if (ip.fromString(h) || h.startsWith("[")) return true;
    if (h.indexOf('.') < 0) return true;
    // Local-only suffixes (plus ones whose DNS an attacker can't control:
    // ts.net = Tailscale MagicDNS, fritz.box/speedport.ip = router names).
    static const char *const suffixes[] = {".local", ".lan", ".home", ".home.arpa", ".internal",
                                           ".localdomain", ".fritz.box", ".speedport.ip",
                                           ".mshome.net", ".ts.net"};
    for (const char *suf : suffixes) {
        if (h.endsWith(suf)) return true;
    }
    // Site-specific extra suffix (e.g. an office DNS zone), set at build time.
    if (strlen(WEB_EXTRA_HOST_SUFFIX) > 0 && h.endsWith(WEB_EXTRA_HOST_SUFFIX)) return true;
    return false;
}

// No login on this LAN device (by design), but no other WEBSITE may drive
// it either: a page open in any browser on the LAN could otherwise POST to
// /update (multipart is CORS-safelisted, no preflight) and flash arbitrary
// firmware, or wipe the WiFi credentials. Browsers always send Origin on
// cross-site POSTs (and "null" from sandboxed frames), so a state-changing
// request whose Origin (or, without one, Referer) names a different host
// than the device is refused. Non-browser clients (curl) send neither and
// stay allowed.
bool WebUi::requestAllowed(bool mutating, bool respond) {
    String host = hostOnly(_server.hostHeader());
    bool ok = isLocalHostName(host);
    if (ok && mutating) {
        String origin = _server.header("Origin");
        if (origin == "null") {
            ok = false;
        } else {
            if (origin.length() == 0) origin = _server.header("Referer");
            if (origin.length() > 0 && hostOnly(origin) != host) ok = false;
        }
    }
    if (!ok) {
        nodeLog.printf("[Web] Refused %s request (Host '%s', Origin '%s')\n",
                      mutating ? "state-changing" : "read", host.c_str(), _server.header("Origin").c_str());
        if (respond) {
            _server.send(403, "text/plain", isLocalHostName(host)
                ? "forbidden: request from another website"
                : "forbidden: unknown host name - open the device by its IP address "
                  "(or add your DNS suffix via WEB_EXTRA_HOST_SUFFIX)");
        }
    }
    return ok;
}

// Park the radar and MQTT tasks for the flash write.
static bool otaMode = false;

static void enterOtaMode() {
    pauseBackgroundTasksForOta();
    otaMode = true;
}

static void leaveOtaMode() {
    if (!otaMode) return;
    otaMode = false;
    resumeBackgroundTasksAfterOta();
}

bool WebUi::otaRunning() const { return otaMode; }

void WebUi::begin() {
    // Content-Type: handleOtaUpload() needs it to tell an upload from a plain POST.
    static const char *headerKeys[] = {"Origin", "Referer", "Content-Type"};
    _server.collectHeaders(headerKeys, 3);

    auto get = [this](const char *path, std::function<void()> h) {
        _server.on(path, HTTP_GET, [this, h]() { if (requestAllowed(false)) h(); });
    };
    auto change = [this](const char *path, HTTPMethod method, std::function<void()> h) {
        _server.on(path, method, [this, h]() { if (requestAllowed(true)) h(); });
    };

    get("/", [this]() { handleRoot(); });
    get("/api/ota/status", [this]() { handleApiOtaStatus(); });
    get("/api/radar", [this]() { handleApiRadar(); });
    get("/api/history", [this]() { handleApiHistory(); });
    get("/api/log", [this]() { _server.send(200, "text/plain; charset=utf-8", nodeLog.recent()); });
#ifdef PRESENCE_RADAR_LD2412
    change("/api/ld2412/read", HTTP_POST, [this]() { handleApiLd2412(LD2412_REQ_READ); });
    change("/api/ld2412/max-gate", HTTP_POST, [this]() { handleApiLd2412(LD2412_REQ_MAX_GATE); });
    change("/api/ld2412/calibrate", HTTP_POST, [this]() { handleApiLd2412(LD2412_REQ_CALIBRATE); });
#endif
    change("/api/reset-wifi", HTTP_POST, [this]() { handleApiResetWifi(); });

    // OTA firmware upload: POST /update with multipart file "firmware".
    // Progress is tracked client-side (browser knows the file size via the
    // upload.onprogress event), since flash writes happen synchronously as
    // each chunk streams in; /api/ota/status lets the UI confirm success
    // before promising a reboot.
    _server.on("/update", HTTP_POST,
        [this]() { handleOtaDone(); },
        [this]() { handleOtaUpload(); }
    );

    _server.begin();
    otaTrialWebStarted();
    nodeLog.printf("[Web] UI and OTA ready at http://%s/\n", WiFi.localIP().toString().c_str());
}

void WebUi::loop() {
    _server.handleClient();
    otaTrialLoop();
}

void WebUi::handleRoot() {
    _server.send_P(200, "text/html", INDEX_HTML);
}

void WebUi::handleApiOtaStatus() {
    JsonDocument doc;
    doc["active"] = (bool)otaActive;
    doc["written"] = (size_t)otaWrittenBytes;
    doc["success"] = otaLastSuccess;
    if (otaLastError.length()) doc["error"] = otaLastError;
    // MD5 of the running image (computed once, then cached by the core) - it
    // changes with every flashed build, so it shows whether an OTA took effect.
    doc["fwMd5"] = ESP.getSketchMD5();
    doc["fwSize"] = ESP.getSketchSize();
    doc["ip"] = WiFi.localIP().toString();
    doc["uptimeSec"] = millis() / 1000;
    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebUi::handleApiRadar() {
    JsonDocument doc;
    doc["uptimeSec"] = millis() / 1000;
    doc["rssi"] = WiFi.RSSI();
    doc["linked"] = ld2454Sensor.isMultiTargetEnabled();
    JsonArray targets = doc["targets"].to<JsonArray>();
    for (uint8_t i = 0; i < ld2454Sensor.getTargetCount(); i++) {
        const Ld2454TargetData t = ld2454Sensor.getTarget(i);
        if (!t.valid) continue;
        JsonObject o = targets.add<JsonObject>();
        o["x"] = t.x; o["y"] = t.y; o["v"] = t.speed;
    }
    doc["secondName"] = LD24XX_NAME;
    Ld24xxReading r;
    if (ld24xxSensor.reading(&r)) {
        JsonObject o = doc["second"].to<JsonObject>();
        o["state"] = r.state;
        o["movingCm"] = r.movingCm; o["movingEnergy"] = r.movingEnergy;
        o["stillCm"] = r.stillCm;   o["stillEnergy"] = r.stillEnergy;
    }
#ifdef PRESENCE_RADAR_LD2412
    bool busy;
    const Ld2412Settings s = ld24xxSensor.settings(&busy);
    static const char* const RESULTS[] = {"none", "ok", "no_answer", "refused"};
    JsonObject c = doc["config"].to<JsonObject>();
    c["result"] = RESULTS[s.result];
    c["busy"] = busy;
    c["calibrating"] = s.calibrating;
    c["minGate"] = s.basic.minGate;
    c["maxGate"] = s.basic.gates > 0 ? s.basic.gates - 1 : 0;
    c["gateCm"] = s.gateCm;
    c["holdSec"] = s.basic.holdS;
#endif
    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebUi::handleApiLd2412(int request) {
#ifdef PRESENCE_RADAR_LD2412
    int gate = 0;
    if (request == LD2412_REQ_MAX_GATE) {
        const String a = _server.arg("gate");
        gate = a.toInt();
        if (a != String(gate) || gate < 1 || gate > LD2412_LAST_GATE) {
            _server.send(400, "text/plain", "gate: 1 to 13");
            return;
        }
    }
    const bool taken = ld24xxSensor.request((Ld2412Request)request, (uint8_t)gate);
    _server.send(taken ? 202 : 409, "text/plain", taken ? "started" : "busy, try again");
#else
    (void)request;
#endif
}

void WebUi::handleApiHistory() {
    _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    _server.send(200, "text/csv", "uptime_s,targets,x_mm,y_mm,second_state,moving_cm,moving_energy,still_cm,still_energy\n");
    String part;
    part.reserve(1100);
    for (size_t i = 0; i < radarHistory.count(); i++) {
        const RadarSample& s = radarHistory.at(i);
        char line[80];
        snprintf(line, sizeof(line), "%lu,%u,%d,%d,%d,%u,%u,%u,%u\n", (unsigned long)s.s, s.targets, s.x, s.y,
                 s.state == 255 ? -1 : s.state, s.movingCm, s.movingEnergy, s.stillCm, s.stillEnergy);
        part += line;
        if (part.length() > 1000) { _server.sendContent(part); part = ""; }
    }
    if (part.length()) _server.sendContent(part);
    _server.sendContent("");
}

void WebUi::handleApiResetWifi() {
    nodeLog.println("[WiFi] Reset requested via web UI - erasing credentials and rebooting");
    _server.send(200, "text/plain", "WiFi credentials cleared - rebooting into setup mode");
    delay(300); // let the reply leave before the reboot drops the connection
    // After a fallback to the backup network the driver's config is RAM-only
    // (wifi_management.cpp): back to flash, or the erase would never reach NVS.
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    WiFiManager wm;
    wm.resetSettings();
    delay(200);
    ESP.restart();
}

void WebUi::handleOtaDone() {
    if (!requestAllowed(true)) return; // the upload itself was already refused at its start
    // Success only if handleOtaUpload() actually completed a flash: a
    // refused upload (cross-site, begin() failed) never starts Update, so
    // !Update.hasError() alone would read as success and reboot the device
    // on the OLD firmware.
    bool ok = otaLastSuccess;
    _server.sendHeader("Connection", "close");
    _server.send(ok ? 200 : 500, "text/plain",
                 ok ? "OK, rebooting" : (otaLastError.length() ? otaLastError.c_str() : "OTA failed"));
    if (ok) {
        delay(500);
        ESP.restart();
    }
    leaveOtaMode();
}

void WebUi::handleOtaUpload() {
    // The core reads the whole body inside handleClient(), so loop() does not come round until it is in, also for an
    // upload refused below. A chunk arriving shows that the web server works: without this a slow upload during a
    // trial would roll back a healthy image.
    otaTrialLoop();
    // The core also calls this for the body of a POST that is not multipart (its "raw" path, the same callback).
    // There is no upload object then: _server.upload() would dereference a null pointer and reboot the node.
    // The core takes its multipart path exactly when Content-Type starts with "multipart/", and clears the
    // collected headers before every request. handleOtaDone() then answers 500.
    if (!_server.header("Content-Type").startsWith("multipart/")) return;
    HTTPUpload &upload = _server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        if (!requestAllowed(true, false)) { // cross-site: never start writing an image
            otaLastError = "forbidden: cross-site request";
            otaLastSuccess = false;
            return;
        }
        if (otaTrialRunning()) { // writing now would overwrite the image to go back to
            otaLastError = "The last update is still on trial - try again in a minute";
            otaLastSuccess = false;
            return;
        }
        nodeLog.printf("[OTA] Start: %s - pausing background tasks\n", upload.filename.c_str());
        otaActive = true;
        otaWrittenBytes = 0;
        otaLastError = "";
        otaLastSuccess = false;
        otaStartMs = millis();
        otaMarker.begin(OTA_BOARD_MARKER);
        enterOtaMode();
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            otaLastError = "Update.begin() failed - check partition scheme has room for OTA";
            Update.printError(Serial);
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (!Update.isRunning()) return; // begin() refused/never ran - drain the stream silently
        otaMarker.feed(upload.buf, upload.currentSize);
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            otaLastError = "Flash write failed mid-upload";
            Update.printError(Serial);
        } else {
            otaWrittenBytes += upload.currentSize;
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        otaActive = false;
        // Not running: begin() refused/never ran, or a write failure already aborted it - error recorded.
        if (Update.isRunning()) {
            // Checked before end(), which is what makes the new image the boot one.
            if (otaLastError.length() == 0 && !otaMarker.found()) {
                otaLastError = "Refused: no marker of this board in the file (not a radar node image)";
            }
            if (otaLastError.length() == 0 && Update.end(true)) {
                otaLastSuccess = true;
                nodeLog.printf("[OTA] Success, %u bytes in %lu ms\n", (unsigned)upload.totalSize, millis() - otaStartMs);
                return; // stay in OTA mode; handleOtaDone() reboots into the new image
            }
            if (otaLastError.length()) {
                Update.abort(); // a write failed or the image is not for this board - never make it the boot one
            } else {
                otaLastError = "Update.end() failed - image may be corrupt or too large";
                Update.printError(Serial);
            }
        }
        nodeLog.printf("[OTA] Failed: %s - resuming normal operation\n", otaLastError.c_str());
        leaveOtaMode();
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        // The browser went away or stalled mid-upload; the boot partition is untouched.
        otaActive = false;
        otaLastError = "Upload aborted";
        Update.end(false);
        nodeLog.println("[OTA] Upload aborted - resuming normal operation");
        leaveOtaMode();
    }
}
