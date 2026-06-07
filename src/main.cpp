#include <Arduino.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>

#include <map>
#include <vector>

#include "RDM.h"
#include "fm225.h"
#include "radar.h"

namespace {

#ifndef FM225_AP_SSID
#define FM225_AP_SSID "ESP32S3-Access-Dashboard"
#endif
#ifndef FM225_AP_PASSWORD
#define FM225_AP_PASSWORD ""
#endif
#ifndef FM225_WIFI_SSID
#define FM225_WIFI_SSID ""
#endif
#ifndef FM225_WIFI_PASSWORD
#define FM225_WIFI_PASSWORD ""
#endif

constexpr char AP_SSID[] = FM225_AP_SSID;
constexpr char AP_PASSWORD[] = FM225_AP_PASSWORD;
constexpr char WIFI_SSID[] = FM225_WIFI_SSID;
constexpr char WIFI_PASSWORD[] = FM225_WIFI_PASSWORD;
constexpr char MDNS_HOSTNAME[] = "fm";
constexpr char MDNS_URL[] = "http://fm.local";
constexpr uint32_t STATUS_PUSH_INTERVAL_MS = 250;
constexpr size_t MAX_LOGS = 40;

struct LogEntry {
  String source;
  String message;
  uint32_t atMs = 0;
};

WebServer server(80);
std::vector<LogEntry> logs;

uint32_t lastBlinkMs = 0;
uint32_t lastStatusRequestMs = 0;

uint16_t fmLastFaceId = 0;
String fmLastFaceName;
uint32_t fmLastFaceAtMs = 0;
int fmLastVerifyCode = -1;
uint32_t fmLastVerifyFailAtMs = 0;
int fmLastEnrollResult = -1;
uint32_t fmLastEnrollAtMs = 0;
String fmStatus = "unknown";
std::vector<uint16_t> fmUserIds;
std::map<uint16_t, String> fmUsers;

Radar::TargetData radarTarget;
uint16_t radarLastAckCommand = 0;
uint16_t radarLastAckStatus = 0;
uint32_t radarLastAckAtMs = 0;
String radarFirmware = "";
String radarMac = "";

RDM::TagData rdmLastTag;
bool rdmNewTagAvailable = false;

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 Access Dashboard</title>
<style>
:root{color-scheme:light;--bg:#f6f7f9;--panel:#fff;--line:#d9dee7;--ink:#18202a;--muted:#677386;--ok:#18794e;--bad:#b42318;--warn:#946200;--accent:#1769aa}
*{box-sizing:border-box}body{margin:0;font:14px/1.4 system-ui,-apple-system,Segoe UI,sans-serif;background:var(--bg);color:var(--ink)}
header{position:sticky;top:0;z-index:2;background:#fff;border-bottom:1px solid var(--line);padding:12px 16px;display:flex;align-items:center;justify-content:space-between;gap:12px}
h1{font-size:18px;margin:0}main{padding:16px;display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px}.wide{grid-column:1/-1}
section{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:14px;min-width:0}h2{font-size:15px;margin:0 0 10px}
.metric{display:grid;grid-template-columns:150px minmax(0,1fr);gap:6px 10px;margin:8px 0}.fm-metric{grid-template-columns:90px minmax(0,1fr) 90px minmax(0,1fr)}.label{color:var(--muted)}.value{font-weight:600;overflow-wrap:anywhere}
.pill{display:inline-flex;align-items:center;min-height:24px;padding:2px 8px;border-radius:999px;background:#eef2f7;color:var(--ink);font-weight:700}.ok{background:#e8f5ee;color:var(--ok)}.bad{background:#fdecec;color:var(--bad)}.warn{background:#fff5d8;color:var(--warn)}
.actions{display:flex;flex-wrap:wrap;gap:8px;margin-top:12px}button,input,select{font:inherit}button{border:1px solid #b8c2d1;background:#fff;border-radius:7px;padding:7px 10px;cursor:pointer}button.primary{background:var(--accent);border-color:var(--accent);color:#fff}
input,select{border:1px solid #b8c2d1;border-radius:7px;padding:7px 9px;min-width:0}.inline{display:grid;grid-template-columns:1fr auto;gap:8px;margin-top:8px}.triple{display:grid;grid-template-columns:1fr 1fr auto;gap:8px;margin-top:8px}
table{width:100%;border-collapse:collapse;margin-top:10px}th,td{border-bottom:1px solid var(--line);padding:7px 6px;text-align:left;vertical-align:middle}th{font-size:12px;color:var(--muted);font-weight:700}td:last-child{text-align:right}.danger{border-color:#f0b8b2;color:var(--bad)}
pre{margin:0;white-space:pre-wrap;max-height:260px;overflow:auto;background:#101820;color:#e8edf4;border-radius:8px;padding:12px}.gates{display:grid;grid-template-columns:repeat(9,1fr);gap:4px;margin-top:8px}.gate{border:1px solid var(--line);border-radius:6px;padding:5px;text-align:center;background:#fbfcfe}.small{font-size:12px;color:var(--muted)}
@media(max-width:980px){main{grid-template-columns:1fr}.metric{grid-template-columns:120px minmax(0,1fr)}.fm-metric{grid-template-columns:90px minmax(0,1fr) 90px minmax(0,1fr)}}@media(max-width:620px){.fm-metric{grid-template-columns:120px minmax(0,1fr)}}@media(max-width:520px){header{align-items:flex-start;flex-direction:column}.inline,.triple{grid-template-columns:1fr}.actions button{flex:1 1 45%}}
</style>
</head>
<body>
<header><h1>ESP32-S3 Access Dashboard</h1><div><span id="wifi" class="pill">starting</span> <span id="uptime" class="pill">0s</span></div></header>
<main>
<section>
<h2>FM225 Facial Recognition</h2>
<div class="metric fm-metric"><div class="label">Status</div><div id="fmStatus" class="value">unknown</div><div class="label">Note</div><div id="fmNote" class="value">none</div><div class="label">Face state</div><div id="fmFaceState" class="value">none</div><div class="label">Last face</div><div id="fmFace" class="value">none</div><div class="label">Verify code</div><div id="fmVerify" class="value">none</div><div class="label">Enroll result</div><div id="fmEnroll" class="value">none</div><div class="label">Version</div><div id="fmVersion" class="value">unknown</div><div class="label">Serial</div><div id="fmSerial" class="value">unknown</div><div class="label">Users</div><div id="fmUsers" class="value">none</div></div>
<table><thead><tr><th>ID</th><th>Name</th><th></th></tr></thead><tbody id="fmUsersTable"><tr><td colspan="3" class="small">No users loaded</td></tr></tbody></table>
<div class="actions">
<button onclick="cmd('/api/fm225?cmd=open')">Open</button><button onclick="cmd('/api/fm225?cmd=verify')" class="primary">Verify</button><button onclick="cmd('/api/fm225?cmd=cancel')">Cancel</button><button onclick="cmd('/api/fm225?cmd=close')">Close</button><button onclick="cmd('/api/fm225?cmd=list')">List Users</button><button onclick="cmd('/api/fm225?cmd=status')">Status</button><button onclick="cmd('/api/fm225?cmd=version')">Version</button><button onclick="cmd('/api/fm225?cmd=sn')">Serial No</button><button onclick="cmd('/api/fm225?cmd=reset')">Reset</button><button onclick="cmd('/api/fm225?cmd=delete_all')">Delete All</button><button onclick="cmd('/api/fm225?cmd=demo&enable=1')">Demo On</button><button onclick="cmd('/api/fm225?cmd=demo&enable=0')">Demo Off</button>
</div>
<div class="inline"><input id="enrollName" placeholder="Name"><button onclick="cmd('/api/fm225?cmd=enroll&name='+enc('enrollName'))">Enroll</button></div>
<div class="inline"><input id="multiEnrollName" placeholder="Name"><button onclick="multiEnroll()">Multi Enroll Auto</button></div>
<div class="triple"><input id="enrollDirName" placeholder="Name"><select id="enrollDir"><option value="1">Middle</option><option value="16">Up</option><option value="8">Down</option><option value="4">Left</option><option value="2">Right</option></select><button onclick="cmd('/api/fm225?cmd=enroll_dir&name='+enc('enrollDirName')+'&direction='+enc('enrollDir'))">Enroll Dir</button></div>
<div class="inline"><input id="fmUserId" type="number" min="0" placeholder="User ID"><button onclick="cmd('/api/fm225?cmd=userinfo&id='+enc('fmUserId'))">User Info</button></div>
</section>

<section>
<h2>HLK-LD2410B Radar</h2>
<div class="metric"><div class="label">Presence</div><div id="radPresent" class="value">unknown</div><div class="label">State</div><div id="radState" class="value">unknown</div><div class="label">Detection</div><div id="radDistance" class="value">0 cm</div><div class="label">Moving</div><div id="radMoving" class="value">0 cm / 0</div><div class="label">Stationary</div><div id="radStationary" class="value">0 cm / 0</div><div class="label">Last ACK</div><div id="radAck" class="value">none</div></div>
<div class="gates" id="radGates"></div>
<div class="actions">
<button onclick="cmd('/api/radar?cmd=enable_config')">Config On</button><button onclick="cmd('/api/radar?cmd=end_config')">Config Off</button><button onclick="cmd('/api/radar?cmd=read_params')">Read Params</button><button onclick="cmd('/api/radar?cmd=eng_on')">Engineering On</button><button onclick="cmd('/api/radar?cmd=eng_off')">Engineering Off</button><button onclick="cmd('/api/radar?cmd=restart')">Restart</button><button onclick="cmd('/api/radar?cmd=factory_reset')">Factory Reset</button>
</div>
<div class="triple"><input id="movingGate" type="number" min="2" max="8" value="8"><input id="stationaryGate" type="number" min="2" max="8" value="8"><button onclick="setRadarDistance()">Set Gates</button></div>
<div class="triple"><input id="movingSensitivity" type="number" min="0" max="100" value="50"><input id="stationarySensitivity" type="number" min="0" max="100" value="40"><button onclick="setRadarSensitivity()">Set Sensitivity</button></div>
</section>

<section>
<h2>RDM6300 RFID</h2>
<div class="metric"><div class="label">Tag</div><div id="rdmTag" class="value">none</div><div class="label">Raw</div><div id="rdmRaw" class="value">none</div><div class="label">UID</div><div id="rdmUid" class="value">0</div><div class="label">Age</div><div id="rdmAge" class="value">none</div></div>
<div class="actions"><button onclick="cmd('/api/rdm?cmd=clear')">Clear New Flag</button></div>
</section>

<section class="wide"><h2>Event Log</h2><pre id="logs"></pre></section>
</main>
<script>
const $=id=>document.getElementById(id); const enc=id=>encodeURIComponent($(id).value);
function fmtAge(v){return v===null?'none':Math.round(v/1000)+'s ago'}
function fmtStamp(ms){const t=Math.floor(ms/1000),h=Math.floor(t/3600),m=Math.floor((t%3600)/60),s=t%60; return `${String(h).padStart(2,'0')}:${String(m).padStart(2,'0')}:${String(s).padStart(2,'0')}`}
function esc(v){return String(v??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
async function cmd(url){await fetch(url); await refresh()}
async function deleteFmUser(id){await fetch('/api/fm225?cmd=delete&id='+encodeURIComponent(id)); setTimeout(()=>cmd('/api/fm225?cmd=list'),700)}
async function initFm225(){await Promise.all([fetch('/api/fm225?cmd=version'),fetch('/api/fm225?cmd=sn'),fetch('/api/fm225?cmd=list')]); setTimeout(refresh,1200)}
function setRadarDistance(){cmd(`/api/radar?cmd=set_distance&moving=${enc('movingGate')}&stationary=${enc('stationaryGate')}&delay=5`)}
function setRadarSensitivity(){cmd(`/api/radar?cmd=all_sensitivity&moving=${enc('movingSensitivity')}&stationary=${enc('stationarySensitivity')}`)}
function multiEnroll(){cmd(`/api/fm225?cmd=enroll_itg&name=${enc('multiEnrollName')}&type=0&direction=31&duplicate=1&timeout=30`)}
function pill(ok,text){return `<span class="pill ${ok?'ok':'bad'}">${text}</span>`}
async function refresh(){
  const r=await fetch('/api/status'); const s=await r.json();
  $('wifi').textContent=s.network.mdns+' ('+s.network.ip+')'; $('uptime').textContent=Math.round(s.uptimeMs/1000)+'s';
  $('fmStatus').textContent=s.fm225.status; $('fmFace').textContent=s.fm225.face.id?`ID ${s.fm225.face.id} ${s.fm225.face.name} (${fmtAge(s.fm225.face.ageMs)})`:'none';
  $('fmNote').textContent=s.fm225.note.text||'none'; $('fmFaceState').textContent=s.fm225.faceState.text?`${s.fm225.faceState.text} (${fmtAge(s.fm225.faceState.ageMs)})`:'none';
  $('fmVerify').textContent=s.fm225.lastVerifyCode===null?'none':s.fm225.lastVerifyCode; $('fmEnroll').textContent=s.fm225.lastEnrollResult===null?'none':s.fm225.lastEnrollResult;
  $('fmVersion').textContent=s.fm225.version||'unknown'; $('fmSerial').textContent=s.fm225.serial||'unknown';
  $('fmUsers').textContent=s.fm225.users.length?`${s.fm225.users.length} loaded`:'none';
  $('fmUsersTable').innerHTML=s.fm225.users.length?s.fm225.users.map(u=>`<tr><td>${u.id}</td><td>${esc(u.name)||'<span class="small">Unnamed</span>'}</td><td><button class="danger" onclick="deleteFmUser(${u.id})">Delete</button></td></tr>`).join(''):'<tr><td colspan="3" class="small">No users loaded</td></tr>';
  $('radPresent').innerHTML=pill(s.radar.present,s.radar.present?'present':'clear'); $('radState').textContent=s.radar.state;
  $('radDistance').textContent=s.radar.detectionDistanceCm+' cm'; $('radMoving').textContent=`${s.radar.movingDistanceCm} cm / ${s.radar.movingEnergy}`;
  $('radStationary').textContent=`${s.radar.stationaryDistanceCm} cm / ${s.radar.stationaryEnergy}`;
  $('radAck').textContent=s.radar.lastAck.command===null?'none':`0x${s.radar.lastAck.command.toString(16)} status ${s.radar.lastAck.status}`;
  $('radGates').innerHTML=s.radar.movingGateEnergy.map((m,i)=>`<div class="gate"><b>${i}</b><div class="small">M ${m}</div><div class="small">S ${s.radar.stationaryGateEnergy[i]}</div></div>`).join('');
  $('rdmTag').innerHTML=s.rdm.newTag?pill(true,s.rdm.uidHex||'new'):(s.rdm.uidHex||'none'); $('rdmRaw').textContent=s.rdm.rawHex||'none'; $('rdmUid').textContent=s.rdm.uid; $('rdmAge').textContent=fmtAge(s.rdm.ageMs);
  $('logs').textContent=s.logs.map(l=>`[${fmtStamp(l.atMs)}] ${l.source}: ${l.message}`).join('\n');
}
setInterval(refresh,1000); refresh(); initFm225();
</script>
</body>
</html>
)HTML";

void appendLog(const String &source, const String &message) {
  logs.push_back({source, message, millis()});
  while (logs.size() > MAX_LOGS) {
    logs.erase(logs.begin());
  }
  Serial.println("[" + source + "] " + message);
}

String jsonEscape(const String &value) {
  String out;
  out.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    char c = value[i];
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if ((uint8_t)c < 0x20) {
          out += ' ';
        } else {
          out += c;
        }
        break;
    }
  }
  return out;
}

String jsonString(const String &value) {
  return "\"" + jsonEscape(value) + "\"";
}

String nullableAge(uint32_t atMs) {
  return atMs == 0 ? "null" : String(millis() - atMs);
}

String nullableInt(int value) {
  return value < 0 ? "null" : String(value);
}

String dashboardIp() {
  return WiFi.getMode() == WIFI_MODE_STA && WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                                                          : WiFi.softAPIP().toString();
}

uint16_t argU16(const String &name, uint16_t fallback) {
  return server.hasArg(name) ? (uint16_t)server.arg(name).toInt() : fallback;
}

uint8_t argU8(const String &name, uint8_t fallback) {
  int value = server.hasArg(name) ? server.arg(name).toInt() : fallback;
  return (uint8_t)constrain(value, 0, 255);
}

bool argBool(const String &name, bool fallback) {
  if (!server.hasArg(name)) return fallback;
  String value = server.arg(name);
  value.toLowerCase();
  return value == "1" || value == "true" || value == "on" || value == "yes";
}

uint32_t argU32Auto(const String &name, uint32_t fallback) {
  if (!server.hasArg(name)) return fallback;
  return strtoul(server.arg(name).c_str(), nullptr, 0);
}

bool parseHexKey(const String &hex, uint8_t key[16]) {
  if (hex.length() != 32) return false;
  for (int i = 0; i < 16; ++i) {
    char pair[3] = {hex[i * 2], hex[i * 2 + 1], 0};
    char *end = nullptr;
    unsigned long value = strtoul(pair, &end, 16);
    if (end == pair || *end != 0 || value > 0xFF) return false;
    key[i] = (uint8_t)value;
  }
  return true;
}

void sendJson(const String &json) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void sendOk(const String &message) {
  sendJson("{\"ok\":true,\"message\":" + jsonString(message) + "}");
}

void sendBadRequest(const String &message) {
  server.send(400, "application/json", "{\"ok\":false,\"message\":" + jsonString(message) + "}");
}

String buildStatusJson() {
  String json;
  json.reserve(8500);
  const FM225::FaceState &fmFaceState = FM225::getLastFaceState();
  const FM225::UsbUvcParameters &fmUsb = FM225::getLastUsbUvcParameters();
  const FM225::ImageInfo &fmImage = FM225::getImageInfo();

  json += "{\"uptimeMs\":";
  json += millis();
  json += ",\"network\":{\"ssid\":";
  json += jsonString(WiFi.getMode() == WIFI_MODE_STA ? WIFI_SSID : AP_SSID);
  json += ",\"ip\":";
  json += jsonString(dashboardIp());
  json += ",\"mdns\":";
  json += jsonString(MDNS_URL);
  json += "},\"fm225\":{\"status\":";
  json += jsonString(fmStatus);
  json += ",\"face\":{\"id\":";
  json += fmLastFaceId;
  json += ",\"name\":";
  json += jsonString(fmLastFaceName);
  json += ",\"ageMs\":";
  json += nullableAge(fmLastFaceAtMs);
  json += "},\"lastVerifyCode\":";
  json += nullableInt(fmLastVerifyCode);
  json += ",\"lastVerifyAgeMs\":";
  json += nullableAge(fmLastVerifyFailAtMs);
  json += ",\"lastEnrollResult\":";
  json += nullableInt(fmLastEnrollResult);
  json += ",\"lastEnrollAgeMs\":";
  json += nullableAge(fmLastEnrollAtMs);
  json += ",\"note\":{\"id\":";
  json += String(FM225::getLastNoteId());
  json += ",\"text\":";
  json += jsonString(FM225::getLastNoteText());
  json += "},\"faceState\":{\"state\":";
  json += fmFaceState.state;
  json += ",\"text\":";
  json += fmFaceState.updatedAtMs == 0 ? jsonString("") : jsonString(FM225::faceStateText(fmFaceState.state));
  json += ",\"ageMs\":";
  json += nullableAge(fmFaceState.updatedAtMs);
  json += ",\"left\":";
  json += fmFaceState.left;
  json += ",\"top\":";
  json += fmFaceState.top;
  json += ",\"right\":";
  json += fmFaceState.right;
  json += ",\"bottom\":";
  json += fmFaceState.bottom;
  json += ",\"yaw\":";
  json += fmFaceState.yaw;
  json += ",\"pitch\":";
  json += fmFaceState.pitch;
  json += ",\"roll\":";
  json += fmFaceState.roll;
  json += "},\"version\":";
  json += jsonString(FM225::getLastVersion());
  json += ",\"serial\":";
  json += jsonString(FM225::getLastSerialNumber());
  json += ",\"deviceId\":";
  json += jsonString(FM225::getLastDeviceId());
  json += ",\"usbUvc\":{\"type\":";
  json += String(fmUsb.usbType);
  json += ",\"rotate180\":";
  json += fmUsb.rotate180 ? "true" : "false";
  json += ",\"mirror\":";
  json += fmUsb.mirror ? "true" : "false";
  json += ",\"quality\":";
  json += String(fmUsb.jpegQuality);
  json += ",\"ageMs\":";
  json += nullableAge(fmUsb.updatedAtMs);
  json += "},\"image\":{\"packetCount\":";
  json += fmImage.packetCount;
  json += ",\"jpegCount\":";
  json += fmImage.jpegCount;
  json += ",\"lastPayloadSize\":";
  json += fmImage.lastPayloadSize;
  json += ",\"lastPacketWasJpeg\":";
  json += fmImage.lastPacketWasJpeg ? "true" : "false";
  json += ",\"lastHeaderHex\":";
  json += jsonString(fmImage.lastHeaderHex);
  json += ",\"ageMs\":";
  json += nullableAge(fmImage.lastPacketAtMs);
  json += ",\"jpegAvailable\":";
  json += FM225::getLastJpegImage().empty() ? "false" : "true";
  json += "}";
  json += ",\"users\":[";
  for (size_t i = 0; i < fmUserIds.size(); ++i) {
    uint16_t id = fmUserIds[i];
    if (i) json += ',';
    json += "{\"id\":";
    json += id;
    json += ",\"name\":";
    json += jsonString(fmUsers.count(id) ? fmUsers[id] : "");
    json += "}";
  }
  json += "]},\"radar\":{\"present\":";
  json += Radar::isPresent() ? "true" : "false";
  json += ",\"state\":";
  json += jsonString(Radar::targetStateName(radarTarget.state));
  json += ",\"ageMs\":";
  json += nullableAge(radarTarget.updatedAtMs);
  json += ",\"movingDistanceCm\":";
  json += radarTarget.movingDistanceCm;
  json += ",\"movingEnergy\":";
  json += radarTarget.movingEnergy;
  json += ",\"stationaryDistanceCm\":";
  json += radarTarget.stationaryDistanceCm;
  json += ",\"stationaryEnergy\":";
  json += radarTarget.stationaryEnergy;
  json += ",\"detectionDistanceCm\":";
  json += radarTarget.detectionDistanceCm;
  json += ",\"engineeringMode\":";
  json += radarTarget.engineeringMode ? "true" : "false";
  json += ",\"firmware\":";
  json += jsonString(radarFirmware);
  json += ",\"mac\":";
  json += jsonString(radarMac);
  json += ",\"lastAck\":{\"command\":";
  json += radarLastAckAtMs == 0 ? "null" : String(radarLastAckCommand);
  json += ",\"status\":";
  json += radarLastAckAtMs == 0 ? "null" : String(radarLastAckStatus);
  json += ",\"ageMs\":";
  json += nullableAge(radarLastAckAtMs);
  json += "},\"movingGateEnergy\":[";
  for (uint8_t i = 0; i <= Radar::MAX_GATE; ++i) {
    if (i) json += ',';
    json += radarTarget.movingGateEnergy[i];
  }
  json += "],\"stationaryGateEnergy\":[";
  for (uint8_t i = 0; i <= Radar::MAX_GATE; ++i) {
    if (i) json += ',';
    json += radarTarget.stationaryGateEnergy[i];
  }
  json += "]},\"rdm\":{\"newTag\":";
  json += rdmNewTagAvailable ? "true" : "false";
  json += ",\"rawHex\":";
  json += jsonString(rdmLastTag.rawHex);
  json += ",\"uidHex\":";
  json += jsonString(rdmLastTag.uidHex);
  json += ",\"uid\":";
  json += rdmLastTag.uid;
  json += ",\"ageMs\":";
  json += nullableAge(rdmLastTag.readAtMs);
  json += "},\"logs\":[";
  for (size_t i = 0; i < logs.size(); ++i) {
    const LogEntry &entry = logs[logs.size() - 1 - i];
    if (i) json += ',';
    json += "{\"source\":";
    json += jsonString(entry.source);
    json += ",\"message\":";
    json += jsonString(entry.message);
    json += ",\"atMs\":";
    json += entry.atMs;
    json += ",\"ageMs\":";
    json += millis() - entry.atMs;
    json += "}";
  }
  json += "]}";

  return json;
}

void onFm225Log(const String &message) {
  appendLog("FM225", message);
}

void onFm225Face(uint16_t userId, const String &name) {
  fmLastFaceId = userId;
  fmLastFaceName = name;
  fmLastFaceAtMs = millis();
}

void onFm225VerifyFailed(uint8_t result) {
  fmLastVerifyCode = result;
  fmLastVerifyFailAtMs = millis();
}

void onFm225Enroll(uint8_t result) {
  fmLastEnrollResult = result;
  fmLastEnrollAtMs = millis();
}

void onFm225Status(const String &status) {
  fmStatus = status;
}

void onFm225UserInfo(uint16_t userId, const String &name) {
  fmUsers[userId] = name;
}

void onFm225UserList(const std::vector<uint16_t> &userIds) {
  fmUserIds = userIds;
}

void onRadarLog(const String &message) {
  appendLog("Radar", message);
}

void onRadarTarget(const Radar::TargetData &data) {
  radarTarget = data;
}

void onRadarAck(const Radar::AckData &ack) {
  radarLastAckCommand = ack.command;
  radarLastAckStatus = ack.status;
  radarLastAckAtMs = millis();
}

void onRadarFirmware(const String &version) {
  radarFirmware = version;
}

void onRadarMac(const String &mac) {
  radarMac = mac;
}

void onRdmLog(const String &message) {
  appendLog("RDM6300", message);
}

void onRdmTag(const RDM::TagData &tag) {
  rdmLastTag = tag;
  rdmNewTagAvailable = true;
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  lastStatusRequestMs = millis();
  sendJson(buildStatusJson());
}

void handleFm225Image() {
  const std::vector<uint8_t> &image = FM225::getLastJpegImage();
  if (image.empty()) {
    server.send(404, "text/plain", "No FM225 JPEG image packet received");
    return;
  }

  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "image/jpeg", reinterpret_cast<const char *>(image.data()), image.size());
}

void handleFm225Command() {
  String cmd = server.arg("cmd");
  if (cmd == "open") {
    FM225::openPort();
  } else if (cmd == "close") {
    FM225::closePort();
  } else if (cmd == "reset") {
    FM225::reset();
  } else if (cmd == "list") {
    FM225::listUsers();
  } else if (cmd == "verify") {
    FM225::verify(argU8("timeout", 10), argBool("powerdown", false));
  } else if (cmd == "cancel") {
    FM225::cancel();
  } else if (cmd == "version") {
    FM225::getVersion();
  } else if (cmd == "status") {
    FM225::getStatus();
  } else if (cmd == "sn") {
    FM225::getSerialNumber();
  } else if (cmd == "userinfo") {
    FM225::getUserInfo(argU16("id", 0));
  } else if (cmd == "enroll") {
    String name = server.arg("name");
    if (name.length() == 0) name = "User";
    FM225::enrollDynamic(name);
  } else if (cmd == "enroll_dir") {
    String name = server.arg("name");
    if (name.length() == 0) name = "User";
    FM225::enrollDirectional(name,
                             FM225::FaceDirection(argU8("direction", uint8_t(FM225::FaceDirection::Middle))),
                             argBool("admin", true),
                             argU8("timeout", 10));
  } else if (cmd == "enroll_single") {
    String name = server.arg("name");
    if (name.length() == 0) name = "User";
    FM225::enrollSingle(name, argBool("admin", true), argU8("timeout", 10));
  } else if (cmd == "enroll_itg") {
    String name = server.arg("name");
    if (name.length() == 0) name = "User";
    FM225::enrollIntegrated(name,
                            FM225::FaceDirection(argU8("direction", 0x1F)),
                            argU8("type", 0) == 0 ? FM225::EnrollType::Interactive : FM225::EnrollType::Single,
                            argU8("duplicate", 1),
                            argBool("admin", true),
                            argU8("timeout", 30));
  } else if (cmd == "delete") {
    FM225::deleteUser(argU16("id", 0));
  } else if (cmd == "delete_all") {
    FM225::deleteAllUsers();
  } else if (cmd == "demo") {
    FM225::setDemoMode(argBool("enable", false));
  } else if (cmd == "read_uvc") {
    FM225::readUsbUvcParameters();
  } else if (cmd == "set_uvc") {
    FM225::setUsbUvcParameters(argU8("type", 0x20),
                               argBool("rotate", false),
                               argBool("mirror", false),
                               argU8("quality", 80));
  } else if (cmd == "upgrade_fw") {
    FM225::upgradeFirmware();
  } else if (cmd == "init_encrypt") {
    FM225::initEncryption(argU32Auto("seed", millis()), argU8("mode", 0));
  } else if (cmd == "set_release_key" || cmd == "set_debug_key") {
    uint8_t key[16] = {};
    if (!parseHexKey(server.arg("key"), key)) {
      sendBadRequest("key must be 32 hex characters");
      return;
    }
    if (cmd == "set_release_key") {
      FM225::setReleaseEncryptionKey(key);
    } else {
      FM225::setDebugEncryptionKey(key);
    }
  } else {
    sendBadRequest("Unknown FM225 command");
    return;
  }

  sendOk("FM225 command sent: " + cmd);
}

void handleRadarCommand() {
  String cmd = server.arg("cmd");
  if (cmd == "enable_config") {
    Radar::enableConfiguration();
  } else if (cmd == "end_config") {
    Radar::endConfiguration();
  } else if (cmd == "read_params") {
    Radar::readParameters();
  } else if (cmd == "eng_on") {
    Radar::enableConfiguration();
    delay(120);
    Radar::loop();
    Radar::enableEngineeringMode();
  } else if (cmd == "eng_off") {
    Radar::enableConfiguration();
    delay(120);
    Radar::loop();
    Radar::disableEngineeringMode();
  } else if (cmd == "version") {
    Radar::getFirmwareVersion();
  } else if (cmd == "mac") {
    Radar::getMacAddress();
  } else if (cmd == "restart") {
    Radar::restart();
  } else if (cmd == "factory_reset") {
    Radar::factoryReset();
  } else if (cmd == "bluetooth_on") {
    Radar::setBluetooth(true);
  } else if (cmd == "bluetooth_off") {
    Radar::setBluetooth(false);
  } else if (cmd == "set_distance") {
    Radar::setMaxDistanceAndNoOneDuration(argU8("moving", 8), argU8("stationary", 8), argU16("delay", 5));
  } else if (cmd == "set_sensitivity") {
    Radar::setGateSensitivity(argU16("gate", Radar::ALL_GATES), argU8("moving", 50), argU8("stationary", 40));
  } else if (cmd == "all_sensitivity") {
    Radar::setAllGateSensitivity(argU8("moving", 50), argU8("stationary", 40));
  } else {
    sendBadRequest("Unknown radar command");
    return;
  }

  sendOk("Radar command sent: " + cmd);
}

void handleRdmCommand() {
  String cmd = server.arg("cmd");
  if (cmd == "clear") {
    RDM::clearTagAvailable();
    rdmNewTagAvailable = false;
  } else {
    sendBadRequest("Unknown RDM command");
    return;
  }

  sendOk("RDM command sent: " + cmd);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

void setupCallbacks() {
  FM225::setLogCallback(onFm225Log);
  FM225::setFaceRecognizedCallback(onFm225Face);
  FM225::setVerificationFailedCallback(onFm225VerifyFailed);
  FM225::setEnrollResultCallback(onFm225Enroll);
  FM225::setStatusCallback(onFm225Status);
  FM225::setUserInfoCallback(onFm225UserInfo);
  FM225::setUserListCallback(onFm225UserList);

  Radar::setLogCallback(onRadarLog);
  Radar::setTargetCallback(onRadarTarget);
  Radar::setAckCallback(onRadarAck);
  Radar::setFirmwareCallback(onRadarFirmware);
  Radar::setMacCallback(onRadarMac);

  RDM::setLogCallback(onRdmLog);
  RDM::setTagCallback(onRdmTag);
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/fm225", HTTP_GET, handleFm225Command);
  server.on("/api/fm225/image", HTTP_GET, handleFm225Image);
  server.on("/api/radar", HTTP_GET, handleRadarCommand);
  server.on("/api/rdm", HTTP_GET, handleRdmCommand);
  server.onNotFound(handleNotFound);
  server.begin();
  appendLog("System", "Web server started at http://" + dashboardIp());
}

void setupMdns() {
  if (!MDNS.begin(MDNS_HOSTNAME)) {
    appendLog("System", "mDNS start failed for fm.local");
    return;
  }

  MDNS.addService("http", "tcp", 80);
  appendLog("System", String("mDNS started at ") + MDNS_URL);
}

void setupWiFi() {
  if (strlen(WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t startedAt = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 15000) {
      delay(250);
    }

    if (WiFi.status() == WL_CONNECTED) {
      appendLog("System", "WiFi connected: " + WiFi.localIP().toString());
      return;
    }

    appendLog("System", "WiFi connection failed, starting SoftAP");
  }

  WiFi.mode(WIFI_AP);
  if (strlen(AP_PASSWORD) > 0) {
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  } else {
    WiFi.softAP(AP_SSID);
  }
  delay(100);
  appendLog("System", "SoftAP started: " + String(AP_SSID));
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(300);

  setupCallbacks();
  setupWiFi();
  setupMdns();
  setupWebServer();

  FM225::begin();
  Radar::begin();
  RDM::begin();

#ifdef LED_BUILTIN
  pinMode(LED_BUILTIN, OUTPUT);
#endif
}

void loop() {
  FM225::loop();
  Radar::loop();
  RDM::loop();
  server.handleClient();

  if (RDM::tagAvailable()) {
    rdmLastTag = RDM::getLastTag();
    rdmNewTagAvailable = true;
  }

#ifdef LED_BUILTIN
  uint32_t interval = millis() - lastStatusRequestMs < STATUS_PUSH_INTERVAL_MS * 8 ? 150 : 1000;
  if (millis() - lastBlinkMs >= interval) {
    lastBlinkMs = millis();
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  }
#endif
}
