# jubeat patches

Extra patches and a timing hook for **jubeat Ave.** (2023-08-08) and **jubeat Beyond the Ave.** (2025-02-05).

- **Web patcher:** https://defvs.github.io/jubeat-patches/
- **spice2x URL:** `https://defvs.github.io/jubeat-patches`
- **Timing hook:** [jbtiming.dll](jbtiming.dll)

## How to patch

**Web patcher:** open the link, choose your `jubeat.dll` (in `contents/modules`), tick the patches you want, click
*Save Patched File*, and put the saved file in place of the old one. Keep a copy of the original.

**spice2x:** open `spicecfg.exe`, go to the *Patches* tab, click *Import from URL*, paste the spice2x URL above and
click *Import*. Then tick the patches you want.

## Patches

### Quick Retry

Hold the four corners for 2 seconds during a song to start it over. The aborted play doesn't use up a stage.

**Quick Retry: result screen corner** also lets you replay the same chart from the result screen: hold the chosen
corner (top-left, top-right or bottom-left) for 2 seconds.

### Always Bonus Tune

You get the Bonus Tune every credit, whatever your bonus points.

### Fixed PIN Pad

The PIN pad always uses the phone layout (1 2 3 at the top, 0 at the bottom) instead of a shuffled one.

### Skip Information

Skips the INFORMATION (news) screen after card-in.

### Skip All Tune Result

Skips the end-of-credit summary (ALL TUNE, GET ITEM, TOTAL REWARD, JUBILITY...). Scores are still saved, but Light
Chat (and Smith Street on Beyond the Ave.) progress isn't counted while this is on.

### Skip Recommend

Skips the grid of recommended songs shown before the Continue prompt.

### Also included

The usual patches from [patcher.573.moe](https://patcher.573.moe): Skip Tutorial, Skip Online Matching, Skip Category
Select, Song Select Timer Freeze, Song Result Timer Freeze, Force Unlock All Markers, Force Unlock All Backgrounds,
Force Enable Expert Option and Force Default Marker For Guest Play.

## Timing hook

`jbtiming.dll` adds three things to both versions, with or without the patches:

- **Timing offsets per card.** Two separate settings, in ms: **AUDIO** shifts the markers against the music (for sound
  that comes out late or early), **JUDGE** shifts when your hits are judged. Set them on the FREE OPTIONS page with
  the empty panels: top row, 3rd / 4th panel = AUDIO -1 / +1; second row, 3rd / 4th panel = JUDGE -1 / +1. Hold to
  repeat. They're saved per card in `timing_offsets.txt`.
- **EARLY / LATE counts** of your GREAT, GOOD and POOR hits on the results screen.
- **Song abort:** hold three of the four corners for half a second to end the song right away. The notes left count
  as MISS.

<img src="img/offsets.png" width="360" alt="AUDIO and JUDGE offsets on the FREE OPTIONS page"> <img src="img/early_late.png" width="176" alt="EARLY and LATE counts on the results screen">

**Install:** put `jbtiming.dll` next to `spice.exe`, then in spicecfg set *Inject DLL Hooks* to `jbtiming.dll` (or
add `-k jbtiming.dll` to your launch line).

Source: [hook/jbtiming.c](hook/jbtiming.c), built with mingw-w64 by [hook/build.sh](hook/build.sh).

## Credits

Web patcher: [BemaniPatcher](https://github.com/mon/BemaniPatcher) by mon. Community patches:
[sp2xpatcher](https://github.com/eamuse/sp2xpatcher) contributors.
