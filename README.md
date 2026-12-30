# Home Tabs

Name, add and arrange the tabs on a jailbroken PS5's home screen from a page on your phone or PC.

- Rename Games and Media, and add up to eight more tabs
- Choose which apps go in which tab, and where new homebrew and PS4 games go
- Draw the tab names in one of ten included fonts, with your own colors, blends, outline, size and spacing
- Or keep the PS5's own text and change its size, color, spacing and weight
- See a preview as you edit, and try a look for 15 seconds before you keep it
- Show your own icon on an app's home screen tile (advanced, see below)
- L1 and R1 move through all the tabs, in your order
- Save your layout to a file and share it
- Comes back after a restart, and steps aside if a new nexHEN version is too different

## What you need

- A jailbroken PS5 with an ELF loader on port 9021
- [nexHEN](https://github.com/ItsJokerZz/nexHEN). Home Tabs changes the home screen script that nexHEN loads

This is an early version. Made and tested on one console with firmware 14.42. Other firmware has not been tested.

## Use it

1. Send `home-tabs.elf` to the console with your payload manager.
2. On your phone or PC, open `http://YOUR-PS5-IP:8097`.
3. Set up your tabs, then press **Apply to PS5**. The first time, the home screen restarts once, and it waits if a game is open. After that, changes show within a few seconds without a restart.

To have it after every restart, add `home-tabs.elf` to your autoload list **before** nexHEN. If it runs after nexHEN it still works, but the home screen restarts one extra time.

## Your own tile icon

For apps that keep putting their old icon back. There is no button for this yet.

1. Copy a square PNG, 512 x 512, to `/data/home-tabs/icons/TITLEID.png`.
2. In `/data/home-tabs/config.json`, add `"icons":{"TITLEID":1}`. Raise the number when you change the picture.
3. Restart the console.

Only the home screen changes. The app's own file is not touched.

## If the home screen stays blank

The PS5 only accepts certain text sizes. Home Tabs uses the nearest one it knows, and falls back to plain text if a look is refused. If the home screen is still blank, delete `/data/home-tabs/config.json` over FTP and restart the console. Your layout goes back to the start.

## Undo

Press **Turn tabs off** on the page. nexHEN's own file is put back. To remove Home Tabs, turn the tabs off, take it out of your autoload list, restart, then delete `/data/home-tabs`.

## How it stays safe

- It changes one file, `/user/data/nexHEN/assets/shellui.elf`, and keeps the original in `/data/home-tabs/stock.elf`. nexHEN also writes a fresh copy each time it loads.
- It never changes system files or the app database, which it only reads.
- It checks nexHEN's file first and leaves it alone if anything is different from what it knows.
- If the home screen ends by itself soon after a restart, the tabs are turned off and the original is put back.
- Restarting the home screen carries a small risk on a jailbroken console, whoever does it. If nexHEN attaches at a bad moment, the home screen can crash, and the console's cleanup can then remove a system folder, `/user/bgft`, that the home screen needs to start. We saw this once in testing. Home Tabs therefore restarts as little as possible, and puts that folder back if it goes missing. Keep a backup of your saves.
- The page has no password. Anyone on your home network can open it, so do not open the port to the internet.

The log is `/data/home-tabs/log.txt`.

## Build

Set `PS5_PAYLOAD_SDK` to [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) and run `make`. `make host` builds a copy for Linux, used by the tests in `tests/`. After changing a file in `js/`, run `node js/small.js FOLDER`, where FOLDER is where you ran `npm i terser react`. The tests need your own copy of nexHEN's `shellui.elf` and a console's `app.db`; neither is included.

## License and thanks

GPL-3.0-or-later, see `LICENSE`. The scripts in `js/` plug into nexHEN by ItsJokerZz (GPL-3.0). The way to find and restart the home screen's process follows Art Swap by Gary Riches (GPL-3.0-or-later). SQLite is in the public domain. The fonts in `web/fonts` are under the SIL Open Font License or the Apache License; each one's license is in `web/fonts/licenses`.

Made with AI help (Claude).

Not made or approved by Sony.
