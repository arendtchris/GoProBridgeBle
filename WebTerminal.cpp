/**
 * WebTerminal.cpp – SoftAP + AsyncWebServer + WebSocket /ws
 *
 * Öffentlich: begin/stop/update, print*, onMessage
 * Privat (file-static): server, ws, HTML, onWsEvent
 */

#include "WebTerminal.h"
#include "config.h"

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <stdarg.h>

static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");
static WebTerminal::MessageCallback s_messageCb;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GoPro Bridge</title>
<style>
  *{box-sizing:border-box}
  body{margin:0;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;
       background:#0d1117;color:#c9d1d9;height:100vh;display:flex;flex-direction:column}
  header{padding:10px 14px;background:#161b22;border-bottom:1px solid #30363d;display:flex;flex-wrap:wrap;align-items:center;gap:12px}
  header h1{margin:0;font-size:1rem;font-weight:600;flex:1}
  #log{flex:1;overflow:auto;padding:12px;white-space:pre-wrap;word-break:break-all;font-size:13px;line-height:1.4}
  #log .in{color:#58a6ff}
  #log .out{color:#c9d1d9}
  form{display:flex;gap:8px;padding:10px;background:#161b22;border-top:1px solid #30363d}
  input{flex:1;background:#0d1117;border:1px solid #30363d;color:#c9d1d9;padding:8px 10px;border-radius:6px;font:inherit}
  button{border:0;color:#fff;padding:8px 14px;border-radius:6px;font:inherit;cursor:pointer}
  button.send{background:#238636}
  button.send:hover{background:#2ea043}
  button.rec{background:#da3633;font-weight:600}
  button.rec:hover{background:#f85149}
  button.stop{background:#6e7681}
  button.stop:hover{background:#8b949e}
  button.ble{background:#1f6feb}
  button.ble:hover{background:#388bfd}
  .status{font-size:12px;opacity:.7}
  .recbar{display:flex;gap:8px;flex-wrap:wrap}
</style>
</head>
<body>
<header>
  <h1>GoPro Bridge – BLE Config</h1>
  <div class="recbar">
    <button type="button" class="rec" id="btnRec">● REC</button>
    <button type="button" class="stop" id="btnStop">■ STOP</button>
    <button type="button" class="ble" id="btnScan">Scan</button>
    <button type="button" class="ble" id="btnReconnect">Reconnect</button>
  </div>
  <div class="status" id="st">Connecting…</div>
</header>
<div id="log"></div>
<form id="f">
  <input id="cmd" autocomplete="off" placeholder="help | rec | stop | bonds | scan | reconnect">
  <button type="submit" class="send">Send</button>
</form>
<script>
const log=document.getElementById('log');
const st=document.getElementById('st');
const inp=document.getElementById('cmd');
let ws;
function add(t,cls){const d=document.createElement('div');d.className=cls||'out';d.textContent=t;log.appendChild(d);log.scrollTop=log.scrollHeight;}
function send(v){
  if(!v||!ws||ws.readyState!==1)return;
  add('> '+v,'in');
  ws.send(v);
}
function connect(){
  const proto=location.protocol==='https:'?'wss':'ws';
  ws=new WebSocket(proto+'://'+location.host+'/ws');
  ws.onopen=()=>{st.textContent='Connected';add('[connected]','in');};
  ws.onclose=()=>{st.textContent='Disconnected – retry…';setTimeout(connect,1500);};
  ws.onerror=()=>{};
  ws.onmessage=(e)=>add(e.data,'out');
}
document.getElementById('f').onsubmit=(e)=>{
  e.preventDefault();
  const v=inp.value.trim();
  send(v);
  inp.value='';
};
document.getElementById('btnRec').onclick=()=>send('rec');
document.getElementById('btnStop').onclick=()=>send('stop');
document.getElementById('btnScan').onclick=()=>send('scan');
document.getElementById('btnReconnect').onclick=()=>send('reconnect');
connect();
</script>
</body>
</html>
)rawliteral";

static void onWsEvent(AsyncWebSocket* /*server*/, AsyncWebSocketClient* /*client*/,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (!(info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT)) return;

  String msg;
  msg.reserve(len);
  for (size_t i = 0; i < len; i++) msg += (char)data[i];
  msg.trim();
  if (msg.length() == 0) return;
  if (s_messageCb) s_messageCb(msg);
}

bool WebTerminal::begin() {
  if (started) return true;

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL)) {
    Serial.println("[WebTerminal] SoftAP failed");
    return false;
  }

  // Lower TX power → less BLE coexistence interference
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  IPAddress ip = WiFi.softAPIP();
  Serial.println("[WebTerminal] SoftAP started");
  Serial.printf("  SSID : %s\n", WIFI_AP_SSID);
  Serial.printf("  Pass : %s\n", WIFI_AP_PASS);
  Serial.println("  TX   : 8.5 dBm");
  Serial.print("  URL  : http://");
  Serial.println(ip);

  if (!routesBound) {
    server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
      request->send_P(200, "text/html", INDEX_HTML);
    });
    ws.onEvent(onWsEvent);
    server.addHandler(&ws);
    routesBound = true;
  }

  server.begin();
  started = true;
  Serial.println("[WebTerminal] WebServer + WS /ws started");
  return true;
}

void WebTerminal::stop() {
  if (!started) return;

  Serial.println("[WebTerminal] Stop (Armed) – WiFi off");
  ws.closeAll();
  server.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  started = false;
}

void WebTerminal::update() {
  if (started) ws.cleanupClients();
}

void WebTerminal::onMessage(MessageCallback cb) {
  messageCb = cb;
  s_messageCb = cb;
}

void WebTerminal::print(const String& s) {
  if (started) ws.textAll(s);
}

void WebTerminal::println(const String& s) {
  if (started) {
    String line = s;
    line += '\n';
    ws.textAll(line);
  }
}

void WebTerminal::printf(const char* fmt, ...) {
  if (!started) return;
  char buf[256];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  print(String(buf));
}

IPAddress WebTerminal::localIP() const {
  if (!started) return IPAddress();
  return WiFi.softAPIP();
}
