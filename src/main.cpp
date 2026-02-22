#include <WiFi.h>
#include <WebServer.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>

#include "esp_wifi.h"

#include "frontend.h"

WiFiManager wm;
WebServer server(80);

// Packed data structure with messages
// One message is
// 1B UserId
// 1B Message length (Max 256)
// Message (not null terminated)
uint8_t *chat;

// The current size of the chat
uint32_t chatSize;
uint32_t messageCount;
#define CHAT_MAX_SIZE (128 * 1024)
#define SYSTEM_USER 0

typedef struct userName_s
{
  char name[16];
} userName_t;

userName_t users[256];

void writeMessage(uint8_t userId, char const *readPtr);

// ====== HANDLERS ======
void handleRoot()
{
  server.send_P(200, "text/html", INDEX_HTML);
}

bool printable(char c)
{
  return c >= 0x20 && c <= 0x7E;
}

bool parseIntArg(const String &s, int &out)
{
  if (s.length() == 0)
    return false;

  char *endptr;
  long val = strtol(s.c_str(), &endptr, 10);

  // check: no digits parsed
  if (endptr == s.c_str())
    return false;

  // check: extra garbage at end
  if (*endptr != '\0')
    return false;

  // check: int range
  if (val < INT_MIN || val > INT_MAX)
    return false;

  out = (int)val;
  return true;
}

uint8_t getUserId()
{
  IPAddress ip = server.client().remoteIP();
  return ip[3];
}

void handleSetName()
{
  if (!server.hasArg("name"))
  {
    server.send(400, "text/plain", "missing name");
    return;
  }

  String name = server.arg("name");

  if (name.length() >= sizeof(userName_t))
  {
    server.send(400, "text/plain", "name too long");
    return;
  }

  if (name.length() <= 3)
  {
    server.send(400, "text/plain", "name too short");
    return;
  }

  uint8_t userId = getUserId();
  userName_t previous;
  strcpy(previous.name, users[userId].name);
  sprintf(users[userId].name, name.c_str());

  char systemMsg[256];
  if (strlen(previous.name) == 0)
  {
    sprintf(systemMsg, "New user '%s' joined!", users[userId].name);
  }
  else
  {
    sprintf(systemMsg, "User '%s' switched name to '%s'!", previous.name, users[userId].name);
  }
  writeMessage(SYSTEM_USER, systemMsg);

  server.send(204);
}

void handleMessages()
{
  int startMsgId = 0;
  if (server.hasArg("startMsgId"))
  {
    if (!parseIntArg(server.arg("startMsgId"), startMsgId))
    {
      server.send(400, "text/plain", "Invalid startMsgId");
      return;
    }
  }
  Serial.printf("handleMessages id=%d\n", startMsgId);

  if (startMsgId >= messageCount)
  {
    server.send(204);
    return;
  }

  int messageId = 0;

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/plain", "");

  char sndBuf[1500];
  char *writePtr = sndBuf;
  int i = 0;
  while (i < chatSize)
  {
    uint8_t msgSize = *(chat + i++);
    if (messageId++ < startMsgId)
    {
      i += msgSize - 1;
      continue;
    }
    else
    {
      uint8_t userId = *(chat + i++);
      char *userNamePtr = users[userId].name;
      char c;

      if (userId != SYSTEM_USER)
      {
        while ((userNamePtr < &users[userId].name[sizeof(userName_t)]) && (c = *userNamePtr++) != 0)
        {
          *(writePtr++) = c;
        }

        *(writePtr++) = ':';
        *(writePtr++) = ' ';
      }

      for (int j = 0; j < msgSize - 2; j++)
      {
        *(writePtr++) = (char)(*(chat + i++));
      }

      *(writePtr++) = '\n';

      if (writePtr - sndBuf > 1000)
      {
        *(writePtr++) = 0;
        server.sendContent_P(sndBuf);
        writePtr = sndBuf;
      }
    }
  }

  if (writePtr != sndBuf)
  {
    *(writePtr++) = 0;
    server.sendContent_P(sndBuf);
    writePtr = sndBuf;
  }

  server.sendContent("");
}

void writeMessage(uint8_t userId, char const *readPtr)
{
  uint8_t *start = &chat[chatSize];
  uint8_t *writePtr = start + 2;
  char c;
  while ((c = *readPtr) != 0)
  {
    readPtr++;
    if (!printable(c))
      continue;

    *writePtr = c;
    writePtr++;
  }
  uint8_t messageSize = (writePtr - start);
  *start = messageSize;
  *(start + 1) = userId;
  chatSize += messageSize;
  messageCount++;
  Serial.printf("Wrote %u bytes to chat\n", messageSize);
}

void handleWrite()
{
  Serial.println("handleWrite");
  if (!server.hasArg("msg"))
  {
    server.send(400, "text/plain", "missing message");
    return;
  }

  String msg = server.arg("msg");

  Serial.print("Received: ");
  Serial.println(msg);

  uint8_t userId = getUserId();

  if (strlen(users[userId].name) == 0)
  {
    server.send(204);
    return;
  }

  writeMessage(userId, msg.c_str());
  server.send(204);
}

void handleDebug()
{
  String result = "Dumping chat\n";
  int i = 0;
  while (i < chatSize)
  {
    uint8_t msgSize = *(chat + i++);
    uint8_t userId = *(chat + i++);
    for (int j = 0; j < msgSize - 2; j++)
    {
      result += (char)(*(chat + i++));
    }
    result += '\n';
  }
  server.send(200, "text/plain", result);
}

// ====== SETUP ======
void setup()
{
  Serial.begin(115200);

  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G);
  WiFi.mode(WIFI_STA);

  bool connected = wm.autoConnect("CursedDevice");
  if (!connected)
  {
    Serial.println("Failed to connect, restarting...");
    ESP.restart();
  }
  Serial.println("Connected!");

  MDNS.begin("cursedchat");

  chat = (uint8_t *)ps_malloc(CHAT_MAX_SIZE);
  chatSize = 0;
  messageCount = 0;

  for (int i = 0; i < 256; i++)
  {
    users[i].name[0] = 0;
  }
  strcpy(users[SYSTEM_USER].name, "System");

  // Routes
  server.on("/", handleRoot);
  server.on("/write", handleWrite);
  server.on("/debug", handleDebug);
  server.on("/messages", handleMessages);
  server.on("/setname", handleSetName);
  server.begin();
  Serial.println("HTTP server started");
  Serial.println(WiFi.localIP());
}

// ====== LOOP ======
void loop()
{
  server.handleClient();
}