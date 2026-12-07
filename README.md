# harbour-claudechat

Unofficial native Sailfish OS client (Silica/QML + C++) for claude.ai chats and
Claude Code sessions. No API key: the app uses the `sessionKey` cookie of a
claude.ai login, stored once, for every request. Only the login page is web.

## Setup

First app start, either:

- **Log in on claude.ai** (recommended): the real claude.ai login page opens in
  the app (Sailfish web view). Log in with your email and the code claude.ai
  sends. The app reads the `sessionKey` from the web view's own cookie store
  (`cookies.sqlite` in the app's data dir) and continues by itself. Google
  sign-in may not work inside apps.
- **Or paste the key**: log in to claude.ai in a desktop browser, developer
  tools (F12) > Storage/Application > Cookies > `https://claude.ai`, copy the
  value of `sessionKey` (starts with `sk-ant-sid`) and paste it.

The app stays logged in until the key expires; then it asks again. Log out
(settings) also removes the web login cookies.

## Features

- **Claude | Code** tabs on the start page; plan usage (5 h / week) in the header.
- Chats: list (newest first, search), open, continue, new chat (claude.ai makes
  the title), delete (long press), open in the browser.
- Answers stream in like in the Claude app: text, thinking, tool calls
  (code runs, searches, files), their results and download buttons appear
  live while Claude works, the same as in the finished answer. What Claude
  is doing ("Searching the web...") and a stop button below.
- Only what matters by default: text, files, plans and to-dos. Thinking,
  tool calls, results and technical notes only with Settings > "Show details";
  then thinking is collapsed ("Thought process · 812 words ▾"), tap opens it.
- Markdown: code blocks, inline code, headings, bold/italic, lists, quotes,
  tables, links. Artifacts and created files are shown with their content.
- Details (with "Show details"): tool calls, tool results, thinking and
  technical messages are small one-line rows; tap opens the full text and all links found in it.
  Pages an answer cites: "Sources" under the bubble. Links in your own
  messages are clickable. Long press copies.
- Attachments: text/code files inline, images and PDFs uploaded.
- Downloads of any kind are buttons (file name, "Download"); tap saves to
  `~/Downloads/Claude` inside the app (no browser) and opens the file:
  - files Claude makes in a chat (`/mnt/user-data/outputs/...`,
    `GET …/conversations/{id}/wiggle/download-file?path=…`, unverified),
  - artifacts and created files (saved from their text; updated artifacts as
    the newest version),
  - your uploads (pasted text, files, images: `files_v2` asset URLs),
  - links to files (.pdf, .zip, .png, .mp3, .apk, ...) in answers, tool results
    and Code sessions,
  - files written in Code sessions (`Write` tool),
  - all files of the chat from its file list
    (`GET …/conversations/{id}/wiggle/list-files`, unverified).
- Chat menu "Save chat data": writes what claude.ai sent for the chat to
  `~/Downloads/Claude/chat-<id>.json` (and `-files.txt`), to find out why
  something is not shown.
- Code sessions look like the desktop app: tool calls as `Bash(git status)`,
  Claude's plan as text ("Plan"), the to-do list as checklist (☑ done,
  ◐ in progress, ☐ open).
- Code sessions: list with status, open (new events every 4 s), send a message, attach a text file, start a new session (reuses the
  environment of an earlier session with the same repository).
- Dots for new answers / finished sessions since you last looked.
- Notifications: Claude answered (app in the background), a Code session stopped
  working. Tapping one opens that chat/session (D-Bus).
- Opens fast: the list and recent chats are saved on the phone and shown at once;
  only changes are applied (no flicker).
- Settings: text size, notifications, log out. German translation.

Uses the private API of the claude.ai web client; claude.ai can change it at any time.

| Feature | Request |
| --- | --- |
| Account | `GET /api/organizations` |
| Chat list | `GET /api/organizations/{org}/chat_conversations?limit=100` |
| Messages | `GET …/chat_conversations/{id}?tree=False&rendering_mode=messages&render_all_tools=true` |
| New chat | `POST …/chat_conversations` |
| Send (SSE stream) | `POST …/chat_conversations/{id}/completion` |
| Title | `POST …/chat_conversations/{id}/title` |
| Delete | `DELETE …/chat_conversations/{id}` |
| Upload | `POST /api/{org}/upload` (unverified) |
| Usage | `GET /api/organizations/{org}/usage` (unverified) |
| Code sessions | `GET/POST /v1/sessions`, `GET /v1/sessions/{id}`, `GET/POST /v1/sessions/{id}/events` (unverified) |

Only the cookie is sent: web-client headers make claude.ai answer "Invalid authorization".

Not for Harbour (private web API, D-Bus activation). Distribute via GitHub releases,
OpenRepos or Chum.

## Code

| File | What |
| --- | --- |
| `src/account.*` | Key, organization, usage; the network layer for both APIs |
| `src/chatclient.*` | Chats: list, open, send/stream, attachments, cache |
| `src/codeclient.*` | Claude Code sessions: list, events, send, new session |
| `src/downloads.*` | Saves every kind of file to ~/Downloads/Claude |
| `src/listmodel.*` | List model that applies only differences (no flicker) |
| `src/settings.*` | Stored settings and the seen markers |
| `src/notifier.*`, `src/appservice.*` | Notifications and their D-Bus taps |
| `qml/components/` | Message bubble, chat list (sticks to the end), input bar, ... |
| `qml/pages/` | Start, chat, Code session, new session, usage, settings, login |

## Files on the phone

- Settings and `sessionKey`: `~/.config/org.roterfux/harbour-claudechat/settings.conf` (mode 600).
- Saved chats and sessions: `~/.cache/org.roterfux/harbour-claudechat/chats/` (removed on log out).

## Build

In WSL on the PC with the Sailfish Platform SDK chroot (see `CLAUDE.md`):

```bash
wsl -d FedoraLinux-44 -- sh /mnt/c/Users/jgrei/PycharmProjects/PythonProject/harbour-claudechat/tools/build-rpm.sh
```

The script checks all QML with the phone's Qt 5.6 first; the RPM lands in `RPMS/`.
GitHub Actions builds the aarch64 RPM for every pull request (only aarch64).
