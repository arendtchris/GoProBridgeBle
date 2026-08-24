/**
 * AppLog.cpp – Serial + optionales Web-Spiegeln
 */

#include "AppLog.h"
#include "WebTerminal.h"
#include <stdarg.h>

static WebTerminal* s_web    = nullptr;
static bool         s_mirror = false;

void AppLog::setWeb(WebTerminal* w) {
  s_web = w;
}

void AppLog::setMirrorWeb(bool on) {
  s_mirror = on;
}

bool AppLog::mirrorWeb() {
  return s_mirror;
}

void AppLog::print(const String& s) {
  Serial.print(s);
  if (s_mirror && s_web && s_web->isRunning()) {
    s_web->print(s);
  }
}

void AppLog::println(const String& s) {
  Serial.println(s);
  if (s_mirror && s_web && s_web->isRunning()) {
    s_web->println(s);
  }
}

void AppLog::printf(const char* fmt, ...) {
  char buf[256];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  print(String(buf));
}
