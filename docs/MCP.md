# AI assistants (MCP)

LYNX SHARE has a built-in [Model Context Protocol](https://modelcontextprotocol.io) server. An AI app that speaks MCP
(Claude Desktop, Claude Code, Cursor, VS Code and others) can then read the open project and make changes in it:
tempo, notes in patterns, channel and mixer levels, plugin parameters, instruments, effects and Playlist clips. Each
change is one undo step in LYNX SHARE.

It is **off by default**. Nothing listens and nothing can connect until you turn it on.

## Turn it on

1. In LYNX SHARE open **Settings › General › Remote control** and tick
   **Let AI assistants on this PC control LYNX (MCP)**.
2. Press **Copy setup for AI apps** and paste it into your AI app's MCP settings (see below), or write the snippet
   yourself with the path of your LYNX SHARE.
3. Restart or reload the AI app. It starts `LYNX --mcp` by itself whenever it needs it.

While MCP is on, a strip under the toolbar says so. When an AI app is connected it shows the app's name and, for a few
seconds after each change, what LYNX SHARE did (for example "Tempo set to 128 BPM"). **Disconnect** on the strip turns
MCP off again.

## Setup for common apps

Use the path of the LYNX SHARE program on your computer. Typical paths:

| System | Path |
| --- | --- |
| Windows | `C:\Program Files\LYNX SHARE\LYNX.exe` |
| macOS | `/Applications/LYNX SHARE.app/Contents/MacOS/LYNX` |
| Linux (AppImage or tarball) | the `LYNX` file you start, for example `/home/you/Apps/LYNX-SHARE/LYNX` |

**Copy setup for AI apps** puts the right path for the LYNX SHARE you are running on the clipboard.

### Claude Desktop

Settings › Developer › Edit Config opens `claude_desktop_config.json`. Add LYNX SHARE under `mcpServers`:

```json
{
  "mcpServers": {
    "lynx-share": {
      "command": "C:\\Program Files\\LYNX SHARE\\LYNX.exe",
      "args": ["--mcp"]
    }
  }
}
```

On macOS use `"/Applications/LYNX SHARE.app/Contents/MacOS/LYNX"` as the command. Restart Claude Desktop.

### Claude Code

```sh
claude mcp add lynx-share -- "/Applications/LYNX SHARE.app/Contents/MacOS/LYNX" --mcp
```

(Windows: `claude mcp add lynx-share -- "C:\Program Files\LYNX SHARE\LYNX.exe" --mcp`.)

### Cursor, VS Code and other apps

Most apps take the same shape in their MCP settings file (Cursor: `.cursor/mcp.json` or `~/.cursor/mcp.json`; VS Code:
`.vscode/mcp.json`, where the top-level key is `servers` instead of `mcpServers`):

```json
{
  "mcpServers": {
    "lynx-share": { "command": "/path/to/LYNX", "args": ["--mcp"] }
  }
}
```

The server uses the stdio transport only.

## What the assistant can do

| Tool | What it does |
| --- | --- |
| `get_project_info` | tempo, meter, transport, channels, patterns with note counts, mixer and Playlist counts |
| `list_mixer_tracks`, `get_pattern_notes`, `get_playlist` | read mixer tracks, the notes of a pattern, the Playlist |
| `inspect_plugin`, `find_instruments`, `find_effects` | plugin parameters; instruments and effects that can be added |
| `play`, `stop` | the transport |
| `set_tempo` | the project tempo (10 to 522 BPM) |
| `add_notes`, `remove_notes` | notes in a pattern (times in beats, keys as MIDI numbers, 60 = middle C) |
| `create_pattern`, `set_pattern` | a new pattern; a pattern's name or length in bars |
| `set_channel`, `set_mixer_track` | volume, pan, mute (and solo on mixer tracks) |
| `add_channel`, `replace_instrument` | an instrument from `find_instruments` |
| `set_plugin_parameters` | parameters of a hosted instrument or a mixer effect |
| `add_effect`, `remove_effect` | effects on a mixer track |
| `place_pattern_clip` | a pattern clip on a Playlist track |
| `undo_change`, `redo_change` | undo or redo the assistant's own last change |

There is also a resource, `lynx://project/summary`, and a resource template, `lynx://pattern/{index}/notes`.

- Every change is **one undo step**: press **Ctrl+Z** in LYNX SHARE to take it back. `undo_change` undoes only the
  change it names and refuses if anything happened after it.
- If you edit the project in LYNX SHARE while the assistant is preparing a change, the change is refused instead of
  overwriting yours; the assistant is told to read the project again.
- Note, pattern, instrument, effect and Playlist edits need playback stopped.

## What it cannot do

The MCP server reaches only the operations listed above. It cannot open, save, export or delete files, read or change
settings, scan plugins, or reach anything outside the open project. Instruments and effects are chosen from LYNX
SHARE's own lists, never by a file path. It cannot use LYNX SHARE's full project-document interface
([REMOTE_CONTROL.md](REMOTE_CONTROL.md)'s `project.read` / `project.edit`).

## Security

- Off until you turn it on. Turning it off stops the listener and deletes its record.
- `LYNX --mcp` opens no network port. It talks to the running LYNX SHARE over an IPv4 loopback connection
  (`127.0.0.1` only) that LYNX SHARE opens while MCP is on. Both sides prove they know a random 64-character token
  (mutual HMAC-SHA-256, as the Remote API). The token is in `control/mcp.json` in LYNX SHARE's settings folder, a file
  only your user account can read; it is new every time MCP is turned on, and it is never sent to the AI app.
- The MCP listener has its own token: the Remote API's token does not open it, and its token does not open the
  Remote API.
- Requests are rate-limited (the server answers "too many requests" instead of running them).
- An AI app can do whatever the tools above allow with the open project. Use AI apps you trust, and keep an eye on the
  strip.

## Several LYNX SHARE windows

`LYNX --mcp` talks to the LYNX SHARE that turned MCP on most recently. `get_project_info` names the project, so the
assistant (and you) can see which one it is.

## Protocol details

- Transport: stdio (newline-delimited JSON-RPC 2.0). Nothing but MCP messages is written to standard output.
- Protocol versions: `2026-07-28` (per-request `_meta`, `server/discover`) and, after an `initialize` request,
  `2025-11-25`, `2025-06-18`, `2025-03-26` and `2024-11-05`.
- Server name `lynx-share`. Capabilities: tools, resources. Tool results carry `structuredContent` and the same JSON as
  text.
- Times are in beats (quarter notes; LYNX SHARE's timebase is 960 ticks per quarter note), levels 0..1, pans -1..1.
