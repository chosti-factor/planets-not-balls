Extract-GameFiles - copy only the files you need out of Starfield's archives
==========================================================================

What it does
------------
Starfield keeps its textures, materials and other files packed in .ba2 archives in the game's
Data folder. This script reads those archives and copies out only the files that match a filter,
keeping their folder paths. Nothing else is unpacked, so there's nothing to clean up afterwards.

By default it copies every planet colour map:
    textures\planets\houdiniplanets\biomemasks\*_color.dds
from the game's own "Starfield - *.ba2" archives in
    F:\SteamLibrary\steamapps\common\Starfield\Data
into
    F:\Ad Astra\Extracted Vanilla

It only reads the archives; it never changes them or anything else in the game folder.


The easy way
------------
Double-click Extract-GameFiles.bat. A window opens and lists each archive it looked in and how
many files it found there. When it says "Done", press a key to close it.

Keep the output folder outside MO2's "mods" folder (the default is fine), so Mod Organizer
doesn't load the extracted files as a mod.


Your own filter or folders
--------------------------
Open PowerShell (or Command Prompt) and run, with any of the options below:

    powershell -ExecutionPolicy Bypass -File "F:\Ad Astra\Tools\Extract-GameFiles.ps1" [options]

Options:
  -Filter "pattern"      Which files. * matches anything (folders too), ? one character; / or \
                         between folders; any case. Several patterns: -Filter "a*", "b*"
  -Out "folder"          Where to put them (default F:\Ad Astra\Extracted Vanilla).
  -GameData "folder"     The game's Data folder, if it isn't the default above.
  -Archives "pattern"    Which archives to read (default "Starfield - *.ba2"; for example
                         "*.ba2" to include DLC and Creations archives too).
  -List                  Only list what would be copied; writes nothing.

Examples:
  Everything under the planets' texture folder, listed first:
    ... -Filter "textures/planets/houdiniplanets/*" -List
  Two planets' colour maps:
    ... -Filter "*/akila_color.dds", "*/washakie_color.dds"
  The planet materials:
    ... -Filter "materials/layered/layeredmaterials/houdiniplanets/*"


Good to know
------------
- Textures come out as .dds files with a "DX10" header, which texconv, Paint.NET, GIMP and
  NifSkope read. The archives only keep each texture's format, size and mip levels, so the
  header is rebuilt from those.
- Reading the big texture archives takes a little while, mostly for the files it copies.
- If it can't read an archive, it says so in red and goes on with the next one.
- Files taken from other people's mods keep those mods' permissions.

Part of the Planets, not Balls tools (github.com/chosti-factor/planets-not-balls).
Not affiliated with Bethesda.
