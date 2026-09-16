#include "WebTerminal.h"
#include "msp.h"

// Keep the existing terminal implementation as an include so the rest of the
// terminal remains unchanged while AUX USER handling lives in MSP.
#define handleUserCommand handleUserCommandLegacy
#include "WebTerminalLegacy.inc"
#undef handleUserCommand

void WebTerminal::handleUserCommand(const String &cmd)
{
  String c = cmd;
  c.trim();

  String low = c;
  low.toLowerCase();

  if (low.equals("aux"))
  {
    println("Usage: aux <user> <auxChannel> <start> <end>");
    println("Example: aux 1 1 1700 2100");
    println("USER: 1..4   AUX: 1..12   range: 900..2100 (25us steps)");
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

    const uint8_t userIndex = (uint8_t)(user - 1);
    msp_->clearUserModeOverride(userIndex);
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

    const uint8_t userIndex = (uint8_t)(user - 1);
    MSP::ModeRange range;
    range.auxChannel = (uint8_t)(auxChannel - 1);
    range.startStep = (uint8_t)((rangeMin - 900) / 25);
    range.endStep = (uint8_t)((rangeMax - 900) / 25);

    msp_->setUserModeOverride(userIndex, range);
    printf("USER%u override saved: AUX%u %d..%d (step %u..%u) source=TERMINAL\n",
           user, auxChannel, rangeMin, rangeMax,
           range.startStep, range.endStep);
    return;
  }

  if (low.equals("help") || low.equals("?"))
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
    println("  presets          List cached GoPro presets");
    println("  load <index>     Load cached GoPro preset");
    println("  osd              Show OSD lines");
    println("  device           Device ID / license");
    println("  LICENSE:<json>   Activate license");
    println("  clearlicense     Clear stored license");
    println("  help             This help");
    return;
  }

  handleUserCommandLegacy(cmd);
}
