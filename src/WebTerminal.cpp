#include "WebTerminal.h"
#include "config.h"
#include "Esp32CamBridge.h"
#include "msp.h"
#include "AppSettings.h"
#include "License.h"

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <stdarg.h>

static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");
static WebTerminal *s_terminal = nullptr;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GoPro Bridge</title>
<style>
  *{box-sizing:border-box}
  body{margin:0;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;background:#0d1117;color:#c9d1d9;height:100vh;display:flex;flex-direction:column}
  header{padding:10px 14px;background:#161b22;border-bottom:1px solid #30363d;display:flex;flex-wrap:wrap;align-items:center;gap:12px}
  header h1{margin:0;font-size:1rem;font-weight:600;flex:1}
  #log{flex:1;overflow:auto;padding:12px;white-space:pre-wrap;word-break:break-all;font-size:13px;line-height:1.4}
  #log .in{color:#58a6ff} #log .out{color:#c9d1d9}
  form{display:flex;gap:8px;padding:10px;background:#161b22;border-top:1px solid #30363d}
  input{flex:1;background:#0d1117;border:1px solid #30363d;color:#c9d1d9;padding:8px 10px;border-radius:6px;font:inherit}
  button{border:0;color:#fff;padding:8px 14px;border-radius:6px;font:inherit;cursor:pointer}
  button.send{background:#238636} button.send:hover{background:#2ea043}
  button.rec{background:#da3633;font-weight:600} button.rec:hover{background:#f85149}
  button.stop{background:#6e7681} button.stop:hover{background:#8b949e}
  button.ble{background:#1f6feb} button.ble:hover{background:#388bfd}
  .status{font-size:12px;opacity:.7}.recbar{display:flex;gap:8px;flex-wrap:wrap}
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
<form id="f"><input id="cmd" autocomplete="off" placeholder="help | rec | stop | aux ... | scan | reconnect"><button type="submit" class="send">Send</button></form>
<script>
const log=document.getElementById('log'),st=document.getElementById('st'),inp=document.getElementById('cmd');let ws;
function add(t,cls){const d=document.createElement('div');d.className=cls||'out';d.textContent=t;log.appendChild(d);log.scrollTop=log.scrollHeight;}
function send(v){if(!v||!ws||ws.readyState!==1)return;add('> '+v,'in');ws.send(v)}
function connect(){const proto=location.protocol==='https:'?'wss':'ws';ws=new WebSocket(proto+'://'+location.host+'/ws');ws.onopen=()=>{st.textContent='Connected';add('[connected]','in')};ws.onclose=()=>{st.textContent='Disconnected – retry…';setTimeout(connect,1500)};ws.onerror=()=>{};ws.onmessage=e=>add(e.data,'out')}
document.getElementById('f').onsubmit=e=>{e.preventDefault();const v=inp.value.trim();send(v);inp.value=''};
document.getElementById('btnRec').onclick=()=>send('rec');document.getElementById('btnStop').onclick=()=>send('stop');document.getElementById('btnScan').onclick=()=>send('scan');document.getElementById('btnReconnect').onclick=()=>send('reconnect');connect();
</script>
</body>
</html>
)rawliteral";

static void onWsEvent(AsyncWebSocket *, AsyncWebSocketClient *, AwsEventType type, void *arg, uint8_t *data, size_t len)
{
  if (type != WS_EVT_DATA)
    return;
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (!(info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT))
    return;
  String msg;
  msg.reserve(len);
  for (size_t i = 0; i < len; ++i)
    msg += (char)data[i];
  msg.trim();
  if (msg.length() && s_terminal)
    s_terminal->handleUserCommand(msg);
}

void WebTerminal::configure(Esp32CamBridge &bridge, MSP &msp, AppSettings &settings,
                            License &license, StartCallback startCallback)
{
  bridge_ = &bridge;
  msp_ = &msp;
  settings_ = &settings;
  license_ = &license;
  startCallback_ = startCallback;
  s_terminal = this;
}

bool WebTerminal::begin()
{
  if (started)
    return true;
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL))
  {
    Serial.println("[WebTerminal] SoftAP failed");
    return false;
  }
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  IPAddress ip = WiFi.softAPIP();
  Serial.println("[WebTerminal] SoftAP started");
  Serial.printf("  SSID : %s\n", WIFI_AP_SSID);
  Serial.printf("  Pass : %s\n", WIFI_AP_PASS);
  Serial.println("  TX   : 8.5 dBm");
  Serial.print("  URL  : http://");
  Serial.println(ip);
  if (!routesBound)
  {
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send_P(200, "text/html", INDEX_HTML); });
    ws.onEvent(onWsEvent);
    server.addHandler(&ws);
    routesBound = true;
  }
  server.begin();
  started = true;
  Serial.println("[WebTerminal] WebServer + WS /ws started");
  return true;
}

void WebTerminal::stop()
{
  if (!started)
    return;
  Serial.println("[WebTerminal] Stop (Armed) – WiFi off");
  ws.closeAll();
  server.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  started = false;
}

void WebTerminal::update()
{
  if (started)
    ws.cleanupClients();
  if (Serial.available())
  {
    String cmd = Serial.readStringUntil('\n');
    handleUserCommand(cmd);
  }
}

void WebTerminal::checkLicense(const String &cmd)
{
  if (!license_)
    return;
  StaticJsonDocument<8192> jsonDoc;
  String c = cmd;
  c.trim();
  if (!c.length())
    return;
  if (deserializeJson(jsonDoc, c))
  {
    println("Invalid license JSON");
    return;
  }
  if (license_->activate(jsonDoc["hash"]))
  {
    if (startCallback_)
      startCallback_();
  }
}

void WebTerminal::handleUserCommand(const String &cmd)
{
  if (!bridge_ || !msp_ || !settings_ || !license_)
    return;
  String c = cmd;
  c.trim();
  if (!c.length())
    return;
  Serial.print("> ");
  Serial.println(c);

  String low = c;
  low.toLowerCase();

  if (c.equalsIgnoreCase("device") || c.equalsIgnoreCase("deviceid"))
  {
    license_->printStatus();
    return;
  }
  if (c.equalsIgnoreCase("clearlicense") || c.equalsIgnoreCase("unlicense") || c.equalsIgnoreCase("license clear") || c.equalsIgnoreCase("clear license"))
  {
    license_->clear();
    return;
  }
  if (!license_->isActive())
  {
    if (c.startsWith("{") || c.startsWith("LICENSE:"))
    {
      if (c.startsWith("LICENSE:"))
        c = c.substring(8);
      checkLicense(c);
    }
    else
      println("Not licensed. LICENSE JSON or device activation required");
    return;
  }

  if (c.equalsIgnoreCase("bonds") || c.equalsIgnoreCase("5"))
  {
    bridge_->printBonds();
    return;
  }
  if (c.equalsIgnoreCase("clear") || c.equalsIgnoreCase("6"))
  {
    bridge_->deleteAllBonds();
    println("All bonds deleted");
    return;
  }
  if (c.equalsIgnoreCase("channels") || c.equalsIgnoreCase("9"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    bridge_->printChannels();
    return;
  }
  if (c.equalsIgnoreCase("reconnect") || c.equalsIgnoreCase("8"))
  {
    println("Reconnect (up to 10s)…");
    bridge_->disconnect();
    delay(300);
    if (bridge_->connectAuto(8000))
      printf("GoPro connected  Name=\"%s\"  enc=%s\n", bridge_->getLastPeerName().empty() ? "-" : bridge_->getLastPeerName().c_str(), bridge_->isEncrypted() ? "yes" : "no");
    else
      println("Connect failed – scan / pairing?");
    return;
  }
  if (low.equals("bonded") || low.equals("bond") || low.equals("connect bonded") || low.equals("connect bond"))
  {
    println("Connect bonded (all indices)…");
    bridge_->disconnect();
    delay(300);
    if (bridge_->connectBondedTryAll())
      printf("GoPro connected  Name=\"%s\"  enc=%s\n", bridge_->getLastPeerName().empty() ? "-" : bridge_->getLastPeerName().c_str(), bridge_->isEncrypted() ? "yes" : "no");
    else
      println("Bond connect failed – bonds / scan?");
    return;
  }
  if (low.startsWith("bonded ") || low.startsWith("bond "))
  {
    int sp = c.indexOf(' '), idx = c.substring(sp + 1).toInt();
    if (idx < 0 || idx >= bridge_->getNumBonds())
    {
      printf("Index 0…%d expected (see bonds)\n", bridge_->getNumBonds() > 0 ? bridge_->getNumBonds() - 1 : 0);
      return;
    }
    printf("Connect bonded [%d]…\n", idx);
    bridge_->disconnect();
    delay(300);
    if (bridge_->connectBonded(idx))
      printf("GoPro connected  Name=\"%s\"  enc=%s\n", bridge_->getLastPeerName().empty() ? "-" : bridge_->getLastPeerName().c_str(), bridge_->isEncrypted() ? "yes" : "no");
    else
      println("Bond connect failed");
    return;
  }
  if (c.equalsIgnoreCase("scan"))
  {
    println("Scan 8s (FEA6 or name GoPro)…");
    if (!bridge_->scan(8000))
      return;
    println("Found, connecting…");
    if (bridge_->connect())
      printf("GoPro connected  Name=\"%s\"  enc=%s\n", bridge_->getLastPeerName().empty() ? "-" : bridge_->getLastPeerName().c_str(), bridge_->isEncrypted() ? "yes" : "no");
    else
      println("Connect/GATT failed – try scan again");
    return;
  }
  if (c.equalsIgnoreCase("status") || c.equalsIgnoreCase("2"))
  {
    printf("Link: %s  Enc: %s\n", bridge_->isConnected() ? "yes" : "no", bridge_->isEncrypted() ? "yes" : "no");
    if (bridge_->isConnected())
      printf("Bat %u%%  Rec %s\n", bridge_->camera().getBatteryPercent(), bridge_->camera().isEncoding() ? "ON" : "OFF");
    return;
  }
  if (c.equalsIgnoreCase("hw") || c.equalsIgnoreCase("info") || c.equalsIgnoreCase("10") || c.equalsIgnoreCase("hardware"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    bridge_->queryHardwareInfo();
    return;
  }
  if (c.equalsIgnoreCase("rec") || c.equalsIgnoreCase("record") || c.equalsIgnoreCase("start") || c.equalsIgnoreCase("1"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected – no REC");
      return;
    }
    println(">>> REC START");
    bool ok = bridge_->shutter(true);
    println(ok ? "Shutter ON OK" : "Shutter ON FAILED");
    return;
  }
  if (c.equalsIgnoreCase("stop") || c.equalsIgnoreCase("0"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected – no STOP");
      return;
    }
    println(">>> REC STOP");
    bool ok = bridge_->shutter(false);
    println(ok ? "Shutter OFF OK" : "Shutter OFF FAILED");
    return;
  }

  if (low.equals("aux") || low.equals("usermodes") || low.equals("mappings"))
  {
    if (low.equals("aux")) {
      println("Usage: aux <user> <auxChannel> <start> <end>");
      println("Example: aux 1 1 1700 2100");
      println("USER: 1..4   AUX: 1..12   range: 900..2100 (25us steps)");
    }
    msp_->printUserModeRanges();
    return;
  }

  if (low.startsWith("aux clear "))
  {
    const String userArg = c.substring(10);
    const int user = userArg.toInt();
    if (user < 1 || user > MSP::USER_MODE_COUNT || userArg != String(user))
    {
      println("Usage: aux clear <user>");
      println("USER: 1..4");
      return;
    }
    msp_->clearUserModeOverride((uint8_t)(user - 1));
    printf("USER%u override cleared - Betaflight mapping requested\n", user);
    return;
  }

  if (low.startsWith("aux "))
  {
    char args[96];
    String rest = c.substring(4);
    rest.trim();
    rest.toCharArray(args, sizeof(args));

    char *tokens[4] = {};
    uint8_t tokenCount = 0;
    char *token = strtok(args, " \t");
    while (token && tokenCount < 4)
    {
      tokens[tokenCount++] = token;
      token = strtok(nullptr, " \t");
    }

    if (tokenCount != 4 || token != nullptr)
    {
      println("Usage: aux <user> <auxChannel> <start> <end>");
      println("Example: aux 1 1 1700 2100");
      return;
    }

    const int user = atoi(tokens[0]);
    const int auxChannel = atoi(tokens[1]);
    const int rangeMin = atoi(tokens[2]);
    const int rangeMax = atoi(tokens[3]);

    if (user < 1 || user > MSP::USER_MODE_COUNT)
    {
      println("USER must be 1..4");
      return;
    }
    if (auxChannel < 1 || auxChannel > (MSP::MAX_RC_CHANNELS - 4))
    {
      println("AUX channel must be 1..12");
      return;
    }
    if (rangeMin < 900 || rangeMin > 2100 ||
        rangeMax < 900 || rangeMax > 2100 ||
        rangeMin > rangeMax)
    {
      println("Range must be 900..2100 and start <= end");
      return;
    }
    if (((rangeMin - 900) % 25) != 0 ||
        ((rangeMax - 900) % 25) != 0)
    {
      println("Range values must be 25us steps (900..2100)");
      return;
    }

    MSP::ModeRange range;
    range.auxChannel = (uint8_t)(auxChannel - 1);
    range.startStep = (uint8_t)((rangeMin - 900) / 25);
    range.endStep = (uint8_t)((rangeMax - 900) / 25);

    msp_->setUserModeOverride((uint8_t)(user - 1), range);
    printf("USER%u override saved: AUX%u %d..%d (step %u..%u) source=TERMINAL\n",
           user, auxChannel, rangeMin, rangeMax,
           range.startStep, range.endStep);
    return;
  }

  if (c.equalsIgnoreCase("settings") || c.equalsIgnoreCase("setts"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    println("Query settings (Res + FPS)…");
    if (!bridge_->querySettings())
    {
      println("Query settings failed");
      return;
    }
    delay(400);
    printf("  Resolution : %s  (id=%u)\n", bridge_->camera().videoResolutionLabel(), (unsigned)bridge_->camera().getVideoResolution());
    printf("  FPS        : %s  (id=%u)\n", bridge_->camera().framesPerSecondLabel(), (unsigned)bridge_->camera().getFramesPerSecond());
    println("Common IDs: 2=Resolution  3=FPS");
    println("Set:  set 2 27   (e.g. 5.3K)   set 3 8  (30fps)");
    return;
  }
  if (c.startsWith("get ") || c.startsWith("GET "))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    int sp = c.indexOf(' '), id = c.substring(sp + 1).toInt();
    if (id < 0 || id > 255)
    {
      println("Usage: get <settingId>");
      return;
    }
    printf("Query setting id=%u…\n", (unsigned)id);
    if (!bridge_->querySingleSetting((uint8_t)id))
    {
      println("Query failed");
      return;
    }
    delay(400);
    if (id == 2)
      printf("  Resolution : %s  (raw=%u)\n", bridge_->camera().videoResolutionLabel(), (unsigned)bridge_->camera().getVideoResolution());
    else if (id == 3)
      printf("  FPS        : %s  (raw=%u)\n", bridge_->camera().framesPerSecondLabel(), (unsigned)bridge_->camera().getFramesPerSecond());
    else
    {
      println("  Response received (see BLE log if debug on)");
      printf("  Cached Res=%u FPS=%u\n", (unsigned)bridge_->camera().getVideoResolution(), (unsigned)bridge_->camera().getFramesPerSecond());
    }
    return;
  }
  if (c.startsWith("set ") || c.startsWith("SET "))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    int sp1 = c.indexOf(' ');
    String rest = c.substring(sp1 + 1);
    rest.trim();
    int sp2 = rest.indexOf(' ');
    if (sp2 < 0)
    {
      println("Usage: set <settingId> <value>");
      println("  e.g. set 2 27   (resolution 5.3K)");
      println("       set 3 8    (30 fps)");
      return;
    }
    int id = rest.substring(0, sp2).toInt(), val = rest.substring(sp2 + 1).toInt();
    if (id < 0 || id > 255 || val < 0 || val > 255)
    {
      println("settingId and value must be 0…255");
      return;
    }
    uint8_t v = (uint8_t)val, st = 2;
    printf("Set setting id=%u value=%u…\n", (unsigned)id, (unsigned)val);
    bool ok = bridge_->setSetting((uint8_t)id, &v, 1, &st, 3000);
    printf("  %s  status=%u\n", ok ? "OK" : "FAILED", (unsigned)st);
    if (ok)
    {
      delay(200);
      bridge_->querySettings();
      delay(400);
      printf("  Now Res=%s FPS=%s\n", bridge_->camera().videoResolutionLabel(), bridge_->camera().framesPerSecondLabel());
    }
    return;
  }

  if (c.equalsIgnoreCase("osd"))
  {
    println("--- OSD ---");
    if (!bridge_->isConnected())
    {
      println("  MSG1: OFFLINE");
      return;
    }
    char line[32];
    bridge_->camera().getCustomOsdMsg1(line, sizeof(line));
    printf("  MSG1: %s\n", line);
    bridge_->camera().getCustomOsdMsg2(line, sizeof(line));
    printf("  MSG2: %s\n", line);
    bridge_->camera().getCustomOsdMsg3(line, sizeof(line));
    printf("  MSG3: %s\n", line);
    bridge_->camera().getCustomOsdMsg4(line, sizeof(line));
    printf("  MSG4: %s\n", line);
    return;
  }

  // ---- USER2-4 → preset slot bindings ----
  if (low.equals("user") || low.equals("users") || low.equals("bindings"))
  {
    println("--- USER → Preset bindings ---");
    println("  USER1: REC (shutter)");
    for (uint8_t u = 1; u <= 3; ++u)
    {
      const uint8_t slot = settings_->getUserPresetSlot(u);
      if (slot == AppSettings::PRESET_SLOT_DISABLED)
        printf("  USER%u: disabled\n", u + 1);
      else
      {
        char titleBuf[16];
        const char *label = "?";
        if (bridge_->camera().getPresetCount() > slot)
          label = bridge_->camera().getPresetTitleLabel(slot, titleBuf, sizeof(titleBuf));
        printf("  USER%u: preset slot %u  (%s)\n", u + 1, slot, label);
      }
    }
    println("Set:  user <2|3|4> <slot>   (slot 0-based, same as load)");
    println("Off:  user <2|3|4> off");
    println("Def:  user clear <2|3|4>");
    return;
  }

  if (low.startsWith("user clear "))
  {
    String arg = c.substring(11);
    arg.trim();
    const int user = arg.toInt();
    if (user < 2 || user > 4 || arg != String(user))
    {
      println("Usage: user clear <2|3|4>");
      return;
    }
    settings_->clearUserPresetSlot((uint8_t)(user - 1));
    const uint8_t slot = settings_->getUserPresetSlot((uint8_t)(user - 1));
    printf("USER%u reset to default slot %u\n", user, slot);
    return;
  }

  if (low.startsWith("user "))
  {
    char args[48];
    String rest = c.substring(5);
    rest.trim();
    rest.toCharArray(args, sizeof(args));
    char *tok1 = strtok(args, " \t");
    char *tok2 = strtok(nullptr, " \t");
    if (!tok1 || !tok2 || strtok(nullptr, " \t"))
    {
      println("Usage: user <2|3|4> <slot|off>");
      println("Example: user 2 1");
      return;
    }
    const int user = atoi(tok1);
    if (user < 2 || user > 4)
    {
      println("USER must be 2, 3 or 4 (USER1 is REC)");
      return;
    }
    uint8_t slot;
    String tok2s(tok2);
    tok2s.toLowerCase();
    if (tok2s == "off" || tok2s == "none" || tok2s == "-")
      slot = AppSettings::PRESET_SLOT_DISABLED;
    else
    {
      const int s = atoi(tok2);
      if (s < 0 || s > 31)
      {
        println("slot must be 0..31 or off");
        return;
      }
      slot = (uint8_t)s;
    }
    settings_->setUserPresetSlot((uint8_t)(user - 1), slot);
    if (slot == AppSettings::PRESET_SLOT_DISABLED)
      printf("USER%u → disabled (saved)\n", user);
    else
      printf("USER%u → preset slot %u (saved)\n", user, slot);
    return;
  }

  if (c.equalsIgnoreCase("presets"))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }
    printf("=== GoPro Presets (%u) ===\n", (unsigned)bridge_->camera().getPresetCount());
    for (uint8_t i = 0; i < bridge_->camera().getPresetCount(); ++i)
    {
      const auto *p = bridge_->camera().getPreset(i);
      if (!p)
        continue;
      char titleBuf[16];
      const char *label = bridge_->camera().getPresetTitleLabel(i, titleBuf, sizeof(titleBuf));
      printf("  [%u] id=%ld group=%ld mode=%ld title=%s\n", (unsigned)i, (long)p->id, (long)p->groupId, (long)p->mode, label);
    }
    return;
  }
  if (c.startsWith("load ") || c.startsWith("LOAD "))
  {
    if (!bridge_->isConnected())
    {
      println("Not connected");
      return;
    }

    int sp = c.indexOf(' ');
    int index = c.substring(sp + 1).toInt();
    uint8_t count = bridge_->camera().getPresetCount();
    if (index < 0 || index >= count)
    {
      printf("Preset index 0…%u expected\n", count > 0 ? (unsigned)count - 1 : 0);
      return;
    }

    const auto *preset = bridge_->camera().getPreset((uint8_t)index);
    if (!preset)
    {
      println("Preset not available");
      return;
    }

    printf("Load preset [%d] id=%ld…\n", index, (long)preset->id);
    bool ok = bridge_->loadPreset((uint8_t)index);
    println(ok ? "Preset load OK" : "Preset load FAILED");
    return;
  }
  if (c.equalsIgnoreCase("help") || c.equalsIgnoreCase("?"))
  {
    println("Commands (Serial = Web):");
    println("  rec | start | 1  Recording START");
    println("  stop | 0         Recording STOP");
    println("  bonds | 5        Bonds + name");
    println("  clear | 6        Delete all bonds");
    println("  bonded | bond    Connect all bonds");
    println("  bonded <n>       Connect bond index n");
    println("  reconnect | 8    Reconnect");
    println("  channels | 9     Characteristics");
    println("  scan             Scan + connect");
    println("  aux              Show USER mode mapping");
    println("  aux <user> <aux> <start> <end>  Set + save USER override");
    println("  aux clear <user>                 Remove USER override");
    println("  usermodes        Show USER mode mapping");
    println("  status | 2       Status (battery/rec)");
    println("  hw | info | 10   Hardware info");
    println("  settings         Query Res/FPS");
    println("  get <id>         Query setting ID");
    println("  set <id> <val>   Set setting (1 byte)");
    println("  user             Show USER2-4 → preset bindings");
    println("  user <2|3|4> <n> Bind USER to preset slot n (0-based)");
    println("  user clear <2|3|4>  Reset binding to default");
    println("  presets          List cached GoPro presets");
    println("  load <index>     Load cached GoPro preset");
    println("  osd              Show OSD lines");
    println("  device           Device ID / license");
    println("  LICENSE:<json>   Activate license");
    println("  clearlicense     Clear stored license");
    println("  help             This help");
    return;
  }
  println("Unknown. Type: help");
}

void WebTerminal::print(const String &s)
{
  Serial.print(s);
  if (started)
    ws.textAll(s);
}

void WebTerminal::println(const String &s)
{
  Serial.println(s);
  if (started)
  {
    String line = s;
    line += '\n';
    ws.textAll(line);
  }
}

void WebTerminal::printf(const char *fmt, ...)
{
  char buf[256];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  print(String(buf));
}

IPAddress WebTerminal::localIP() const { return started ? WiFi.softAPIP() : IPAddress(); }