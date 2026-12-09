# Pult

A small window for the wayvnc server on this machine: it shows the address,
user, and password to type into a phone VNC client, starts or stops the server
without a terminal, can put the machine on a Tailscale network so it works from
anywhere, and has a game mode that trades quality for latency.

It is a front end, not a server. The remote desktop itself comes from
[wayvnc](https://github.com/any1/wayvnc), configured in
`~/.config/wayvnc/config`; Pult reads that file, follows it when it changes, and
reports whether wayvnc is running.

## What it shows

- **Address** — the current LAN address and the configured port, one click to
  copy.
- **User** and **Password** — from the wayvnc config, with the password hidden
  until you ask for it.
- **Running / Stopped** — checked every two seconds while the window is in
  front, and immediately after a start or stop.
- **From anywhere** — the Tailscale address of this machine. When Tailscale is
  missing, one button installs it, starts its daemon, and logs in; the login
  page opens from the window.
- **Game mode** — starts wayvnc with 60 fps and GPU features instead of 30 fps.
  Turn it on or off at any time; a running server takes the new mode on its next
  restart.

## Shortcuts

| Key     | Action                          |
| ------- | ------------------------------- |
| `Space` | Start or stop the server        |
| `R`     | Refresh the status              |
| `G`     | Turn game mode on or off        |
| `?`     | Show or hide the shortcuts      |
| `Q`     | Quit                            |

## Build and install

```bash
bin/test
cmake --install build --prefix ~/.local
```

The last step puts `pult` in `~/.local/bin`, its entry in the app launcher, and
its icon in the hicolor theme. Requirements: `wayvnc` installed and a config
with a password in `~/.config/wayvnc/config`.

## Notes

- wayvnc speaks TLS; make sure the phone client accepts the machine's
  self-signed certificate the first time.
- The firewall must allow the port on the LAN, and on `tailscale0` for remote
  access. Pult does not change firewall rules.
- Setting up Tailscale asks for the administrator password once (through
  polkit), because it installs a package and runs `tailscale up`.
- Game mode is still VNC: it lowers latency, but for fast games a streaming
  host such as Sunshine with Moonlight is the better tool.
- The app only manages the server; it does not connect to another machine.
