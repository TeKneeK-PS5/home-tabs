# Home Tabs

Name, add and arrange the tabs on a jailbroken PS5's home screen from a page on your phone or PC.

- Rename Games and Media, and add up to eight more tabs
- Choose which apps go in which tab, and where new homebrew and PS4 games go
- Draw the tab names in one of 15 styles, or with your own font, colors, fades, outline, 3D shadow, glow and spacing
- Or keep the PS5's own text and change its size, color, spacing and weight
- See a preview as you edit, and try a look for 15 seconds before you keep it
- Add your own fonts (TTF, OTF, WOFF or WOFF2)
- Give any app on the home screen your own icon, from any picture
- Play your own song as the menu music (needs a theme from [ProsperoThemes](https://github.com/Darkatek7/ProsperoThemes))
- Sort all your apps into tabs with one button, or hide the ones you don't want to see
- Put an icon beside a tab's name, and give each tab its own wallpaper
- Make the open tab move: 13 effects for the name, ten for what happens around it, and 28 characters to put beside it, including Hatsune Miku in sixteen acts, a kitty, a pirate crew, a robot and a rocket. Preview each one, and set its size and speed
- L1 and R1 move through all the tabs, in your order
- Copy your style as a short code to share it, or save your whole layout to a file
- Comes back after a restart, and steps aside if a new nexHEN version is too different

## What you need

- A jailbroken PS5 with an ELF loader on port 9021
- [nexHEN](https://github.com/ItsJokerZz/nexHEN). Home Tabs changes the home screen script that nexHEN loads

Made and tested on one console with firmware 14.42. Other firmware has not been tested.

## Use it

1. Send `home-tabs.elf` to the console with your payload manager.
2. On your phone or PC, open `http://YOUR-PS5-IP:8097`.
3. Set up your tabs, then press **Apply to PS5**. The first time, the home screen restarts once, and it waits if a game is open. After that, changes show within a few seconds without a restart.

To have it after every restart, add `home-tabs.elf` to your autoload list **before** nexHEN. If it runs after nexHEN it still works, but the home screen restarts one extra time.

If your console crashes while the jailbreak loads, a wait may help. On our console, kstuff was still busy for about 50 seconds after it started. In Payload Manager, **Add Delay** puts a pause between two entries: we use 75 seconds after kstuff, and 10 seconds before nexHEN.

## Your own icons, fonts and music

- **Icons:** under Apps, tap one app, then **Change icon**. The picture is cut to a square. Press **Apply to PS5** to show it. Only the home screen changes; the app's own file is not touched.
- **Tab icons and wallpapers:** under Tabs, press the pencil beside a tab. Each icon has its own size. A wallpaper is cut to 1920 x 1080 and shows behind every app in that tab. The apps' own files are not touched.
- **Fonts:** press **Add your own font** under Style. Up to 20 fonts, 8 MB each. A shared layout file does not include the font.
- **Menu music:** under Music, press **Choose a song**. Your phone or PC converts it, and the first 3 minutes 40 seconds play in a loop. The song goes into the ProsperoThemes theme that is on, and plays once you press **Restart home screen**. **Put the theme's music back** undoes it.
- **Themes:** after you apply a theme in PS5 Themes, the home screen restarts once by itself, so all of the theme shows. It waits for the theme to be complete and for open games and apps to be closed.

Only use pictures, fonts and songs you have the right to use, and check their licenses before you share a layout or theme.

## Sorting and hiding apps

**Sort my apps for me**, under Apps, makes a first guess from each app's name and ID. Apps you hid, and apps in your other tabs, stay where they are. Check the result, fix what it got wrong, then apply. **Undo sorting** takes it back.

A hidden app is only left out of the home screen's tabs. It stays installed and in the Game Library, and **Show again** brings it back.

**Show first** puts the apps you pick at the front of their tab, in the order you picked them. Without it, the PS5's own order counts, with the apps you used last at the front, and games and apps from its Media row take turns.

nexHEN's folders work in every tab. A folder shows in each tab that has one of its apps, and opens with everything in it.

The PS5 has two library tiles: Game Library for games, and App Library for streaming apps. Tick the tabs that show each one under Apps, **New apps and libraries**. Until you choose, App Library is in Media and Game Library is in every other tab. A tab with nothing else in it keeps its library. In a long row the libraries are the last of the first nine tiles.

## If the home screen stays blank

The PS5 only accepts certain text sizes. Home Tabs uses the nearest one it knows, and falls back to plain text if a look is refused. If the home screen is still blank, delete `/data/home-tabs/config.json` over FTP and restart the console. Your layout goes back to the start.

## Undo

Press **Turn tabs off** under More. nexHEN's own file is put back. To remove Home Tabs, turn the tabs off, take it out of your autoload list, restart, then delete `/data/home-tabs`.

## How it stays safe

- It changes one file, `/user/data/nexHEN/assets/shellui.elf`, and keeps the original in `/data/home-tabs/stock.elf`. nexHEN also writes a fresh copy each time it loads.
- It never changes system files or the app database, which it only reads. Your own menu music goes into the theme's folder, and the theme's own file is kept in `/data/home-tabs/music`.
- It checks nexHEN's file first and leaves it alone if anything is different from what it knows.
- If the home screen ends by itself soon after a restart, the tabs are turned off and the original is put back.
- Restarting the home screen carries a real risk on a jailbroken console, whoever does it. If it restarts while the jailbreak is still patching it, it can crash, and the console's cleanup can then remove a system folder, `/user/bgft`, that the home screen needs to start. We saw several home screen crashes in testing, with and without Home Tabs on. Home Tabs therefore restarts as little as possible, waits at least two minutes between two of its own restarts, and puts that folder back if it is missing. Keep a backup of your saves.
- The page has no password. Anyone on your home network can open it, so do not open the port to the internet.

The log is `/data/home-tabs/log.txt`.

## Build

Set `PS5_PAYLOAD_SDK` to [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) and run `make`. `make host` builds a copy for Linux, used by the tests in `tests/`. After changing a file in `js/`, run `node js/small.js FOLDER`, where FOLDER is where you ran `npm i terser react`. The tests need your own copy of nexHEN's `shellui.elf` and a console's `app.db`; neither is included.

## License and thanks

GPL-3.0-or-later, see `LICENSE`. The scripts in `js/` plug into nexHEN by ItsJokerZz (GPL-3.0). The way to find and restart the home screen's process follows Art Swap by Gary Riches (GPL-3.0-or-later). SQLite is in the public domain. The fonts in `web/fonts` are under the SIL Open Font License or the Apache License; each one's license is in `web/fonts/licenses`. The music converter, `web/atrac9.js`, is from ProsperoThemes by Darkatek7 (GPL-3.0) and follows LibAtrac9 by Alex Barney (MIT, see `web/atrac9-license.txt`).

The little Miku is fan art. Hatsune Miku © Crypton Future Media, INC. www.piapro.net. She is used under the Piapro Character License, for non-commercial use only.

Made with AI help (Claude).

Not made or approved by Sony.
