# Pult

A small window for the wayvnc server on this machine: it shows the address,
user, and password to type into a phone VNC client, and starts or stops the
server without a terminal.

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

## Shortcuts

| Key     | Action                      |
| ------- | --------------------------- |
| `Space` | Start or stop the server    |
| `R`     | Refresh the status          |
| `?`     | Show or hide the shortcuts  |
| `Q`     | Quit                        |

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
- The firewall must allow the port on the LAN. Pult does not change it.
- The app only manages the server; it does not connect to another machine.
