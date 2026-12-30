r6_kit v1.0 — single-exe R6 Siege aim + ESP
============================================

for you (the builder):
  1. install Visual Studio 2022 Build Tools (once)
     https://aka.ms/vs/17/release/vs_BuildTools.exe
     check "Desktop development with C++"
  2. double-click GO.bat
  3. output: bin\r6_kit.exe  <-- ship this one file

for your friends:
  1. open R6 Siege (Borderless Fullscreen, not exclusive fullscreen)
  2. double-click r6_kit.exe
  3. hold Mouse5 to aim, END to quit

tree
----
r6_kit\
  client\
    offsets.h     Y10S4.3 offsets (Dec 2026 — re-derive after patches)
    mem.h/.cpp    OpenProcess + RPM + entity walk + bones + w2s
    app.cpp       overlay + aim loop, three threads (snapshot, aim, draw)
    r6_kit.rc     exe version info
  bin\            output
  GO.bat          build
  README.txt

tuning (edit client\app.cpp top, rebuild)
-----------------------------------------
  aim_key    hold key: VK_XBUTTON2 = mouse5, VK_RBUTTON = right-click/ADS
  fov_px     scan radius around crosshair (px)
  smooth     higher = slower pull. 1 = snap. 3-5 = human-ish
  bone       BONE_HEAD, BONE_NECK, BONE_CHEST

re-deriving offsets after a Siege patch
---------------------------------------
Y10S4.3 is baked in. Siege shuffles its layout every major (~3 months).
when it stops working, open RainbowSix.exe in IDA/Ghidra, AOB-scan:

  GAME_MANAGER:
    48 8B 05 ? ? ? ? 48 8B 88 ? ? ? ? 48 85 C9 74 ? 48 8B 01 FF 50 ? 48 8B C8
    resolve the RIP-rel at +3.

  CAMERA_MGR:
    48 8B 0D ? ? ? ? 48 85 C9 74 ? F3 0F 10 81
    resolve RIP-rel at +3.

  ENTITY_LIST / ENTITY_COUNT:
    x64dbg on live game, break in match init, trace the loop iterating entities.

  PAWN / HEALTH / TEAM_ID:
    hardware breakpoint on your own HP after taking damage, back-trace.

  VIEW_MATRIX:
    find the 4x4 of floats whose row 4 matches camera world position.

  bone indices + 0x20 stride: stable since Y7.

notes on surviving a match
--------------------------
this is the simple-exe build — pure usermode RPM. BE's ring-3 handle scan
fires roughly every 30-90 min of play. mitigations baked in:
  - single OpenProcess at startup, not per-read
  - bounded read sizes, no scans
  - layered transparent overlay (BE doesn't scan foreign DCs)

for longer sessions do not run this across warmup -> live. restart r6_kit
between matches. for heavy use switch to the driver build (removed in v1
at your request; if you want it back, say so and we'll re-add the WDK path).
