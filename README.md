# Sunshine Native

An independent VISE phone frontend for **Real Garages VI 0.30.0** on VIModLoader.
It builds one x86-64 ASI. It contains no Real Garages gameplay code, payment
implementation or replacement Luau modules. It checks the version in the status
reply before enabling actions. Other versions are unsupported.

## Requirements

- The [original Real Garages VI 0.30.0 release](https://github.com/korpsicle/real-garages-vi/releases/tag/v0.30.0)
- The [VISE 1.2.0 Windows x64 runner bundle](https://github.com/letilav0/VISE/releases/tag/v1.2.0)
- A build of [VIModLoader](https://github.com/flashierpeak/VIModLoader) with
  the GameUI and VISE money changes on the companion `compat/real-garages-vi`
  branch. Stock beta 0.35 lacks these changes. The plugin ZIP does not
  contain a replacement loader. (I didn't send a PR yet)

## Install for a console test

Back up the story save and /data/viceport/saves together. The loader stores
garage data in a separate VFS profile shared across story saves. Loading a
different save does not restore the corresponding garage state. The earlier
console port used another storage format. It is not imported.

1. Move any older Real Garages port or Sunshine plugin out of the active mod
   directories with the game closed. Keep its backup.
2. Copy the original Real Garages `scripts` directory intact to
   `GTAVI-MODS/RealGaragesVI/scripts`. Keep all three entry scripts and
   all libraries.
3. Install one copy of `vise-luau.asi` in `GTAVI-MODS/VISE/plugins`. Install
   the VISE library scripts under `GTAVI-MODS/VISE/scripts/lib`. The staging
   tool includes the six modules used by this configuration.
4. Merge the plugin ZIP's GTAVI-MODS directory with your mod directory.
   The ASI belongs at `GTAVI-MODS/SunshineNative/plugins/sunshine-native.asi`.
   The test setup omits the original Windows plugins, including the WebView2
   host. Keep them out of the loader directories to avoid duplicate hosts.
   ViceHook is supplied by the loader.
5. In story free roam, select the Sunshine tile and press Cross. Use the
   D-pad to navigate, Cross to select and confirm, and Circle to cancel or
   return. Compare the displayed balance with the game before making any
   purchase. Check the in-game balance and ATM again after the first purchase.
   Save the story after transactions.

The app covers LLC formation, property purchases, registration, GPS, vehicle
delivery and repairs, moves, scuba equipment, Rafi hiring, messages and balances.
The original script determines the final fee and chooses wallet or BuckMe.
Quotes for vehicles and delivery can change while the game runs. After a lost
receipt, check the game balance and ownership before retrying. The frontend
never retries a purchase automatically.

This is a native text interface. Windows-only pictures, loadout, tracker and
performance plugins are outside this distribution. The loader has a partial
GameUI implementation. Map styling, parts, spawning, delivery and controller
behaviour still need a console test.

## Build independently

Use Python 3.10+ and MinGW-w64 x64 with g++, dlltool and objdump on PATH.
Put the [pinned VISE header](https://github.com/letilav0/VISE/blob/v1.2.0/sdk/include/vise.h)
in `local/sdk/include` or pass its directory with `--sdk`.

```powershell
python build.py --package
```

Only the header and this repository are required for the plugin build. The
result is `dist/Sunshine-Native-RGVI-0.30.0.zip`. The build checks the
header digest, PE architecture, exports and ViceHook imports.

To assemble a separate local test ZIP, supply the two original release archives.
This verifies their digests, copies the scripts byte for byte and includes the
VISE runner, selected libraries and this ASI. The original archives are read
only. The combined ZIP is a local build output excluded from Git.

```powershell
python stage.py real-garages-vi-0.30.0.zip VISE-Runner-Bundle-1.2.0-windows-x64.zip
```

## Offline integration test

Use a checkout of Real Garages VI at v0.30.0 and the Luau CLI. Run from this
repository's root. The first command runs the upstream simulator and captures
event messages. It writes only under out. The second loads the compiled ASI
in a mock host. Never install the mock ViceHook.dll from out.

```powershell
python tests/fixtures.py ../real-garages-vi path/to/luau.exe
python build.py --test
```

The ASI announces Sunshine through rgvi_phone.host, emits rgvi_phone.call and
listens for rgvi_phone.reply and the ssr.cars batches on rgvi_phone.to_page.
It validates request IDs, sequential chunks, batch identity, count and version.
The native tile ID is the loader's 32-bit FNV-1a of rgvi_sunshine. The test
uses the upstream simulated game and a mock ViceHook DLL. It cannot verify
hardware rendering or live game balances.
