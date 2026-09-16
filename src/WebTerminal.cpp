#include "WebTerminal.h"
#include "msp.h"

// Keep the existing terminal implementation as an include so we can adapt
// the AUX command syntax without duplicating the rest of the terminal code.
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
    // Keep the existing persistent override removal implementation.
    handleUserCommandLegacy(cmd);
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

    // Translate the user-facing one-based syntax to the existing internal
    // terminal command: aux <slot> <modeId> <aux0> <start> <end>.
    const int modeId = MSP::MODE_USER1 + user - 1;
    const int auxIndex = auxChannel - 1;

    String legacy = "aux 0 ";
    legacy += String(modeId);
    legacy += ' ';
    legacy += String(auxIndex);
    legacy += ' ';
    legacy += String(rangeMin);
    legacy += ' ';
    legacy += String(rangeMax);

    handleUserCommandLegacy(legacy);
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
