# AI assistant

LYNX SHARE has an AI assistant inside the app: a chat panel where you ask for changes to the open project ("add a
4-bar bass line to pattern 1", "set the tempo to 128") and the assistant makes them. It uses **your own API key**:
you pay the AI service directly, and LYNX SHARE runs no server in between. It is off until you enter a key.

## Set it up

1. Get an API key from [Anthropic's Console](https://platform.claude.com/) (or use an OpenAI-compatible service or a
   local model server, see below).
2. In LYNX SHARE open **Settings › General › AI assistant › Set up the AI assistant...**.
3. Paste the key into **Your API key** and press **Save key**. **Test key** checks it (it asks the service for its list
   of models, which costs nothing).
4. Choose the **Model**:

| Model | Note (Anthropic's prices on 2026-12-28, per million tokens) |
| --- | --- |
| Claude Opus 5.6 (default) | the most capable; about $4 input / $20 output. Needs 30-day data retention on your Anthropic organization (Anthropic's rule for this model). |
| Claude Sonnet 5.6 | faster; about $2 input / $10 output |
| Claude Haiku 5.5 | the fastest and cheapest; from $0.10 input / $0.50 output |

Open the chat with **View › AI assistant...** (**Alt+F1**, the key FL Studio uses for its Gopher assistant; on GNOME
and KDE, which keep Alt+F1 for themselves, the key moves to **Shift+Alt+F1**).

## Using it

- Type what you want and press **Send** (or Enter). The answer appears as it is written.
- Each change the assistant makes is one row in the panel, in LYNX SHARE's own words ("Tempo set to 128 BPM"), with
  **Undo**. Undo works on the newest change, and on older ones once the newer ones were undone from the panel; otherwise
  use **Edit › Undo** as usual. Every change is one undo step in LYNX SHARE.
- Before it removes notes, removes an effect, replaces an instrument or undoes a change, the assistant asks: **Allow**,
  **Deny**, or **Allow for this session**.
- **Stop** ends the current request at once.
- **New conversation** starts again. Changing the model also starts a new conversation, and so does a request the model
  declines.
- The bottom line counts the session's tokens and, for the three Claude models above, an estimate in dollars from
  Anthropic's prices of 2026-12-28. Your bill comes from the service, not from LYNX SHARE.

## What the assistant can do

Exactly what the MCP server allows ([MCP.md](MCP.md)): read the project; play and stop; set the tempo; add, remove and
change notes; create and change patterns; set channel and mixer levels, pans and mute; add instruments and effects
from LYNX SHARE's lists; set plugin parameters; place pattern clips in the Playlist; undo and redo its own changes. It
cannot open, save, export or delete files, change settings or reach anything outside the open project.

## Limits

- A token limit per session: **Stop a session after 2,000,000 tokens** by default (input, cache and output together).
  Change it or switch it off in the setup window.
- At most 25 requests to the model per message and 20 per minute.

## Privacy

Nothing is sent until you send a message. What is sent: your messages and the project details the assistant reads
(names, tempo, notes, mixer, plugin names); no audio, no files, no file paths. Your key stays on this computer (on
Windows encrypted for your account) and never goes into projects, logs, crash reports or *Export settings...* (Settings › General › Backup). Offline mode
blocks the assistant. Details: [PRIVACY.md](../PRIVACY.md).

## OpenAI-compatible endpoints

Choose **Service: OpenAI-compatible endpoint**, type the endpoint's base URL (for example `https://.../v1`, or
`http://localhost:1234/v1` for a model server on this computer; plain http is accepted only for this computer) and the
model name, and save the key if the service needs one. The assistant has the same tools there; token counts are shown
without a price.
