MadWorld for PC
===============

You need your own disc of "MadWorld" (Wii, Europe) as a file or extracted folder:
RVZ, WIA, NKit or a folder with sys and files. This package contains nothing from the game.

Encrypted discs (ISO, WBFS, CISO, GCZ, NFS)
  This package contains no Wii keys. Two easy ways with the Dolphin emulator:
  - Right click the game, "Convert File", format RVZ.
  - Right click the game, Properties, Filesystem, extract the entire disc. Then choose the folder.
  Or put the key file of your own Wii (keys.bin or common-key.bin) next to the disc file or next to the program.

Windows
  1. Extract the whole ZIP.
  2. Start MadWorld.exe. If Windows warns about an unknown program: "More info", then "Run anyway".
  3. Choose the disc file or folder, or drop it onto the window.
  If the Microsoft Visual C++ runtime is missing, the program tells you and opens the page for it.

Linux
  1. Make MadWorld-x86_64.AppImage executable (right click, Properties, Permissions) and start it.
  2. Choose the disc file or folder, or drop it onto the window.

Steam Deck
  1. Switch to desktop mode. Copy the AppImage and the disc file to the Deck.
  2. Make the AppImage executable. In Steam: Games, "Add a Non-Steam Game", choose the AppImage.
  3. Go back to gaming mode and start it. The file window works with the D-pad, A and B.

At the first start the game is built from your disc. This takes about one to ten minutes depending on your computer and needs 6 GB of space.
If you stop it, it continues at the next start.
After that it starts right away and no longer needs the disc file. After an update it is rebuilt once, your save data stays.

Requirements
  64-bit processor with AVX2 (Intel from 2013, AMD from 2015), graphics card with Vulkan or Direct3D 12, 8 GB of memory recommended.
  Windows 10 or 11, or Linux with glibc 2.35 or newer (for example Ubuntu 22.04, SteamOS 3.5).

Where is what? (usual folder, you can choose another one at the first start)
  Windows: %LOCALAPPDATA%\MadWorldRecomp          Linux: ~/.local/share/MadWorldRecomp
  UserData  settings and save data (nand)         mods  your own mods, a folder or ZIP for each
  spiel     the built game                        einrichtung.log  log, in case something goes wrong
  To remove the game, delete this folder. Back up UserData first if you want to keep your save data.
  To move the game later, move the whole folder, start the program and choose the new place.

Languages: the start window and the game follow the language of your computer (English, German, French, Italian, Spanish).
The game itself has no German: on a German computer it is in English.

The built game contains parts of your disc. Do not share it.

Source code: the file ending in -source.tar.xz, next to the package.
Linux: this guide and the licenses are inside the AppImage, unpack them with  ./MadWorld-x86_64.AppImage --appimage-extract

Licenses: see the folder "lizenzen" (runtime GPL-3.0). Not a product of SEGA, PlatinumGames or Nintendo.
