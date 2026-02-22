#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Cursed Chat</title>

<style>
  html, body {
    height: 100%;
    margin: 0;
    font-family: system-ui, sans-serif;
    background: #0f1115;
    color: #e6e6e6;
  }

  /* ===== ROOT LAYOUT ===== */
  :root {
    --app-height: 100dvh;
  }

  body {
    display: flex;
    flex-direction: column;
    min-height: var(--app-height);
  }

  .topbar {
  background: #1b1f2a;
  padding: 10px 12px;
  border-bottom: 1px solid #2a2f3a;

  display: flex;
  align-items: center;
  gap: 10px;
}

.title {
  font-weight: bold;
  flex: 1;
}

.namebox {
  width: 110px;
  padding: 6px 8px;
  border-radius: 6px;
  border: none;
  outline: none;
  font-size: 14px;
}

  /* ===== CHAT AREA ===== */
  .chat {
    flex: 1;
    overflow-y: auto;
    padding: 12px;
    display: flex;
    flex-direction: column;
    gap: 8px;
  }

  .msg {
    background: #222733;
    padding: 8px 10px;
    border-radius: 8px;
    max-width: 80%;
    word-wrap: break-word;
  }

  /* ===== INPUT BAR ===== */
  .inputbar {
    display: flex;
    gap: 8px;
    padding: 10px;
    background: #1b1f2a;
    border-top: 1px solid #2a2f3a;
  }

  .inputbar input {
    flex: 1;
    padding: 10px;
    border-radius: 6px;
    border: none;
    outline: none;
    font-size: 16px;
  }

  .inputbar button {
    padding: 10px 16px;
    border: none;
    border-radius: 6px;
    background: #4c8dff;
    color: white;
    font-weight: bold;
    cursor: pointer;
  }

  .inputbar button:active {
    transform: scale(0.97);
  }
</style>
</head>

<body>

  <div class="topbar">
    <div class="title">😈 Cursed Chat</div>

    <input
        id="nameInput"
        class="namebox"
        placeholder="User name"
        maxlength="16"
    />
  </div>

  <div id="chat" class="chat">
  </div>

  <div class="inputbar">
    <input id="msgInput" placeholder="Type something cursed…" />
    <button onclick="sendMsg()">Send</button>
  </div>

<script>
const chat = document.getElementById('chat');
const input = document.getElementById('msgInput');

function addMessage(text) {
  const div = document.createElement('div');
  div.className = 'msg';
  div.textContent = text;
  chat.appendChild(div);

  // auto-scroll only if near bottom
  const nearBottom =
    chat.scrollHeight - chat.scrollTop - chat.clientHeight < 40;

  if (nearBottom) {
    chat.scrollTop = chat.scrollHeight;
  }
}

// demo send (replace with your API later)
function sendMsg() {
  const text = input.value.trim();
  if (!text) return;

  fetch('/write?msg=' + encodeURIComponent(text));
  input.value = "";
}

// Enter key support
input.addEventListener('keydown', e => {
  if (e.key === 'Enter') sendMsg();
});

function updateAppHeight() {
  const vh = window.visualViewport
    ? window.visualViewport.height
    : window.innerHeight;

  document.documentElement.style.setProperty(
    '--app-height',
    vh + 'px'
  );
}

async function pollMessages() {
  if (polling) return; // prevent overlap
  polling = true;

  try {
    const r = await fetch(`/messages?startMsgId=${nextMsgId}`);

    if (!r.ok) {
      console.warn("poll failed:", r.status);
      return;
    }

    const text = await r.text();

    if (!text) return; // no new messages

    const lines = text.split('\n');

    for (const line of lines) {
      if (!line) continue;

      addMessage(line);
      nextMsgId++; // advance cursor
    }

  } catch (err) {
    console.warn("poll error:", err);
  } finally {
    polling = false;
  }
}

const nameInput = document.getElementById('nameInput');
let nameUpdateTimer = null;

nameInput.addEventListener('input', () => {
  // debounce so we don't spam ESP
  clearTimeout(nameUpdateTimer);

  nameUpdateTimer = setTimeout(sendNameUpdate, 400);
});

async function sendNameUpdate() {
  const name = nameInput.value.trim();

  try {
    await fetch('/setname?name=' + encodeURIComponent(name));
  } catch (e) {
    console.warn('name update failed', e);
  }
}

// Run on load
updateAppHeight();

// Run on resize (keyboard open/close)
window.visualViewport?.addEventListener('resize', updateAppHeight);
window.addEventListener('resize', updateAppHeight);

let nextMsgId = 0;
let polling = false;
setInterval(pollMessages, 1000); // 1 second
pollMessages(); // immediate first fetch

</script>

</body>
</html>
)rawliteral";