// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
//
// Setup portal: SoftAP "Sarandip-Setup" + wildcard DNS + a one-page HTTP server that answers the OS captive-portal
// probes, lists Wi-Fi networks and takes the Wi-Fi password, the pairing code and the server URL. On Save it joins the
// Wi-Fi (AP+STA), gets NTP time, calls POST {server}/v1/devices/pair and stores the result in NVS atomically. The old
// settings stay active until the new ones are verified. Nothing secret is ever written to Serial.
// A device with its own claim code (claim_code.h) checks the typed code HERE, before any network, for every save
// (wrong codes are counted and locked out); the server the owner then types is the one the device pairs with.
#include <Arduino.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <time.h>

#include "portal.h"
#include "provision.h"
#include "claim_code.h"

// Set by gestureTask in main.cpp (1 = setup armed / blue, 2 = factory reset armed / red).
extern volatile uint8_t ledGesture;

namespace {

const IPAddress kApIp(192, 168, 4, 1);
const IPAddress kApMask(255, 255, 255, 0);

enum FlowState : uint8_t { FS_IDLE = 0, FS_JOINING, FS_TIME, FS_PAIRING, FS_VERIFYING, FS_SAVING, FS_DONE, FS_FAILED };
const char *flowName(uint8_t s) {
  static const char *n[] = {"idle", "joining", "time", "pairing", "verifying", "saving", "done", "failed"};
  return s < 8 ? n[s] : "idle";
}

struct Job {
  char ssid[PV_SSID_MAX + 1];
  char pass[PV_PASS_MAX + 1];
  char code[PV_CODE_MAX + 1];
  char base[PV_URL_MAX + 1];
  bool claim;      // code checked against the on-device claim code
  bool wifiOnly;   // keep the saved token (same server); with claim, fall back to pairing if the token is rejected
};

WebServer *gSrv = nullptr;
DNSServer gDns;
Kv *gKv = nullptr;
const DeviceCreds *gOld = nullptr;
const char *gFw = "";
bool gAllowHttp = false;
char gHwId[24] = "";
char gApSsid[40] = "";
Job gJob;
volatile uint8_t gFlow = FS_IDLE;
volatile PairStatus gErr = PAIR_OK;
volatile uint32_t gLastActivity = 0, gFailedAt = 0;
volatile uint8_t gLastDiscReason = 0;
char gDoneSsid[PV_SSID_MAX + 1] = "";
bool gHaveClaim = false;
char gClaim[CLAIM_LEN + 1] = "";
ClaimGuard gGuard;

void wipe(void *p, size_t n) { volatile uint8_t *v = (volatile uint8_t *)p; while (n--) *v++ = 0; }

// ------------------------------------------------------------------ LED
struct LedCtx { Adafruit_NeoPixel *ring; int leds; };
LedCtx gLed;
void ledTask(void *) {
  uint32_t t = 0;
  for (;;) {
    t++;
    Adafruit_NeoPixel &r = *gLed.ring;
    r.clear();
    uint8_t gest = ledGesture;   // factory-reset / setup arm wins over portal flow
    uint8_t s = gFlow;
    if (gest) {
      bool on = (t / 6) % 2;
      r.fill(on ? (gest == 2 ? r.Color(90, 0, 0) : r.Color(0, 0, 90)) : 0);
    } else if (s == FS_DONE) r.fill(r.Color(0, 60, 0));
    else if (s == FS_FAILED) { if ((t / 5) % 2) r.fill(r.Color(70, 25, 0)); }
    else if (s != FS_IDLE) { int h = (t / 2) % gLed.leds; r.setPixelColor(h, r.Color(0, 0, 90)); r.setPixelColor((h + gLed.leds - 1) % gLed.leds, r.Color(0, 0, 20)); }
    else { float v = 0.5f + 0.5f * sinf(t * 0.06f); r.fill(r.Color(0, 0, (uint8_t)(4 + v * 40))); }   // setup mode: slow blue breathing
    r.show();
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}

// ------------------------------------------------------------------ network steps
void onWifiEvent(arduino_event_id_t ev, arduino_event_info_t info) {
  if (ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) gLastDiscReason = info.wifi_sta_disconnected.reason;
}

PairStatus joinWifi(const char *ssid, const char *pass) {
  WiFi.disconnect(false, true);
  delay(100);
  gLastDiscReason = 0;
  WiFi.begin(ssid, pass[0] ? pass : nullptr);
  uint32_t t0 = millis();
  while (millis() - t0 < 25000) {
    if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) return PAIR_OK;
    uint8_t r = gLastDiscReason;
    if (r == WIFI_REASON_NO_AP_FOUND) return PAIR_ERR_WIFI_NO_SSID;
    if (r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT ||
        r == WIFI_REASON_MIC_FAILURE)
      return PAIR_ERR_WIFI_AUTH;
    delay(200);
  }
  return PAIR_ERR_WIFI_TIMEOUT;
}

bool syncTime() {
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  uint32_t t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 15000) delay(200);
  return time(nullptr) >= 1700000000;
}

// One HTTPS (or, in development builds, HTTP) request. Returns the status (<0 = transport error). The body is read
// into `resp` up to `cap` bytes and is never printed.
int request(const char *method, const String &url, const char *body, size_t bodyLen, const DeviceCreds *auth, char *resp, size_t cap) {
  resp[0] = 0;
  NetworkClientSecure tls;
  WiFiClient plain;
  HTTPClient http;
  http.setReuse(false);
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  http.setUserAgent(String("sarandip-casa/") + gFw);
  bool ok;
  if (url.startsWith("https://")) { tls.useBuiltinCACertBundle(); tls.setHandshakeTimeout(12); ok = http.begin(tls, url); }
  else if (gAllowHttp && url.startsWith("http://")) ok = http.begin(plain, url);
  else return -10;
  if (!ok) return -11;
  if (auth) { http.addHeader("X-Device-Token", auth->token); http.addHeader("X-Device-Id", auth->deviceId); }
  int code;
  if (!strcmp(method, "POST")) { http.addHeader("Content-Type", "application/json"); code = http.POST((uint8_t *)body, bodyLen); }
  else code = http.GET();
  if (code > 0) {
    NetworkClient *s = http.getStreamPtr();
    int len = http.getSize();
    size_t n = 0; uint32_t t0 = millis();
    while (s && n + 1 < cap && (len < 0 || (int)n < len) && millis() - t0 < 5000) {
      int a = s->available();
      if (a > 0) { int k = s->read((uint8_t *)resp + n, min((size_t)a, cap - 1 - n)); if (k > 0) n += k; }
      else if (!s->connected()) break;
      else delay(5);
    }
    resp[n] = 0;
  }
  http.end();
  return code;
}

void flowTask(void *) {
  // Heap, not static: these exist only while a setup attempt runs.
  const size_t RESP_CAP = 2048;
  char *resp = (char *)calloc(1, RESP_CAP);
  DeviceCreds *nextP = (DeviceCreds *)calloc(1, sizeof(DeviceCreds));
  if (!resp || !nextP) { free(resp); free(nextP); wipe(&gJob, sizeof gJob); gErr = PAIR_ERR_STORAGE; gFailedAt = millis(); gFlow = FS_FAILED; vTaskDelete(nullptr); }
  DeviceCreds &next = *nextP;
  PairStatus st = PAIR_OK;
  bool pairing = !gJob.wifiOnly;

  gFlow = FS_JOINING;
  Serial.printf("[setup] joining '%s'\n", gJob.ssid);
  st = joinWifi(gJob.ssid, gJob.pass);
  if (st == PAIR_OK) { gFlow = FS_TIME; if (!syncTime()) st = PAIR_ERR_TIME; }
  if (st == PAIR_OK && !pairing) {   // Wi-Fi-only change: verify the saved token on the new network first
    gFlow = FS_VERIFYING;
    int code = request("GET", String(gOld->base) + "/bloco/config", nullptr, 0, gOld, resp, RESP_CAP);
    wipe(resp, RESP_CAP);
    Serial.printf("[setup] verify saved token -> HTTP %d\n", code);
    if (code == 200) {
      next = *gOld;
      next.ssid[0] = 0; next.pass[0] = 0;
    } else if ((code == 401 || code == 403) && gJob.claim && gJob.code[0]) {
      Serial.println("[setup] saved token rejected: pairing again with the device code");
      pairing = true;
    } else st = (code == 401 || code == 403) ? PAIR_ERR_TOKEN_REJECTED : (code < 0 ? PAIR_ERR_UNREACHABLE : PAIR_ERR_SERVER);
  }
  if (st == PAIR_OK && pairing) {
    gFlow = FS_PAIRING;
    char body[384];
    char sec[CLAIM_SECRET_HEX + 1] = "";
    bool secOk = !gJob.claim || claimDeviceSecret(*gKv, sec, sizeof sec, [](uint8_t *b, size_t n) { esp_fill_random(b, n); });
    int n = secOk ? pvBuildPairRequest(body, sizeof body, gJob.code, gHwId, gFw, gJob.claim, gJob.claim ? sec : nullptr) : -2;
    wipe(sec, sizeof sec);
    if (n == -2) st = PAIR_ERR_STORAGE;
    else if (n < 0) st = PAIR_ERR_INPUT;
    else {
      int code = request("POST", String(gJob.base) + "/v1/devices/pair", body, (size_t)n, nullptr, resp, RESP_CAP);
      wipe(body, sizeof body);
      Serial.printf("[setup] pair -> HTTP %d\n", code);
      st = pvPairStatusFromHttp(code);
      if (st == PAIR_OK) {
        PairResponse pr;
        st = pvParsePairResponse(resp, gAllowHttp, pr);
        if (st == PAIR_OK) {
          strlcpy(next.deviceId, pr.deviceId, sizeof next.deviceId);
          strlcpy(next.token, pr.token, sizeof next.token);
          strlcpy(next.base, pr.baseUrl[0] ? pr.baseUrl : gJob.base, sizeof next.base);
          strlcpy(next.wsUrl, pr.wsUrl, sizeof next.wsUrl);
          strlcpy(next.tz, pr.tz, sizeof next.tz);
        }
        wipe(&pr, sizeof pr);
      }
      wipe(resp, RESP_CAP);
    }
  }
  if (st == PAIR_OK) {
    gFlow = FS_SAVING;
    strlcpy(next.ssid, gJob.ssid, sizeof next.ssid);
    strlcpy(next.pass, gJob.pass, sizeof next.pass);
    if (!credsCommit(*gKv, next, gAllowHttp)) st = PAIR_ERR_STORAGE;
  }
  wipe(&next, sizeof next);
  free(nextP); free(resp);
  strlcpy(gDoneSsid, gJob.ssid, sizeof gDoneSsid);
  wipe(&gJob, sizeof gJob);
  gErr = st;
  Serial.printf("[setup] result: %s\n", pvPairStatusName(st));
  if (st == PAIR_OK) gFlow = FS_DONE;
  else { WiFi.disconnect(false, true); gFailedAt = millis(); gFlow = FS_FAILED; }
  vTaskDelete(nullptr);
}

// ------------------------------------------------------------------ HTTP
const char kPage[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Sarandip setup</title>
<style>body{font-family:system-ui,sans-serif;max-width:28rem;margin:1rem auto;padding:0 1rem;color:#222}
label{display:block;margin:.8rem 0 .2rem;font-weight:600}input,select,button{width:100%;box-sizing:border-box;padding:.6rem;font-size:1rem}
button{margin-top:1rem;background:#2457d6;color:#fff;border:0;border-radius:.4rem}small{color:#666}
#msg{margin-top:1rem;padding:.7rem;border-radius:.4rem;display:none}.ok{background:#e3f6e5}.err{background:#fde8e4}.busy{background:#e8eefc}</style></head>
<body><h2>Sarandip setup</h2><p><small>Device <span id="dev"></span> &middot; firmware <span id="fw"></span></small></p>
<form id="f"><label for="net">Wi-Fi network (2.4 GHz)</label><select id="net"><option value="">Scanning...</option></select>
<input id="ssid" name="ssid" maxlength="32" placeholder="or type the network name" style="margin-top:.4rem">
<label for="pass">Wi-Fi password</label><input id="pass" name="pass" type="password" maxlength="64" autocomplete="off">
<label for="code">Pairing code</label><input id="code" name="code" maxlength="32" autocomplete="off" autocapitalize="characters">
<small id="codehint">From your agent or your server.</small>
<details id="adv"><summary>Advanced</summary><label for="url">Server URL</label>
<input id="url" name="url" maxlength="159" placeholder="https://your-server.example.workers.dev"></details>
<button type="submit" id="go">Save</button></form><div id="msg"></div>
<script>
const $=id=>document.getElementById(id);const M={wifi_not_found:"Wi-Fi network not found. Check the name (2.4 GHz only).",
wifi_auth_failed:"Wrong Wi-Fi password.",wifi_timeout:"Could not join the Wi-Fi network.",no_time:"No internet time (NTP). Check the internet connection.",
server_unreachable:"Server unreachable. Check the server URL and the internet connection.",code_invalid:"Invalid pairing code.",
code_expired:"Pairing code expired or already used. Ask for a new one.",code_required:"Type the code from the card that came with the device.",
locked:"Too many wrong codes. Wait and try again.",claim_closed:"This server is not accepting new devices. Ask its owner to allow this device id (CLAIM_DEVICE_IDS).",rate_limited:"Too many attempts. Wait a minute and try again.",
bad_request:"The server refused the request.",token_rejected:"This device is no longer accepted by the server. Enter a new pairing code.",
server_error:"Server error. Try again later.",bad_response:"Unexpected server response.",storage_failed:"Could not save the settings.",invalid_input:"Check the fields."};
function show(t,c){const m=$("msg");m.textContent=t;m.className=c;m.style.display="block"}
async function st(){try{const r=await fetch("/state",{cache:"no-store"});return await r.json()}catch(e){return null}}
async function scan(){try{const r=await fetch("/scan",{cache:"no-store"});const j=await r.json();if(j.scanning){setTimeout(scan,1500);return}
const s=$("net");s.textContent="";const o=document.createElement("option");o.value="";o.textContent=j.networks.length?"Choose a network":"No networks found";s.appendChild(o);
for(const n of j.networks){const e=document.createElement("option");e.value=n.ssid;e.textContent=n.ssid+(n.open?" (open)":"")+" "+n.rssi+" dBm";s.appendChild(e)}}catch(e){setTimeout(scan,3000)}}
$("net").onchange=()=>{if($("net").value)$("ssid").value=$("net").value};
async function poll(){const s=await st();if(!s){show("Waiting for the device... if this stays, reconnect to the setup network.","busy");return setTimeout(poll,2000)}
if(s.state==="done"){show("Saved. The device restarts and connects to "+(s.ssid||"your Wi-Fi")+". You can close this page.","ok");return}
if(s.state==="failed"){show(M[s.error]||("Error: "+s.error),"err");$("go").disabled=false;return}
if(s.state!=="idle"){show({joining:"Joining Wi-Fi...",time:"Getting time...",pairing:"Pairing with the server...",verifying:"Checking the server...",saving:"Saving..."}[s.state]||s.state,"busy");setTimeout(poll,1000)}}
$("f").onsubmit=async ev=>{ev.preventDefault();const b=new URLSearchParams();b.set("ssid",$("ssid").value||$("net").value);b.set("pass",$("pass").value);
b.set("code",$("code").value);b.set("url",$("url").value);$("go").disabled=true;show("Starting...","busy");
try{const r=await fetch("/save",{method:"POST",body:b});const j=await r.json();if(!r.ok){show((M[j.error]||j.error)+(j.retry_s?" ("+j.retry_s+" s)":""),"err");$("go").disabled=false;if(j.error==="code_invalid"||j.error==="locked")$("code").value="";return}}catch(e){}
$("pass").value="";$("code").value="";setTimeout(poll,800)};
(async()=>{const s=await st();if(s){$("dev").textContent=s.device;$("fw").textContent=s.fw;$("url").value=s.default_url||"";if(!s.default_url)$("adv").open=true;
if(s.claim)$("codehint").textContent="The code on the card that came with this device. Checked by the device itself.";else if(s.paired)$("codehint").textContent="Leave empty to only change the Wi-Fi (device already paired).";if(s.state!=="idle")poll()}scan()})();
</script></body></html>)HTML";

void touch() { gLastActivity = millis(); }

void redirectToPortal() {
  touch();
  gSrv->sendHeader("Location", String("http://") + kApIp.toString() + "/", true);
  gSrv->sendHeader("Cache-Control", "no-store");
  gSrv->send(302, "text/plain", "");
}

void sendJson(int code, const String &j) {
  gSrv->sendHeader("Cache-Control", "no-store");
  gSrv->send(code, "application/json", j);
}

String jsonStr(const char *s) {
  char b[200];
  if (!pvJsonEscape(s, b, sizeof b)) b[0] = 0;
  return String("\"") + b + "\"";
}

void handleRoot() {
  touch();
  // Requests for another host (a captive check) go to the portal address first.
  if (gSrv->hostHeader().length() && gSrv->hostHeader() != kApIp.toString()) return redirectToPortal();
  gSrv->sendHeader("Cache-Control", "no-store");
  gSrv->send_P(200, "text/html", kPage);
}

void handleState() {
  touch();
  const char *def = (gOld && gOld->base[0]) ? gOld->base : SARANDIP_DEFAULT_BASE_URL;
  String j = String("{\"state\":\"") + flowName(gFlow) + "\",\"error\":\"" + (gFlow == FS_FAILED ? pvPairStatusName(gErr) : "") +
             "\",\"paired\":" + (gOld ? "true" : "false") + ",\"device\":" + jsonStr(gHwId) + ",\"fw\":" + jsonStr(gFw) +
             ",\"default_url\":" + jsonStr(def) + ",\"ssid\":" + jsonStr(gFlow == FS_DONE ? gDoneSsid : "") +
             ",\"claim\":" + (gHaveClaim ? "true" : "false") + ",\"retry_s\":" + String((gGuard.waitMs(millis()) + 999) / 1000) + "}";
  sendJson(200, j);
}

void handleScan() {
  touch();
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return sendJson(200, "{\"scanning\":true}");
  if (n < 0) {
    if (gFlow == FS_IDLE || gFlow == FS_FAILED || gFlow == FS_DONE) WiFi.scanNetworks(true, false);
    return sendJson(200, "{\"scanning\":true}");
  }
  String j = "{\"networks\":[";
  int shown = 0;
  for (int i = 0; i < n && shown < 20; i++) {
    String s = WiFi.SSID(i);
    if (!s.length() || !pvSsidOk(s.c_str())) continue;
    bool dup = false;
    for (int k = 0; k < i; k++) if (WiFi.SSID(k) == s && WiFi.RSSI(k) >= WiFi.RSSI(i)) { dup = true; break; }
    if (dup) continue;
    if (shown++) j += ",";
    j += String("{\"ssid\":") + jsonStr(s.c_str()) + ",\"rssi\":" + WiFi.RSSI(i) + ",\"open\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  j += "]}";
  WiFi.scanDelete();   // the next call starts a fresh scan
  sendJson(200, j);
}

void handleSave() {
  touch();
  if (gFlow != FS_IDLE && gFlow != FS_FAILED) return sendJson(409, "{\"error\":\"busy\"}");
  if (gFlow == FS_FAILED && millis() - gFailedAt < 3000) return sendJson(429, "{\"error\":\"rate_limited\"}");
  Job j; memset(&j, 0, sizeof j);
  bool ok = pvTrimCopy(gSrv->arg("ssid").c_str(), j.ssid, sizeof j.ssid) && pvSsidOk(j.ssid);
  // The password is taken as typed (spaces are valid in a passphrase).
  String pass = gSrv->arg("pass");
  ok = ok && pass.length() <= PV_PASS_MAX && pvPassOk(pass.c_str());
  if (ok) strlcpy(j.pass, pass.c_str(), sizeof j.pass);
  String code = gSrv->arg("code"); code.trim();
  bool haveCode = code.length() > 0;
  String url = gSrv->arg("url"); url.trim();
  if (!url.length()) url = (gOld && gOld->base[0]) ? gOld->base : SARANDIP_DEFAULT_BASE_URL;
  SaveMode mode;
  if (gHaveClaim) {
    // On-device claim code: required for every change, checked here before any network.
    uint32_t wait = gGuard.waitMs(millis());
    if (wait) {
      for (size_t i = 0; i < pass.length(); i++) pass.setCharAt(i, 0);
      for (size_t i = 0; i < code.length(); i++) code.setCharAt(i, 0);
      wipe(&j, sizeof j);
      return sendJson(429, String("{\"error\":\"locked\",\"retry_s\":") + ((wait + 999) / 1000) + "}");
    }
    if (ok && !haveCode) {
      wipe(&j, sizeof j);
      return sendJson(400, "{\"error\":\"code_required\"}");
    }
    if (ok && !gGuard.check(*gKv, gClaim, code.c_str(), millis())) {
      for (size_t i = 0; i < pass.length(); i++) pass.setCharAt(i, 0);
      for (size_t i = 0; i < code.length(); i++) code.setCharAt(i, 0);
      wipe(&j, sizeof j);
      Serial.println("[setup] wrong device code");
      uint32_t w = gGuard.waitMs(millis());
      return sendJson(403, String("{\"error\":\"code_invalid\",\"retry_s\":") + ((w + 999) / 1000) + "}");
    }
    if (ok) {
      strlcpy(j.code, gClaim, sizeof j.code);   // normalized device code
      j.claim = true;
      ok = pvBaseUrlNormalize(url.c_str(), gAllowHttp, j.base, sizeof j.base);
    }
    mode = pvClaimSaveMode(gOld != nullptr, ok && gOld && !strcmp(j.base, gOld->base));
  } else {
    if (ok && haveCode) ok = pvPairingCodeNormalize(code.c_str(), j.code, sizeof j.code);
    mode = pvSaveMode(haveCode, gOld != nullptr);
    if (ok && mode == SAVE_REJECT) ok = false;
    if (ok && mode == SAVE_PAIR) ok = pvBaseUrlNormalize(url.c_str(), gAllowHttp, j.base, sizeof j.base);
  }
  j.wifiOnly = (mode == SAVE_WIFI_ONLY);
  // Overwrite the request copies we can reach (the WebServer keeps its own until the next request).
  for (size_t i = 0; i < pass.length(); i++) pass.setCharAt(i, 0);
  for (size_t i = 0; i < code.length(); i++) code.setCharAt(i, 0);
  if (!ok) { wipe(&j, sizeof j); return sendJson(400, "{\"error\":\"invalid_input\"}"); }
  gJob = j; wipe(&j, sizeof j);
  gErr = PAIR_OK; gFlow = FS_JOINING;
  if (xTaskCreatePinnedToCore(flowTask, "setupflow", 12288, nullptr, 1, nullptr, 1) != pdPASS) {
    wipe(&gJob, sizeof gJob); gErr = PAIR_ERR_STORAGE; gFlow = FS_FAILED; gFailedAt = millis();
    return sendJson(500, "{\"error\":\"storage_failed\"}");
  }
  sendJson(202, "{\"ok\":true}");
}

}  // namespace

// USB serial: "!claim XXXX-XXXX" stores the device code once (write-once); "!claim?" says whether one is set.
// The code is never echoed. Returns true when a code was stored by this call.
bool claimSerialPoll(Kv &kv) {
  if (!Serial.available() || Serial.peek() != '!') return false;
  char line[48]; size_t n = 0; uint32_t t0 = millis();
  Serial.read();
  while (millis() - t0 < 5000 && n + 1 < sizeof line) {
    int c = Serial.read();
    if (c < 0) { delay(5); continue; }
    if (c == '\n' || c == '\r') break;
    line[n++] = (char)c;
  }
  line[n] = 0;
  bool stored = false;
  if (!strcmp(line, "claim?")) {
    char tmp[CLAIM_LEN + 1];
    Serial.printf("[claim] device code %s\n", claimLoad(kv, tmp, sizeof tmp) ? "present" : "missing");
    wipe(tmp, sizeof tmp);
  } else if (!strncmp(line, "claim ", 6)) {
    ClaimSetResult r = claimProvision(kv, line + 6);
    static const char *msg[] = {"stored", "already set (same code)", "invalid (8 characters, 0-9 A-Z without I L O U)",
                                "refused: a different code is already set (re-provision NVS over USB to change it)", "storage failed"};
    Serial.printf("[claim] %s\n", msg[r]);
    stored = r == CLAIM_SET_OK;
  } else Serial.println("[claim] commands: !claim XXXX-XXXX | !claim?");
  wipe(line, sizeof line);
  return stored;
}

[[noreturn]] void portalRun(Adafruit_NeoPixel &ring, int leds, const DeviceCreds *existing, Kv &kv, const char *fwVersion, bool allowHttp) {
  gKv = &kv; gOld = existing; gFw = fwVersion; gAllowHttp = allowHttp;
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  pvHardwareId(mac, gHwId, sizeof gHwId);
  gHaveClaim = claimLoad(kv, gClaim, sizeof gClaim);
  gGuard.begin(kv, millis());
#ifdef SARANDIP_SETUP_SSID_SUFFIX
  snprintf(gApSsid, sizeof gApSsid, "%s-%02X%02X", SARANDIP_SETUP_SSID, mac[4], mac[5]);
#else
  strlcpy(gApSsid, SARANDIP_SETUP_SSID, sizeof gApSsid);
#endif
  gLed.ring = &ring; gLed.leds = leds;
  xTaskCreatePinnedToCore(ledTask, "setupled", 2048, nullptr, 1, nullptr, 0);

  WiFi.persistent(false);
  WiFi.onEvent(onWifiEvent);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPConfig(kApIp, kApIp, kApMask);
#ifdef SARANDIP_SETUP_AP_PASSWORD
  bool apOk = WiFi.softAP(gApSsid, SARANDIP_SETUP_AP_PASSWORD, 1, 0, 2);   // WPA2, password printed on the device
#else
  bool apOk = WiFi.softAP(gApSsid, nullptr, 1, 0, 2);                      // open network, max 2 clients
#endif
  Serial.printf("[setup] setup mode: AP '%s' %s, http://%s/ (device %s, device code %s)\n", gApSsid, apOk ? "up" : "FAILED",
                kApIp.toString().c_str(), gHwId, gHaveClaim ? "present" : "none (server-issued codes)");
  gDns.setErrorReplyCode(DNSReplyCode::NoError);
  gDns.setTTL(1);
  gDns.start(53, "*", kApIp);

  static WebServer srv(80);
  gSrv = &srv;
  srv.on("/", HTTP_GET, handleRoot);
  srv.on("/state", HTTP_GET, handleState);
  srv.on("/scan", HTTP_GET, handleScan);
  srv.on("/save", HTTP_POST, handleSave);
  // OS captive-portal probes: anything but the expected answer makes the OS open the portal page.
  for (const char *probe : {"/generate_204", "/gen_204", "/hotspot-detect.html", "/library/test/success.html", "/connecttest.txt",
                            "/ncsi.txt", "/redirect", "/canonical.html", "/success.txt", "/fwlink"})
    srv.on(probe, redirectToPortal);
  srv.onNotFound(redirectToPortal);
  srv.begin();
  WiFi.scanNetworks(true, false);
  touch();

  uint32_t doneAt = 0;
  for (;;) {
    gDns.processNextRequest();
    srv.handleClient();
    if (claimSerialPoll(kv)) { gHaveClaim = claimLoad(kv, gClaim, sizeof gClaim); gGuard.begin(kv, millis()); }
    if (gFlow == FS_DONE) {
      if (!doneAt) doneAt = millis();
      if (millis() - doneAt > 5000) { Serial.println("[setup] done, restarting"); delay(100); ESP.restart(); }
    }
    bool busy = gFlow != FS_IDLE && gFlow != FS_FAILED && gFlow != FS_DONE;
    if (pvPortalShouldExit(existing != nullptr, busy, millis(), gLastActivity)) {
      Serial.println("[setup] no activity: leaving setup with the previous settings");
      delay(100); ESP.restart();
    }
    delay(2);
  }
}
